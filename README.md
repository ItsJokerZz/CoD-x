<h1 align="center">CoD-x</h1>

<p align="center"  <b>Call of Duty on PS4 and PS5, connected to the PC community clients.</b><br/>
  Their servers, their mods, keyboard and mouse, and a lot more.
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

---

## Features

- **Crossplay with PC.** Browse and join the PC client's servers, and host matches PC players can join.
- **Server browser.** Favorites, recent servers and a live player map, built into the game's menus.
- **Mods.** The PC client's mod layout and GSC scripts, with a mods menu to load them.
- **Keyboard and mouse.** Plug in a USB keyboard and mouse and play like on PC.
- **Console.** An in-game console, plus the same console in your browser.
- **Stats.** Set your prestige and rank, toggle unlocks, and reset to what you earned at any time.
- **PC touches.** Chat, colored names, clan tags, options and more, the way the PC client has them.

What each game has is listed on its own page under [Games](#games).

## Games

| Game | PC client | Status |
| --- | --- | :---: |
| Black Ops (T5) | Plutonium | Planned |
| Black Ops II (T6) | Plutonium | Planned |
| **[Ghosts (IW6)](docs/IW6.md)** | iw6x / iw6-mod | Released |
| Advanced Warfare (S1) | s1x / s1-mod | Next up |
| Black Ops III (T7) | BOIII | Nearly done |
| Infinite Warfare (IW7) | iw7x | Planned |
| Modern Warfare Remastered (H1) | h1-mod / HorizonMW | In progress |
| WWII (S2) | s2x | Planned |
| Black Ops 4 (T8) | Shield / Project-BO4 | Planned |
| Modern Warfare 2 Campaign Remastered (H2) | h2-mod | Planned |

### Development Roadmap

Support for additional titles is planned in the following release order:

1. **Advanced Warfare (S1)**
2. **Black Ops III (T7)**
3. **Modern Warfare 2 Campaign Remastered (H2)**
4. **Modern Warfare Remastered (H1)**
5. **Infinite Warfare (IW7)**
6. **WWII (S2)** / **Black Ops 4 (T8)**
7. **Black Ops 4 (T8)** / **WWII (S2)**
8. **Black Ops (T5)**
9. **Black Ops II (T6)**

The release order is tentative and subject to change based on development
progress, client maturity, and compatibility. WWII and Black Ops 4 may
swap positions depending on the state of s2x at the time of development.

## Install

You need a PS4 or PS5 running [nexHEN](https://github.com/ItsJokerZz/nexHEN) and your own copy of a supported game, on the update its page lists.

1. Download `CoD-x.sprx` from the [latest release](https://github.com/ItsJokerZz/CoD-x/releases/latest).
2. Put it in `/data/nexHEN/plugins` on the console.
3. In the nexHEN toolbox, set CoD-x to autoload for the game.
4. Start the game. The CoD-x version shows in the top-left corner.

## Docs

- [**How to Build**](docs/building.md): building CoD-x from source
- [**Configuration**](docs/config.md): the files CoD-x keeps, config files and console commands
- [**Mod Support**](docs/mods.md): where mods and GSC scripts go
- **Games**: one page per game, linked from [Games](#games)

## Support

- **Bugs and ideas**: [open an issue](https://github.com/ItsJokerZz/CoD-x/issues/new/choose) and attach `/data/CoD-x/<game>/log.txt`.
- **Community**: join the [Discord](https://discord.gg/RjG4Whf). It is not a support server.
- **Donations**: [GitHub Sponsors](https://www.github.com/sponsors/ItsJokerZz)

## Credits

<table align="center">
  <tr>
    <td align="center" width="160"><a href="https://github.com/ItsJokerZz"><img src="https://github.com/ItsJokerZz.png?size=160" width="80" height="80" alt="ItsJokerZz"/><br/><b>ItsJokerZz</b></a><br/><sub>Creator</sub></td>
    <td align="center" width="160"><a href="https://github.com/TsudaKageyu/minhook"><img src="https://github.com/TsudaKageyu.png?size=160" width="80" height="80" alt="MinHook"/><br/><b>MinHook</b></a><br/><sub>HDE64 decoder</sub></td>
    <td align="center" width="160"><a href="https://github.com/ip7z/7zip"><img src="https://github.com/ip7z.png?size=160" width="80" height="80" alt="7-Zip"/><br/><b>7-Zip</b></a><br/><sub>LZMA decoder</sub></td>
    <td align="center" width="160"><a href="https://github.com/ItsJokerZz/ps4-libjbc"><img src="https://github.com/sleirsgoevy.png?size=160" width="80" height="80" alt="libjbc"/><br/><b>libjbc</b></a><br/><sub>Sandbox escape</sub></td>
  </tr>
</table>

<p align="center"><sub>Thanks to the teams behind every PC client under <a href="#games">Games</a>, the reference for each game's protocol, features, menus and mods.</sub></p>

## Disclaimer

- CoD-x is an unofficial fan project. It is not affiliated with, endorsed by or sponsored by Activision, Call of Duty, Infinity Ward, Treyarch, Sledgehammer Games, Raven Software, Microsoft, Sony Interactive Entertainment or any of their developers.
- It is also not affiliated with the PC client projects listed under [Games](#games) or their developers; they are credited only as references.
- *Call of Duty* and every game name, logo and asset belong to their respective owners. CoD-x contains no game files and gives no way to get them.
- You must own a legal copy of every game you use CoD-x with. CoD-x does not support or allow piracy.
- CoD-x is provided as is, without any warranty. Use it at your own risk; the author is not responsible for bans, lost progress, damaged saves or any other harm to your console or account.

## License

GNU General Public License v3.0 or later; see [LICENSE](LICENSE) and [REUSE.toml](REUSE.toml).
