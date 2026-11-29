#include "Ini.h"

#include <windows.h>

namespace SocketLoader {

    namespace {

        char Lower(char c) {
            return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
        }

        bool ReadWholeFile(const std::wstring& path, std::string& data) {
            HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return false;

            char buf[4096];
            DWORD read = 0;
            while (ReadFile(file, buf, sizeof(buf), &read, nullptr) && read > 0)
                data.append(buf, read);
            CloseHandle(file);
            return true;
        }

        // "value   ; note" -> "value". A ';' without whitespace in front stays part of the value.
        std::string StripInlineComment(const std::string& value) {
            for (size_t i = 1; i < value.size(); ++i) {
                if (value[i] == ';' && (value[i - 1] == ' ' || value[i - 1] == '\t'))
                    return value.substr(0, i);
            }
            return value;
        }

        void SetValue(IniSection& section, const std::string& key, const std::string& value) {
            for (auto& kv : section.values) {
                if (IniEquals(kv.first, key.c_str())) {
                    kv.second = value;
                    return;
                }
            }
            section.values.emplace_back(key, value);
        }

    }

    std::string IniSection::Get(const char* key) const {
        for (const auto& kv : values) {
            if (IniEquals(kv.first, key))
                return kv.second;
        }
        return std::string();
    }

    std::string IniTrim(const std::string& s) {
        const char* ws = " \t\r\n";
        const size_t a = s.find_first_not_of(ws);
        if (a == std::string::npos)
            return std::string();
        return s.substr(a, s.find_last_not_of(ws) - a + 1);
    }

    bool IniEquals(const std::string& a, const char* b) {
        size_t i = 0;
        for (; i < a.size() && b[i]; ++i) {
            if (Lower(a[i]) != Lower(b[i]))
                return false;
        }
        return i == a.size() && b[i] == '\0';
    }

    bool IniParseBool(const std::string& s, bool& out) {
        if (IniEquals(s, "true") || IniEquals(s, "1") || IniEquals(s, "yes")) {
            out = true;
            return true;
        }
        if (IniEquals(s, "false") || IniEquals(s, "0") || IniEquals(s, "no")) {
            out = false;
            return true;
        }
        return false;
    }

    bool LoadIni(const std::wstring& path, std::vector<IniSection>& sections) {
        sections.clear();

        std::string data;
        if (!ReadWholeFile(path, data))
            return false;

        // A UTF-8 BOM would hide the first section header.
        if (data.compare(0, 3, "\xEF\xBB\xBF") == 0)
            data.erase(0, 3);

        IniSection* current = nullptr;   // keys before the first section are ignored

        size_t pos = 0;
        while (pos < data.size()) {
            size_t end = data.find('\n', pos);
            if (end == std::string::npos)
                end = data.size();

            const std::string line = IniTrim(data.substr(pos, end - pos));
            pos = end + 1;

            if (line.empty() || line[0] == ';' || line[0] == '#')
                continue;

            if (line[0] == '[') {
                const size_t close = line.find(']');
                if (close != std::string::npos) {
                    sections.emplace_back();
                    sections.back().name = IniTrim(line.substr(1, close - 1));
                    current = &sections.back();
                }
                continue;
            }

            const size_t eq = line.find('=');
            if (current && eq != std::string::npos) {
                const std::string key = IniTrim(line.substr(0, eq));
                if (!key.empty())
                    SetValue(*current, key, IniTrim(StripInlineComment(line.substr(eq + 1))));
            }
        }
        return true;
    }

}