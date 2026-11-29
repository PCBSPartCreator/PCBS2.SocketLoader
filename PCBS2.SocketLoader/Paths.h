#pragma once

#include <string>

namespace SocketLoader {

    struct Paths {
        std::wstring gameDir;      // folder of the game exe
        std::wstring addonDir;     // folder of this DLL, anywhere below addons
        std::wstring logFile;
        std::wstring configFile;
        std::wstring socketsFile;  // pre-1.0.2 socket list, migrated into configFile

        static Paths FromModule();
    };

    std::string ToUtf8(const std::wstring& s);

}
