# Building CoD-x

CoD-x builds on Windows with Visual Studio and the SCE ORBIS SDK 12.00.

- [1. Install the tools](#1-install-the-tools)
- [2. Build CoD-x](#2-build-cod-x)
- [3. Send it to the console](#3-send-it-to-the-console)
- [What the build does](#what-the-build-does)
- [Project layout](#project-layout)

## 1. Install the tools

- Visual Studio with the ORBIS platform toolset. Visual Studio 2019 and 2022 are known to work.
- The SCE ORBIS SDK 12.00, installed in `C:\Program Files (x86)\SCE\ORBIS SDKs\12.000`, with `SCE_ORBIS_SDK_DIR` pointing at it. Older SDKs do not build CoD-x.
- Python 3 on the path. `psutil` is optional; with it, the deploy step finds consoles on every network adapter.

## 2. Build CoD-x

Clone with the submodules (7-Zip, MinHook and XZ Utils):

```powershell
git clone --recursive https://github.com/ItsJokerZz/CoD-x.git
```

In a copy cloned without them, run `git submodule update --init` once.

Open `CoD-x.sln`, pick `Release` and `ORBIS`, and build. From a shell:

```powershell
MSBuild.exe CoD-x.vcxproj -p:Configuration=Release -p:Platform=ORBIS
```

The plugin ends up at `output\Release\CoD-x.sprx`. A `Debug` build works the same way and goes to `output\Debug\`.

## 3. Send it to the console

The build copies the plugin to every console it finds on the network, into `/data/nexHEN/plugins`. Consoles in rest mode are skipped. Restart the game afterwards to load the new plugin.

The deploy step finds consoles by itself. To name one, set `CODX_CONSOLE` to its address; it takes several addresses separated by spaces or commas, or `off` to skip deploying. To build without deploying:

```powershell
MSBuild.exe CoD-x.vcxproj -p:Configuration=Release -p:Platform=ORBIS -p:PostBuildEventUseInBuild=false
```

## What the build does

| Step | Tool | What it does |
| --- | --- | --- |
| Before compiling | `tools/stamp_build.py` | Raises the build number in `source/headers/SHARED/core/build.hpp` when the source changed |
| Before compiling | `tools/embed_layout.py` | Lays out the memory for the built-in files so each game's files share one area with the other games' files, since only one game runs at a time, and marks the code of changed built-in files to be compiled again |
| Before compiling | `tools/pack_data.py` | Packs everything in `source/data/` into one LZMA blob that is built into the plugin |
| Before linking | `tools/link_script.py` | Writes a linker script from the SDK's own one that places every game's static memory at the same address, and stops the build if code outside a game uses that game's static memory or a built-in file is out of date in the compiled code |
| After linking | `tools/downgrade_elf.py` | Lowers the module's SDK version so it loads on older firmware |
| After linking | `tools/make_fself.py` | Wraps the module as a fake-signed `CoD-x.sprx` |
| After linking | `tools/deploy.py` | Copies the plugin to the console |

`tools/status_gif.py` is not part of the build. It reads the table in `docs/games.md`, so edit that when a game's status changes or a game is added, then run `python tools/status_gif.py` to redraw `docs/status.gif` and `docs/status-dark.gif`, the chart in the README. It also rewrites the chart's alt text in the README to match.

`tools/core_extract.py`, `tools/script_zone.py` and the `tools/xpak_*.py` scripts are not part of the build either. They cut the Black Ops III [zone files](T7.md#zone-files) down from your own PC copy of the game. The zone files are not in this repository.

Every source file uses a precompiled `source/headers/includes.hpp`, so a change to a header that it includes recompiles everything, while a change to one `.cpp` file only recompiles that file. Third-party code and files with their own optimization level are built without it.

When a file in `source/data/` changes, the build recompiles the code that has it built in. It stops with an error if a built-in file and the compiled code do not match.

## Project layout

| Folder | What is in it |
| --- | --- |
| `source/main.cpp` | Module entry points and the start-up thread |
| `source/SHARED`, `source/headers/SHARED` | Code every game shares: console, crash handler, crypto, networking, HTTPS, JSON, storage, input, keyboard and mouse, overlay, chat, the server browser, strings, mods, downloads, the Steam Workshop, the updater, the memory pool and the GSC compiler |
| `source/SHARED/console/commands` | Console commands every game has, grouped by area |
| `source/TITLES/<game>`, `source/headers/TITLES/<game>` | Everything specific to one game. `core/addresses.hpp` holds the game's addresses and nothing else, `core/engine.cpp` hands the shared code the game's addresses and layouts, and `console/commands` registers the game's own commands |
| `source/data/<game>/lua` | Lua that runs in the game's UI: menus, the server browser, the mods menu |
| `source/data/<game>/localize` | Strings in each of the game's languages |
| `source/data/SHARED/lua` | Lua that Ghosts, Advanced Warfare and Modern Warfare Remastered share: the server browser, PC options, keyboard and mouse, stats and mods menus |
| `source/data/SHARED/localize` | Strings that are the same in every game |
| `source/data/web` | The web console |
| `source/third_party` | Git submodules: MinHook (HDE64 decoder), 7-Zip (LZMA and Zstandard decoders) and XZ Utils (the LZMA decoder for Workshop downloads) |
| `source/stubs` | Library stubs for weak imports, and the type names MinHook expects from `windows.h` |
| `tools` | Build and deploy scripts, and tools that work on files from the PC game |
| `output` | Build output, not committed |

`<game>` is the game's folder name, the code in brackets in the README's games list.
