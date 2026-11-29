#pragma once

#include "SocketResolver.h"

namespace SocketLoader {

    // Debug=true only: logs FilterHolder.motherboardSockets whenever the shop
    // rebuilds it, to see which sockets end up in the filter.
    class FilterProbe {
    public:
        void Poll(const Il2CppApi& api, const SocketTargets& targets, Logger& log);

    private:
        void* m_field = nullptr;
        bool      m_disabled = false;
        void* m_lastArray = nullptr;
        uintptr_t m_lastLength = 0;
    };

}