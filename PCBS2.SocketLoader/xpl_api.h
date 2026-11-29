// xpl_api.h - PCBS2.XPL addon interface (PCBS2.XPL 1.0.6)
//
// Include this header in exactly the form below in your addon. The
// declarations fix the export signatures: defining an XPL_ export with a
// different return type or parameter list is a compile error instead of
// undefined behaviour at runtime. Define the exports with XPL_EXPORT as well,
// otherwise a changed parameter list compiles as a C++ overload that is never
// exported.
//
// Required exports:  XPL_Initialize, XPL_GetName, XPL_GetVersion
// Optional exports:  XPL_Tick, XPL_Shutdown, XPL_GetFlags
//
// Do not include this header in the loader itself.

#pragma once

#include <windows.h>
#include <psapi.h>
#include <stdint.h>
#ifndef __cplusplus
#include <stdbool.h>
#endif

#ifdef __cplusplus
#define XPL_EXTERN_C extern "C"
#else
#define XPL_EXTERN_C
#endif

#define XPL_EXPORT XPL_EXTERN_C __declspec(dllexport)

// ---------------------------------------------------------------------------
// Addon exports (implemented by the addon, called by XPL)
// ---------------------------------------------------------------------------

// Called once on Unity's main thread, inside the il2cpp_runtime_invoke hook,
// before the part database is loaded. IL2CPP calls are allowed here. gameDir
// is the game folder with a trailing backslash. Return false to reject the
// addon: hooks created up to this point are removed and the DLL is unloaded
// unless XPL_GetFlags returns XPL_ADDON_FLAG_NO_UNLOAD.
XPL_EXPORT bool XPL_Initialize(const char* gameDir);

// Display name and version for the XPL log. Must return static strings.
XPL_EXPORT const char* XPL_GetName(void);
XPL_EXPORT const char* XPL_GetVersion(void);

// Optional. Called on Unity's main thread, at most once per frame. During
// Unity's startup frame, which includes the part database load, it runs on
// every managed call instead. A crashing tick is disabled by XPL.
XPL_EXPORT void XPL_Tick(void);

// Optional. Called once when Unity quits, while IL2CPP is still alive.
// No XPL_Tick call starts after this. The DLL is not unloaded afterwards.
XPL_EXPORT void XPL_Shutdown(void);

// Optional. Read before XPL_Initialize.
XPL_EXPORT uint32_t XPL_GetFlags(void);

#define XPL_ADDON_FLAG_NONE      0u
#define XPL_ADDON_FLAG_NO_UNLOAD (1u << 0)   // never FreeLibrary this addon

// ---------------------------------------------------------------------------
// Loader services (implemented by XPL, called by the addon)
// ---------------------------------------------------------------------------

// Creates and enables a hook. *original receives the trampoline.
typedef bool (*XPL_CreateHookFn)(void* target, void* detour, void** original);

// 1.0.6+. Disables a hook created with XPL_CreateHook; it stays registered.
typedef bool (*XPL_DisableHookFn)(void* target);

// 1.0.6+. Removes a hook completely. Do not call the saved original pointer
// after this returns true.
typedef bool (*XPL_RemoveHookFn)(void* target);

typedef struct XplApi
{
    XPL_CreateHookFn  CreateHook;
    XPL_DisableHookFn DisableHook;   // null on XPL 1.0.5
    XPL_RemoveHookFn  RemoveHook;    // null on XPL 1.0.5
} XplApi;

// Finds the loader by its exports, independent of the proxy file name
// (version.dll, d3d11.dll, ...). The game process also loads the system
// version.dll, so looking the loader up by module name is not reliable.
// Call from XPL_Initialize or later, not from DllMain.
static inline bool XPL_ResolveApi(XplApi* api)
{
    HMODULE modules[512];
    DWORD needed = 0;
    DWORD count;
    DWORD i;

    if (!api)
        return false;

    api->CreateHook = NULL;
    api->DisableHook = NULL;
    api->RemoveHook = NULL;

    if (!K32EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &needed))
        return false;

    count = (needed < sizeof(modules) ? needed : (DWORD)sizeof(modules)) / sizeof(HMODULE);
    for (i = 0; i < count; ++i)
    {
        FARPROC createHook = GetProcAddress(modules[i], "XPL_CreateHook");
        if (!createHook)
            continue;

        api->CreateHook = (XPL_CreateHookFn)(void*)createHook;
        api->DisableHook = (XPL_DisableHookFn)(void*)GetProcAddress(modules[i], "XPL_DisableHook");
        api->RemoveHook = (XPL_RemoveHookFn)(void*)GetProcAddress(modules[i], "XPL_RemoveHook");
        return true;
    }

    return false;
}
