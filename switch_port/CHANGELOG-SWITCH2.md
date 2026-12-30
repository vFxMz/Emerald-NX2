# Emerald NX2: changes from the Switch 1 port to Switch 2

Version **v0.5.0-SW2** (loader NACP: "Emerald NX2", authors "Zallax / eonlynx / vFxMz").
Based on the Switch 1 port of eonlynx (`emerald-nx`, release v0.5.0-switch).
Target: Nintendo Switch 2 with kaiHEN, built with ounce-devkit.

Tested by hand on a console: the Italian build boots, runs at the right speed,
sound and settings work, follower sprites work. The English build was built but
not run on a console.

## Toolchain

- Built with **ounce-devkit** (libounce, libkaihen, OunceVK) instead of plain
  libnx: `switch2_rules` / `switch2_cpu.mk`, portlibs in `portlibs/switch2`,
  new define `-D__SWITCH2__`, link against `-lkaihen`.
  Files: `switch.mk`, `loader/Makefile`.
- `build_switch.sh`: PATH no longer puts devkitPro's own MSYS2 in front of the
  one the build uses; `DIST_DIR` / `ZIP_NAME` choose the output; only the
  build's own files are removed, not the whole output folder.

## Loader and boot

- The game image and its 512 MiB heap are mapped at low addresses through the
  **kaiHEN RO session** (`kaihenGetRoSession`) instead of the Switch 1 code that
  called `svcMapProcessCodeMemory` directly.
- GPU/NVN fixes in the game's `nvIoctl3` / `svcQueryMemory` wrappers: the GPU
  characteristics word is patched, memory of the heap override is reported with
  the type the driver expects, an unknown SVC (0x80) is logged, and the heap is
  shrunk as the last loader step.
- Boot diagnostics are written to `boot.log` / `emerald-nx.log`
  (SVC and NV tracing wrappers, still enabled in this version).

## Timing (the 2x speed bug)

- The Switch 2 system counter runs at **31.25 MHz**, not the 19.2 MHz libnx
  assumes. Everything timed from it was 1.63x too fast: game speed, music pitch,
  the FPS overlay (37/60) and audio overflow.
  `armGetSystemTick` now rescales to a virtual 19.2 MHz, calibrated at start with
  a kernel-timed 500 ms sleep (`switch_arm.c`). The measured value is logged.

## Audio

- New feeder (`switch_audio.c`): a ring buffer of 8192 frames, four 1024-frame
  audout buffers at 48 kHz, a gate that keeps a cushion of one to two game
  frames, and a small rate servo, because the game runs at 59.73 Hz and the
  mixer assumes 60. This removed the clicks. A statistics line is logged every
  10 s.

## Settings

- On Switch the settings file (`settings.txt`) is written **synchronously**
  (temp file, remove, rename). The thread that wrote it before never produced a
  file. The 3D (voxel) options now persist. Failures log the `errno`.

## Follower Pokémon

- Without the HeartGold/SoulSilver sprites the follower option showed nothing.
  The engine reads them loose from `switch/emerald-nx/followers/` when the pak
  has none. `build-from-rom` now downloads them (about 15 MB, SHA-256 checked),
  converts them and copies the sprites plus the messages of the ROM's language
  there, and into the zip. `-NoFollowers` skips this. They are not part of the
  ROM or of this repository.

## Build from your own ROM (nothing from the game is distributed)

- `setup-prereqs.ps1` / `.cmd`: checks (and, after asking, installs) Git,
  Python 3.13 + Pillow, MSYS2 with gcc/make/zip, devkitPro and ounce-devkit.
  `-DryRun` only reports. Install paths were not run on a clean PC.
- `build-from-rom.ps1` / `.cmd`: takes your `.gba`, detects the language from
  the header (BPEE, BPES, BPEF, BPEI, BPED, BPEJ), builds the loader, the game
  and the pak, and writes them to `switch_port\dist-<code>` plus
  `emerald-nx2-<code>.zip` (one folder per language). Options: `-Out`, `-Jobs`,
  `-Clean`, `-NoFollowers`, `-CheckOnly`.
- `BUILD-FROM-ROM.md`: the short guide for users.
- The `.cmd` launchers run PowerShell with `-ExecutionPolicy Bypass`, because
  `.ps1` files open in an editor on some PCs and the default policy blocks them.

## Branding

- Name "Emerald NX2", authors "Zallax / eonlynx / vFxMz", version
  "v0.5.0-SW2" (the NACP version field holds 16 bytes).
- New icon: the logo's Pokéball with "NX2" under it. Earlier icons are in
  `loader/icon.*.jpg` and in `C:\dev\backup-loader-prima-icone`.

## Still open

- The diagnostics (SVC/NV wrappers, boot dumps, Mesa debug variables) are still
  in the shipping build and should be removed; `SWITCH2_CPU` is not yet
  re-enabled in `switch.mk`.
- The English (BPEE) build has not been run on a console.
- A Docker-based builder was discussed, not started.
- The loader's `emerald-nx.zip` in `dist` still contains the old loader and icon
  until the next full build.
