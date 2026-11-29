#include "CoolerPatcher.h"
#include "Log.h"

namespace SocketLoader {

    namespace {

        const unsigned long long kPollIntervalMs = 100;
        const unsigned long long kStableDelayMs = 1500;   // addons may still be adding parts
        const unsigned long long kWaitTimeoutMs = 60000;

        // PartType values
        const int kAirCooler = 2;
        const int kLiquidCooler = 4;
        const int kCpuBlock = 23;

        using GetPartsFn = void* (*)(void* instance, void* method);
        using ListContainsFn = bool (*)(void* list, int value, void* method);
        using ListAddFn = void (*)(void* list, int value, void* method);

    }

    // List<CpuSocket> methods, called through their native pointers.
    struct CoolerPatcher::ListMethods {
        void* listClass = nullptr;
        void* containsMethod = nullptr;
        void* addMethod = nullptr;
        ListContainsFn contains = nullptr;
        ListAddFn      add = nullptr;

        bool Resolve(const Il2CppApi& api, void* list) {
            listClass = Il2CppLayout::ObjectClass(list);
            containsMethod = api.class_get_method_from_name(listClass, "Contains", 1);
            addMethod = api.class_get_method_from_name(listClass, "Add", 1);
            contains = reinterpret_cast<ListContainsFn>(Il2CppLayout::MethodPointer(containsMethod));
            add = reinterpret_cast<ListAddFn>(Il2CppLayout::MethodPointer(addMethod));
            return contains && add;
        }

        bool Contains(void* list, int id) const { return contains(list, id, containsMethod); }
        void Add(void* list, int id) const { add(list, id, addMethod); }
    };

    bool CoolerPatcher::Prepare(const Il2CppApi& api, const SocketTargets& targets,
        const std::vector<SocketEntry>& sockets, Logger& log)
    {
        if (!targets.coolers)
            return false;   // already reported by ResolveSocketTargets

        if (!Il2CppLayout::MethodPointer(targets.getPartsMethod)) {
            log.Log("[-] Cooler compatibility: PartsDatabase.GetParts has no native pointer");
            return false;
        }

        // s_names already holds the custom sockets, so they can be named here too.
        SocketTables tables;
        if (!ReadSocketTables(api, targets, tables)) {
            log.Log("[-] Cooler compatibility: socket names unavailable");
            return false;
        }

        for (const SocketEntry& e : sockets) {
            if (e.coolerMode == CoolerMode::None)
                continue;

            Rule rule;
            rule.socket = &e;
            rule.all = e.coolerMode == CoolerMode::All;

            for (const std::string& name : e.coolerSockets) {
                int found = -1;
                for (uintptr_t i = 0; i < tables.count && found < 0; ++i) {
                    if (static_cast<int>(i) != e.id && Il2CppLayout::SameAsciiName(tables.names[i], name))
                        found = static_cast<int>(i);
                }

                if (found >= 0)
                    rule.refIds.push_back(found);
                else
                    log.Logf("[!] [Socket.%s] CoolerSockets: unknown socket \"%s\" ignored", e.name.c_str(), name.c_str());
            }

            if (!rule.all && rule.refIds.empty()) {
                log.Logf("[!] [Socket.%s] CoolerSockets names no known socket; treated as None", e.name.c_str());
                continue;
            }
            m_rules.push_back(rule);
        }

        return !m_rules.empty();
    }

    void CoolerPatcher::Poll(const Il2CppApi& api, const SocketTargets& targets, Logger& log) {
        if (m_finished)
            return;

        void* parts = nullptr;
        if (PartsSettled(api, targets, parts, log)) {
            Patch(api, targets, parts, log);
            m_finished = true;
        }
    }

