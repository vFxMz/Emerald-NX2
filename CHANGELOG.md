# Changelog

Changes of Emerald NX2, the Nintendo Switch 2 port. For the changes of the game
engine itself, see the
[Emerald 3DS changelog](https://github.com/ZallaxDev/emerald-3ds/blob/main/CHANGELOG.md).

## 0.6.1-NX2-r1 (End December 2026) - First Public Build

Reworked in-game interface to offer a better experience on Switch 2, with a hybrid system, in both layout and graphics, between the Game Boy Advance original and the 3DS one.

### Battle menu: SW2 Optimized
- A third mode alongside **Classic** and **New**, made specifically for Switch 2.
- **Fight, Pokémon, Bag** and **Menu** entries with their own colors and icons.
- Every move has a background in the color of its type, with a small icon next to it.
- New **Yes / No** boxes, for example when switching Pokémon or learning a new move.
- New **level up** box, showing how the stats grow.

### Box style (HP in battle)
The boxes now sit at the edges of the screen, in three variants:

1. **Classic HD+** (default): the original remastered, with the experience bar and remaining HP in double battles too.
2. **Classic Revisited**: the same, with a new box shape.
3. **Minimal**: a modern style, with a faded black backdrop, text and bars.

### Menu style
- **Windowed**: a window over the game, like the second screen of the 3DS.
- **Fullscreen** (new): menus fill the whole screen.

### Restart confirmation
- A prompt asks you to confirm before restarting, so you don't lose unsaved progress.
- It applies both to the **L+R+START+SELECT** shortcut and to the new icon under the running shoes, on the map screen.
- The prompt for the shortcut can be turned off.

### On-screen clock
- The time is visible outside the menu too, while you explore the world.
- Dedicated icons that change with the in-game time, following the day/night cycle: **dawn** (4–8), **day** (8–17), **dusk** (17–20) and **night** (20–4).
- The same icons appear on the clock inside the menu, opened with **X**.
- Five styles (v1–v5), or off.

### Switch 2 quick settings
- A new **SWITCH 2** tab, first in Options, gathers battle menu, menu style, box style, clock and restart warning.
- The entries also stay in their original tabs, always in sync.
- Every choice has its own explanation, on a separate line.

### Centered camera (new)
- A **CENTERED CAMERA** option, in the SWITCH 2 tab and in 3D > Camera, keeps the player in the middle of the screen even at the edges of a map, where the camera normally stops.
- **On by default.** Beyond the edge of a map the ground may look empty or blurred.

### Market (new)
- A brand new screen drawn on the second screen: a **striped awning** on top with the MARKET sign and your money in a pill with a coin.
- On the left a **showcase** with the chosen item (the game's own icon enlarged 2×), its name and how many you have in the bag.
- The list is styled like the bag's: the **price in a pill** on every row, the chosen row highlighted, and finger scrolling.
- Choosing the quantity also shows **how much money you will have left** after the purchase.
- **Buy, Sell and Quit** appear at once in the small box, with no other menu overlapping and no flashes, neither when the market opens nor when it closes.

### Choice boxes in dialogues
- A dialogue's choices (Yes/No and answer lists) show in a smaller box, raised and next to the edge, without the full-screen menu flashing before they appear.

### Languages
- **Spanish, French and German** join English and Italian.

### Switch 2 defaults
- The settings tuned for Switch 2 are part of the game: the loader writes `settings.txt` and `resolution.txt` if they are missing, and never touches files already there.
- Centered camera on and clock speed at **60x**.

### Pokémon boxes (new)
- A full-screen PC box: the chosen Pokémon's card on the left, the box on its own wallpaper on the right.
- Leaving it asks for confirmation.

### Pokémon overlay stats (new)
- A small card at the bottom right with your follower's name, gender, level and HP while you explore. It can be turned off.

### Graphics and fixes
- The low HP warning beeps three times and stops, at any game speed. It sounds again when that Pokémon is sent back into battle.
- The volcanic fog, the Attract animation, the Battle Factory rental screen and the cable car now fill the whole screen.
- A stat change animation no longer repeats in the top left corner.
- The Team Aqua and Team Magma logos before their battles keep their proportions.
- The Yes/No boxes when teaching an HM sit side by side.
- Y no longer switches the 3D view while the menu panel is open.
- In Italian, leaving the slot machine asks whether you want to stop playing.
- The Pokédex **SEARCH** button now shows the **−** button icon, dark with a white minus sign.
- The **OK** button after saving now has its red outline.
- The **+** sign no longer shows as **?** in the menu.
- Fixed house and shop windows sometimes staying unlit at night (`no room yet for building page … window mask`): it was a video memory issue, and the memory reserved for buildings on Switch went from about 1 MB to 8 MB, and the building pages from 4 to 8, so more buildings keep their windows lit at once.
- Fixed a short hesitation when crossing from one zone to the next, most visible with the centered camera: on the frame of the crossing the camera was moved to the new map's coordinates but did not follow the player, so the world stopped scrolling for a moment while the character walked on. The camera now keeps following on that frame too.
- Fixed buildings and ground popping in: the memory for the 3D world's chunks was the 3DS's 1.5 MiB and was full (`no VRAM ahead for chunk … arena used 1531 KiB, largest gap 4 KiB`), so the chunks around the view could not be built ahead of time, and at times not even in time: `[ERROR] VOXEL: no VRAM for chunk 0,0 of 0:2 … waits 60 frames`, a hole in the ground for about a second. On Switch the memory is now 8 MiB.
- The 3D world now remembers the chunks it has already built (its cold mesh cache), so going back across a zone border no longer rebuilds them. The free-memory check (`HeapRoom`) read only the part of the heap already in use, so the cache never started (`stored 0 … no-heap 1` in every log); it now counts what the 1 GiB heap has not handed out. The cache itself went from 3 MiB to 16 MiB on Switch.
- Leaving the market no longer shows a black flash over the whole screen: the field comes back without the fade from black.
- The box that opens at the start of a battle is now full screen.
- Fixed a black band at the top of the screen during evolutions: the evolution background is now enlarged up to the top edge, and the text box stays as it was.
- The area name sign now sits at the left edge.
- Fixed the black bars on the title screen and the orange streak.
- Many other interface elements adapted to the Switch 2 screen.

## 0.6.0-switch-2 (December 2026)

Moved to the Emerald 3DS update 0.6.0 base

### Added

- **Web builder:** makes the SD card folder from your own ROM, inside the
  browser. The language is detected from the ROM, and the
  follower sprites are included in the data pack.
- `resolution.txt` to choose the docked and handheld resolution, up to 2160
  lines. The included file sets 4K docked and 1080p handheld.
- Version number on the title screen.
- New loader description and icon.

### Changed

- The loader is now `emerald-nx2.nro` and the SD card folder is
  `switch/emerald-nx2/`. To keep your progress, copy `emerald3ds.sav` there from
  the old `switch/emerald-nx/` folder.
- New default settings in `settings.txt`.
- The game has a 1 GiB heap.

### Fixed

- Crash when pressing Down for the first time in the bag.
- Bottom panel closing and flickering.
- Missing red cursor on the map, on the lens and encounter list, on the card's
  FLIP button, in the party screen and on YES/NO.
- Blank PC window with the new battle menu.
- Choice and YES/NO menus not showing, in NPC dialogues and on the PC.
- The web-built folder did not start because the `data/` folder was missing.

## 0.5.0-switch-2 (Early November 2026)

First Switch 2 version, from the Switch 1 port
[Emerald NX](https://github.com/eonlynx/emerald-nx) by eonlynx.

### Added

- Build from your own ROM, with a script that checks the required tools.
- Follower Pokémon sprites, downloaded during the build.

### Changed

- Built with ounce-devkit for Switch 2 (kaiHEN).
- The loader maps the game through the kaiHEN RO session.

### Fixed

- Game, music and timers running too fast: the Switch 2 system counter runs at
  31.25 MHz, not 19.2 MHz.
- Audio clicks, with a new audio feeder.
- Settings not being saved, including the 3D options.
- Graphics driver problems at start-up.
