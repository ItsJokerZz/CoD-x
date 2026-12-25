# Mods and GSC

Mods and GSC scripts work like they do in each game's PC client: the same MODS menu and folder rules. `loadmod mods/<folder>` and `unloadmod` do the same from the console. In Black Ops III, where several mods can be loaded at once, `unloadmod <folder>` unloads just one.

- [Which scripts load](#which-scripts-load)
- [Where files go](#where-files-go)
- [When a script runs](#when-a-script-runs)
- [Example](#example)
- [Drives](#drives)
- [Errors](#errors)
- [Limits](#limits)

## Which scripts load

| Kind | Ghosts, Advanced Warfare, Modern Warfare Remastered | Black Ops III |
| --- | :---: | :---: |
| **Raw**: the script as text, straight from a PC mod or written by you | `.gsc` | `.gsc`, `.csc` |
| **Compiled**: already compiled for the PS4 version of the game | `.gscbin` | `.gscbin`, `.cscbin` |
| **Ported**: a compiled PC script turned into a PS4 one with a tool | no | `.gscbin`, `.cscbin` |
| **PC copy**: a compiled script taken from the PC game or a PC mod as it is | no | `.gscc`, `.cscc` |

Raw is the easiest in every game: CoD-x compiles it on the console when the match loads, so you only edit the text and start a new match. In Black Ops III, `.gsc` runs on the host and `.csc` on every player's own console, and PC copies are converted when the match loads.

## Where files go

| Folder | What goes in it |
| --- | --- |
| `CoD-x/<game>/mods/raw/scripts/` | Raw scripts. In Black Ops III, scripts BOIII compiled work here too |
| `CoD-x/<game>/mods/compiled/` | Compiled scripts, and in Black Ops III ported ones and PC copies |
| `CoD-x/<game>/mods/<Mod>/` | A mod for the MODS menu, with its scripts in `<Mod>/scripts/` |

`raw` and `compiled` load in every match and are not shown in the MODS menu. A mod's scripts only load while that mod is loaded, and go before the other two. A PC client's `scripts` folder can be copied into `raw` or into a mod as it is.

In Black Ops III a mod can also have its own game files (`zone`), such as weapons, sounds and menus. Many PC mods, including Steam Workshop ones, load as they are, and can be installed on the console from its [Workshop menu](T7.md#workshop). They are experimental: read [Mods](T7.md#mods) before you report a problem with one.

## When a script runs

The folder inside `scripts` decides it:

| Folder | Ghosts, Advanced Warfare, Modern Warfare Remastered | Black Ops III |
| --- | --- | --- |
| `scripts/` | Every match | Every match |
| `scripts/mp/` | Every match | Multiplayer |
| `scripts/zm/` | Not used | Zombies |
| `scripts/mp/<map>/`, `scripts/mp/<mode>/` | Only on that map or in that game mode | The same |
| `scripts/zm/<map>/`, `scripts/zm/<mode>/` | Not used | Only on that map or in that game mode |
| `scripts/<map>/` | Not used | Only on that map |

`<mode>` is the game mode's short name, such as `dm` or `zclassic`. In `compiled`, the same folders sit straight inside it: `compiled/mp/`, not `compiled/scripts/mp/`.

Ghosts, Advanced Warfare and Modern Warfare Remastered call `main()` before the game mode's own scripts start and `init()` after, whichever the script has. Black Ops III starts every function marked `autoexec`.

In Black Ops III, a script with the same path as one of the game's, such as `scripts/zm/_zm_perks.gsc`, replaces it, and scripts in other folders can be used with `#using`.

## Example

The same script for every game: it greets a player each time they spawn. Ghosts, Advanced Warfare and Modern Warfare Remastered share one language, and Black Ops III has its own, so only the way it starts is different.

**Ghosts, Advanced Warfare and Modern Warfare Remastered:** save as `CoD-x/<game>/mods/raw/scripts/mp/hello.gsc`.

```gsc
init()
{
    level thread on_connect();
}

on_connect()
{
    for (;;)
    {
        level waittill("connected", player);
        player thread on_spawn();
    }
}

on_spawn()
{
    self endon("disconnect");

    for (;;)
    {
        self waittill("spawned_player");
        self iprintlnbold("Hello, " + self.name);
    }
}
```

**Black Ops III:** save as `CoD-x/T7/mods/raw/scripts/hello.gsc`.

```gsc
#using scripts\shared\callbacks_shared;

#namespace hello;

function autoexec init()
{
    callback::on_spawned(&on_spawn);
}

function on_spawn()
{
    self iPrintLnBold("Hello, " + self.name);
}
```

## Drives

Mods and scripts are read from internal storage (`/data`), then every USB and extended drive (`/mnt/usb0` to `/mnt/usb7`, `/mnt/ext0` to `/mnt/ext7`). nexHEN mounts the drives: turn on **Mount USB and External Drives** in the nexHEN toolbox, or only `/data` is read. If the same script name is found more than once, the first one wins: the loaded mod before raw, raw before compiled, `/data` before the drives. The same goes for a mod folder found on more than one drive.

## Errors

Compile errors go to `/data/CoD-x/<game>/logs/current.txt` as `[gsc] failed to compile '<file>': <error>`, with the line it stopped at, and show in the console.

## Limits

- Scripts load in Multiplayer. In Black Ops III they load in Zombies too; Extinction and Exo Zombies are not supported yet.
- Up to 128 scripts per match and 32 mods in the list.
- In Ghosts, Advanced Warfare and Modern Warfare Remastered, a PC mod's `mod.ff` and `.gscbin` files dumped from the PC game do not load, since both are in the PC format. The mod's raw scripts do.
