#include "Addon.h"
#include "FilterHook.h"
#include "HookManager.h"
#include "SocketPatcher.h"
#include "version.h"

namespace SocketLoader {

    Addon& Addon::Get() {
        static Addon instance;
        return instance;
    }

    const char* Addon::Name() { return "PCBS2.SocketLoader"; }
    const char* Addon::Version() { return SL_VERSION_STR; }

    bool Addon::Initialize() {
        if (m_initialized)
            return true;

        m_paths = Paths::FromModule();
        if (!m_log.Open(m_paths.logFile))
            return false;

        m_log.Logf("[*] Addon folder: %s", ToUtf8(m_paths.addonDir).c_str());

        LoadConfig(m_paths, m_log, m_config);
        m_log.Debugf("[*] Game folder: %s", ToUtf8(m_paths.gameDir).c_str());

        if (!m_config.addon.enabled) {
            m_log.Log("[*] Disabled in config (EnableSocketLoader=false)");
            m_initialized = true;
            return true;
        }

        if (!SetupSockets()) {
            m_log.Log("[-] Initialize failed; addon disabled");
            return false;
        }

        m_initialized = true;
        m_log.Log("[+] Ready");
        return true;
    }

    // Runs inside XPL_Initialize: main thread, IL2CPP ready and the part database
    // not loaded yet, so parts using a custom socket import with a valid id.
    bool Addon::SetupSockets() {
        if (m_config.sockets.empty())
            return true;

        if (!m_api.Resolve(GetModuleHandleW(L"GameAssembly.dll"), m_log) ||
            !ResolveSocketTargets(m_api, m_targets, m_log) ||
            !PatchSocketTables(m_api, m_targets, m_config.sockets, m_log))
            return false;

        if (Hook::Init(m_log))
            InstallFilterHook(m_api, m_targets, m_config.sockets, m_log);

        m_coolerPending = m_coolerPatcher.Prepare(m_api, m_targets, m_config.sockets, m_log);
        return true;
    }

    // Only the cooler patch waits for the part database; after that the tick
    // goes idle unless the debug probe is running.
    void Addon::Tick() {
        if (m_settled || !m_initialized)
            return;

        ++m_tickCount;

        if (m_coolerPending) {
            m_coolerPatcher.Poll(m_api, m_targets, m_log);
            m_coolerPending = !m_coolerPatcher.Finished();
        }

        if (m_config.addon.debug && m_targets.tables) {
            m_filterProbe.Poll(m_api, m_targets, m_log);
            return;
        }

        m_settled = !m_coolerPending;
    }

    void Addon::Shutdown() {
        if (m_initialized) {
            m_log.Logf("[*] Shutdown after %llu tick(s)", m_tickCount);
            m_initialized = false;
        }
        m_log.Close();
    }

}