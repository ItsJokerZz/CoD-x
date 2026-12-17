# What CoD-x adds

Everything here works the same in every supported game. What only one game has is in its own document, listed in [games.md](games.md).

- [Crossplay](#crossplay)
- [Stats](#stats)
- [Keyboard and mouse](#keyboard-and-mouse)
- [PC touches](#pc-touches)
- [Console](#console)
- [Console commands](#console-commands)
- [Web console](#web-console)

## Crossplay

- **Server browser.** Browse and join the PC client's servers, with Favorites and Recent tabs. The list comes from the PC client's master server.
- **Hosting.** Host a private match that PC players can join, and run it from the console like a PC server: kick, say, map, map rotation, bots and `sv_cheats`.
- **Passwords.** Locked servers ask for their password when you pick them in the server browser, using the PS keyboard, or a PC text field with keyboard and mouse. Set `g_password` to lock your own private match.
- **Your field of view stays yours.** Servers that try to change `cg_fov` or `cg_fovScale` are ignored.
- **Smooth online play.** Input is sent to the server every frame (`cl_maxpackets` 1000).

## Stats

- Stats are saved in `/data/CoD-x/<game>`, so your rank and loadouts survive without PlayStation Network.
- The **STATS** menu sets your prestige and rank and toggles unlocks. **Reset to Earned Stats** puts back what you earned and keeps anything gained since.

## Keyboard and mouse

Plug in a USB keyboard and mouse to play and use the menus like on PC. Binds are set in the PC options menu and saved to `binds.cfg`. The controller stops vibrating while you play on keyboard and mouse.

Menus show the PC mouse cursor, which stays until you pick up the controller. Button prompts switch between keyboard and controller as soon as you change.

## PC touches

- Chat from the server shows on screen like on PC, and `say` / `say_team` reach the server you joined.
- Colored names (`^0` to `^7`, and `^:` for rainbow) and clan tags, both ways with PC players.
- The PC options menu, with video settings and weapon field of view saved to `graphics.cfg`.
- A **Max FPS** setting, from 30 to 240 or Unlimited. Turning V-sync off sets it to Unlimited.
- The CoD-x message of the day replaces the game's own, once a day.
- An FPS counter.

## Console

Open the console with a swipe down on the touchpad, or `~` on a USB keyboard. Close it with a swipe up or Circle. While it is open, press the touchpad to show or hide the log.

## Console commands

Every command of the game's PC client works, plus these.

| Command | What it does |
| --- | --- |
| `connect <address> [password]` | Joins a server, with its password if it has one |
| `clanname [tag]` | Shows or sets your clan tag, up to 4 characters; `setClanName` works too. Saved in `config.cfg`. Your first load with CoD-x sets it to `xCoD` once |
| `devmap <map>` | Starts a map with `sv_cheats` on |
| `removeBot [count\|all]` | Removes bots from a match you host |
| `unlockall [0/1]` | Turns every unlock toggle on or off |
| `unlock [name] [0/1]` | Lists the unlock toggles, or flips one |
| `loadmod mods/<folder>`, `unloadmod` | Loads or unloads a mod |
| `lui_open <menu>`, `lui_restart` | Opens a menu by name, or reloads the menus |
| `player [1-2]` | Shows or picks which local player the console types for |
| `dumpfile <path>` | Copies a file the game can read to `/data/CoD-x/dump` |
| `overlay [0/1]`, `overlaylog [0/1]` | Shows or hides the console prompt and the log panel |
| `vid_restart` | Restarts the game, for example after copying a new `CoD-x.sprx` |
| `launch_mp [0/1]` | 1 starts multiplayer whenever the game opens in single player, and going back to the main menu asks to exit the game instead. Saved in `config.cfg`, off by default; only for games that have a multiplayer executable |
| `clear` | Clears the console |
| `vstr <dvar>` | Runs the commands stored in a dvar |

## Web console

Open `http://<console address>:8080` in a browser on the same network. The game prints the exact address in its log when it starts. If 8080 is taken, the next free port is used.
