<!--
Copyright (C) 2026 ItsJokerZz

This program is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the
Free Software Foundation; either version 3, or (at your option) any
later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; see the file COPYING. If not, see
<http://www.gnu.org/licenses/>.
-->

# Changelog

Every release of CoD-x, newest first. Changes apply to every supported game on both consoles unless marked **Ghosts**, **AW**, **MWR**, **BO3**, **PS4** or **PS5**.

<details>
<summary><strong>v4.00</strong></summary>

Black Ops III joins Ghosts, Advanced Warfare and Modern Warfare Remastered.

### Black Ops III (T7)

- **BO3:** Black Ops III on version 1.33 is now supported. Join BOIII servers in Multiplayer and Zombies from the server browser, and host matches BOIII players can join. It comes with PC custom maps and mods, a Workshop menu to install them on the console, downloads of missing maps and mods when you join, the STATS menu, an offline Black Market, all DLC map packs, keyboard and mouse, PC options, PC-style chat, host commands, GSC scripts, the console and the FPS counter. See [T7.md](docs/T7.md).
- **BO3:** On PS4, the game no longer stops at start with "Not enough flexible memory to create thread". CoD-x now measures the memory the console has, takes a share that fits, and leaves the rest to the game. Extra memory from nexHEN is still used when it is there.
- **BO3:** Big PC maps no longer fail to load with "Could not find zone" when memory is short, and leave more memory for the match itself.
- **BO3:** nexHEN is recommended, but no longer required.
- **BO3:** The support link in the Network options points to the CoD-x issues page.

### Client

- CoD-x updates itself. Every time a game starts it asks GitHub for the latest release, and a newer one is downloaded to `/data/CoD-x/latest.elf`, checked, and used the next time a game starts. The `CoD-x.sprx` you installed stays as it is, and takes over again if it is the newer one, or if a game fails to start twice with the downloaded one. `auto_update 0` turns this off for every game, and you are then only told that a new version is out.
- Every game is still in the one `CoD-x.sprx`, but only the running game's built-in files and buffers take memory, so each game has more memory free than before.
- The web console keeps working after the console wakes from rest mode, instead of needing a game restart.
- **MWR:** On PS4, the game no longer crashes when you enter multiplayer. Preparing its GSC scripts used up the last of the game's memory ([#15](https://github.com/ItsJokerZz/CoD-x/issues/15)).
- Config files have no size limit any more. Only the first 32 lines used to count, so binds and settings after them were lost in a long `binds.cfg` or `config.cfg`. Long lines, lines with many words, long key binds and any number of keyboard and mouse binds are kept too.

### Console

