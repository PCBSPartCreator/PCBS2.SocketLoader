#pragma once

#include "Paths.h"

#include <string>
#include <vector>

namespace SocketLoader {

    class Logger;

    struct AddonConfig {
        bool enabled = true;   // EnableSocketLoader
        bool debug = false;
    };

    // CoolerSockets: which stock coolers and CPU blocks accept the socket.
    enum class CoolerMode {
        All,    // every cooler
        None,   // only coolers that list the socket themselves
        List    // coolers that already fit one of coolerSockets
    };

    struct SocketEntry {
        std::string              name;          // section suffix, e.g. "AM6" in [Socket.AM6]
        int                      id = -1;
        std::string              displayName;
        CoolerMode               coolerMode = CoolerMode::All;
        std::vector<std::string> coolerSockets; // socket names, CoolerMode::List only
    };

    struct Config {
        AddonConfig              addon;
        std::vector<SocketEntry> sockets;   // enabled and valid entries only
    };

    // Reads PCBS2.SocketLoader.ini. Creates it on first start and migrates the
    // pre-1.0.2 sockets.ini if one is found.
    void LoadConfig(const Paths& paths, Logger& log, Config& out);

}