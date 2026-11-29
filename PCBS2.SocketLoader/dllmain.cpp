#include <windows.h>

#include "xpl_api.h"
#include "Addon.h"

// No DllMain on purpose: the CRT supplies a default one. DisableThreadLibraryCalls
// is not allowed with the static CRT, which needs the thread notifications.

// RTTI is off and type_info::name() is never called, so the CRT's cleanup has
// nothing to free; its own version would pull in the C++ name undecorator.
extern "C" void __cdecl __std_type_info_destroy_list(void*) {}

XPL_EXPORT const char* XPL_GetName() {
    return SocketLoader::Addon::Name();
}

XPL_EXPORT const char* XPL_GetVersion() {
    return SocketLoader::Addon::Version();
}

// gameDir is ANSI; the addon takes all paths from its own DLL location instead.
XPL_EXPORT bool XPL_Initialize(const char* /*gameDir*/) {
    return SocketLoader::Addon::Get().Initialize();
}

XPL_EXPORT void XPL_Tick() {
    SocketLoader::Addon::Get().Tick();
}

XPL_EXPORT void XPL_Shutdown() {
    SocketLoader::Addon::Get().Shutdown();
}