- The console shows what the game itself prints and the answers to the commands you type, like on PC. What CoD-x writes about its own work goes to `logs/current.txt` only.
- `dvarDump [filter]` and `commandDump [filter]` list every dvar or command with that text in its name, in every game.
- Every game now has the same console commands. See [the list](docs/client.md#console-commands).
- **Ghosts**, **AW**, **MWR:** New commands for a match you host with `sv_cheats 1`: `god`, `demigod`, `notarget`, `noclip`, `ufo`, `give`, `take` and `drop`. Players who join can use them too. `player_sustainAmmo 1` keeps everyone's ammo from running out.
- **Ghosts**, **AW**, **MWR:** `kill`, `muteclient`, `unmuteclient`, `echo`, `dvarlist`, `cmdlist`, `listassetpool` and `findasset`.
- **MWR:** `lui_restart` reloads the menus.

### Servers and hosting

- The server list fills much faster. Servers are asked quicker and only once, a lost answer is asked for again, and a master server that does not answer no longer holds up the search.
- **Ghosts**, **AW:** Text in the server browser is larger, the same size as in the other games.
- **Ghosts**, **AW:** On PC servers, the D-pad always controls your scorestreaks when you press it on the controller. With a keyboard or mouse plugged in, a press right after using either one could count as a keyboard key and do nothing.
- **MWR:** Joining a server on a Variety Map Pack map you don't have says the map is missing and stops there, instead of connecting and failing with a weapon index mismatch.
- **MWR:** The game no longer crashes when the server changes map while you are still loading in.
- **MWR:** Find Game no longer opens to an empty grey screen when CoD-x was loaded after the game had already started ([#18](https://github.com/ItsJokerZz/CoD-x/issues/18)).
- **AW:** In Exo Zombies on PC servers, turning on the generator no longer freezes or crashes the game ([#17](https://github.com/ItsJokerZz/CoD-x/issues/17)).

### Splitscreen

- **Ghosts**, **AW**, **MWR:** A second player on their own PlayStation user can join your lobby or private match without PlayStation Network, with their own stats, classes, unlocks, name and clan tag. See [Splitscreen](docs/client.md#splitscreen).

### Stats and progression

- **AW:** Emblem icons, calling cards and other challenge rewards stay locked until you finish the challenge, like online, instead of always being unlocked. This also relocks rewards that older CoD-x versions saved as unlocked in your stats.
- **AW:** New Unlock Emblems and Unlock Calling Cards toggles in the STATS menu unlock them and show only the challenges behind them as complete. Turning on Unlock Challenges turns both on.
- **AW:** Fresh Start in the Operator menu, under Prestige, once you are ready to prestige. It resets your stats to prestige 0, level 1 without restarting the game. Your clan tag, supply drops and their items stay.

### Menus

- The message of the day shows the CoD-x logo.
- **AW:** The message of the day shows once a day, instead of every time the game starts.
- **MWR:** The server browser, MODS menu and map selection go around at both ends while you hold the direction. Holding down used to stop at the last row until you let go and pressed again.

### Mods

- In the MODS menu, X loads the selected mod or unloads it if it is the loaded one, and the button says which. Square deletes a mod and Triangle refreshes the list, the same in every game.
- **AW**, **MWR:** The MODS menu scrolls when you have more than 12 mods, instead of running off the bottom of the screen.

### Graphics

- **Ghosts**, **AW:** More video settings in the PC options, as in Modern Warfare Remastered: render resolution, texture resolution, normal and specular maps, shadow map resolution, shadowed lights, model detail, volumetric lighting and FXAA sharpness. Render resolution changes right away up to 100%, more needs a PS4 Pro or PS5 and `vid_restart`.
- **MWR:** Render resolution changes right away up to 100%, only more than that still needs `vid_restart`.
- **Ghosts:** Dynamic light limit and bullet impacts are in the video settings too.
- **AW:** Subsurface scattering quality, distortion effects, tonemapping and tessellation are in the video settings too.

</details>

<details>
<summary><strong>v3.00</strong></summary>

Modern Warfare Remastered joins Ghosts and Advanced Warfare.

### Modern Warfare Remastered (H1)

- **MWR:** Modern Warfare Remastered on version 1.15 is now supported. Join h1-mod servers from the server browser, and host private matches that h1-mod players can join. It comes with host commands, PC-style chat, keyboard and mouse, PC options, the STATS menu, an offline Depot, Fresh Start, mods and GSC, the CoD-x message of the day, colored names, the console and the FPS counter. See [H1.md](docs/H1.md).

### Client

- Logs moved into a `logs` folder in each game's folder: `logs/current.txt` for this session and `logs/previous.txt` for the one before.
- `launch_mp 1` starts multiplayer whenever the game opens in single player, and going back to the main menu asks to exit the game instead. It is saved in your `config.cfg` and is off by default. The console shows its value like a dvar. Each game only follows its own setting, so turning it on in one game does not affect the others.
- Your clan tag is saved in `config.cfg`, so it follows your CoD-x files. Changing it in Personalization saves it too.
- The default clan tag is now `xCoD` instead of `CoDx`, as in Black Ops III, since some servers kick players whose tag looks like `CoDx`.
- `overlay` and `overlaylog` show their current value when typed on their own, like a dvar.
- HTTPS (server lists and the message of the day) no longer depends on the game having loaded the system's SSL library. CoD-x loads it itself when needed.
- **PS5:** The log shows the PS5's real firmware version. It used to read the PS4 one, so a PS5 on 12.20 showed 13.09.
- `graphics.cfg` and `binds.cfg` are created on first launch with every video setting and both controller and keyboard and mouse binds, instead of only after you change something.

### Servers and hosting

- **Ghosts:** In Extinction on PC servers, effects on aliens and maps, such as the blue aliens' lightning, are the right ones and stay attached. The console was missing the PC's seven NVIDIA effects, which shifted every map effect after them.

### Keyboard and mouse

- **Ghosts**, **AW:** The keyboard and mouse pages in Controls are greyed out while you play on a controller, like on PC, and open as soon as a keyboard and mouse are in use.
- **Ghosts**, **AW:** Restore Default Controls resets your controller binds too, instead of only the keyboard and mouse binds.
- The mouse wheel switches weapons by default, as on PC. Saved binds that left the wheel unbound get it too.
- **AW:** Button prompts switch between keyboard keys and controller buttons as soon as you change input, in every menu including the server browser.

### Chat

- **Ghosts**, **AW:** Team chat now shows, and `cg_teamChatsOnly` hides everyone else's messages, as on PC.
- Chat is hidden while the pause menu or any other menu is open.
- **Ghosts**, **AW:** Chat sits where it does on PC, with the dark bar starting at the screen edge. Ghosts uses the PC chat font and AW the PC text style.
- **Ghosts**, **AW:** The box you type chat into looks like each game's PC version: "Say:" or "Say Team:" in white and in the game's language, in the chat font, with no background, at `cg_hudSayPosition`.

### Stats and progression

- **Ghosts**, **AW:** STATS menu options ignore input for a moment after the menu opens, so an option cannot change as the menu builds.

### Menus

- **Ghosts:** In a match, Optimal Video & Audio in the PC options is greyed out like on PC, instead of showing grey text on a button that could still be picked.

### Mods

- Deleting a mod from the MODS menu asks first in a Yes/No popup, instead of asking you to press the button again.

### Graphics

- **AW:** The first-person boost, dodge, slam and slide effects are gone. They were drawn with the weapon's field of view and drifted off when `cg_fov` or the weapon field of view changed ([#13](https://github.com/ItsJokerZz/CoD-x/issues/13)).

</details>

<details>
<summary><strong>v2.00</strong></summary>

Advanced Warfare joins Ghosts, servers can now have passwords, and the console opens with a swipe on the touchpad.

### Advanced Warfare (S1)

- **AW:** Advanced Warfare on version 1.24 is now supported. Join s1x and s1-mod servers in Multiplayer and Exo Zombies from the server browser, and host private matches that s1-mod players can join. It comes with host commands, PC-style chat, keyboard and mouse, PC options, the STATS menu, supply drops, mods and GSC, the CoD-x message of the day, colored names, the console and the FPS counter. See [S1.md](docs/S1.md).

### Servers and hosting

- Password-protected servers can be joined. Picking a locked server in the server browser opens the keyboard (the PS keyboard, or a PC text field with keyboard and mouse) and joins as soon as you confirm. `connect <address> [password]` works too.
- Your private match can have a password. Set `g_password` and PC players have to enter it to join. A wrong one gets "Invalid server password.".
- **Ghosts:** Input is sent to the server every frame (`cl_maxpackets` 1000, up from 30), for a more responsive feel online.
- **Ghosts:** Joining a PC server no longer fails with "transmission error" on maps whose string lists do not fit the console's, such as Showtime. The strings that do not fit are left out.
- **Ghosts:** PC servers can no longer change your field of view. `cg_fov` and `cg_fovScale` stay at your own setting.
- **Ghosts:** On PC servers and with PCs in your private match, melee, Square, jump and the other buttons no longer also trigger D-pad actions. Button notifies are now translated between the console and PC numbering.
- **Ghosts:** Scorestreaks work on PC servers. D-pad right uses the selected streak and D-pad up and down cycle them, like on console ([#1](https://github.com/ItsJokerZz/CoD-x/issues/1)).
- **Ghosts:** On PC servers, Change Team no longer offers Spectator, which left you unable to spawn.
- **Ghosts:** Extinction on PC servers shows models, effects and entities correctly again.

### Server browser (Ghosts)

- Long server names are cut to fit their column and scroll inside it when selected, and the list has a scrollbar.
- The browser uses a new blue that matches the menus, and the selected server is outlined instead of filled.
- The details panel no longer repeats players and ping, so server names get a little more room.

### Stats and progression (Ghosts)

- XP from matches on PC servers is kept after leaving and after closing the game. Stats are also saved during matches.
- `unlockall` also sets prestige to one below the top, so the last prestige is reached the normal way, and level to the top, in Multiplayer and Extinction.

### Keyboard and mouse

- While you play on keyboard and mouse, the controller no longer vibrates, like in Black Ops III. Rumble comes back when you pick the controller up again.
- **Ghosts:** Esc, the 1 and 2 keys, and toggle ADS work again.
- **Ghosts:** Pressing the PS button with a USB keyboard plugged in no longer crashes the game.

### Console and log

- The console now opens with a swipe down on the touchpad instead of L1 + R1 + touchpad, and a swipe up closes it (Circle still works). While it is open, press the touchpad to show or hide the log.
- The log is much shorter. It keeps errors, failures and the information that helps with a bug report, without the developer detail.

### Menus (Ghosts)

- The Extinction Intel menu opens and works.
- The scoreboard has a Ping column for every player, like on PC.
- Options menus no longer show their buttons in capitals. Menu titles still are.
- Leaving Advanced Video without changing anything no longer asks to apply settings.
- In the pause menu, Quit to Home Screen sits apart from the other buttons, with the same gap as Change Loadout.
- System Info's support link points to the CoD-x GitHub issues page.
- The message of the day shows only the CoD-x message, once a day.
- The Season Pass, "Welcome back, Soldier!" and "Get the most from Call of Duty: Ghosts" popups no longer show, along with the other store and download reminder popups.

### Graphics (Ghosts)

- New **Max FPS** setting in Advanced Video, from 30 to 240 or Unlimited. V-sync no longer locks the game to 60 FPS, so 120Hz output can reach 120 FPS ([#9](https://github.com/ItsJokerZz/CoD-x/issues/9)).
- Turning V-sync off sets Max FPS to Unlimited.

### Language

- **Ghosts:** CoD-x's own text now follows the language the game's text is actually in. A French copy on a console set to another language no longer shows CoD-x's menus in Spanish.

### Drives

- USB and external drives are now mounted by nexHEN. Turn on **Mount USB and External Drives** in the nexHEN toolbox to use mods and files from a drive. CoD-x no longer mounts them itself, and libjbc is gone.

### Loading

- CoD-x checks the game's version at start and shows a clear message when the game or its version is not supported.
- **Ghosts:** CoD-x's menu scripts can use more than 200 local variables.

</details>

## v1.00

- First public release, with Ghosts (IW6): crossplay, mods from any drive, keyboard and mouse, per-user saves and console tools.
