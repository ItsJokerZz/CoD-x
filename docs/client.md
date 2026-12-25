# What CoD-x adds

Everything here works the same in every supported game. What only one game has is in its own document, listed in [games.md](games.md).

- [Crossplay](#crossplay)
- [Stats](#stats)
- [Splitscreen](#splitscreen)
- [Keyboard and mouse](#keyboard-and-mouse)
- [PC touches](#pc-touches)
- [Console](#console)
- [Console commands](#console-commands)
- [Web console](#web-console)
- [Updates](#updates)

## Crossplay

- **Server browser.** Browse and join the PC client's servers, with Favorites and Recent tabs. The list comes from the PC client's master server.
- **Hosting.** Host a private match that PC players can join, and run it from the console like a PC server: kick, say, map, map rotation, bots and `sv_cheats`.
- **Passwords.** Locked servers ask for their password when you pick them in the server browser, using the PS keyboard, or a PC text field with keyboard and mouse. Set `g_password` to lock your own private match.
- **Your field of view stays yours.** Servers that try to change `cg_fov` or `cg_fovScale` are ignored.
- **Smooth online play.** Input is sent to the server every frame (`cl_maxpackets` 1000).

## Stats

- Stats are saved in `/data/CoD-x/<game>`, so your rank and loadouts survive without PlayStation Network.
- The **STATS** menu sets your prestige and rank and toggles unlocks. You can go back to what you earned at any time, and keep anything gained since.

## Splitscreen

A second player can join your lobby or private match, without PlayStation Network. Turn on a second controller, sign it in to its own PlayStation user on the console, and join from the lobby.

- Player 2 keeps their own stats, classes, unlocks, name and clan tag, saved under their own user.
- In Ghosts, Advanced Warfare and Modern Warfare Remastered, the STATS menu, supply drops and Depot are player 1's.
- Commands typed in the console count for the player who opened it.
- The graphics settings are player 1's.
- Joining a server takes one player.

## Keyboard and mouse

Plug in a USB keyboard and mouse to play and use the menus like on PC. Binds are set in the PC options menu and saved to `binds.cfg`. The controller stops vibrating while you play on keyboard and mouse.

Menus show the PC mouse cursor, which stays until you pick up the controller. Button prompts switch between keyboard and controller as soon as you change.

## PC touches

- Chat from the server shows on screen like on PC, and `say` / `say_team` reach the server you joined.
- Colored names (`^0` to `^7`, and `^:` for rainbow) and clan tags, both ways with PC players.
- The PC options menu, with video settings and weapon field of view saved to `graphics.cfg`.
- **Render resolution** in the video settings changes right away up to 100%. Above 100% needs a PS4 Pro or PS5 and takes effect after `vid_restart`.
- A **Max FPS** setting, from 30 to 240 or Unlimited. Turning V-sync off sets it to Unlimited.
- The CoD-x message of the day replaces the game's own, once a day.
- An FPS counter.

## Console

Open the console with a swipe down on the touchpad, or `~` on a USB keyboard. Close it with a swipe up or Circle. While it is open, press the touchpad to show or hide the log.

It shows what the game prints and the answers to your commands. What CoD-x does itself is in the [log file](config.md#folder-layout).

## Console commands

Every command of the game's PC client works, plus these. They are the same in every game.

| Command | What it does |
| --- | --- |
| `connect <address> [password]` | Joins a server, with its password if it has one |
| `clanname [tag]` | Shows or sets your clan tag, up to 4 characters; `setClanName` works too. Saved in `config.cfg`. Your first load with CoD-x sets it to `xCoD` once |
| `devmap <map>` | Starts a map with `sv_cheats` on |
| `removeBot [count\|all]` | Removes bots from a match you host |
| `status` | Lists the players in a match you host, with their numbers |
| `tell <num> <message>` | Sends a chat message to one player |
| `muteclient <num>`, `unmuteclient <num>` | Hides or shows a player's chat for everyone in a match you host |
| `kill` | Kills you |
| `unlockall [0/1]` | Turns every unlock toggle on or off |
| `unlock [name] [0/1]` | Lists the unlock toggles, or flips one |
| `loadmod mods/<folder>`, `unloadmod` | Loads or unloads a mod |
| `lui_open <menu>` | Opens a menu by name |
| `lui_restart` | Reloads the menus |
| `player [1-2]` | Shows or picks which local player the console types for |
| `dumpfile <path>` | Copies a file the game can read to `/data/CoD-x/dump` |
| `overlay [0/1]`, `overlaylog [0/1]` | Shows or hides the console prompt and the log panel |
| `vid_restart` | Restarts the game, for example after copying a new `CoD-x.sprx` |
| `launch_mp [0/1]` | 1 starts multiplayer whenever the game opens in single player, and going back to the main menu asks to exit the game instead. Saved in `config.cfg`, off by default; only for games that have a multiplayer executable |
| `auto_update [0/1]` | 1 downloads new CoD-x releases by itself, 0 only tells you about them. One setting for every game, on by default. See [Updates](#updates) |
| `dvarDump [filter]`, `commandDump [filter]` | Lists every dvar or command, or only those with the filter in their name. `dvarlist` and `cmdlist` do the same |
| `listassetpool [type] [filter]` | Lists the loaded assets of one type, or the types |
| `findasset <type> <name>` | Says if an asset is loaded, such as an `image`, `material` or `xmodel` |
| `echo <text>` | Prints text in the console |
| `clear` | Clears the console |
| `vstr <dvar>` | Runs the commands stored in a dvar |

These need `sv_cheats 1` on the server. In a match you join, they run on the host if it has them:

| Command | What it does |
| --- | --- |
| `god [on\|off]`, `demigod [on\|off]` | You take no damage, or take damage without dying |
| `notarget [on\|off]` | Enemies ignore you |
| `noclip [on\|off]`, `ufo [on\|off]` | Fly through walls |
| `give <weapon or item>`, `take [weapon or item]` | Gives or takes a weapon or an item. `take` alone takes the weapon you hold |
| `give health [amount]`, `give ammo [amount]`, `give allammo [amount]`, `give all` | Fills your health, your ammo or both, or adds an amount. `take` works the same way |
| `drop [all]` | Drops the weapon you hold, or all of them |
| `player_sustainAmmo [0/1]` | 1 keeps ammo from running out |

## Web console

Open `http://<console address>:8080` in a browser on the same network. The game prints the exact address in its log when it starts. If 8080 is taken, the next free port is used.

## Updates

Each time a game starts, CoD-x looks up the latest release on GitHub. If it is newer than the one running, it is downloaded to `/data/CoD-x/latest.elf` in the background and a notification tells you when it is ready. It is used the next time a game starts, in every game.

- The download is only kept when it matches the checksum GitHub gives for the release.
- Your `CoD-x.sprx` in `/data/nexHEN/plugins` is not changed. It starts first and hands over to `latest.elf` when that one is newer. If you install a newer version yourself, the old `latest.elf` is deleted.
- `auto_update 0` in the console turns it off: nothing is downloaded and `latest.elf` is not used. You still get a notification when a new version is out.
- If a game doesn't get through its start with the new version twice in a row, CoD-x deletes that download and goes back to the version you installed. It doesn't download that version again, and only tells you that it is out.
- To go back to the version you installed, turn it off or delete `latest.elf`.
