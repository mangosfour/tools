# MaNGOS 5.4.8 Connection Patcher (Qt)

A small Qt 6 desktop tool that redirects a retail **World of Warcraft 5.4.8.18414**
client from the Battle.net login (port 1119) to the legacy *grunt* logon (port 3724)
used by MaNGOS realmd, by applying five verified byte patches to `Wow.exe` (32-bit)
and `Wow-64.exe` (64-bit).

Patches are applied **in place** with a `Wow_backup.exe` / `Wow-64_backup.exe` kept
alongside, and a single button toggles **Patch / Unpatch**. Every patch site is
byte-verified before any write, the client build is identified by exe length (so the
tool refuses to touch an unexpected binary), and the live exe is only ever replaced by
renaming a fully-written temp file — a crash can never leave a half-written `Wow.exe`.

## Prerequisites

- **Qt 6** (developed against **6.10.1**, `msvc2022_64` kit). Only `qtbase` is needed
  (it provides the Widgets and Test modules).
- **CMake** ≥ 3.21.
- **Visual Studio 2026** (or 2022) with the C++ toolset. The Qt `msvc2022_64` kit is
  ABI-compatible with both the v143 (2022) and the 2026 toolset, so either works.

## Build

From this folder (the one containing `CMakeLists.txt`):

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.10.1/msvc2022_64"
cmake --build build --config Release
```

Point `CMAKE_PREFIX_PATH` at your own Qt kit. On a machine with Visual Studio 2022
instead of 2026, use `-G "Visual Studio 17 2022"` — nothing else changes.

If `windeployqt` is found under the Qt kit, the build automatically stages the Qt
runtime (the `Qt6*.dll` files and the `platforms/`, `styles/`, … plugin folders) next
to `build/Release/MaNGOSPatcher.exe`, so it is runnable straight from `build/Release/`.

> `build/` is disposable and git-ignored — always regenerate it with the commands
> above rather than copying an old one.

## Install (deployable folder)

Like the mangos server cores, the project **installs automatically at the end of every
build** — each build refreshes a self-contained folder holding `MaNGOSPatcher.exe` plus a
**trimmed** Qt runtime: just `Qt6Core/Gui/Widgets.dll`, `icuuc.dll`, and
`platforms/qwindows.dll`. (This is a plain Fusion Widgets app, so the deploy skips the
OpenGL/Direct3D fallbacks, networking, SVG/image and style plugins `windeployqt` would
otherwise bundle — see the deploy flags in `CMakeLists.txt`.)

```
cmake --build build --config RelWithDebInfo
# → the deployable folder is now populated
```

By default that folder is **`MaNGOSPatcher_install` alongside your build folder** — e.g. a
build dir at `…/MaNGOSPatcher_build` installs to `…/MaNGOSPatcher_install`. Override the
location with `-DCMAKE_INSTALL_PREFIX=<dir>` at configure time. You can also install
explicitly at any point with `cmake --install build --config RelWithDebInfo` or by building
the `INSTALL` project. Copy the folder's whole contents into your WoW directory (see
**Usage**).

## Test

The test suites are **off by default** (a normal build produces only the app). Enable them
with `-DMANGOSPATCHER_BUILD_TESTS=ON` at configure time, which also pulls in the Qt `Test`
module:

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.10.1/msvc2022_64" -DMANGOSPATCHER_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The engine (`patchcore`) has headless unit tests; the GUI test runs offscreen; and a
skip-if-absent integration test validates against a real 5.4.8 client if one is present.

> The GUI test (`test_mainwindow`) must run under `ctest`, which sets
> `QT_QPA_PLATFORM=offscreen` for it. Launching `test_mainwindow.exe` directly (without
> that variable) makes Qt try the desktop platform and pop a "no platform plugin" dialog
> — run it via `ctest`, not on its own.

## Usage

A Qt app needs its runtime beside it, so copy the **whole** install folder — not just the
exe. Copy the entire contents of your install folder (`MaNGOSPatcher_install` by default:
`MaNGOSPatcher.exe` **plus** `Qt6Core/Gui/Widgets.dll`, `icuuc.dll`, and the `platforms/`
folder) into your WoW 5.4.8.18414 directory. Close WoW, then run `MaNGOSPatcher.exe`:

1. It scans its own folder for `Wow.exe` / `Wow-64.exe`, identifies them by length, and
   shows their state.
2. Click **Patch**. It backs up each original as `*_backup.exe` and patches it in place.
3. Launch WoW normally — it now connects to the realmlist in your `WTF/Config.wtf` on
   port 3724.
4. Click **Unpatch** any time to restore the originals from the backups.

Running the lone `MaNGOSPatcher.exe` without its Qt DLLs + `platforms/` beside it will
fail with a "no Qt platform plugin could be initialized" message — that is a missing
runtime, not a bug; copy the full `build/Release/` set.

## Layout

- `src/PatchTable.h` — the verified per-build patch sites (offsets + orig/patched bytes).
- `src/PatchEngine.{h,cpp}` — GUI-free core: identify, validate, buildCopy, discover,
  applyPatch/applyUnpatch (in-place with backup + rollback).
- `src/MainWindow.{h,cpp}` — the thin Qt Widgets view.
- `tests/` — Qt Test suites (unit + offscreen GUI + skip-if-absent integration).

Design notes (spec + implementation plan) live in the `mangos` repo under
`Docs/superpowers/{specs,plans}/2026-07-13-four-mop-qt-patcher*`.
