#include "Paths.h"

#include <windows.h>

namespace SocketLoader {

    namespace {

        std::wstring ModulePath(HMODULE module) {
            std::wstring path(32768, L'\0');
            const DWORD len = GetModuleFileNameW(module, &path[0], static_cast<DWORD>(path.size()));
            path.resize(len);
            return path;
        }

        // Folder of a file path, with a trailing backslash.
        std::wstring FolderOf(const std::wstring& path) {
            const size_t slash = path.find_last_of(L"\\/");
            return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash + 1);
        }

    }

    Paths Paths::FromModule() {
        HMODULE self = nullptr;
        if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&Paths::FromModule), &self))
            return Paths();

        Paths p;
        p.gameDir = FolderOf(ModulePath(nullptr));
        p.addonDir = FolderOf(ModulePath(self));
        p.logFile = p.addonDir + L"PCBS2.SocketLoader.log";
        p.configFile = p.addonDir + L"PCBS2.SocketLoader.ini";
        p.socketsFile = p.addonDir + L"sockets.ini";
        return p;
    }

    std::string ToUtf8(const std::wstring& s) {
        if (s.empty())
            return std::string();

        const int len = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
            nullptr, 0, nullptr, nullptr);
        if (len <= 0)
            return std::string();

        std::string out(static_cast<size_t>(len), '\0');
        WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()),
            &out[0], len, nullptr, nullptr);
        return out;
    }

}