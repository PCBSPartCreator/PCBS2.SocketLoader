#include "Config.h"
#include "Ini.h"
#include "Log.h"

#include <windows.h>
#include <cstdlib>

namespace SocketLoader {

    namespace {

        const char   kSocketPrefix[] = "Socket.";
        const size_t kSocketPrefixLen = sizeof(kSocketPrefix) - 1;

        // Written on top of every new or migrated INI. No column alignment,
        // editors with proportional fonts would break it.
        const char kIniHeader[] =
            "; ----------------------------------------------------------------\r\n"
            "; PCBS2.SocketLoader\r\n"
            "; ----------------------------------------------------------------\r\n"
            ";\r\n"
            "; [General]\r\n"
            ";   EnableSocketLoader: turns the addon on or off (true / false)\r\n"
            ";   Debug: writes every step to the log (true / false)\r\n"
            ";\r\n"
            "; [Socket.<Name>]\r\n"
            ";   One section per custom socket. <Name> is a free label.\r\n"
            ";   Enabled: loads this socket (true / false)\r\n"
            ";   Id: unique socket number (100 - 999)\r\n"
            ";   DisplayName: socket name in part XML files and the shop (any text)\r\n"
            ";   CoolerSockets: coolers that fit this socket\r\n"
            ";     All = every cooler\r\n"
            ";     None = only coolers that list this socket\r\n"
            ";     AM5, AM4 = coolers that already fit one of these sockets\r\n"
            ";\r\n"
            "; Example, copy it below and remove the semicolons:\r\n"
            ";\r\n"
            "; [Socket.AM6]\r\n"
            "; Enabled=true\r\n"
            "; Id=100\r\n"
            "; DisplayName=AM6\r\n"
            "; CoolerSockets=AM5, AM4\r\n"
            "; ----------------------------------------------------------------\r\n"
            "\r\n";

        const char kDefaultBody[] =
            "[General]\r\n"
            "EnableSocketLoader=true\r\n"
            "Debug=false\r\n";

        using IniSections = std::vector<IniSection>;

        // ------------------------------------------------------------
        // Helpers
        // ------------------------------------------------------------

        bool FileExists(const std::wstring& path) {
            const DWORD attr = GetFileAttributesW(path.c_str());
            return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
        }

        bool WriteTextFile(const std::wstring& path, const std::string& content) {
            HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return false;

            DWORD written = 0;
            const BOOL ok = WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
            CloseHandle(file);
            return ok && written == content.size();
        }

        bool ParseInt(const std::string& s, int& out) {
            if (s.empty())
                return false;

            char* end = nullptr;
            const long v = std::strtol(s.c_str(), &end, 10);
            if (*end != '\0')
                return false;

            out = static_cast<int>(v);
            return true;
        }

        const char* BoolText(bool b) { return b ? "true" : "false"; }

        // Leaves the field untouched if the key is missing or not a bool.
        void ReadBool(const IniSection& s, const char* key, bool& field) {
            IniParseBool(s.Get(key), field);
        }

        bool IsSocketSection(const std::string& name) {
            return name.size() > kSocketPrefixLen && IniEquals(name.substr(0, kSocketPrefixLen), kSocketPrefix);
        }

        bool HasSocketSections(const IniSections& ini) {
            for (const IniSection& s : ini) {
                if (IsSocketSection(s.name))
                    return true;
            }
            return false;
        }

        // ------------------------------------------------------------
        // Migration from the pre-1.0.2 layout: toggles in [General]/[Runtime]
        // of this INI, socket list in sockets.ini as "<Id> = <Name>". Either
        // file alone is enough to trigger it.
        // ------------------------------------------------------------

        std::string SectionLabel(const std::string& displayName, int id, const std::vector<std::string>& used) {
            std::string label;
            for (char c : displayName) {
                if (c != ' ' && c != '.' && c != '[' && c != ']')
                    label.push_back(c);
            }
            if (label.empty())
                label = std::to_string(id);

            for (const std::string& u : used) {
                if (IniEquals(u, label.c_str())) {
                    label += "_" + std::to_string(id);
                    break;
                }
            }
            return label;
        }

        // A pre-1.0.2 config has a [Runtime] section or [General] EnableSockets.
        bool IsLegacyConfig(const IniSections& ini) {
            for (const IniSection& s : ini) {
                if (IniEquals(s.name, "Runtime") ||
                    (IniEquals(s.name, "General") && !s.Get("EnableSockets").empty()))
                    return true;
            }
            return false;
        }

