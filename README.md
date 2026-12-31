<p align="center">
  <img src="switch_port/web/site/logo.png" alt="Emerald NX2" width="360">
</p>

<h1 align="center">Emerald NX2</h1>

<p align="center">
  <strong>Rediscover Hoenn on Nintendo Switch 2.</strong><br>
  A native port with an optional Voxel 3D Overworld, up to 4K in Docked mode, 1080p Handheld, New UI & QoL for Switch 2.
</p>

> [!WARNING]
> **Known issue (0.6.1-NX2-r1): do not start a New Game.**
> The gender selection and name entry screens do not appear, so the game seems to freeze. Loading an existing save is not affected. A hotfix is coming soon. Very sorry for the incovenience

<p align="center">
  <a href="#features">Features</a> &nbsp; · &nbsp;
  <a href="#getting-started">Getting started</a> &nbsp; · &nbsp;
  <a href="#controls">Controls</a> &nbsp; · &nbsp;
  <a href="#building-from-source">Building from source</a> &nbsp; · &nbsp;
  <a href="#credits-and-licence">Credits</a>
</p>

---

Emerald NX2 brings the adventure to Switch 2 as **native homebrew**, without an
emulator. The porting work started from version 0.5.0 of
[Emerald NX](https://github.com/eonlynx/emerald-nx) by eonlynx, the Switch 1 port of
[Emerald 3DS](https://github.com/ZallaxDev/emerald-3ds). For version 0.6.0 the base
was updated to Emerald 3DS 0.6.0 by Zallax, and the Switch 2 changes were carried over
onto it.

Current version: **0.6.1-NX2-r1**: Emerald 3DS version, then `NX2-r` and the
revision of this port.

Full changelog [here](CHANGELOG.md).

## Features

| | What to expect |
| :--- | :--- |
| **Made for Switch 2** | 4K in Docked Mode and 1080p in Handheld Mode, with correct game speed, audio timing UI fixes & more |
| **One Screen** | The game and the menu panel on the same screen, with buttons and touch in handheld mode. |
| **New UI for Switch 2** | A redesigned interface, detailed [below](#new-ui-for-switch-2). |
| **Voxel Overworld** | Explore Hoenn in 3D, with 3D battles and an HD battle interface. |
| **Follower Pokémon** | Your lead Pokémon walks behind you. |
| **Day & Night Cycle** | Outdoor lighting that changes with the time of day. |
| **Speed Control** | Hold ZL or ZR to speed up the game. |
| **Five Languages** | English, Italian, Spanish, French and German, chosen from your ROM. |
| **Built from your own cartridge** | The game data is generated from your dump. No ROM is distributed. |

## Screenshots

<table>
  <tr>
    <td align="center"><img src="screenshots/01-title-screen.jpg" alt="Title screen" width="400"></td>
    <td align="center"><img src="screenshots/02-overworld.jpg" alt="Overworld, with the clock and the follower card" width="400"></td>
  </tr>
  <tr>
    <td align="center"><img src="screenshots/03-town-morning.jpg" alt="A town in the morning" width="400"></td>
    <td align="center"><img src="screenshots/04-town-night.jpg" alt="The same world at night" width="400"></td>
  </tr>
  <tr>
    <td align="center"><img src="screenshots/05-trainer-battle.jpg" alt="Trainer battle" width="400"></td>
    <td align="center"><img src="screenshots/06-town-map.jpg" alt="Map panel" width="400"></td>
  </tr>
  <tr>
    <td align="center"><img src="screenshots/12-party.jpg" alt="Pok&eacute;mon party" width="400"></td>
    <td align="center"><img src="screenshots/14-bag.jpg" alt="Bag" width="400"></td>
  </tr>
  <tr>
    <td align="center"><img src="screenshots/15-pokedex.jpg" alt="Pok&eacute;dex" width="400"></td>
    <td align="center"><img src="screenshots/17-route.jpg" alt="Wild Pok&eacute;mon on a route" width="400"></td>
  </tr>
  <tr>
    <td align="center" colspan="2"><img src="screenshots/17-clock-styles.png" alt="On-screen clock: the five styles at dawn, day, dusk and night" width="800"></td>
  </tr>
</table>

Most features come from Emerald 3DS. The majority have been tested on Switch 2.

### Switch 2 Improvements

These options can be changed in the Options menu. The classic menus remain available.

| | What changes |
| :--- | :--- |
| **SW2 Optimized Battle Menu** | Actions, moves and Yes/No as colored buttons in a wide bottom bar, with each move's type color and icon. |
| **Box Style** | Classic HD+, Classic Revisited or Minimal for the name and HP boxes, placed at the sides of the screen. |
| **Level Up** | The new stats appear inside the bottom bar, each with its own color. |
| **Menu Style** | Party, Bag, Pokédex, map, save, options and the other menus run fullscreen or in a window. |
| **On-screen Clock** | The time while you explore, in five styles, with icons for dawn, day, dusk and night. |
| **Pokémon Boxes** | A full-screen PC box: the chosen Pokémon's card on the left, the box on its own wallpaper on the right. Leaving it asks for confirmation. |
| **Market** | A new shop screen with a showcase of the chosen item, its price, how many you own and the money you will have left. Leaving the sell list asks for confirmation. |
| **Dialogue Choices** | Yes/No and answer lists in a small box beside the message, so the character and the question stay in sight. |
| **Pokémon Overlay Stats** | A card at the bottom right with your follower's name, gender, level and HP while you explore. It can be turned off. |
| **Centered Camera** | Keeps the player in the middle of the screen, even at the edges of a map. On by default. |
| **Tuned Defaults** | The Switch 2 settings are part of the game: centered camera, 60x clock speed, 4K Docked and 1080p Handheld. |
| **Restart Confirmation** | A prompt before restarting, from the on-screen icon or L+R+START+SELECT. |
| **Quick Settings** | A SWITCH 2 tab in the options gathers these choices, each with its explanation. |
| **General UI Fixes** | Multiple UI Fixes, opening battle animation, Route/City signs, Box Stats position, Menu Fixes & much more. |
| **Raised 3D Limits** | The 3D world no longer works within the 3DS's memory limits: 8 MiB for the world's chunks (3DS: 1.5 MiB), a 16 MiB cache of the chunks already built (3 MiB), and 8 building pages with 8 MiB (4 pages, about 1 MB). Less pop-in of buildings and ground, and windows stay lit at night. |

<p align="center">
  <img src="screenshots/16-quick-settings.jpg" alt="Switch 2 quick settings" width="800">
</p>

<table>
  <tr>
    <td align="center"><img src="screenshots/07-battle-actions.jpg" alt="Battle actions, SW2 Optimized" width="400"></td>
    <td align="center"><img src="screenshots/11-minimal-boxes.jpg" alt="Minimal box style" width="400"></td>
  </tr>
  <tr>
    <td align="center"><img src="screenshots/10-level-up.jpg" alt="Level up" width="400"></td>
    <td align="center"><img src="screenshots/20-level-up-stats.jpg" alt="Level up, new totals" width="400"></td>
  </tr>
  <tr>
    <td align="center"><img src="screenshots/18-market.jpg" alt="The new Market" width="400"></td>
    <td align="center"><img src="screenshots/19-pokemon-box.jpg" alt="The new Pok&eacute;mon box" width="400"></td>
  </tr>
</table>

## Getting started

You need:

- a Nintendo Switch 2 with the kaiHEN
- a clean, unmodified dump of your own Pokémon Emerald cartridge.

### Supported cartridges

| Language | Cartridge | Game code |
| :--- | :--- | :--- |
| English | Pokémon Emerald Version (USA, Europe) | BPEE |
| Italian | Pokémon Versione Smeraldo (Italy) | BPEI |
| Spanish | Pokémon Edición Esmeralda (Spain) | BPES |
| French | Pokémon Version Émeraude (France) | BPEF |
| German | Pokémon Smaragd-Edition (Germany) | BPED |

### Web builder

1. Open the [web builder](https://vfxmz.github.io/Emerald-NX2-Web-Builder/) and choose your ROM. The language is detected automatically.
2. Press **Build the folder** and download the ZIP.
3. Extract it to the root of the SD card. You get `switch/emerald-nx2/`.
4. Start **Emerald NX2** from the homebrew menu as a title takeover: hold **R**
   while opening a game. Do not use the album (applet mode).

Your ROM stays on your computer: it is read only inside the browser.

The web builder has its own repository, [Emerald-NX2-Web-Builder](https://github.com/vFxMz/Emerald-NX2-Web-Builder). The tools that make its payload are in [switch_port/web](switch_port/web).

### Files on the SD card

```
switch/emerald-nx2/
├── emerald-nx2.nro
├── emerald-game.nro
├── data/
├── emerald3ds.pak
├── settings.txt
├── resolution.txt
└── LICENSES.txt
```

- `settings.txt` holds the settings, tuned for Switch 2. Changes made in the
  game's Options are saved to it.
- `resolution.txt` sets 4K docked and 1080p handheld. For 1080p docked and 720p
  handheld, write `1080 720` in it.
- If either file is missing, the loader writes it again with the Switch 2 values.
- Your save is `emerald3ds.sav`, in the same folder. Back it up before updating.

## Controls

| Button | Action |
| :--- | :--- |
| A / B | Confirm / cancel |
| D-pad, left stick | Move |
| X | Open the menu panel |
| Y | Switch 3D on or off (not while the menu panel is open) |
| ZL / ZR | Hold to speed up; press both to lock |
| Left stick click | Show the FPS counter |
| Right stick click | Day and night on or off |
| Plus / Minus | Start / Select |

## Troubleshooting

If the game does not start, check that the whole `data/` folder is next to
`emerald-game.nro`, and that the NRO files, `data/` and `emerald3ds.pak` come from
the same build. To report a problem, attach `loader.log`, `boot.log` and
`emerald-nx.log` from `switch/emerald-nx2/`.

## Building from source

See [switch_port/BUILD-FROM-ROM.md](switch_port/BUILD-FROM-ROM.md).

## Reporting bugs

For obvious reasons I couldn't test every language thoroughly, also because I
don't speak all five of them. If you find a bug or anything that looks wrong,
please [open an issue](https://github.com/vFxMz/Emerald-NX2/issues) and include:

- **Version and language:** the version string shown in the loader and in the
  main menu (for example `0.6.1-NX2-r1`), and the language of your ROM.
- **What happened:** what you saw and what you expected instead.
- **Steps to reproduce**, if you can.
- **Screenshots** or a short video, if possible.
- **Logs:** the files from `switch/emerald-nx2/` on your SD card:
  `emerald-nx.log`, `emerald-nx-prev.log`, `boot.log` and `loader.log`.

For a more detailed log, create an empty file named `debug.txt` in that folder,
reproduce the problem, then attach the logs. Delete `debug.txt` when you're done.

Each run replaces the current log and only keeps the previous one, so copy the
logs soon after the problem happens.

Please **never attach ROMs or generated game data** (`.gba`, `.pak`).

## AI use disclosure

AI-assisted development tools have been used in this project for implementation,
debugging, refactoring, testing and documentation, both upstream in Emerald 3DS
and in this Switch 2 port, which was developed with Claude Code. Changes to the
port are tried on a real console by the maintainer, although not every feature
has been tested.

## Credits and licence

- [Emerald 3DS](https://github.com/ZallaxDev/emerald-3ds) by Zallax and contributors.
- [Emerald NX](https://github.com/eonlynx/emerald-nx) by eonlynx.
- [pret/pokeemerald](https://github.com/pret/pokeemerald), the decompilation.
- Web builder design inspired by [emerald-3ds.com](https://emerald-3ds.com) and the
  [nfsmw-nx installer](https://stevensnd.github.io/nfsmw-nx-installer/) by StevensND.
- Original Logo By Zallax - Adapted to Switch 2

The port's code is shared under
[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/): see
[LICENSE-PORT.md](LICENSE-PORT.md) and [NOTICE.md](NOTICE.md).

Unofficial fan project, not affiliated with or endorsed by Nintendo, Game Freak,
Creatures or The Pokémon Company. Provided as is: you take full responsibility for
its use. Using homebrew can damage a console or get it banned.
