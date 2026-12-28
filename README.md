<div align="center">

<img src="tools/paket/symbol.svg" width="140" alt="Saw blade with a red M">

# MadWorld Recomp

**MadWorld (Wii, 2009) running natively on PC.**<br>
Not an emulator: the code of the Wii game is translated into a real PC program.

![Linux](https://img.shields.io/badge/Linux-AppImage-111111)
![Windows](https://img.shields.io/badge/Windows-10_|_11_untested-111111)
![License](https://img.shields.io/badge/License-GPL--3.0-b00808)

### [Windows (ZIP)](https://github.com/Taktloss/MadWorldRecomp/releases/latest/download/MadWorld-Windows.zip) · [Linux (AppImage)](https://github.com/Taktloss/MadWorldRecomp/releases/latest/download/MadWorld-x86_64.AppImage)

[All releases](https://github.com/Taktloss/MadWorldRecomp/releases) · [Get started](#get-started) · [Status](#status) · [Controls](#controls) · [Mods](#mods-and-hd-textures) · [Build it yourself](#build-it-yourself)

![Fight against Little Eddie](docs/bilder/little_eddie.jpg)

</div>

> [!IMPORTANT]
> **Nothing from the game is included**, neither game data nor translated game code. You need your own disc of
> *MadWorld* for the Wii, **European version** (`RZZP8P`, revision 0). Other versions are not supported.

## Features

| Feature | What you get |
|---|---|
| **Play it your way** | Gamepad (two layouts) or mouse and keyboard, every key can be changed |
| **Matching button hints** | The game shows your own keys instead of the Wii Remote, in the tutorial texts too |
| **Smooth** | In-between frames up to your screen's refresh rate, at the original game speed |
| **Sharp picture** | Higher resolution, anti-aliasing (SMAA), FSR 1, real widescreen including 21:9 |
| **HD textures** | Enlarged 2x or 4x while the game loads them |
| **Mods** | Folders or ZIP files, switched on and off and sorted in the menu |
| **Cheats** | Full health, endless tries and chainsaw fuel, weak enemies, points, straight to the boss (on the Game aids page, newer than release 0.1.2) |
| **Languages** | Menu in English, German, French, Italian and Spanish; the game itself has no German |

| | |
|---|---|
| ![Area map](docs/bilder/karte.jpg) Area selection | ![Samurai hall](docs/bilder/samurai_halle.jpg) Samurai hall |
| ![Shogun on the roof](docs/bilder/shogun.jpg) The Shogun on the roof | ![Elise in the church](docs/bilder/elise.jpg) Elise in the church |
| ![Start menu](docs/bilder/startmenue.jpg) Start menu | ![Settings](docs/bilder/setup_menue.jpg) Settings (F10) |

*All pictures come from our own test runs of the PC version on Linux.*

## Get started

1. **Get your disc file ready.** RVZ, WIA, NKit and extracted folders work directly. ISO, WBFS, CISO, GCZ and NFS files are encrypted, and the download contains no Wii keys. For those:
   - convert the file to RVZ with the [Dolphin emulator](https://dolphin-emu.org) (right click the game, Convert File), **or**
   - put the key file of your own Wii (`keys.bin` or `common-key.bin`) next to the disc file or next to the program.
2. **Download** the [latest release](https://github.com/Taktloss/MadWorldRecomp/releases/latest). Windows: extract the whole ZIP and start `MadWorld.exe`. Linux: make the AppImage executable and start it.
3. **Choose where the game goes.** The usual folder is preselected, an SD card or another drive works too. If you move the folder later, the program asks for the new place.
4. **Choose the disc file or folder**, or drop it onto the window. The game is then built on your computer, without internet. This takes about one to ten minutes and 6 GB of space. After that it starts right away.

More in the [player guide](tools/paket/anleitung/README.txt), also in German, French, Italian and Spanish.

## Status

**Work in progress.** What has been checked and what has not:

| Area | Status |
|---|---|
| Start, videos, menus, saving and loading | works |
| All 15 levels of the five areas, ending and credits | reached the end in tests, **with test aids** (jumps, refilled health, weakened bosses) |
| First level up to the boss | played in one go by a test program; a fair playthrough by a person is still open |
| Speed | 30 game steps per second like the original, in-between frames on top |
| Linux package | sets itself up and plays into a level, tested on one computer |
| Windows package | sets itself up under Wine; **not tested on a real Windows PC** |
| Real Wii Remote, Steam Deck | not tested |
| macOS | not available |

Details (in German) are in [STATUS.md](STATUS.md).

## Controls

| Action | Gamepad “As shown” | Gamepad “Modern” | Keyboard and mouse |
| --- | --- | --- | --- |
| Move | left stick | left stick | WASD |
| Swings | right stick | right stick | swipe the mouse or arrow keys |
| Punch, OK | A | X (A in menus) | left mouse button, Enter |
| Chainsaw, back | RT, B | RT (B in menus too) | right mouse button |
| Grab | Y | Y | E |
| Jump | X | A | Space |
| Backflip | LB | B | Ctrl |
| Lock on (hold), camera | LT | LT | Shift |
| Forward thrust | RB | RB | V |
| Shake both hands (hold) | press left stick | press left stick | C |
| Pick up, taunt, switch weapon | D-pad | D-pad | F, T, Q and R |
| Pause, map | Start | Start | Esc |

**F10** (or F1), pressing both sticks, or Back + Start opens the settings, the game pauses meanwhile. A click into the game catches the mouse, F10 releases it.

## Mods and HD textures

A mod is a folder or a ZIP file in the `mods` folder next to `Config.toml`:

```text
mods/My mod/
  mod.json      optional: {"name": "...", "version": "...", "author": "...", "description": "..."}
  textures/     replacement textures, named as in Dolphin (tex1_...), DDS or PNG
  files/        replacement files, at the same place as on the disc
  riivolution/  a Riivolution pack
```

Textures change at once, files with the next start of the game. If two mods change the same thing, the upper one wins and the menu says so.

## Build it yourself

You only need this if you want to change something. Linux, with Clang, CMake, Ninja, the .NET 8 SDK and Python 3. You also need your own disc unpacked in `work/disc` and the Aurora
version from [THIRD_PARTY.md](THIRD_PARTY.md) in `ref/aurora-wiicompiled`. The preparation is described in [CLAUDE.md](CLAUDE.md) (German). Then:

```bash
tools/build_game.sh      # translates and builds the game, uses 4 cores
tools/run_game.sh        # starts the game
```

> [!WARNING]
> The finished game contains parts of your disc. Please do not share it.

## How it works

- **Translator** (C#): turns the PowerPC functions of `main.dol` and `enemyRSO.rso` into C++
- **Runtime** (C++20): replaces the parts of the Wii system such as threads, memory, disc, input and sound
- **Graphics**: Aurora with Dawn, Vulkan on Linux

Based on [Wiicompiled](https://github.com/patchzyy/Wiicompiled) with our own changes.

## Legal

License: GPL-3.0, see [LICENSE](LICENSE). Third-party parts are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
MadWorld belongs to SEGA and PlatinumGames. This project is unofficial and not affiliated with them or with Nintendo.
