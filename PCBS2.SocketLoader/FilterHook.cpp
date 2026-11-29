#include "FilterHook.h"
#include "HookManager.h"
#include "Log.h"

namespace SocketLoader {

    namespace {

        using SocketFilterFn = void* (*)(void* part, void* method);
        using ListGetCountFn = int (*)(void* list, void* method);
        using ListGetItemFn = int (*)(void* list, int index, void* method);

        // Upper bound for List<CpuSocket>.Count read through a raw method pointer.
        const int kMaxListSize = 512;

        struct ListAccessors {
            void* listClass = nullptr;
            void* countMethod = nullptr;
            void* itemMethod = nullptr;
            ListGetCountFn getCount = nullptr;
            ListGetItemFn  getItem = nullptr;
        };

        // The detour has no context parameter, so its state lives here.
        struct HookState {
            const Il2CppApi* api = nullptr;
            const SocketTargets* targets = nullptr;
            const std::vector<SocketEntry>* sockets = nullptr;
            Logger* log = nullptr;
            SocketFilterFn                  original = nullptr;
            ListAccessors                   list;
            void* stringClass = nullptr;

            bool faulted = false;
            bool errorLogged = false;
            bool singleLogged = false;
            bool coolerLogged = false;
            bool cpuBlockLogged = false;
        };

        HookState g;

        void LogErrorOnce(const char* message) {
            if (!g.errorLogged) {
                g.errorLogged = true;
                g.log->Log(message);
            }
        }

        // True for committed, executable memory inside GameAssembly.dll.
        bool IsGameCode(const void* address) {
            HMODULE module = nullptr;
            if (!address || !GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                static_cast<LPCWSTR>(address), &module) ||
                module != GetModuleHandleW(L"GameAssembly.dll"))
                return false;

            MEMORY_BASIC_INFORMATION mbi = {};
            const DWORD executable = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            return VirtualQuery(address, &mbi, sizeof(mbi)) &&
                mbi.State == MEM_COMMIT &&
                !(mbi.Protect & PAGE_GUARD) &&
                (mbi.Protect & executable);
        }

        const SocketEntry* FindSocket(int id) {
            for (const SocketEntry& e : *g.sockets) {
                if (e.id == id)
                    return &e;
            }
            return nullptr;
        }

        // Socket id of a CPU or motherboard, -1 for other parts.
        int SingleSocket(void* part) {
            void* klass = Il2CppLayout::ObjectClass(part);
            if (klass == g.targets->cpuClass)
                return Il2CppLayout::ReadField<int>(part, g.targets->cpuSocketOffset);
            if (klass == g.targets->mbClass)
                return Il2CppLayout::ReadField<int>(part, g.targets->mbSocketOffset);
            return -1;
        }

        // List<CpuSocket> of a cooler or CPU block, nullptr for other parts.
        void* SocketList(void* part) {
            const SocketTargets& t = *g.targets;
            if (!t.coolers)
                return nullptr;

            void* klass = Il2CppLayout::ObjectClass(part);
            int offset = -1;
            if (klass == t.coolerClass)
                offset = t.coolerRequirementOffset;
            else if (klass == t.cpuBlockClass)
                offset = t.cpuBlockRequirementOffset;
            else
                return nullptr;

            void* requirement = Il2CppLayout::ReadField<void*>(part, offset);
            if (Il2CppLayout::ObjectClass(requirement) != t.requirementClass)
                return nullptr;

            return Il2CppLayout::ReadField<void*>(requirement, t.requirementListOffset);
        }

        bool ResolveListAccessors(void* list) {
            void* klass = Il2CppLayout::ObjectClass(list);
            if (!klass)
                return false;
            if (klass == g.list.listClass)
                return true;

            ListAccessors a;
            a.listClass = klass;
            a.countMethod = g.api->class_get_method_from_name(klass, "get_Count", 0);
            a.itemMethod = g.api->class_get_method_from_name(klass, "get_Item", 1);
            void* count = Il2CppLayout::MethodPointer(a.countMethod);
            void* item = Il2CppLayout::MethodPointer(a.itemMethod);
            a.getCount = reinterpret_cast<ListGetCountFn>(count);
            a.getItem = reinterpret_cast<ListGetItemFn>(item);

            if (!IsGameCode(count) || !IsGameCode(item)) {
                LogErrorOnce("[-] Socket filter: List<CpuSocket>.Count/Item not found");
                return false;
            }

            g.list = a;
            return true;
        }

        void* NewStringArray(void* const* values, size_t count) {
            if (!g.stringClass) {
                void* names = g.api->GetStatic(g.targets->namesField);
                g.stringClass = g.api->class_get_element_class(Il2CppLayout::ObjectClass(names));
                if (!g.stringClass)
                    return nullptr;
            }

            void* array = g.api->array_new(g.stringClass, count);
            if (!Il2CppLayout::ArrayLayoutMatches(array, count)) {
                LogErrorOnce("[-] Socket filter: generated array uses an unexpected IL2CPP layout");
                return nullptr;
            }

            void** data = Il2CppLayout::ArrayData<void*>(array);
            for (size_t i = 0; i < count; ++i)
                g.api->SetRef(array, &data[i], values[i]);
            return array;
        }

