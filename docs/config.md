# CoD-x files

Everything CoD-x keeps is in `/data/CoD-x/`. The game and the menus write these files for you. Editing them by hand is optional; a missing file is made again.

- [Folder layout](#folder-layout)
- [Config files](#config-files)

## Folder layout

```text
CoD-x/
├── config.cfg               settings for every game: auto_update
├── latest.elf               a newer CoD-x that was downloaded, see client.md
├── latest.txt               starts of that version that haven't worked yet
├── key.bin                  identity seed, shared by every game
├── XUIDs/                   one identity per console user
├── clock                    the clock CoD-x trusts for timed rewards
├── dump/                    files copied with dumpfile
└── <game>/
    ├── logs/
    │   ├── current.txt      this session's log
    │   └── previous.txt     the session before
    ├── servers.txt          the last server list from the master
    ├── storage/<user>/
    │   ├── config/
    │   │   ├── config.cfg   general settings, sv_cheats, name and console
    │   │   ├── graphics.cfg video settings and the FPS counter
    │   │   └── binds.cfg    keyboard and controller binds
    │   ├── stats/           stats and unlocks
    │   ├── modified/earned  sealed earned stats, kept while the STATS menu has changed them
    │   ├── favorites.txt    favorite servers
    │   ├── recent.txt       recently joined servers
    │   └── motd_day         the last day the message of the day was shown
    └── mods/                see mods.md
```

Each console user gets their own `storage/<user>` folder, so settings, binds and stats follow whoever is signed in. See [mods.md](mods.md) for the `mods` folder and the drives it is read from.

Each game keeps a few files of its own on top of these; they are listed in its document.

## Config files

The `.cfg` files are plain console commands, one per line, run when the game starts. The menus write them when you change a setting:

| File | What writes it |
| --- | --- |
| `config.cfg` | General settings: name, clan tag, chat and console options, `sv_cheats`, `launch_mp` |
| `graphics.cfg` | **Options > Graphics** and the FPS counter |
| `binds.cfg` | **Options > Controls**. Starts with `unbindall`, then one `bind` per key |

Console commands and the web console are in [client.md](client.md).
