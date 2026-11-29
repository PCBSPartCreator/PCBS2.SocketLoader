#pragma once

#include "Config.h"
#include "SocketResolver.h"

namespace SocketLoader {

    // Registers the custom sockets by replacing CpuSocketExt.s_names/s_used with
    // longer copies. Restores the originals if anything fails.
    bool PatchSocketTables(const Il2CppApi& api, const SocketTargets& targets,
        const std::vector<SocketEntry>& sockets, Logger& log);

}