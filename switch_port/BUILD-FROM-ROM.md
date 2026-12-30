# Emerald NX2 (Switch 2): build it from your own ROM

This repository contains **no game data**. `emerald-game.nro` and `emerald3ds.pak`
are generated on your PC from your own Pokémon Emerald ROM. The files you get
contain game data: use them for yourself and do not share them.

Requires a Switch 2 with the kaiHEN jailbreak. Play offline, and remember that
faulty homebrew with NAND access can brick a console: you do it at your own risk.

## 1. What you need

- Windows 10/11 and about 10 GB of free disk space.
- Your own **clean, unmodified** ROM, exactly 16 MiB:
  Emerald USA/Europe (`BPEE`), Spanish (`BPES`), French (`BPEF`),
  Italian (`BPEI`), German (`BPED`) or Japanese (`BPEJ`).
  The language of the game is the language of the ROM.
- An Internet connection (tools and follower sprites are downloaded).

## 2. Install the prerequisites

Double-click `switch_port\setup-prereqs.cmd`.

It checks Git, Python 3.13 + Pillow, MSYS2 (gcc, make, zip), devkitPro
(devkitA64, devkitARM, libnx) and ounce-devkit, and installs what is missing
after asking you. To only see what is missing: `setup-prereqs.cmd -DryRun`.

devkitPro itself is installed by hand: download its installer from
https://github.com/devkitPro/installer/releases (the script prints the link),
install it with `switch-dev` and `devkitARM`, then run the script again.

## 3. Build

Drag your `.gba` file onto `switch_port\build-from-rom.cmd`, or from a Command
Prompt (`cmd`):

```bat
switch_port\build-from-rom.cmd "C:\roms\your-emerald.gba"
```

Options go after the ROM, for example
`switch_port\build-from-rom.cmd "C:\roms\your-emerald.gba" -Out "D:\emerald out" -Jobs 8`.
(The same thing from PowerShell: `.\switch_port\build-from-rom.ps1 -Rom "C:\roms\your-emerald.gba"`.)

- The ROM's language is detected from its header.
- The first build takes about 10-15 minutes. The log is `switch_port\build-from-rom.log`.
- To check the ROM and the tools without building: add `-CheckOnly`.
- Other options: `-Out <folder>` to choose the output folder, `-Jobs <n>`,
  `-Clean` (rebuild from scratch), `-NoFollowers`.

If a double-click shows nothing or an editor opens, use the `.cmd` launchers:
they run PowerShell with the right policy.

## 4. Follower sprites (automatic)

At the end of the build the script downloads the HeartGold/SoulSilver follower
sprites and messages (about 15 MB, each file checked by SHA-256) and keeps the
messages of your ROM's language. They enable the **Follower** option
(your lead Pokémon walking behind you). They are not part of the ROM.
Without a connection the game still works, only without the follower;
`-NoFollowers` skips the download on purpose.

## 5. Copy to the SD card

The output is in `switch_port\dist-<code>` (for example `dist-BPEI` for an Italian
ROM), together with `emerald-nx2-<code>.zip`.

Copy the **`switch`** folder to the **root** of the Switch's SD card
(merge it with the existing `switch` folder), or extract the zip there.
You get `switch\emerald-nx2\`:

| File | What it is |
|---|---|
| `emerald-nx2.nro` | the loader: the entry in the homebrew menu ("Emerald NX2") |
| `emerald-game.nro` | the game, built from your ROM |
| `emerald3ds.pak` | the data pack, built from your ROM |
| `followers\` | follower sprites and messages |
| `settings.txt` | recommended Switch 2 configuration (extras on); delete it for the defaults. It replaces your own settings if you copy over an existing install |
| `data\`, `licences\` | other data and licences |

`emerald-game.nro` and `emerald3ds.pak` belong together: always copy both
from the same build. Save, settings and screenshots are kept in
`switch\emerald-nx2\` on the SD card.

Start **Emerald NX2** from the homebrew menu.

## Problems

- A missing tool: the script lists it and points to `setup-prereqs`.
- "the ROM must be 16 MiB" or an unsupported game code: the ROM is modified,
  trimmed or not Emerald. Use a clean dump of your own cartridge.
- A failed build: read `switch_port\build-from-rom.log` and keep it if you report the problem.
- The game does not start: send `boot.log` and `emerald-nx.log` from
  `switch\emerald-nx2\`.

License of the project: CC BY-NC-SA 4.0.
