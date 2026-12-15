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

Every release of CoD-x, newest first. Changes apply to every supported game on both consoles unless marked **Ghosts**, **AW**, **PS4** or **PS5**.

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
