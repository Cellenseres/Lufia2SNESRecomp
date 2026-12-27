# Settings and build options

## config.ini

Most settings are in the launcher. These are easier to change in `config.ini`:

| Key | Values | |
|---|---|---|
| `HDMode7` | `Off`, `1x` to `8x` | Resolution of the world map. The launcher only turns it on or off. |
| `HDMode7Filter` | `Off`, `On` | Smooths the world map. Off keeps it pixel exact. |
| `PresentRateHz` | `0` or a number | Refresh rate, if the detected one is wrong, for example over remote desktop. |
| `Shader` | path to a `.glslp` file | Shader preset, OpenGL only. |

`OutputMethod` picks the renderer: `SDL`, `SDL-Software`, `OpenGL` or `Vulkan`.
If one can't start, the game falls back to the next simpler one.

## Frue Lufia Experience

Adds the changes of [Frue Lufia 8.2](https://www.romhacking.net/) by Artemis:
balance, equipment effects, more variety in the Ancient Cave and several fixes.
English also gets the new translation, the other languages keep their text.

Click Install next to "Frue Lufia" on the main page of the launcher and choose
the downloaded ZIP or IPS file. After that it can be turned on and off in the
settings, for all languages. The patch is not part of this project.

- Existing saves keep working.
- The quick action on L is off, as in Frue Lufia.
- MSU-1 packs work with it as usual, see [msu/README.md](../msu/README.md). The
  separate MSU-1 patch is not needed.

"The Wrath of Foomy" is the bonus of the same download. It replaces the last boss
with a much harder one and has its own switch below Frue Lufia. If the launcher
shows "8.2 without Foomy", click Install and choose the ZIP again.

## Build options

Pass these to CMake as `-D<option>=ON` or `OFF`:

| Option | |
|---|---|
| `LUFIA2_ENABLE_VULKAN` | Adds the Vulkan renderer. Needs the Vulkan SDK with `glslc`. The releases have it. |
| `LUFIA2_ENABLE_EXACT_TIMING` | On by default. Off costs less CPU time, but leaves out the Japanese version and some bug fixes. |
| `LUFIA2_ENABLE_RUNTIME_LOG` | Logs maps, music and widescreen. |
| `LUFIA2_ENABLE_PATCH_REPORTING` | Counts how often the patches run. |

A Linux build can be copied to a Steam Deck as it is, as long as the build
machine's glibc is not newer than the one on the Deck.

## Menu panel

You can replace the menu frame with your own picture. Put
`lufia2_menu_panel.tga` into `assets/img` and the margins as
`left top right bottom tile` into `lufia2_menu_panel.9slice` next to it.
`scripts/ui_asset_tool.py` creates both from a screenshot and needs Pillow:

```bash
python3 scripts/ui_asset_tool.py panel.png lufia2_menu_panel.tga --slice 16 16 16 16 --tile 16x16 --compact
```
