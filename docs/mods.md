# Mods and GSC

Mods and GSC scripts work like they do in each game's PC client: the same MODS menu, `loadmod` / `unloadmod`, and folder rules. Raw `.gsc` is compiled on the console, so PC scripts work unchanged.

## Where scripts go

| Folder | Files |
| --- | --- |
| `CoD-x/<game>/mods/raw/scripts/` | Raw `.gsc` source, compiled on the console |
| `CoD-x/<game>/mods/compiled/` | `.gscbin` already compiled for the PS4 version of the game |
| `CoD-x/<game>/mods/<Mod>/` | A mod shown in the MODS menu |

Both script folders load in every match and use the same subfolders as the PC client. A PC `scripts` folder can be copied into `raw/` as it is. `raw` and `compiled` are not shown in the MODS menu.

## Drives

Mods and scripts are read from internal storage (`/data`), then every USB and extended drive (`/usb0` to `/usb7`, `/ext0` to `/ext7`). If the same script name is found more than once, the first one wins: raw before compiled, `/data` before the drives. The same goes for a mod folder found on more than one drive.

## Errors

Compile errors go to `/data/CoD-x/<game>/log.txt` as `[gsc] <file> did not compile: <error>`.

Each game's own folder rules and limits are in its document.
