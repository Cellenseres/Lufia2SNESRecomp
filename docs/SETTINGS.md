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

Install either or both versions from the launcher. Each works with all
five languages. Only English uses the new translation by Artemis.

- **8.1** accepts the [RetroAchievements compatibility ZIP](https://retroachievements.org/game/1005/hashes)
  or its BPS file.
- **8.2** accepts the original ZIP or IPS. The ZIP also installs the optional
  harder final boss, **The Wrath of Foomy**.

After installing patches, click **US ROM** and choose the unchanged US release
once. This builds the 8.1 data and identifies each patched image for
RetroAchievements. You can skip this step for 8.2 without achievements.
The launcher keeps no copy of the ROM. Repeat this step to repair missing data.

Enable **Frue Lufia Experience** in Settings. When both versions are installed,
**Frue version** switches between them. The Foomy switch applies only to 8.2.

- Existing saves keep working.
- The quick action on L is off, as in Frue Lufia.
- MSU-1 packs work with it as usual, see [msu/README.md](../msu/README.md). The
  separate MSU-1 patch is not needed.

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