        // The patched s_names already holds the string, so nothing is allocated for it.
        void* SingleSocketFilter(const SocketEntry& socket, const SocketTables& tables) {
            void* name = static_cast<uintptr_t>(socket.id) < tables.count ? tables.names[socket.id] : nullptr;
            if (!name)
                name = g.api->string_new(socket.displayName.c_str());

            if (!g.singleLogged) {
                g.singleLogged = true;
                g.log->Debugf("[*] Socket filter returns \"%s\" for socket %d", socket.displayName.c_str(), socket.id);
            }
            return name ? NewStringArray(&name, 1) : nullptr;
        }

        // Names of all used sockets in the list, or nullptr if none of them is
        // custom and the game's filter can handle it.
        void* SocketListFilter(void* part, void* list, const SocketTables& tables) {
            if (!ResolveListAccessors(list))
                return nullptr;

            const int count = g.list.getCount(list, g.list.countMethod);
            if (count <= 0)
                return nullptr;
            if (count > kMaxListSize) {
                LogErrorOnce("[-] Socket filter: socket list returned an invalid item count");
                return nullptr;
            }

            int ids[kMaxListSize];
            void* names[kMaxListSize];
            int found = 0;
            int custom = 0;

            for (int i = 0; i < count; ++i) {
                const int id = g.list.getItem(list, i, g.list.itemMethod);
                if (id < 0 || static_cast<uintptr_t>(id) >= tables.count || !tables.used[id])
                    continue;

                void* name = tables.names[id];
                if (Il2CppLayout::StringLength(name) <= 0)
                    continue;

                bool duplicate = false;
                for (int j = 0; j < found && !duplicate; ++j)
                    duplicate = ids[j] == id;
                if (duplicate)
                    continue;

                ids[found] = id;
                names[found] = name;
                ++found;
                if (FindSocket(id))
                    ++custom;
            }

            if (custom == 0)
                return nullptr;

            void* klass = Il2CppLayout::ObjectClass(part);
            bool& logged = klass == g.targets->coolerClass ? g.coolerLogged : g.cpuBlockLogged;
            if (!logged) {
                logged = true;
                g.log->Debugf("[*] Socket filter for a %s returns %d socket(s), %d custom",
                    klass == g.targets->coolerClass ? "cooler" : "CPU block", found, custom);
            }

            return NewStringArray(names, static_cast<size_t>(found));
        }

        // nullptr leaves the part to the game's filter.
        void* CustomSocketFilter(void* part) {
            const SocketEntry* socket = nullptr;
            void* list = nullptr;

            const int id = SingleSocket(part);
            if (id >= 0)
                socket = FindSocket(id);
            else
                list = SocketList(part);

            if (!socket && !list)
                return nullptr;

            SocketTables tables;
            if (!ReadSocketTables(*g.api, *g.targets, tables)) {
                LogErrorOnce("[-] Socket filter: socket tables unavailable");
                return nullptr;
            }

            return socket
                ? SingleSocketFilter(*socket, tables)
                : SocketListFilter(part, list, tables);
        }

        // Object-free for SEH. The game's filter is called outside of this so
        // its managed exceptions are not swallowed.
        bool SafeCustomSocketFilter(void* part, void** result) {
            __try {
                *result = CustomSocketFilter(part);
                return true;
            }
            __except (EXCEPTION_EXECUTE_HANDLER) {
                *result = nullptr;
                return false;
            }
        }

        void* DetourSocketFilter(void* part, void* method) {
            if (part && !g.faulted) {
                void* result = nullptr;
                if (!SafeCustomSocketFilter(part, &result)) {
                    g.faulted = true;
                    g.log->Log("[-] Socket filter faulted; using the game's filter from now on");
                }
                else if (result) {
                    return result;
                }
            }
            return g.original(part, method);
        }

    }

    bool InstallFilterHook(const Il2CppApi& api, const SocketTargets& targets,
        const std::vector<SocketEntry>& sockets, Logger& log)
    {
        if (!targets.parts) {
            log.Log("[!] Socket filter: not hooked, CPU/motherboard targets missing");
            return false;
        }

        void* holder = api.class_from_name(targets.image, "PCBS2.UI.Filters", "FilterHolder");
        void* method = holder ? api.class_get_method_from_name(holder, "SocketFilter", 1) : nullptr;
        void* target = Il2CppLayout::MethodPointer(method);
        if (!target) {
            log.Log("[-] Method not found: PCBS2.UI.Filters.FilterHolder.SocketFilter");
            return false;
        }
        if (!IsGameCode(target)) {
            log.Log("[-] FilterHolder.SocketFilter does not point into GameAssembly.dll");
            return false;
        }

        g.api = &api;
        g.targets = &targets;
        g.sockets = &sockets;
        g.log = &log;

        if (!Hook::Create(target, reinterpret_cast<void*>(&DetourSocketFilter),
            reinterpret_cast<void**>(&g.original), "FilterHolder.SocketFilter", log))
            return false;

        log.Log("[+] Hooked FilterHolder.SocketFilter");
        return true;
    }

}