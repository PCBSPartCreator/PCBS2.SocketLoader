#pragma once

#include <windows.h>
#include <sal.h>
#include <cstdarg>
#include <string>

namespace SocketLoader {

    // Plain Win32 file log in the style of PCBS2.XPL.log. Prefixes:
    // [+] success, [*] info, [!] warning, [-] error, [=] summary, [ ] skipped.
    class Logger {
    public:
        Logger() = default;
        ~Logger() { Close(); }

        Logger(const Logger&) = delete;
        Logger& operator=(const Logger&) = delete;

        bool Open(const std::wstring& path);
        void Close();

        // Debugf only writes with Debug=true in the config.
        void SetDebug(bool debug) { m_debug = debug; }
        bool IsDebug() const { return m_debug; }

        void Log(const char* msg);
        void Logf(_Printf_format_string_ const char* fmt, ...);
        void Debugf(_Printf_format_string_ const char* fmt, ...);

    private:
        void VLogf(const char* fmt, va_list args);
        void WriteLine(const char* s, size_t len);

        HANDLE  m_file = INVALID_HANDLE_VALUE;
        SRWLOCK m_lock = SRWLOCK_INIT;
        bool    m_debug = false;
    };

}