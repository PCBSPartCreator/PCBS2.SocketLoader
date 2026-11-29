#pragma once

#include <string>
#include <utility>
#include <vector>

namespace SocketLoader {

    struct IniSection {
        std::string name;
        std::vector<std::pair<std::string, std::string>> values;   // file order, duplicate keys: last wins

        // Empty string if the key is missing.
        std::string Get(const char* key) const;
    };

    // Minimal INI reader: [sections], key=value, ';' and '#' comments, optional UTF-8 BOM.
    bool LoadIni(const std::wstring& path, std::vector<IniSection>& sections);

    std::string IniTrim(const std::string& s);
    bool IniEquals(const std::string& a, const char* b);   // ASCII case-insensitive
    bool IniParseBool(const std::string& s, bool& out);     // true/false, 1/0, yes/no

}