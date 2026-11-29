#pragma once

#include "Config.h"
#include "SocketResolver.h"

namespace SocketLoader {

    // Hooks FilterHolder.SocketFilter so the shop filter shows custom socket
    // names instead of their numeric ids. All arguments must outlive the hook.
    bool InstallFilterHook(const Il2CppApi& api, const SocketTargets& targets,
        const std::vector<SocketEntry>& sockets, Logger& log);

}