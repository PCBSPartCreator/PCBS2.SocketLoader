#include "FilterProbe.h"
#include "Log.h"

#include <string>

namespace SocketLoader {

    namespace {

        const uintptr_t kMaxLogged = 64;

        // ASCII only; this is for the log, not for comparisons.
        void AppendName(std::string& out, const void* str) {
            const int32_t len = Il2CppLayout::StringLength(str);
            const uint16_t* chars = len > 0 ? Il2CppLayout::StringChars(str) : nullptr;
            for (int32_t i = 0; i < len && i < 64; ++i)
                out += (chars[i] >= 32 && chars[i] < 127) ? static_cast<char>(chars[i]) : '?';
        }

    }

    void FilterProbe::Poll(const Il2CppApi& api, const SocketTargets& targets, Logger& log) {
        if (m_disabled)
            return;

        if (!m_field) {
            void* holder = api.class_from_name(targets.image, "PCBS2.UI.Filters", "FilterHolder");
            m_field = holder ? api.class_get_field_from_name(holder, "motherboardSockets") : nullptr;
            if (!m_field) {
                log.Log("[-] FilterProbe: FilterHolder.motherboardSockets not found; disabled");
                m_disabled = true;
                return;
            }
            log.Log("[*] FilterProbe: watching FilterHolder.motherboardSockets");
        }

        void* array = api.GetStatic(m_field);
        if (!array)
            return;   // the shop has not built its filter yet

        const uintptr_t length = api.array_length(array);
        if (array == m_lastArray && length == m_lastLength)
            return;

        m_lastArray = array;
        m_lastLength = length;

        if (!Il2CppLayout::ArrayLayoutMatches(array, length)) {
            log.Log("[-] FilterProbe: motherboardSockets uses an unexpected IL2CPP array layout; disabled");
            m_disabled = true;
            return;
        }

        SocketTables tables;
        ReadSocketTables(api, targets, tables);

        const int* ids = Il2CppLayout::ArrayData<int>(array);
        std::string values;
        for (uintptr_t i = 0; i < length && i < kMaxLogged; ++i) {
            if (!values.empty())
                values += ", ";
            values += std::to_string(ids[i]);
            if (ids[i] >= 0 && static_cast<uintptr_t>(ids[i]) < tables.count) {
                values += ' ';
                AppendName(values, tables.names[ids[i]]);
            }
        }
        if (length > kMaxLogged)
            values += ", ...";

        log.Logf("[*] FilterProbe: motherboardSockets (%zu) = %s", static_cast<size_t>(length), values.c_str());
    }

}