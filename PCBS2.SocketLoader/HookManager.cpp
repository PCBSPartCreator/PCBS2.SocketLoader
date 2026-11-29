#include "HookManager.h"
#include "Log.h"
#include "xpl_api.h"

namespace SocketLoader {
    namespace Hook {

        namespace {
            XplApi s_xpl = {};
            bool   s_ready = false;
        }

        bool Init(Logger& log) {
            if (s_ready)
                return true;

            // Finds XPL by its exports; the game also loads the system version.dll.
            if (!XPL_ResolveApi(&s_xpl)) {
                log.Log("[-] PCBS2.XPL hook service not found");
                return false;
            }

            s_ready = true;
            log.Debugf("[*] Using PCBS2.XPL hook service");
            return true;
        }

        bool Create(void* target, void* detour, void** original, const char* name, Logger& log) {
            if (!s_ready) {
                log.Logf("[-] Hook service not initialized: %s", name);
                return false;
            }
            if (!target) {
                log.Logf("[-] Hook target is null: %s", name);
                return false;
            }

            if (s_xpl.CreateHook(target, detour, original))   // creates and enables in one call
                return true;

            log.Logf("[-] XPL_CreateHook failed: %s", name);
            return false;
        }

    }
}