        struct LegacyToggles {
            bool enabled = true;
            bool debug = false;
            bool coolers = true;
        };

        // HookFilter has no counterpart: the filter hook is always installed now.
        LegacyToggles ReadLegacyToggles(const IniSections& oldConfig) {
            LegacyToggles t;
            for (const IniSection& s : oldConfig) {
                bool b = false;
                if (IniEquals(s.name, "General")) {
                    ReadBool(s, "EnableSockets", t.enabled);
                    if (IniParseBool(s.Get("LogConfig"), b) && b)
                        t.debug = true;
                }
                else if (IniEquals(s.name, "Runtime")) {
                    // Without resolve or patch no socket was ever registered.
                    if ((IniParseBool(s.Get("ResolveEnabled"), b) && !b) ||
                        (IniParseBool(s.Get("PatchEnabled"), b) && !b))
                        t.enabled = false;
                    ReadBool(s, "PatchCoolerCompatibility", t.coolers);
                    if ((IniParseBool(s.Get("LogResolveSteps"), b) && b) ||
                        (IniParseBool(s.Get("DebugFilter"), b) && b))
                        t.debug = true;
                }
            }
            return t;
        }

        // Rewrites the config in the new layout. Sockets come from sockets.ini
        // if it exists; both old files are kept as .bak.
        void MigrateLegacy(const Paths& paths, const IniSections& oldConfig, Logger& log) {
            const bool hadSockets = FileExists(paths.socketsFile);
            IniSections legacy;
            if (hadSockets && !LoadIni(paths.socketsFile, legacy)) {
                log.Log("[-] Migration: sockets.ini is not readable; skipped");
                return;
            }

            const LegacyToggles t = ReadLegacyToggles(oldConfig);
            const char* coolers = t.coolers ? "All" : "None";

            std::string text = kIniHeader;
            text += "[General]\r\nEnableSocketLoader=";
            text += BoolText(t.enabled);
            text += "\r\nDebug=";
            text += BoolText(t.debug);
            text += "\r\n";

            std::vector<std::string> labels;
            for (const IniSection& s : legacy) {
                if (!IniEquals(s.name, "Sockets"))
                    continue;

                for (const auto& row : s.values) {
                    int id = -1;
                    if (!ParseInt(row.first, id) || row.second.empty())
                        continue;   // range and duplicates are checked on the next load

                    labels.push_back(SectionLabel(row.second, id, labels));
                    text += "\r\n[Socket." + labels.back() + "]\r\nEnabled=true\r\nId=" + row.first +
                        "\r\nDisplayName=" + row.second + "\r\nCoolerSockets=" + coolers + "\r\n";
                }
            }

            // Keep the old config until the new one is written, then back up both.
            const std::wstring configBak = paths.configFile + L".bak";
            const bool hadConfig = FileExists(paths.configFile);
            if (hadConfig && !MoveFileExW(paths.configFile.c_str(), configBak.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                log.Log("[-] Migration: the old config could not be backed up; skipped");
                return;
            }

            if (!WriteTextFile(paths.configFile, text)) {
                if (hadConfig)
                    MoveFileExW(configBak.c_str(), paths.configFile.c_str(), MOVEFILE_REPLACE_EXISTING);
                log.Log("[-] Migration: the new config could not be written; skipped");
                return;
            }

            if (hadSockets)
                MoveFileExW(paths.socketsFile.c_str(), (paths.socketsFile + L".bak").c_str(), MOVEFILE_REPLACE_EXISTING);

            log.Logf("[+] Migrated the pre-1.0.2 config: EnableSocketLoader=%s, Debug=%s, %zu socket(s) "
                "(old files kept as .bak)", BoolText(t.enabled), BoolText(t.debug), labels.size());
        }

        // ------------------------------------------------------------
        // Reading
        // ------------------------------------------------------------

        void ParseCoolerSockets(const std::string& value, SocketEntry& e) {
            const std::string v = IniTrim(value);
            if (v.empty() || IniEquals(v, "All")) {
                e.coolerMode = CoolerMode::All;
                return;
            }
            if (IniEquals(v, "None")) {
                e.coolerMode = CoolerMode::None;
                return;
            }

            size_t pos = 0;
            while (pos <= v.size()) {
                size_t comma = v.find(',', pos);
                if (comma == std::string::npos)
                    comma = v.size();

                const std::string name = IniTrim(v.substr(pos, comma - pos));
                if (!name.empty())
                    e.coolerSockets.push_back(name);
                pos = comma + 1;
            }

            e.coolerMode = e.coolerSockets.empty() ? CoolerMode::None : CoolerMode::List;
        }

        std::string CoolerText(const SocketEntry& e) {
            if (e.coolerMode != CoolerMode::List)
                return e.coolerMode == CoolerMode::All ? "All" : "None";

            std::string text;
            for (const std::string& name : e.coolerSockets) {
                if (!text.empty())
                    text += ", ";
                text += name;
            }
            return text;
        }

        // Returns false if the section is disabled or invalid; the reason is logged.
        bool ParseSocket(const IniSection& s, const std::vector<SocketEntry>& accepted, SocketEntry& e, Logger& log) {
            const char* sec = s.name.c_str();

            e.name = IniTrim(s.name.substr(kSocketPrefixLen));
            if (e.name.empty()) {
                log.Logf("[!] [%s] has no socket name; skipped", sec);
                return false;
            }

            bool enabled = true;
            ReadBool(s, "Enabled", enabled);
            if (!enabled) {
                log.Logf("[ ] [%s] disabled", sec);
                return false;
            }

            if (!ParseInt(s.Get("Id"), e.id)) {
                log.Logf("[!] [%s] missing or invalid Id; skipped", sec);
                return false;
            }
            if (e.id < 100 || e.id > 999) {
                log.Logf("[!] [%s] Id %d is outside 100-999; skipped", sec, e.id);
                return false;
            }

            e.displayName = s.Get("DisplayName");
            if (e.displayName.empty())
                e.displayName = e.name;

            for (const SocketEntry& other : accepted) {
                if (other.id == e.id || IniEquals(other.displayName, e.displayName.c_str())) {
                    log.Logf("[!] [%s] Id or DisplayName already used by [Socket.%s]; skipped", sec, other.name.c_str());
                    return false;
                }
            }

            ParseCoolerSockets(s.Get("CoolerSockets"), e);
            log.Debugf("[*] [%s] Id=%d DisplayName=\"%s\" CoolerSockets=%s",
                sec, e.id, e.displayName.c_str(), CoolerText(e).c_str());
            return true;
        }

        void ReadConfig(const IniSections& ini, Config& out, Logger& log) {
            for (const IniSection& s : ini) {
                if (IniEquals(s.name, "General")) {
                    ReadBool(s, "EnableSocketLoader", out.addon.enabled);
                    ReadBool(s, "Debug", out.addon.debug);
                }
            }

            log.SetDebug(out.addon.debug);
            if (!out.addon.enabled)
                return;

            for (const IniSection& s : ini) {
                if (IniEquals(s.name, "General"))
                    continue;

                if (!IsSocketSection(s.name)) {
                    log.Logf("[!] Unknown section [%s] ignored", s.name.c_str());
                    continue;
                }

                SocketEntry e;
                if (ParseSocket(s, out.sockets, e, log))
                    out.sockets.push_back(e);
            }
        }

    }

    void LoadConfig(const Paths& paths, Logger& log, Config& out) {
        IniSections ini;
        bool loaded = LoadIni(paths.configFile, ini);

        const bool legacySockets = FileExists(paths.socketsFile);
        if (HasSocketSections(ini)) {
            if (legacySockets)
                log.Log("[!] sockets.ini is no longer used; sockets are configured in PCBS2.SocketLoader.ini");
        }
        else if (legacySockets || IsLegacyConfig(ini)) {
            MigrateLegacy(paths, ini, log);
            loaded = LoadIni(paths.configFile, ini);
        }

        if (!loaded && !FileExists(paths.configFile) &&
            WriteTextFile(paths.configFile, std::string(kIniHeader) + kDefaultBody)) {
            log.Log("[+] Created default config: PCBS2.SocketLoader.ini");
            loaded = LoadIni(paths.configFile, ini);
        }
        if (!loaded)
            log.Log("[!] Config not readable; using defaults");

        ReadConfig(ini, out, log);
        if (!out.addon.enabled)
            return;

        if (out.sockets.empty())
            log.Log("[!] No sockets configured");
        else
            log.Logf("[+] Config loaded: %zu socket(s) enabled", out.sockets.size());
    }

}