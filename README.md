# Lufia II Recompiled

A PC port of Lufia II: Rise of the Sinistrals (SNES) for Windows and Linux,
including the Steam Deck. The original game code is recompiled to C with
[snesrecomp](https://github.com/mstan/snesrecomp).

**This repository does not include the ROM. You need your own copy of the game.**

<p align="center">
  <img src="docs/assets/screenshots/intro2.png" alt="The Lufia II title screen rendered at 16:9" width="100%">
  <br><sub><b>Title screen</b></sub>
</p>

<p align="center">
  <img src="docs/assets/screenshots/intro1.png" alt="The Mode 7 intro flyover rendered at 16:9" width="100%">
  <br><sub><b>Mode 7 intro flyover</b></sub>
</p>

<table>
  <tr>
    <td width="33%"><img src="docs/assets/screenshots/overworld1.png" alt="The Mode 7 overworld in Lufia II Recompiled" width="100%"><br><sub><b>Overworld</b></sub></td>
    <td width="34%"><img src="docs/assets/screenshots/city1.png" alt="A town in Lufia II Recompiled" width="100%"><br><sub><b>Town</b></sub></td>
    <td width="33%"><img src="docs/assets/screenshots/interior1.png" alt="A building interior in Lufia II Recompiled" width="100%"><br><sub><b>Interior</b></sub></td>
  </tr>
  <tr>
    <td><img src="docs/assets/screenshots/shop1.png" alt="A shop in Lufia II Recompiled" width="100%"><br><sub><b>Shop</b></sub></td>
    <td><img src="docs/assets/screenshots/dungeon1.png" alt="A dungeon in Lufia II Recompiled" width="100%"><br><sub><b>Dungeon</b></sub></td>
    <td><img src="docs/assets/screenshots/saveselectscreen.png" alt="The Lufia II save selection screen" width="100%"><br><sub><b>Save selection</b></sub></td>
  </tr>
</table>

## Installation

1. Download the [latest release](https://github.com/Cellenseres/Lufia2SNESRecomp/releases)
   and extract it.
2. Run `Lufia2Recomp` and select your ROM.

The unmodified US, German, Spanish, Dutch and Japanese ROMs are supported. The
game data is extracted to `gamedata` on the first start, after that the ROM is
no longer needed.

Saves are in `saves`. To update, extract the new version to a new folder and
copy `saves` and `gamedata` over.

## Features

- Widescreen (16:9)
- Frame interpolation for high refresh rates
- HD Mode 7
- Save states and rewind
- SDL, OpenGL and Vulkan renderers, GLSL shader presets with OpenGL
- MSU-1 audio, see [msu/README.md](msu/README.md)
- Switchable text language and custom translations, see
  [TRANSLATIONS.md](scripts/TRANSLATIONS.md)
- Optional Frue Lufia Experience, see below

## RetroAchievements

Sign in under **Settings > RetroAchievements** in the launcher. For an older
`gamedata` folder, select the original ROM once more to identify it.
The [existing set](https://retroachievements.org/game/1005/hashes) supports
the US and German originals. Spanish and Dutch text can use the same set
when applied to imported US game data. For Frue Lufia 8.1 and 8.2, the launcher
identifies each patched US image separately. The Japanese version needs its
own supported hash.

Achievements use Casual mode. After choosing a save file, press F11, then Tab
(gamepad Select + R, then Y) to browse them. Press Enter or A on an earned
achievement to preview its notification. Turn off **Play achievement sound**
in Settings to keep game audio unchanged.

“Remember me” stores a login token in Windows Credential Manager or a
user-only file on Linux.
Sign out in Settings to remove it. Report port issues [here](https://github.com/Cellenseres/Lufia2SNESRecomp/issues).

## Frue Lufia Experience

[Frue Lufia](https://www.romhacking.net/) by Artemis changes the balance, fixes
bugs and has a new English translation. Install 8.1 and 8.2 side by side
and switch versions in Settings. Other languages keep their original text.

Click **Install** next to **Frue Lufia**. Choose the [RetroAchievements 8.1
patch](https://retroachievements.org/game/1005/hashes) (ZIP or BPS) or the
8.2 download (ZIP or IPS). Use **US ROM** once after installation for 8.1
and for achievement detection. See [Settings](docs/SETTINGS.md) for details.

## Controls

Keys and buttons can be changed in the launcher. Default hotkeys:

| Key | Action |
|---|---|
| F11 | Save states (gamepad: Select + R) |
| F12 | Rewind (gamepad: Select + right stick) |
| Tab | Turbo |
| P | Pause |
| F | Show FPS |
| Alt+Enter | Fullscreen |
| Ctrl+R | Reset |

## Bug fixes

The following bugs of the original game are fixed:

- Changing the music setting could corrupt party data ("Level 0" bug)
- Broken graphics in the Submarine Shrine and on the last floor of the Ancient
  Cave (US)
- Crash when using the Statue in the menu (US)
- Spells cost 65,536 gold too much after spending that much on items
- Dragon eggs found in the Ancient Cave were lost
- Dying on stairs in the Ancient Cave continued on the next floor
- HP and MP could go above 999
- Battles did not end when poison killed the last enemy
- Missing message for some item drops
- Play time wrapped around after 99 hours
- Leftover letters in equipment names
- Wrong wall and walking flags on six maps

For known issues see [ISSUES.md](ISSUES.md).

## Building

The ROM is not needed for building.

```bash
git clone --recursive https://github.com/Cellenseres/Lufia2SNESRecomp.git
```

### Windows

Requires Visual Studio 2022 with C++, CMake 3.24 or later and Python 3.

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
```

The output is in `build\windows\Release`. The CMake from MSYS or devkitPro does
not work, it has no Visual Studio generator.

### Linux

Packages for Debian and Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build pkg-config python3 \
  libgl1-mesa-dev libegl1-mesa-dev libx11-dev libxext-dev libxrandr-dev \
  libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev libxkbcommon-dev \
  libwayland-dev wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev \
  libasound2-dev libpulse-dev libudev-dev libdbus-1-dev libcurl4-openssl-dev
```

```bash
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux --parallel
```

For build options (Vulkan etc.) see [docs/SETTINGS.md](docs/SETTINGS.md).

## License

[PolyForm Noncommercial 1.0.0](LICENSE.md), see also [NOTICE.md](NOTICE.md).
