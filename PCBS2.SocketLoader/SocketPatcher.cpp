#include "SocketPatcher.h"
#include "Log.h"

#include <cstring>

namespace SocketLoader {

    namespace {

        // Config limits ids to 100-999, so the tables never exceed 1000 entries.
        uintptr_t RequiredLength(uintptr_t oldLen, const std::vector<SocketEntry>& sockets) {
            uintptr_t len = oldLen;
            for (const SocketEntry& e : sockets) {
                if (static_cast<uintptr_t>(e.id) + 1 > len)
                    len = static_cast<uintptr_t>(e.id) + 1;
            }
            return len;
        }

        // Allocates an array of the same element type; logs and returns nullptr on failure.
        void* NewArrayLike(const Il2CppApi& api, void* current, uintptr_t oldLen, uintptr_t newLen,
            const char* fieldName, Logger& log)
        {
            if (!Il2CppLayout::ArrayLayoutMatches(current, oldLen)) {
                log.Logf("[-] %s uses an unexpected IL2CPP array layout", fieldName);
                return nullptr;
            }

            void* elementClass = api.class_get_element_class(Il2CppLayout::ObjectClass(current));
            void* array = elementClass ? api.array_new(elementClass, newLen) : nullptr;
            if (!Il2CppLayout::ArrayLayoutMatches(array, newLen)) {
                log.Logf("[-] Could not allocate a new %s array", fieldName);
                return nullptr;
            }
            return array;
        }

        bool StoreAndVerify(const Il2CppApi& api, void* field, void* array, const char* fieldName, Logger& log) {
            api.field_static_set_value(field, array);
            if (api.GetStatic(field) == array)
                return true;

            log.Logf("[-] %s was not updated", fieldName);
            return false;
        }

        void WarnStockNameClash(const SocketEntry& e, void* const* stockNames, uintptr_t stockCount, Logger& log) {
            for (uintptr_t i = 0; i < stockCount; ++i) {
                if (stockNames[i] && Il2CppLayout::SameAsciiName(stockNames[i], e.displayName)) {
                    log.Logf("[!] [Socket.%s] uses the stock name \"%s\" (id %zu); "
                        "parts naming this socket may resolve to the stock one",
                        e.name.c_str(), e.displayName.c_str(), static_cast<size_t>(i));
                    return;
                }
            }
        }

        bool PatchNames(const Il2CppApi& api, void* field, void* current,
            const std::vector<SocketEntry>& sockets, Logger& log)
        {
            const uintptr_t oldLen = api.array_length(current);
            const uintptr_t newLen = RequiredLength(oldLen, sockets);
            log.Debugf("[*] s_names: %zu -> %zu entries", static_cast<size_t>(oldLen), static_cast<size_t>(newLen));

            void* array = NewArrayLike(api, current, oldLen, newLen, "s_names", log);
            if (!array)
                return false;

            void** const oldData = Il2CppLayout::ArrayData<void*>(current);
            void** const newData = Il2CppLayout::ArrayData<void*>(array);

            for (uintptr_t i = 0; i < oldLen; ++i)
                api.SetRef(array, &newData[i], oldData[i]);

            // Unused ids between the stock sockets and the custom ones get "" instead of null.
            void* empty = api.string_new("");
            for (uintptr_t i = oldLen; i < newLen; ++i)
                api.SetRef(array, &newData[i], empty);

            for (const SocketEntry& e : sockets) {
                WarnStockNameClash(e, oldData, oldLen, log);
                api.SetRef(array, &newData[e.id], api.string_new(e.displayName.c_str()));
                log.Debugf("[*] s_names[%d] = \"%s\"", e.id, e.displayName.c_str());
            }

            return StoreAndVerify(api, field, array, "s_names", log);
        }

        bool PatchUsed(const Il2CppApi& api, void* field, void* current,
            const std::vector<SocketEntry>& sockets, Logger& log)
        {
            const uintptr_t oldLen = api.array_length(current);
            const uintptr_t newLen = RequiredLength(oldLen, sockets);

            void* array = NewArrayLike(api, current, oldLen, newLen, "s_used", log);
            if (!array)
                return false;

            uint8_t* const newData = Il2CppLayout::ArrayData<uint8_t>(array);
            std::memcpy(newData, Il2CppLayout::ArrayData<uint8_t>(current), static_cast<size_t>(oldLen));

            for (const SocketEntry& e : sockets)
                newData[e.id] = 1;

            return StoreAndVerify(api, field, array, "s_used", log);
        }

    }

    bool PatchSocketTables(const Il2CppApi& api, const SocketTargets& targets,
        const std::vector<SocketEntry>& sockets, Logger& log)
    {
        // The tables are filled by the static constructor, which may not have run yet.
        if (api.runtime_class_init)
            api.runtime_class_init(targets.cpuSocketExtClass);

        void* names = api.GetStatic(targets.namesField);
        void* used = api.GetStatic(targets.usedField);
        if (!names || !used) {
            log.Log("[-] Socket tables are not initialized");
            return false;
        }

        if (!PatchNames(api, targets.namesField, names, sockets, log) ||
            !PatchUsed(api, targets.usedField, used, sockets, log)) {
            api.field_static_set_value(targets.namesField, names);
            api.field_static_set_value(targets.usedField, used);

            if (api.GetStatic(targets.namesField) == names && api.GetStatic(targets.usedField) == used)
                log.Log("[-] Socket patch failed; original socket tables restored");
            else
                log.Log("[-] Socket patch failed and the socket tables could not be restored");
            return false;
        }

        std::string list;
        for (const SocketEntry& e : sockets) {
            if (!list.empty())
                list += ", ";
            list += e.displayName + " (" + std::to_string(e.id) + ")";
        }
        log.Logf("[+] Sockets registered: %s", list.c_str());
        return true;
    }

}