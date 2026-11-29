#include "Log.h"
#include "version.h"

#include <strsafe.h>
#include <cstdarg>
#include <cstring>

namespace SocketLoader {

    bool Logger::Open(const std::wstring& path) {
        AcquireSRWLockExclusive(&m_lock);
        if (m_file != INVALID_HANDLE_VALUE)
            CloseHandle(m_file);

        m_file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

        const bool ok = m_file != INVALID_HANDLE_VALUE;
        if (ok) {
            static const char kBanner[] =
                "========================================\r\n"
                "PCBS2.SocketLoader v" SL_VERSION_STR " - Custom Socket Loader\r\n"
                "========================================";
            WriteLine(kBanner, sizeof(kBanner) - 1);
        }
        ReleaseSRWLockExclusive(&m_lock);
        return ok;
    }

    void Logger::Close() {
        AcquireSRWLockExclusive(&m_lock);
        if (m_file != INVALID_HANDLE_VALUE) {
            CloseHandle(m_file);
            m_file = INVALID_HANDLE_VALUE;
        }
        ReleaseSRWLockExclusive(&m_lock);
    }

    void Logger::Log(const char* msg) {
        if (!msg)
            return;

        AcquireSRWLockExclusive(&m_lock);
        if (m_file != INVALID_HANDLE_VALUE)
            WriteLine(msg, strlen(msg));
        ReleaseSRWLockExclusive(&m_lock);
    }

    void Logger::Logf(const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        VLogf(fmt, args);
        va_end(args);
    }

    void Logger::Debugf(const char* fmt, ...) {
        if (!m_debug)
            return;

        va_list args;
        va_start(args, fmt);
        VLogf(fmt, args);
        va_end(args);
    }

    void Logger::VLogf(const char* fmt, va_list args) {
        char buf[1024];
        StringCchVPrintfA(buf, ARRAYSIZE(buf), fmt, args);   // truncates, always terminated
        Log(buf);
    }

    // Caller holds m_lock. No flush: WriteFile data sits in the system cache
    // and still reaches the disk if the game crashes.
    void Logger::WriteLine(const char* s, size_t len) {
        DWORD written = 0;
        WriteFile(m_file, s, static_cast<DWORD>(len), &written, nullptr);
        WriteFile(m_file, "\r\n", 2, &written, nullptr);
    }

}