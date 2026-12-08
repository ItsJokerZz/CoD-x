# CoD-x files

Everything CoD-x keeps is in `/data/CoD-x/`. The game and the menus write these files for you. Editing them by hand is optional; a missing file is made again.

- [Folder layout](#folder-layout)
- [Config files](#config-files)
- [Console commands](#console-commands)
- [Web console](#web-console)

## Folder layout

```text
CoD-x/
├── key.bin                  identity seed, shared by every game
├── XUIDs/                   one identity per console user
├── clock                    the clock CoD-x trusts for timed rewards
└── <game>/
    ├── log.txt              this session's log
    ├── log_previous.txt     the session before
    ├── storage/<user>/
    │   └── config/
    │       ├── config.cfg   general settings, sv_cheats, name and console
    │       ├── graphics.cfg video settings and the FPS counter
    │       └── binds.cfg    keyboard and controller binds
    └── mods/                see mods.md
```

Each console user gets their own `storage/<user>` folder, so settings, binds and stats follow whoever is signed in. See [mods.md](mods.md) for the `mods` folder and the drives it is read from.
Each game keeps a few files of its own on top of these; they are listed in its document.

## Config files

The `.cfg` files are plain console commands, one per line, run when the game starts. The menus write them when you change a setting:

| File | What writes it |
| --- | --- |
| `config.cfg` | General settings: name, chat and console options, `sv_cheats` |
| `graphics.cfg` | **Options > Graphics** and the FPS counter |
| `binds.cfg` | **Options > Controls**. Starts with `unbindall`, then one `bind` per key |

## Console commands

Open the console with L1 + R1 + touchpad, or `~` on a USB keyboard. Every command of the game's PC client works, plus these. Commands only one game has are in its document.

| Command | What it does |
| --- | --- |
| `player [1-2]` | Shows or picks which local player the console types for |
| `dumpfile <path>` | Copies a file the game can read to `/data/CoD-x/dump` |
| `overlay [0/1]`, `overlaylog [0/1]` | Shows or hides the console prompt and the log panel |

## Web console

Open `http://<console address>:8080` in a browser on the same network. If 8080 is taken, the next free port is used.
