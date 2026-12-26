# Lufia II Recompiled

Play **Lufia II: Rise of the Sinistrals** natively on Windows, Linux and the
Steam Deck. No emulator, just the game, with widescreen and a few comforts it
never had. Built with [snesrecomp](https://github.com/mstan/snesrecomp).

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

## How to play

1. Download the latest version from the
   [releases page](https://github.com/Cellenseres/Lufia2SNESRecomp/releases)
   and unpack it.
2. Start `Lufia2Recomp`.
3. Pick your Lufia II ROM and press **Play**.

The ROM is not included. You need your own unmodified copy of the US, German,
Spanish, Dutch or Japanese release. You only have to pick it once.

## What you get

- 16:9 widescreen in towns, dungeons, battles and menus
- Smooth motion on fast displays
- HD Mode 7 and a sharp pixel filter
- Rewind, save states and turbo
- English, German, Spanish, Dutch or Japanese text, depending on your ROMs
- [Your own translations](scripts/TRANSLATIONS.md)
- [MSU-1 music packs](msu/README.md)

## Controls

Buttons and hotkeys can be changed in the launcher.

| | Keyboard | Gamepad |
|---|---|---|
| Rewind | F12 | Select + right stick click |
| Save states | F11 | Select + R |
| Turbo | Tab | |
| Pause | P | |
| Fullscreen | Alt + Enter | |
| Reset | Ctrl + R | |

Your saves are in the `saves` folder next to the game. When you update, copy
that folder and `gamedata` over.

## Fixed bugs

These bugs were in the original game:

- The Sound option in the menu could wreck your party (the "Level 0" bug).
- The US version showed broken graphics in the Submarine Shrine and on the last
  floor of the Ancient Cave.
- Using the Statue from the menu crashed the US version.
- Spells could cost 65,536 gold too much after a big shopping trip.
- Dragon eggs found in the Ancient Cave were lost for good.
- Dying on the stairs in the Ancient Cave sent you one floor deeper.
- HP and MP could grow past 999 and break when you loaded your save.
- A battle went on when poison killed the last enemy.
- Some item drops were never announced.
- The play time went back to zero after 99 hours.
- Names of equipment left letters behind, like "Gladiussword".

Found another one? Please
[open an issue](https://github.com/Cellenseres/Lufia2SNESRecomp/issues). The
known ones are in [ISSUES.md](ISSUES.md).

## Build it yourself

You don't need a ROM to build, only to play. Clone with submodules:

```bash
git clone --recursive https://github.com/Cellenseres/Lufia2SNESRecomp.git
```

**Windows:** install Visual Studio 2022 with C++, CMake 3.24 and Python 3, then:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
```

The game ends up in `build\windows\Release`. If CMake can't find Visual Studio,
you are probably using the CMake from MSYS or devkitPro. Put the normal Windows
one first in your `PATH`.

**Linux:** on Debian or Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build pkg-config python3 \
  libgl1-mesa-dev libegl1-mesa-dev libx11-dev libxext-dev libxrandr-dev \
  libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev libxkbcommon-dev \
  libwayland-dev wayland-protocols libdecor-0-dev libdrm-dev libgbm-dev \
  libasound2-dev libpulse-dev libudev-dev libdbus-1-dev
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux --parallel
```

More options, including the Vulkan renderer, are in
[docs/SETTINGS.md](docs/SETTINGS.md).

## License

[PolyForm Noncommercial](LICENSE.md). Lufia II belongs to its rights holders,
see [NOTICE.md](NOTICE.md).
