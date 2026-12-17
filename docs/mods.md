# Mods and GSC

Mods and GSC scripts work like they do in each game's PC client: the same MODS menu, `loadmod` / `unloadmod`, and folder rules. Raw `.gsc` is compiled on the console, so PC scripts work unchanged.

## Where scripts go

| Folder | Files |
| --- | --- |
| `CoD-x/<game>/mods/raw/scripts/` | Raw `.gsc` source, compiled on the console |
| `CoD-x/<game>/mods/compiled/` | `.gscbin` already compiled for the PS4 version of the game |
| `CoD-x/<game>/mods/<Mod>/` | A mod shown in the MODS menu |

Both script folders load in every match and use the same subfolders as the PC client. A PC `scripts` folder can be copied into `raw/` as it is. `raw` and `compiled` are not shown in the MODS menu.

## Example

Save this as `CoD-x/<game>/mods/raw/scripts/mp/codx_example.gsc` (Ghosts or Advanced Warfare). In every multiplayer match it greets each player once and prints a line on every spawn.

```gsc
init()
{
    level thread on_player_connect();
}

on_player_connect()
{
    for (;;)
    {
        level waittill("connected", player);
        player thread on_player_spawned();
    }
}

on_player_spawned()
{
    self endon("disconnect");
    self.codx_welcomed = false;

    for (;;)
    {
        self waittill("spawned_player");

        if (!self.codx_welcomed)
        {
            self.codx_welcomed = true;
            self iprintlnbold("Welcome to CoD-x, " + self.name);
        }

        self iprintln("Raw mod example: scripts/mp/codx_example.gsc");
    }
}
```

## Drives

Mods and scripts are read from internal storage (`/data`), then every USB and extended drive (`/usb0` to `/usb7`, `/ext0` to `/ext7`). nexHEN mounts the drives: turn on **Mount USB and External Drives** in the nexHEN toolbox, or only `/data` is read. If the same script name is found more than once, the first one wins: raw before compiled, `/data` before the drives. The same goes for a mod folder found on more than one drive.

## Errors

Compile errors go to `/data/CoD-x/<game>/logs/current.txt` as `[gsc] <file> did not compile: <error>`.

## Limits

- Scripts load in Multiplayer only for now.
- Up to 128 scripts per match and 32 mods in the list.
- `.gscbin` files dumped from the PC game and PC `mod.ff` fastfiles do not load; both are in the PC format.
- A mod folder adds scripts only through its `mod.ff`, which CoD-x cannot load yet. `.gsc` files placed in a mod folder are not loaded; put them in `raw/scripts/` instead.
