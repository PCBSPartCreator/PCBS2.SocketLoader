#pragma once

#include "Config.h"
#include "SocketResolver.h"

#include <vector>

namespace SocketLoader {

    // Adds the custom sockets to the socket lists of stock coolers and CPU blocks,
    // as configured by CoolerSockets. Coolers only exist once the part database
    // has loaded, so the actual patch runs from the tick.
    class CoolerPatcher {
    public:
        // Resolves the CoolerSockets names. Returns false if there is nothing to patch.
        bool Prepare(const Il2CppApi& api, const SocketTargets& targets,
            const std::vector<SocketEntry>& sockets, Logger& log);

        void Poll(const Il2CppApi& api, const SocketTargets& targets, Logger& log);

        bool Finished() const { return m_finished; }

    private:
        struct Rule {
            const SocketEntry* socket = nullptr;
            bool               all = false;
            std::vector<int>   refIds;
            int                coolers = 0;
        };

        struct ListMethods;

        bool PartsSettled(const Il2CppApi& api, const SocketTargets& targets, void*& parts, Logger& log);
        void Patch(const Il2CppApi& api, const SocketTargets& targets, void* parts, Logger& log);
        bool ApplyRules(void* list, const ListMethods& methods, int& additions, Logger& log);

        std::vector<Rule>  m_rules;
        bool               m_finished = false;
        bool               m_loggedWaiting = false;
        uintptr_t          m_lastPartCount = 0;
        unsigned long long m_waitStartedAt = 0;
        unsigned long long m_stableSince = 0;
        unsigned long long m_nextPollAt = 0;
    };

}