    // Waits until GetParts() returns the same count for kStableDelayMs.
    bool CoolerPatcher::PartsSettled(const Il2CppApi& api, const SocketTargets& targets, void*& parts, Logger& log) {
        const unsigned long long now = GetTickCount64();
        if (m_waitStartedAt == 0)
            m_waitStartedAt = now;

        if (now < m_nextPollAt)
            return false;
        m_nextPollAt = now + kPollIntervalMs;

        if (now - m_waitStartedAt > kWaitTimeoutMs) {
            log.Log("[-] Cooler compatibility: part database not ready after 60 s; skipped");
            m_finished = true;
            return false;
        }

        void* database = api.GetStatic(targets.partsDbInstanceField);
        auto getParts = reinterpret_cast<GetPartsFn>(Il2CppLayout::MethodPointer(targets.getPartsMethod));
        parts = database ? getParts(database, targets.getPartsMethod) : nullptr;

        const uintptr_t count = parts ? api.array_length(parts) : 0;
        if (count == 0) {
            if (!m_loggedWaiting) {
                m_loggedWaiting = true;
                log.Debugf("[*] Cooler compatibility: waiting for the part database");
            }
            return false;
        }

        if (count != m_lastPartCount) {
            m_lastPartCount = count;
            m_stableSince = now;
            log.Debugf("[*] Cooler compatibility: %zu parts, waiting for the database to settle", static_cast<size_t>(count));
            return false;
        }

        return now - m_stableSince >= kStableDelayMs;
    }

    void CoolerPatcher::Patch(const Il2CppApi& api, const SocketTargets& targets, void* parts, Logger& log) {
        const uintptr_t count = api.array_length(parts);
        if (!Il2CppLayout::ArrayLayoutMatches(parts, count)) {
            log.Log("[-] Cooler compatibility: GetParts returned an unexpected array layout");
            return;
        }

        void* const* data = Il2CppLayout::ArrayData<void*>(parts);
        ListMethods methods;
        int coolers = 0;
        int updated = 0;
        int additions = 0;
        int skipped = 0;

        for (uintptr_t i = 0; i < count; ++i) {
            void* part = data[i];
            if (!part)
                continue;

            const int type = Il2CppLayout::ReadField<int>(part, targets.partTypeOffset);
            void* expectedClass = nullptr;
            int requirementOffset = -1;

            if (type == kAirCooler || type == kLiquidCooler) {
                expectedClass = targets.coolerClass;
                requirementOffset = targets.coolerRequirementOffset;
            }
            else if (type == kCpuBlock) {
                expectedClass = targets.cpuBlockClass;
                requirementOffset = targets.cpuBlockRequirementOffset;
            }
            else {
                continue;
            }

            ++coolers;

            void* requirement = Il2CppLayout::ObjectClass(part) == expectedClass
                ? Il2CppLayout::ReadField<void*>(part, requirementOffset) : nullptr;
            void* list = Il2CppLayout::ObjectClass(requirement) == targets.requirementClass
                ? Il2CppLayout::ReadField<void*>(requirement, targets.requirementListOffset) : nullptr;
            if (!list) {
                ++skipped;
                continue;
            }

            if (!methods.listClass && !methods.Resolve(api, list)) {
                log.Log("[-] Cooler compatibility: List<CpuSocket>.Contains/Add not found");
                return;
            }

            const int before = additions;
            if (!ApplyRules(list, methods, additions, log))
                return;
            if (additions != before)
                ++updated;
        }

        for (const Rule& rule : m_rules)
            log.Debugf("[*] [Socket.%s] added to %d cooler(s)", rule.socket->name.c_str(), rule.coolers);

        if (skipped > 0)
            log.Logf("[!] Cooler compatibility: %d cooler(s) without a readable socket list skipped", skipped);

        log.Logf("[=] Cooler compatibility: %d entr%s added to %d of %d cooler(s)",
            additions, additions == 1 ? "y" : "ies", updated, coolers);
    }

    // Repeats until nothing changes, so a socket can follow another custom
    // socket regardless of their order in the INI.
    bool CoolerPatcher::ApplyRules(void* list, const ListMethods& methods, int& additions, Logger& log) {
        if (Il2CppLayout::ObjectClass(list) != methods.listClass) {
            log.Log("[-] Cooler compatibility: unexpected socket list class");
            return false;
        }

        bool changed = true;
        for (size_t pass = 0; changed && pass <= m_rules.size(); ++pass) {
            changed = false;

            for (Rule& rule : m_rules) {
                const int id = rule.socket->id;
                if (methods.Contains(list, id))
                    continue;

                bool match = rule.all;
                for (size_t i = 0; !match && i < rule.refIds.size(); ++i)
                    match = methods.Contains(list, rule.refIds[i]);
                if (!match)
                    continue;

                methods.Add(list, id);
                if (!methods.Contains(list, id)) {
                    log.Logf("[-] Cooler compatibility: socket %d could not be added", id);
                    return false;
                }

                ++rule.coolers;
                ++additions;
                changed = true;
            }
        }
        return true;
    }

}