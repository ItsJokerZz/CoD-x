# Call of Duty: Ghosts (IW6)

| | |
| --- | --- |
| Status | Released |
| PC client | iw6x / iw6-mod |
| Game | PS4 version, update 3.15, multiplayer and Extinction |
| Folder | `/data/CoD-x/IW6` |

Servers, menus, commands and mods follow iw6x / iw6-mod. This page covers only what is specific to Ghosts; everything shared is in the [README](../README.md), [config.md](config.md) and [mods.md](mods.md).

- [Features](#features)
- [Files](#files)
- [Console commands](#console-commands)
- [Mods](#mods)

## Features

- **Crossplay.** Join iw6x / iw6-mod servers, and host private matches iw6-mod players can join.
- **STATS menu.** In multiplayer: prestige, rank, squad points and unlock toggles. In Extinction: prestige (up to a 26th prestige), rank, teeth, and toggles for items, upgrades and ability levels. Both have **Reset to Earned Stats**, which puts back what you earned and keeps anything gained since.
- **DLC and clan unlocks** are always on.

## Files

On top of the shared files:

```text
IW6/
├── servers.txt              the last server list from the master
└── storage/<user>/
    ├── stats/               stats and unlocks
    ├── modified/earned      sealed earned stats, kept while the STATS menu has changed them
    ├── favorites.txt        favorite servers
    └── recent.txt           recently joined servers
```

## Console commands

Commands CoD-x adds that Ghosts and iw6x / iw6-mod do not have. Every command from the game and iw6x / iw6-mod works too. Open the console with L1 + R1 + touchpad, or `~` on a USB keyboard.

| Command | What it does |
| --- | --- |
| `player [1-2]` | Shows or picks which local player the console types for |
| `clanname [tag]` | Shows or sets your clan tag, up to 4 characters; `setClanName` works too |
| `dumpfile <path>` | Copies a file the game can read to `/data/CoD-x/dump` |
| `overlay [0/1]` | Shows or hides the console prompt |
| `overlaylog [0/1]` | Shows or hides the log panel |
| `removeBot [count\|all]` | Removes bots from a match you host |
| `unlockall [0/1]` | Turns every unlock toggle on or off |
| `unlock [name] [0/1]` | Lists the unlock toggles, or flips one |

## Mods

| Command | What it does |
| --- | --- |
| `loadmod mods/<folder>` | Loads a mod from the `mods` folder |
| `unloadmod` | Unloads the current mod |

### Stats

| Command | What it does |
| --- | --- |
| `unlockall [0/1]` | Turns every unlock toggle on or off |
| `unlock [name] [0/1]` | Lists the unlock toggles, or flips one |
| `unlockstats` | Writes every unlock into the profile for good |

### Menus

| Command | What it does |
| --- | --- |
| `lui_open <menu>` | Opens a menu by name |
| `lui_restart` | Reloads the menus |

## Mods

Mods follow iw6-mod's rules: `mp/`, `mp/<map>/` and `mp/<gametype>/` folders, the MODS menu, `loadmod` / `unloadmod`.

- Multiplayer only for now.
- Up to 128 scripts per match and 32 mods in the list.
- `.gscbin` files dumped from the PC game and PC `mod.ff` fastfiles do not load; both are in the PC format.
- A mod folder adds scripts only through its `mod.ff`, which CoD-x cannot load yet. `.gsc` files placed in a mod folder are not loaded.
