// Single source of truth for the version. Also included by version.rc, so
// keep this file to plain #defines.
#ifndef SL_VERSION_H
#define SL_VERSION_H

#define SL_VERSION_MAJOR 1
#define SL_VERSION_MINOR 0
#define SL_VERSION_PATCH 2

// rc.exe can't stringize/concatenate reliably, so the strings are spelled out.
#define SL_VERSION_STR      "1.0.2"
#define SL_VERSION_FULL_STR "1.0.2.0"

#endif
