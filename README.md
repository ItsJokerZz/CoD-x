<p align="center">
  <img src="logo.png" width="420" alt="CoD-x logo"/>
</p>

<p align="center"><b>Call of Duty on PS4 and PS5, connected to the PC community clients.</b><br/>
  Their servers, settings, mods, keyboard and mouse support, and a lot more.
</p>

<p align="center">
  <a href="https://github.com/ItsJokerZz/CoD-x/releases/latest"><img src="https://img.shields.io/github/v/release/ItsJokerZz/CoD-x?include_prereleases&style=flat-square&label=version&color=8957e5" alt="Latest version"></a>
  <a href="https://github.com/ItsJokerZz/CoD-x/releases"><img src="https://img.shields.io/github/downloads/ItsJokerZz/CoD-x/total?style=flat-square&label=downloads&color=2ea44f" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/PS4-003791?style=flat-square" alt="PS4">
  <img src="https://img.shields.io/badge/PS5-0070d1?style=flat-square" alt="PS5">
  <a href="LICENSE"><img src="https://img.shields.io/badge/GPLv3%2B-d73a49?style=flat-square" alt="License: GPLv3+"></a>
  <a href="https://discord.gg/RjG4Whf"><img src="https://img.shields.io/badge/Discord-5865f2?style=flat-square&logo=discord&logoColor=white" alt="Discord"></a>
</p>

<p align="center">
  <a href="#features">Features</a> •
  <a href="#games">Games</a> •
  <a href="#install">Install</a> •
  <a href="#docs">Docs</a> •
  <a href="#support">Support</a> •
  <a href="#credits">Credits</a>
</p>

> [!IMPORTANT]
> **CoD-x works best with [nexHEN](https://github.com/ItsJokerZz/nexHEN), with autoload enabled for the plugin. For Black Ops III, nexHEN is required.**

---

## Features

- **Crossplay with PC.** Browse and join the PC client's servers, and host matches PC players can join.
- **Server browser.** Favorites and recent servers, built into the game's menus.
- **Mods.** The PC client's mod layout and GSC scripts, with a mods menu to load them.
- **Keyboard and mouse.** Plug in a USB keyboard and mouse and play like on PC.
- **Console.** An in-game console, plus the same console in your browser.
- **Stats.** Set your prestige and rank, toggle unlocks, and reset to what you earned at any time.
- **PC touches.** Chat, colored names, clan tags, options and more, the way the PC client has them.

## Games

<p align="center"><a href="docs/games.md">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/status-dark.gif"/>
    <img src="docs/status.gif" width="960" alt="CoD-x support status: Ghosts (IW6) Released, Advanced Warfare (S1) Released, Modern Warfare Remastered (H1) Released, Black Ops III (T7) Released, Modern Warfare 2 Campaign Remastered (H2) Next up, Infinite Warfare (IW7) Planned, WWII (S2) Planned, Black Ops 4 (T8) Planned, Black Ops (T5) Planned, Black Ops II (T6) Planned"/>
  </picture>
</a></p>

## Install

You need a PS4 or PS5, [nexHEN](https://github.com/ItsJokerZz/nexHEN) (recommended for every game, required for Black Ops III) and your own copy of a supported game, on the version its page lists (press Options on the game's tile and pick Information to check it).

1. Download `CoD-x.sprx` from the [latest release](https://github.com/ItsJokerZz/CoD-x/releases/latest).
2. Put it in `/data/nexHEN/plugins` on the console.
3. In the nexHEN toolbox, set CoD-x to autoload for the game. To use mods or files from a USB or external drive, also turn on **Mount USB and External Drives**.
4. Start the game. The CoD-x version shows in the top-left corner.

PC custom maps in Black Ops III also need files from your own PC copy of the game, see [Zone files](docs/T7.md#zone-files).

After that CoD-x [updates itself](docs/client.md#updates).

## Docs

- [**How to Build**](docs/building.md): building CoD-x from source
- [**What CoD-x Adds**](docs/client.md): features every game shares, console commands and the web console
- [**Configuration**](docs/config.md): the files CoD-x keeps and the config files
- [**Mod Support**](docs/mods.md): where mods and GSC scripts go
- **Games**: one page per game, linked from [Games](#games)

## Support

- **Bugs and ideas**: [open an issue](https://github.com/ItsJokerZz/CoD-x/issues/new/choose) and attach `/data/CoD-x/<game>/logs/current.txt`.
- **Community**: join the [Discord](https://discord.gg/RjG4Whf). It is not a support server.
- **Donations**: [GitHub Sponsors](https://www.github.com/sponsors/ItsJokerZz)

## Credits

<div align="center">
<table align="center">
  <tr>
    <td align="center" width="160"><a href="https://github.com/ItsJokerZz"><img src="https://github.com/ItsJokerZz.png?size=160" width="80" height="80" alt="ItsJokerZz"/><br/><b>ItsJokerZz</b></a><br/><sub>Creator</sub></td>
    <td align="center" width="160"><a href="https://github.com/TsudaKageyu/minhook"><img src="https://github.com/TsudaKageyu.png?size=160" width="80" height="80" alt="MinHook"/><br/><b>MinHook</b></a><br/><sub>HDE64 decoder</sub></td>
    <td align="center" width="160"><a href="https://github.com/ip7z/7zip"><img src="https://github.com/ip7z.png?size=160" width="80" height="80" alt="7-Zip"/><br/><b>7-Zip</b></a><br/><sub>LZMA and Zstandard decoders</sub></td>
    <td align="center" width="160"><a href="https://github.com/tukaani-project/xz"><img src="https://github.com/tukaani-project.png?size=160" width="80" height="80" alt="XZ Utils"/><br/><b>XZ Utils</b></a><br/><sub>Fast LZMA decoder</sub></td>
  </tr>
</table>
</div>

<p align="center"><sub>Thanks to the teams behind every PC client under <a href="#games">Games</a>, the reference for each game's protocol, features, menus and mods.</sub></p>

## Disclaimer

- CoD-x is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Activision, Call of Duty, Infinity Ward, Treyarch, Sledgehammer Games, Raven Software, Microsoft, Sony Interactive Entertainment or any of their developers.
- It is also not affiliated with the PC client projects listed under [Games](#games) or their developers; they are credited only as references.
- *Call of Duty* and every game name, logo and asset belong to their respective owners. CoD-x contains no game files and gives no way to get them.
- You must own a legal copy of every game you use CoD-x with. CoD-x does not support or allow piracy.
- CoD-x is provided as is, without any warranty. Use it at your own risk; the author is not responsible for bans, lost progress, damaged saves or any other harm to your console or account.

## License

GNU General Public License v3.0 or later; see [LICENSE](LICENSE) and [REUSE.toml](REUSE.toml).
