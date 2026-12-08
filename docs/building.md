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

Clone with the submodules (7-Zip and libjbc):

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
| Before compiling | `tools/pack_data.py` | Packs everything in `source/data/` into one LZMA blob that is built into the plugin |
| After linking | `tools/downgrade_elf.py` | Lowers the module's SDK version so it loads on older firmware |
| After linking | `tools/make_fself.py` | Wraps the module as a fake-signed `CoD-x.sprx` |
| After linking | `tools/deploy.py` | Copies the plugin to the console |

When you change a file in `source/data/` and the build does not pick it up, touch the game's `source/TITLES/<game>/ui/lua.cpp` (Lua) or `source/TITLES/<game>/ui/localize.cpp` (strings) and build again.

## Project layout

| Folder | What is in it |
| --- | --- |
| `source/main.cpp` | Module entry points and the start-up thread |
| `source/SHARED`, `source/headers/SHARED` | Code every game shares: console, crash handler, crypto, networking, HTTPS, JSON, storage, input, overlay, the memory pool and the GSC compiler |
| `source/TITLES/<game>`, `source/headers/TITLES/<game>` | Everything specific to one game. `core/addresses.hpp` holds the game's addresses and nothing else |
| `source/data/<game>/lua` | Lua that runs in the game's UI: menus, the server browser, the mods menu |
| `source/data/<game>/localize` | Strings in each of the game's languages |
| `source/data/web` | The web console |
| `source/third_party` | HDE64 from MinHook, plus the 7-Zip (LZMA decoder) and libjbc submodules |
| `source/stubs` | Library stubs for weak imports |
| `tools` | Build and deploy scripts |
| `output` | Build output, not committed |

`<game>` is the game's folder name, the code in brackets in the README's games list.
