<div align="center">

<img src="assets/SocketLoader Logo.png" alt="SocketLoader Logo"  width="560" />  </br>

[![Version](https://img.shields.io/badge/version-1.0.2-blue.svg)](https://github.com/PCBSPartCreator/PCBS2.SocketLoader/releases)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](https://github.com/PCBSPartCreator/PCBS2.SocketLoader/blob/main/LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey.svg)](https://github.com/PCBSPartCreator/PCBS2.SocketLoader/blob/main)
[![Game](https://img.shields.io/badge/game-PC%20Building%20Simulator%202-orange.svg)](https://www.pcbuildingsim.com/)
[![Loader](https://img.shields.io/badge/loader-PCBS2.XPL-8A2BE2.svg)](https://github.com/PCBSPartCreator/PCBS2.XPL)
[![C++](https://img.shields.io/badge/C%2B%2B-14-00599C.svg?logo=cplusplus)](https://github.com/PCBSPartCreator/PCBS2.SocketLoader/blob/main)

A [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL) addon that registers custom CPU / mainboard sockets in PC Building Simulator 2.

Define a socket with an ID and a display name in `PCBS2.SocketLoader.ini`, and the game treats it as a first-class socket: it has a proper name, custom CPUs and motherboards can use it, coolers can be made to fit it, and it shows up correctly in the parts-shop **socket filter** and matches there. This makes it possible to ship fictional or next-gen platforms (a new AMD/Intel socket) as fully buildable parts.

[✨ Features](#-features) • [🔧 Requirements](#-requirements) • [📦 Installation](#-installation) • [⚙️ Configuration](#️-configuration) • [🛠 Building from Source](#-building-from-source) • [🔬 How It Works](#-how-it-works)  
[📖 Usage Notes](#-usage-notes) • [🐛 Troubleshooting](#-troubleshooting) • [© Credits](#-credits)

</div>

## ✨ Features

✅ **Custom CPU / mainboard sockets**:  
Register new sockets by ID and name. The game shows the name everywhere a socket name appears.

✅ **Shop filter fix**:  
Custom sockets appear in the parts-shop socket filter dropdown *and* match against it.

✅ **One config file**:  
Everything lives in `PCBS2.SocketLoader.ini`, with one `[Socket.<Name>]` section per socket and an on/off switch for each.

✅ **Cooler support per socket**:  
Choose for each socket which coolers fit: all of them, none, or the ones that already fit e.g. `AM5, AM4`.

✅ **Automatic migration**:  
Configs from 1.0.1 (`sockets.ini` + old switches) are carried over on first launch. The old files are kept as `.bak`.

✅ **Config checks**:  
Clear log warnings for duplicate IDs or names, IDs out of range, names that clash with stock sockets, unknown sections and unknown `CoolerSockets` names.

✅ **No loader of its own**:  
Runs as a native PCBS2.XPL addon and shares the loader's hook engine.

✅ **Version-safe hooking**:  
Game methods are resolved by name at runtime, not by fixed offsets, so it survives most game updates.

✅ **Fail-safe**:  
If the shop-filter hook runs into an error, the game's own filter takes over. If the socket patch fails, the original socket tables are restored. If the part database never loads, the cooler step gives up after 60 s instead of hanging.

✅ **Light on frame time**:  
Setup runs once at startup, then the addon goes idle - no per-frame work.

✅ **Compact logging**:  
A short status log in `PCBS2.SocketLoader.log`; every step is logged only with `Debug=true`.

## 🔧 Requirements

- **Game**: [PC Building Simulator 2](https://store.epicgames.com/p/pc-building-simulator-2) v1.18.x
- **Loader**: [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL) v1.0.6 or newer, installed and working
- **OS**: Windows 10 / 11 (x64)

No Visual C++ Redistributable is needed - the C++ runtime is built into the DLL.

## 📦 Installation

### Step 1: Install PCBS2.XPL

SocketLoader is a PCBS2.XPL addon, so the loader has to be installed first. Follow the [PCBS2.XPL installation steps](https://github.com/PCBSPartCreator/PCBS2.XPL#-installation).  
In short, place its `version.dll` next to `PCBS2.exe` and launch the game once so it creates the `addons/` folder.

### Step 2: Install the addon

1. Download the latest release.
2. Copy the DLL so it sits at:
   ```
   ...\PCBuildingSimulator2\addons\PCBS2.SocketLoader\PCBS2.SocketLoader.dll
   ```
   The folder name matters - the addon reads its config from its own `addons/PCBS2.SocketLoader/` folder.
3. Launch the game once. The addon creates `PCBS2.SocketLoader.ini` and `PCBS2.SocketLoader.log` in that folder.

> **Updating from 1.0.1?** Just replace the DLL. On the next launch your `sockets.ini` and old settings are moved into the new `PCBS2.SocketLoader.ini` automatically, and the old files are kept as `.bak`.

### Step 3: Define your sockets

Open `addons\PCBS2.SocketLoader\PCBS2.SocketLoader.ini` and add one `[Socket.<Name>]` section per socket (see [Configuration](#️-configuration)). Restart the game to apply changes.

### Verification

The addon writes `PCBS2.SocketLoader.log` inside its folder. A healthy run looks roughly like this:

```
========================================
PCBS2.SocketLoader v1.0.2 - Custom Socket Loader
========================================
[*] Addon folder: ...\addons\PCBS2.SocketLoader\
[+] Config loaded: 1 socket(s) enabled
[+] IL2CPP API loaded
[+] Sockets registered: AM6 (100)
[+] Hooked FilterHolder.SocketFilter
[+] Ready
[=] Cooler compatibility: 42 entries added to 42 of 42 cooler(s)
[*] Shutdown after 18342 tick(s)
```

On the very first launch, `[+] Created default config: PCBS2.SocketLoader.ini` appears before the config line, and `[!] No sockets configured` replaces it until you add a socket.

Log prefixes: `[+]` success, `[=]` result summary, `[!]` warning (something was skipped or ignored), `[ ]` socket disabled, `[-]` error, `[*]` info / detail (most detail lines only with `Debug=true`).

## ⚙️ Configuration

All settings live in one file, `addons\PCBS2.SocketLoader\PCBS2.SocketLoader.ini`, created automatically on first launch. An existing file is never overwritten, so your edits are safe across updates. `sockets.ini` is no longer used.

```ini
[General]
EnableSocketLoader=true   ; turns the addon on or off
Debug=false               ; writes every step to the log

[Socket.AM6]
Enabled=true
Id=100
DisplayName=AM6
CoolerSockets=AM5, AM4

[Socket.LGA2027]
Enabled=true
Id=101
DisplayName=LGA 2027
CoolerSockets=All
```

### [General]

| Key                  | Values           | Description                          |
| -------------------- | ---------------- | ------------------------------------ |
| `EnableSocketLoader` | `true` / `false` | Master switch for the whole addon    |
| `Debug`              | `true` / `false` | Logs every step (only for diagnosis) |

### [Socket.&lt;Name&gt;]

One section per custom socket. `<Name>` is a free label used only in the config and the log.

| Key             | Values                | Description                                                                                       |
| --------------- | --------------------- | ------------------------------------------------------------------------------------------------- |
| `Enabled`       | `true` / `false`      | Loads this socket. Set to `false` to switch it off without deleting the section.                |
| `Id`            | `100` - `999`         | Unique socket number. IDs below 100 are reserved for the game's built-in sockets.                |
| `DisplayName`   | any text              | The socket name used in part XML files and shown in the game (shop, tooltips, filter). If empty, `<Name>` is used. |
| `CoolerSockets` | `All` / `None` / list | Which coolers fit this socket - see below. If empty, `All` is used.                              |

**CoolerSockets**

- `All` - every air cooler, liquid cooler and CPU block fits.
- `None` - only coolers whose own part data lists this socket fit.
- A list such as `AM5, AM4` - every cooler that already fits one of these sockets also fits the new one. The list can name stock sockets and other custom sockets.

Every socket needs a unique `Id` and a unique `DisplayName`. Mistakes are reported in the log and the affected section is skipped (see [Troubleshooting](#-troubleshooting)).

## 🛠 Building from Source

### Requirements

- **[Visual Studio](https://visualstudio.microsoft.com/de/downloads/)** with the *Desktop development with C++* workload
- **[Windows SDK 10](https://learn.microsoft.com/de-de/windows/apps/windows-sdk/downloads)**
- **C++ 14 or newer**

### Steps

1. Clone the repository.
2. Open the solution in Visual Studio.
3. Set the configuration to **Release / x64**.
4. Build. The output is `PCBS2.SocketLoader.dll`.

No third-party libraries are vendored and there is **no MinHook dependency**. All hooking goes through PCBS2.XPL's exported `XPL_CreateHook`, found at runtime by scanning the loaded modules for that export (`xpl_api.h`) - so there is no import library to link against PCBS2.XPL. The C++ runtime is linked statically (`/MT`), so the DLL has no Visual C++ Redistributable dependency. The project targets x64 only, matching the game's 64-bit IL2CPP build.

### Project Layout

| File                 | Purpose                                                                     |
| -------------------- | --------------------------------------------------------------------------- |
| `dllmain.cpp`        | XPL exports (`XPL_GetName` / `GetVersion` / `Initialize` / `Tick` / `Shutdown`) |
| `Addon.*`            | Addon lifecycle: setup in `Initialize`, cooler patch and debug probe in `Tick` |
| `Config.*`           | `PCBS2.SocketLoader.ini` reading, validation, default generation and 1.0.1 migration |
| `Ini.*`              | Minimal INI parser                                                          |
| `Paths.*`            | Addon / game folder and file paths (Unicode)                                |
| `Il2CppApi.*`        | IL2CPP export loading, array/field helpers and GC write barrier             |
| `SocketResolver.*`   | Resolves the game's socket classes, fields and methods by name              |
| `SocketPatcher.*`    | Extends the socket name / usable arrays with the custom sockets             |
| `CoolerPatcher.*`    | Adds the custom sockets to cooler / CPU-block compatibility lists per `CoolerSockets` |
| `FilterHook.*`       | The parts-shop socket-filter hook (installed via `XPL_CreateHook`)          |
| `FilterProbe.*`      | `Debug=true` only: logs which sockets end up in the shop filter             |
| `HookManager.*`      | Thin wrapper over the XPL hook service                                      |
| `xpl_api.h`          | PCBS2.XPL hook API types and runtime lookup                                 |
| `Log.*`              | Win32-backed logger                                                         |
| `version.h` / `version.rc` | Version number and DLL version resource                               |

## 🔬 How It Works

PC Building Simulator 2 is a 64-bit Unity IL2CPP game whose sockets live in fixed-size internal tables. SocketLoader loads as a PCBS2.XPL addon and, at startup, extends those tables with your custom entries and fixes the one place the game would otherwise ignore them.

1. **Load** - PCBS2.XPL calls `XPL_Initialize`. The addon resolves its paths, migrates a 1.0.1 config if one is found, creates `PCBS2.SocketLoader.ini` if missing, reads it and checks every `[Socket.<Name>]` section.
2. **Resolve** - Still inside `XPL_Initialize`, it locates the game's socket classes and the arrays that hold socket names and usable flags, all by name so a game update rarely breaks it. This runs before the part database loads, so parts using a custom socket are imported with a valid socket.
3. **Register** - It rebuilds those arrays to include the custom sockets: each socket's ID gets its display name, and its "usable" flag is set so CPUs and motherboards using that socket can be installed. If this fails, the original tables are restored.
4. **Fix the filter** - It installs a single hook (through `XPL_CreateHook`) on the parts-shop socket filter. For parts that use a custom socket, the hook returns the custom socket name, so the socket appears in the filter dropdown and parts match against it correctly. If the hook ever runs into an error, it hands over to the game's own filter for the rest of the session.
5. **Make coolers compatible** - In `XPL_Tick`, it waits until the part database has loaded and its part count has stayed the same for 1.5 s (other addons may still be adding parts). Then it adds each custom socket to the coolers chosen by its `CoolerSockets` setting (air coolers, liquid coolers and CPU blocks). If the database isn't ready after 60 s, this step is skipped.
6. **Go idle** - Once the cooler step is done, there is nothing left to do, so the addon stops doing per-tick work. With `Debug=true` it keeps watching the shop filter and logs which sockets end up in it. When the game closes, PCBS2.XPL calls `XPL_Shutdown` while the runtime is still alive and leaves the addon loaded, so the filter hook stays valid until Windows ends the process.

```
XPL_Initialize
     │  migrate 1.0.1 config, read + check PCBS2.SocketLoader.ini
     ▼
Resolve
     │  find socket classes + name/usable arrays by name
     ▼
Register
     │  extend arrays: ID -> name, mark usable (restore on failure)
     ▼
Filter hook (via XPL_CreateHook)
     │  return custom name for custom-socket parts, fall back on error
     ▼
XPL_Tick: cooler patch (per CoolerSockets, 60 s timeout)
     │  add custom sockets to matching cooler / CPU-block lists
     ▼
Idle  ──►  on exit: XPL_Shutdown, addon stays loaded until process end
```

## 📖 Usage Notes

### Note 1: Defining a socket

Add a `[Socket.<Name>]` section to `PCBS2.SocketLoader.ini` with `Enabled=true`, a unique `Id` between 100 and 999 and a unique `DisplayName`. Restart the game. The socket now exists in-game with that name. Set `Enabled=false` to switch it off again.

### Note 2: Making parts that use a custom socket

SocketLoader registers the *socket* - it does not create CPUs or motherboards. To get buildable parts on a custom socket, create custom CPU / motherboard parts that use the socket's `DisplayName` as their socket, using [PCBS2 Part Creator](https://www.nexusmods.com/pcbuildingsimulator2/mods/102) and [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL) to load them. A CPU and a motherboard that share the same custom socket will fit together, just like a stock platform.

Don't reuse a stock socket name (e.g. `AM5`) as a `DisplayName`: parts naming it may resolve to the stock socket instead. The log warns about this.

### Note 3: Cooler compatibility

A custom socket is its own platform and normally wouldn't inherit any other socket's cooler list. `CoolerSockets` decides which coolers fit:

- `CoolerSockets=AM5, AM4` is the usual choice for a successor platform: every cooler that already fits AM5 or AM4 also fits the new socket.
- `CoolerSockets=All` lets any cooler mount on it.
- `CoolerSockets=None` leaves it to the cooler parts themselves - only coolers that list the custom socket fit.

Unknown names in the list are ignored with a warning. If no name in the list is known, the socket is treated as `None`. Sockets updated from 1.0.1 get `All` (or `None` if `PatchCoolerCompatibility` was off).

### Note 4: Removing the addon and save safety

Saved builds can reference custom parts and sockets. If you remove SocketLoader (or the custom parts) later, use [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL)'s SaveFix - or the dedicated PCBS2 Save Fixer - so saves that referenced the now-missing content still load.

### Note 5: Debug logging

`Debug` is off by default and only adds log detail. Turn it on when you are diagnosing a problem or reporting an issue, then turn it off again.

## 🐛 Troubleshooting

Most issues can be read straight from `PCBS2.SocketLoader.log` in the addon folder. Check it first; for more detail set `Debug=true` and restart the game.

### The addon doesn't load

**Symptoms**: No `PCBS2.SocketLoader.log` appears, or PCBS2.XPL's own log doesn't list the addon.

**Solutions**:

- Confirm the DLL is at `addons\PCBS2.SocketLoader\PCBS2.SocketLoader.dll` (exact folder name).
- Confirm PCBS2.XPL itself is installed and working, and that its log lists `PCBS2.SocketLoader` under loaded addons.
- If the log says `PCBS2.XPL hook service not found`, update PCBS2.XPL to v1.0.6 or newer. Without it the sockets are still registered, but the shop filter isn't fixed.
- `Disabled in config (EnableSocketLoader=false)` means the master switch is off.

### A socket doesn't show up

**Symptoms**: The addon loads but a socket isn't in-game.

**Solutions**:

- Check the section: it must be named `[Socket.<Name>]`, have `Enabled=true`, an `Id` between 100 and 999 and a `DisplayName`.
- Look for `[!]` lines about that section in the log, for example:
  - `missing or invalid Id; skipped` / `Id ... is outside 100-999; skipped`
  - `Id or DisplayName already used by [Socket....]; skipped` - give each socket its own ID and name.
  - `Unknown section [...] ignored` - typo in the section name (it must start with `Socket.`).
- `No sockets configured` means no enabled socket section was found.
- Look for `Sockets registered: ...` in the log to see which sockets were applied.

### I updated from 1.0.1 and my sockets are gone

**Symptoms**: After updating, the custom sockets from `sockets.ini` don't appear.

**Solutions**:

- Check the log for `Migrated the pre-1.0.2 config`. If you see a `Migration: ... skipped` line instead, the old files could not be read or the new one could not be written - check the folder isn't read-only.
- `sockets.ini is no longer used` means `PCBS2.SocketLoader.ini` already contains `[Socket.<Name>]` sections, so `sockets.ini` is ignored and nothing is migrated. Move any missing sockets into `PCBS2.SocketLoader.ini` by hand, then delete `sockets.ini` to silence the warning.
- After a migration the old files are kept as `PCBS2.SocketLoader.ini.bak` and `sockets.ini.bak`.

### The socket is missing from the shop filter

**Symptoms**: The socket works when building, but doesn't appear in / match the parts-shop socket filter.

**Solutions**:

- Check the log for `Hooked FilterHolder.SocketFilter`. If it isn't there, look for a `[-]` line about the socket filter.
- `Socket filter faulted; using the game's filter from now on` means the hook hit an error and stepped aside. Set `Debug=true`, reproduce it and open an [issue](https://github.com/PCBSPartCreator/PCBS2.SocketLoader/issues) with the log.

### No coolers are compatible with a custom socket

**Symptoms**: A custom socket works when building, but no cooler (or CPU block) can be installed on it.

**Solutions**:

- Check `CoolerSockets` for that socket. With `None`, only coolers that list the socket themselves fit - use `All` or a list like `AM5, AM4`.
- Look for `CoolerSockets: unknown socket "..." ignored` or `CoolerSockets names no known socket; treated as None` - fix the spelling of the socket names.
- `part database not ready after 60 s; skipped` means the parts database didn't load in time. Restart the game; if it keeps happening, open an issue with the log.

### "Class not found" / "Field not found"

**Symptoms**: Log lines like `Class not found` or `Field not found`, and no patching happens.

**Solutions**:

- A game update likely changed the internal layout. Watch the repository for an updated release, or open an [issue](https://github.com/PCBSPartCreator/PCBS2.SocketLoader/issues) with the log (set `Debug=true` first for more detail).
- Confirm you're running the official Epic Games build of the game, v1.18.x.

## © Credits

- **[PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL)** - the mod loader that hosts this addon and provides the shared hook service
- **[Jelly's Socket Creator](https://github.com/ZeOs360/JellysSocketCreator)** - the original custom-socket mod that inspired this one

---

<div align="center">

**Made with ❤️ by anonymus637**  
<sub>Parts of this project and its documentation were created with the help of AI.</sub>
</div>
