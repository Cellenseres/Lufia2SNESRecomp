#ifdef LUFIA2_ENABLE_QUIESCENCE_INDEX
#include "patches/quiescence_index.h"
#endif
#ifdef LUFIA2_ENABLE_BRIDGE_AUDIT
#include "src/diagnostics/lufia2_bridge_audit.h"
#endif
#if defined(LUFIA2_ENABLE_NATIVE_WAIT) || defined(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD) || \
    defined(LUFIA2_ENABLE_ACTOR_EARLY_RETURN)
#include "patches/native_patches.h"
#endif
#if defined(LUFIA2_ENABLE_DMA_HOST_FASTFORWARD) || \
    defined(LUFIA2_ENABLE_DMA_DIRECT_SOURCE_READ)
#include "patches/dma_host_fastforward.h"
#endif
#include "diagnostics/lufia2_gameplay_capture.h"
/* Lufia II desktop host. */
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

#include "desktop/sdl_compat.h"
#include "snesrecomp_platform/frame_overscan.h"
#include "snesrecomp_platform/snes_bg_continuity.h"
#include "snesrecomp_platform/snes_obj_continuity.h"
#include "snesrecomp_platform/glsl_shader_adapter.h"
#include "snesrecomp_platform/present_timeline.h"
#include "snesrecomp_platform/presenter.h"
#include "snesrecomp_platform/snes_bg_upload.h"
#include "snesrecomp_platform/task.h"
#include "snesrecomp_platform/msu_pack.h"
#include "snes/msu1.h"
#include "host_report.h"
#include "host_paths.h"
#include "launcher_cache.h"
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "snes/snes.h"
#include "snes/ppu.h"
#include "snes/ws_shadow.h"
#include "widescreen.h"
#include "desktop/display_aspect.h"
#include "lufia2_game_data.h"
#include "achievements/client.h"
#include "achievements/menu.h"
#include "achievements/unlock.h"
#include "lufia2_map_names.h"
#include "lufia2_overlay_ui.h"
#include "lufia2_battle_ui.h"
#include "lufia2_menu_ui.h"
#include "lufia2_savestate_menu.h"
#include "lufia2_ui_assets.h"

#include "recomp_launcher.h"
#include "launcher_profile.h"
#include "common/keybinds.h"
#include "common/sha1.h"
#include "common/launcher_binds.h"
#include "snes_osd.h"
#include "snes_rewind.h"

#include "config.h"
#include "lufia2_log.h"
#include "lufia2_wide_range.h"
#include "lufia2_sprite_visibility.h"
#include "lufia2_battle.h"
#include "lufia2_build_identity.h"
#include "lufia2_battle_widescreen.h"
#include "lufia2_battle_effects.h"
#include "lufia2_map_load.h"
#include "lufia2_equip_names.h"
#include "lufia2_spell_price.h"
#include "patches/lufia2_sound_menu.h"
#include "patches/lufia2_shrine_graphics.h"
#include "lufia2_play_time.h"
#include "lufia2_program.h"
#include "decomp_bridge/port_routines.h"
#include "lufia2_party_limits.h"
#include "lufia2_drop_text.h"
#include "lufia2_cave_eggs.h"
#include "lufia2_cave_stairs.h"
#include "lufia2_msu_driver.h"
#if defined(LUFIA2_ENABLE_NATIVE_SPC)
#include "lufia2_spc_native.h"
#endif
#include "lufia2_map_widescreen.h"
#include "lufia2_ui_margins.h"
#include "lufia2_intro_mode7_world.h"
#include "lufia2_mode7_substep.h"
#include "lufia2_intro_widescreen.h"
#include "lufia2_margin_assets.h"
#include "lufia2_runtime.h"
#include "lufia2_splash_credit.h"
#include "lufia2_video_handoff.h"
#include "lufia2_video_policy.h"
#include "desktop_glue.h"
#if defined(__ANDROID__)
#include "android_host.h"
#endif

enum {
    SNES_WIDTH = 256,
    /* Columns per side that fill 16:9 and 21:9 displays. */
    SNES_WIDE_EXTRA = 43,
    SNES_WIDE_EXTRA_MAX = 102,
    SNES_WIDE_WIDTH_MAX = SNES_WIDTH + 2 * SNES_WIDE_EXTRA_MAX,
    SNES_HEIGHT = 224,
    PPU_BUFFER_HEIGHT = 240,
    DEFAULT_WINDOW_SCALE = 3,

    PAD_B      = 0x001,
    PAD_Y      = 0x002,
    PAD_SELECT = 0x004,
    PAD_START  = 0x008,
    PAD_UP     = 0x010,
    PAD_DOWN   = 0x020,
    PAD_LEFT   = 0x040,
    PAD_RIGHT  = 0x080,
    PAD_A      = 0x100,
    PAD_X      = 0x200,
    PAD_L      = 0x400,
    PAD_R      = 0x800,

    LUFIA2_ROM_SIZE = 2621440,
    LUFIA2_EUROPEAN_ROM_SIZE = 3145728,
    LUFIA2_COPIER_HEADER = 512,

    /* BG1 and BG2 carry the map; BG3 is its parallax backdrop. */
    LUFIA2_MAP_LAYER_MASK = 0x07,
    LUFIA2_MAP_BACKDROP_LAYER_MASK = 0x04,
    LUFIA2_MAP_WINDOW_LAYER_MASK = 0x33,
    LUFIA2_WORLD_WINDOW_LAYER_MASK = 0x31,
    LUFIA2_OUTDOOR_WINDOW_MASK = 0x03,
    LUFIA2_MODE7_LAYER_MASK = 0x01,
    LUFIA2_MENU_REPEAT_LAYER_MASK = 0x02,
    LUFIA2_MENU_CLAMP_LAYER_MASK = 0x0d,
};

typedef enum {
    MENU_NONE, MENU_SAVE_STATES, MENU_ACHIEVEMENTS, MENU_REWIND
} MenuRequest;

typedef enum PlayerInputSource {
    PLAYER_INPUT_NONE = 0,
    PLAYER_INPUT_KEYBOARD,
    PLAYER_INPUT_GAMEPAD,
} PlayerInputSource;

/* SHA-1 without copier header: USA, Germany, Spain, Netherlands, Japan. */
static const char *const kLufia2Sha1[] = {
    "a89931c1f29b161b8be717dfab4a4adb54b42b84",
    "858197f17ac8081bd7d43f4089a75785a2016c6c",
    "eaf67e123573ca50d7fb8828c59e4f7a1df23fa2",
    "2cbb1a60656c6571ecb0b0cd8ae8e46609f37514",
#if defined(LUFIA2_HAVE_JAPANESE_PROGRAM)
    "fb532e487094037aba6cffa0f3d922383e73cb5f",
#endif
};
enum { LUFIA2_ROM_COUNT = sizeof(kLufia2Sha1) / sizeof(kLufia2Sha1[0]) };

enum {
    LUFIA2_LAUNCHER_RENDERER_SDL = 0,
    LUFIA2_LAUNCHER_RENDERER_SDL_SOFTWARE,
#if !defined(__ANDROID__)
    LUFIA2_LAUNCHER_RENDERER_OPENGL,
#endif
#if SNESRECOMP_PLATFORM_HAS_VULKAN
    LUFIA2_LAUNCHER_RENDERER_VULKAN,
#endif
    LUFIA2_LAUNCHER_RENDERER_COUNT,
};

static const char *const kLufia2LauncherRendererLabels[] = {
    "SDL Accelerated",
    "SDL Software",
#if !defined(__ANDROID__)
    "OpenGL 3.3",
#endif
#if SNESRECOMP_PLATFORM_HAS_VULKAN
    "Vulkan",
#endif
};

/* The launcher config enum comes from the pinned snesrecomp source and has
 * no Vulkan entry, so the value is read here rather than by patching a
 * hash-pinned file. */
static bool s_output_vulkan;

extern Ppu *g_ppu;
extern bool g_fail;
extern uint8_t g_ram[0x20000];

static SnesRecompPresenter *s_presenter;
static SDL_AudioStream *s_audio_stream;
static SDL_Gamepad *s_gamepad;

static uint8_t s_pixels[SNES_WIDE_WIDTH_MAX * 4 * PPU_BUFFER_HEIGHT];
static uint8_t s_present_pixels[SNES_WIDE_WIDTH_MAX * 4 * SNES_HEIGHT];
static uint8_t s_map_handoff_pixels[SNES_WIDE_WIDTH_MAX * 4 * SNES_HEIGHT];
static uint16_t s_handoff_line_scroll_x[SNES_HEIGHT];
static uint16_t s_handoff_line_scroll_y[SNES_HEIGHT];
static uint8_t s_handoff_line_mosaic[SNES_HEIGHT];
static uint8_t *s_audio_scratch;
static size_t s_audio_scratch_size;

static bool s_paused;
static bool s_turbo;
static bool s_fullscreen;
static bool s_display_perf;
static int s_current_window_scale = DEFAULT_WINDOW_SCALE;
static SDL_AtomicInt s_volume_percent;
static PlayerInputSource s_player1_source = PLAYER_INPUT_KEYBOARD;
static int s_frame_width = SNES_WIDTH;
static int s_display_extra = SNES_WIDE_EXTRA;
static bool s_vsync_enabled = true;
static bool s_window_resize_pending;
static MenuRequest s_menu_requested;
static uint64_t s_state_generation;
static uint32_t s_input_release_mask;
static Lufia2VideoLayout s_last_video_layout = LUFIA2_VIDEO_LAYOUT_COUNT;
static Lufia2VideoLayout s_held_video_layout = LUFIA2_VIDEO_CENTERED;
static Lufia2VideoLayout s_current_video_layout = LUFIA2_VIDEO_CENTERED;
static Lufia2VideoHandoff s_video_handoff;
static uint64_t s_last_intro_raster_reject_signature = UINT64_MAX;

typedef enum Lufia2VisualPreset {
    LUFIA2_VISUAL_ORIGINAL = 0,
    LUFIA2_VISUAL_CLEAN_HD,
} Lufia2VisualPreset;

static Lufia2VisualPreset s_visual_preset = LUFIA2_VISUAL_CLEAN_HD;
static unsigned s_hd_mode7_scale = 2;
/* The launcher's checkbox must not forget the configured scale. */
static unsigned s_hd_mode7_preferred_scale = 2;
/* Present on the display's clock, not the guest's. */
static bool s_high_refresh;
/* Overrides the reported refresh; a remote session misreports it. */
static unsigned s_present_rate_millihertz;
static SnesRecompPresentTimeline s_present_timeline;
static double s_guest_period_fraction;
/* The last picture can be shown again without recomposing. */
static bool s_frame_repeatable;
static bool s_hd_mode7_perspective;
static bool s_hd_mode7_filter;
static bool s_hide_bottom_scanline = true;
static bool s_motion_interpolation;
static SnesRecompMode7Line s_hd_mode7_lines[SNES_HEIGHT];
static SnesRecompMode7Line s_intro_mode7_world_lines[SNES_HEIGHT];
static SnesRecompMode7MapSource s_intro_mode7_world_source;
static SnesRecompObjSliver
    s_hd_mode7_obj_slivers[SNESRECOMP_OBJ_MAX_SLIVERS];
static uint8_t s_hd_mode7_obj_line_priority[SNES_HEIGHT];
static SnesPpuUnsupported s_hd_mode7_last_reject = SNES_PPU_SUPPORTED;
static bool s_hd_mode7_present_error_reported;
static Lufia2IntroMode7WorldStatus s_last_intro_world_status =
    LUFIA2_INTRO_WORLD_INVALID_ARGUMENT;
static bool s_intro_mode7_world_active_reported;
static bool s_mode7_substep_live; /* refined on the last frame */

static const char kCleanHdPresetPath[] =
    "assets/shaders/clean-hd/clean-hd.glslp";

static uint64_t s_perf_last_ms;
static uint32_t s_perf_frames;

static void ResetPresentationTimeline(void) {
    snesrecomp_present_timeline_reset(&s_present_timeline, snesrecomp_now_us());
    s_guest_period_fraction = 0.0;
}

static void CreditGuestFramePeriods(double periods) {
    if (periods <= 1.0)
        return;
    /* The platform step already consumed one nominal guest period. */
    const double extra_us = (periods - 1.0) * (1000000.0 / 60.0) +
        s_guest_period_fraction;
    const uint64_t whole_us = (uint64_t)extra_us;
    s_present_timeline.next_guest_us += whole_us;
    s_guest_period_fraction = extra_us - (double)whole_us;
}

static void PrintUsage(const char *exe) {
    fprintf(stderr,
        "Lufia II Recompiled\n\n"
        "Usage:\n"
        "  %s                         Open launcher\n"
        "  %s <rom.sfc>               Boot ROM directly (developer path)\n"
        "  %s --launcher              Force launcher even with SkipLauncher=1\n\n"
        "Runtime hotkeys are editable in Launcher -> Settings -> Hotkeys.\n",
        exe, exe, exe);
}

static bool FileExists(const char *path) {
    if (!path || !*path)
        return false;
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fclose(f);
    return true;
}

static char *TrimAscii(char *text) {
    while (*text && isspace((unsigned char)*text))
        text++;
    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return text;
}

static bool AsciiEqualsNoCase(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return false;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static bool ReadIniText(const char *path, const char *wanted_section,
                        const char *wanted_key, char *out,
                        size_t out_capacity) {
    FILE *f;
    char section[64] = "";
    char line[512];

    if (!out || !out_capacity)
        return false;
    out[0] = '\0';
    f = fopen(path, "rb");
    if (!f)
        return false;

    while (fgets(line, sizeof(line), f)) {
        char *comment = strpbrk(line, "#;");
        char *text;
        size_t length;
        char *equals;
        if (comment)
            *comment = '\0';
        text = TrimAscii(line);
        length = strlen(text);
        if (length >= 2 && text[0] == '[' && text[length - 1] == ']') {
            text[length - 1] = '\0';
            snprintf(section, sizeof(section), "%s", TrimAscii(text + 1));
            continue;
        }
        if (!AsciiEqualsNoCase(section, wanted_section))
            continue;
        equals = strchr(text, '=');
        if (!equals)
            continue;
        *equals = '\0';
        if (!AsciiEqualsNoCase(TrimAscii(text), wanted_key))
            continue;
        snprintf(out, out_capacity, "%s", TrimAscii(equals + 1));
        fclose(f);
        return true;
    }
    fclose(f);
    return false;
}

/* `Off`, or a scale written as `2`, `2x` or `x2`. */
static unsigned Lufia2HdMode7ScaleFromText(const char *text,
                                           unsigned fallback) {
    unsigned scale = 0;

    if (!text || !text[0])
        return fallback;
    if (AsciiEqualsNoCase(text, "Off") || AsciiEqualsNoCase(text, "0"))
        return 0;
    if (*text == 'x' || *text == 'X')
        text++;
    while (*text >= '0' && *text <= '9')
        scale = scale * 10u + (unsigned)(*text++ - '0');
    if (*text == 'x' || *text == 'X')
        text++;
    if (*text || !scale || scale > SNESRECOMP_MODE7_MAX_SCALE)
        return fallback;
    return scale;
}

static const char *Lufia2HdMode7ScaleName(unsigned scale) {
    static const char *const kNames[SNESRECOMP_MODE7_MAX_SCALE + 1u] = {
        "Off", "1x", "2x", "3x", "4x", "5x", "6x", "7x", "8x",
    };
    return scale <= SNESRECOMP_MODE7_MAX_SCALE ? kNames[scale] : "?";
}

static void LoadVisualConfig(const char *path) {
    char value[64];

    s_output_vulkan = false;
#if SNESRECOMP_PLATFORM_HAS_VULKAN
    if (ReadIniText(path, "Graphics", "OutputMethod", value,
                    sizeof(value)) &&
        AsciiEqualsNoCase(value, "Vulkan"))
        s_output_vulkan = true;
#endif

    s_visual_preset = LUFIA2_VISUAL_CLEAN_HD;
    if (ReadIniText(path, "Graphics", "VisualPreset",
                    value, sizeof(value)) &&
        AsciiEqualsNoCase(value, "Original"))
        s_visual_preset = LUFIA2_VISUAL_ORIGINAL;

    s_hd_mode7_scale = 2;
    if (ReadIniText(path, "Graphics", "HDMode7", value, sizeof(value)))
        s_hd_mode7_scale = Lufia2HdMode7ScaleFromText(value, 2u);
    if (s_hd_mode7_scale)
        s_hd_mode7_preferred_scale = s_hd_mode7_scale;

    /* Both refine the HD pass only; the ordinary path stays exact. Filtering
     * is off by default: it softens a palette image more than it smooths it,
     * and the world map is meant to stay pixel exact. */
    s_hd_mode7_filter = false;
    if (ReadIniText(path, "Graphics", "HDMode7Filter", value,
                    sizeof(value)) &&
        (AsciiEqualsNoCase(value, "On") ||
         AsciiEqualsNoCase(value, "1")))
        s_hd_mode7_filter = true;

    /* Consumer sets cropped the bottom scanline. */
    s_hide_bottom_scanline = true;
    if (ReadIniText(path, "Graphics", "HideBottomScanline", value,
                    sizeof(value)) &&
        (AsciiEqualsNoCase(value, "Off") ||
         AsciiEqualsNoCase(value, "0")))
        s_hide_bottom_scanline = false;

    /* Off until sprites move with the camera too. */
    s_motion_interpolation = false;
    if (ReadIniText(path, "Graphics", "MotionInterpolation", value,
                    sizeof(value)) &&
        (AsciiEqualsNoCase(value, "On") ||
         AsciiEqualsNoCase(value, "1")))
        s_motion_interpolation = true;

    s_high_refresh = false;
    if (ReadIniText(path, "Graphics", "PresentRate", value, sizeof(value)) &&
        (AsciiEqualsNoCase(value, "Display") ||
         AsciiEqualsNoCase(value, "On")))
        s_high_refresh = true;

    s_present_rate_millihertz = 0;
    if (ReadIniText(path, "Graphics", "PresentRateHz", value, sizeof(value))) {
        const double hz = atof(value);
        if (hz > 0.0 && hz < 1000.0)
            s_present_rate_millihertz = (unsigned)(hz * 1000.0 + 0.5);
    }

    s_hd_mode7_perspective = true;
    if (ReadIniText(path, "Graphics", "HDMode7Perspective",
                    value, sizeof(value)) &&
        (AsciiEqualsNoCase(value, "Off") ||
         AsciiEqualsNoCase(value, "0")))
        s_hd_mode7_perspective = false;
}

static bool ReadIniBool(
    const char *path,
    const char *wanted_section,
    const char *wanted_key,
    bool fallback) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return fallback;

    char section[64] = "";
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char *comment = strpbrk(line, "#;");
        if (comment)
            *comment = '\0';
        char *text = TrimAscii(line);
        const size_t length = strlen(text);
        if (length >= 2 && text[0] == '[' && text[length - 1] == ']') {
            text[length - 1] = '\0';
            snprintf(section, sizeof(section), "%s", TrimAscii(text + 1));
            continue;
        }
        if (!AsciiEqualsNoCase(section, wanted_section))
            continue;

        char *equals = strchr(text, '=');
        if (!equals)
            continue;
        *equals = '\0';
        if (!AsciiEqualsNoCase(TrimAscii(text), wanted_key))
            continue;

        char *value = TrimAscii(equals + 1);
        fclose(f);
        if (AsciiEqualsNoCase(value, "1") ||
            AsciiEqualsNoCase(value, "true") ||
            AsciiEqualsNoCase(value, "on")) {
            return true;
        }
        if (AsciiEqualsNoCase(value, "0") ||
            AsciiEqualsNoCase(value, "false") ||
            AsciiEqualsNoCase(value, "off")) {
            return false;
        }
        return fallback;
    }

    fclose(f);
    return fallback;
}

static bool EnsureDefaultConfig(const char *path) {
    if (FileExists(path))
        return true;

    FILE *f = fopen(path, "wb");
    if (!f)
        return false;

    static const char kDefaultConfig[] =
        "# Lufia II Recompiled desktop configuration\n"
        "# The launcher edits the supported settings in-place.\n"
        "\n"
        "[General]\n"
        "SkipLauncher = 0\n"
        "DisplayPerfInTitle = 0\n"
        "DisableFrameDelay = 0\n"
        "\n"
        "[Graphics]\n"
        "WindowScale = 3\n"
#if defined(__ANDROID__)
        "Fullscreen = 1\n"
#else
        "Fullscreen = 0\n"
#endif
        "IgnoreAspectRatio = 0\n"
        "DisplayAspect = 4:3\n"
        "# OutputMethod: SDL, SDL-Software, OpenGL, Vulkan.\n"
        "# Vulkan needs a build configured with LUFIA2_ENABLE_VULKAN=ON;\n"
        "# it falls back to OpenGL when it cannot start.\n"
#if defined(__ANDROID__)
        "OutputMethod = SDL\n"
#else
        "OutputMethod = OpenGL\n"
#endif
        "LinearFiltering = 0\n"
        "Shader =\n"
        "VisualPreset = CleanHD\n"
        "HDMode7 = 2x\n"
        "HDMode7Filter = Off\n"
        "HDMode7Perspective = On\n"
        "HideBottomScanline = On\n"
        "MotionInterpolation = Off\n"
        "PresentRate = Guest\n"
        "PresentRateHz = 0\n"
        "NewRenderer = 0\n"
        "NoSpriteLimits = 0\n"
        "Widescreen = 1\n"
        "\n"
        "[Sound]\n"
        "EnableAudio = 1\n"
        "AudioFreq = 32040\n"
        "AudioChannels = 2\n"
        "AudioSamples = 512\n"
        "\n"
        "[Lufia2Features]\n"
        "FixSoundMenu = 1\n"
        "AchievementKey = F10\n"
        "\n"
        "[GamepadMap]\n"
        "EnableGamepad1 = true\n"
        "EnableGamepad2 = false\n"
        "GamepadDeadzone = 10000\n"
        "\n"
        "[KeyMap]\n"
        "# Controller buttons are stored separately in keybinds.ini.\n"
        "# Slots belong to SaveStateMenu; leaving these empty unbinds them.\n"
        "Load =\n"
        "Save =\n"
        "Reset = Ctrl+r\n"
        "ToggleWidescreen =\n"
        "Fullscreen = Alt+Return\n"
        "Pause = Shift+p\n"
        "PauseDimmed = p\n"
        "Turbo = Tab\n"
        "DisplayPerf = f\n"
        "ToggleRenderer = r\n"
        "WindowBigger =\n"
        "WindowSmaller =\n"
        "VolumeUp =\n"
        "VolumeDown =\n"
        "SaveStateMenu = F11\n"
        "Rewind = F12\n";

    const size_t n = sizeof(kDefaultConfig) - 1;
    const bool ok = fwrite(kDefaultConfig, 1, n, f) == n;
    fclose(f);

    if (ok)
        fprintf(stderr, "[config] created %s\n", path);
    return ok;
}

static bool EnsureDefaultPlatformConfig(const char *path) {
    if (FileExists(path))
        return true;

    FILE *f = fopen(path, "wb");
    if (!f)
        return false;

    static const char kDefaultPlatformConfig[] =
        "[Video]\n"
        "VSync = 1\n";
    const size_t n = sizeof(kDefaultPlatformConfig) - 1;
    const bool ok = fwrite(kDefaultPlatformConfig, 1, n, f) == n;
    fclose(f);
    return ok;
}

static void PersistInt(const char *section, const char *key, int value) {
    char text[64];
    snprintf(text, sizeof(text), "%d", value);
    launcher_ini_kv_write("config.ini", section, key, text);
}

static void PersistText(const char *section, const char *key,
                        const char *value) {
    launcher_ini_kv_write(
        "config.ini", section, key, value ? value : "");
}

static bool LoadVerifiedRom(const char *path,
                            uint8_t **rom_out,
                            uint32_t *size_out,
                            bool quiet) {
    if (rom_out) *rom_out = NULL;
    if (size_out) *size_out = 0;

    FILE *f = fopen(path, "rb");
    if (!f) {
        if (!quiet)
            fprintf(stderr, "Could not open ROM: %s\n", path);
        return false;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }

    long file_size_long = ftell(f);
    if (file_size_long <= 0) {
        fclose(f);
        return false;
    }
    rewind(f);

    const size_t file_size = (size_t)file_size_long;
    uint8_t *file_data = (uint8_t *)malloc(file_size);
    if (!file_data) {
        fclose(f);
        return false;
    }

    if (fread(file_data, 1, file_size, f) != file_size) {
        free(file_data);
        fclose(f);
        return false;
    }
    fclose(f);

    /* Accept legacy 512-byte copier headers. */
    const size_t payload_offset =
        file_size % 1024 == LUFIA2_COPIER_HEADER ? LUFIA2_COPIER_HEADER : 0;
    const size_t payload_size = file_size - payload_offset;

    if (payload_size != LUFIA2_ROM_SIZE &&
        payload_size != LUFIA2_EUROPEAN_ROM_SIZE) {
        if (!quiet)
            fprintf(stderr, "Wrong Lufia II ROM size: %zu bytes\n", file_size);
        free(file_data);
        return false;
    }

    uint8_t digest[20];
    char sha1_hex[41];
    recompui_sha1_compute(file_data + payload_offset, payload_size, digest);
    recompui_sha1_hex(digest, sha1_hex);

    bool known = false;
    for (int i = 0; i < LUFIA2_ROM_COUNT; ++i)
        known = known || strcmp(sha1_hex, kLufia2Sha1[i]) == 0;
    if (!known) {
        if (!quiet)
            fprintf(stderr, "Unknown ROM, SHA-1: %s\n", sha1_hex);
        free(file_data);
        return false;
    }

    uint8_t *payload = file_data;
    if (payload_offset != 0) {
        payload = (uint8_t *)malloc(payload_size);
        if (!payload) {
            free(file_data);
            return false;
        }
        memcpy(payload, file_data + payload_offset, payload_size);
        free(file_data);
        fprintf(stderr,
            "[rom] stripped 512-byte copier header before boot/hash\n");
    }

    if (rom_out) *rom_out = payload;
    else free(payload);
    if (size_out) *size_out = (uint32_t)payload_size;
    return true;
}

bool Lufia2FruePrepareFromFile(const char *path) {
    uint8_t *rom = NULL;
    uint32_t size = 0;
    if (!LoadVerifiedRom(path, &rom, &size, true))
        return false;
    const bool ok = Lufia2FruePrepare(LUFIA2_GAME_DATA_DIRECTORY, rom, size);
    free(rom);
    return ok;
}

/* One of the exported files stands for the whole set in the launcher. The
 * Japanese release brings only one. */
static const char *const kGameDataMarkers[] = {
    LUFIA2_GAME_DATA_DIRECTORY "/tables.dat",
    LUFIA2_GAME_DATA_DIRECTORY "/" LUFIA2_JAPANESE_DATA,
};

static bool GameDataPath(char *path, size_t capacity) {
    for (int i = 0; i < 2; ++i)
        if (snesrecomp_abspath(kGameDataMarkers[i], path, capacity) &&
            SDL_GetPathInfo(path, NULL))
            return true;
    return false;
}

static bool IsGameData(const char *path) {
    char expected[1024];
    for (int i = 0; i < 2; ++i)
        if (snesrecomp_abspath(kGameDataMarkers[i], expected, sizeof(expected)) &&
            strcmp(path, expected) == 0)
            return true;
    return false;
}

static bool CachedRomIsValid(const char *path) {
    uint8_t *data = NULL;
    uint32_t size = 0;
    const bool valid = IsGameData(path)
        ? Lufia2GameDataLoad(LUFIA2_GAME_DATA_DIRECTORY, &data, &size)
        : LoadVerifiedRom(path, &data, &size, true);
    free(data);
    return valid;
}

static bool HashFile(const char *path, char hex[41]) {
    size_t size = 0;
    uint8_t digest[20];
    uint8_t *data = (uint8_t *)SDL_LoadFile(path, &size);
    if (!data)
        return false;
    recompui_sha1_compute(data, size, digest);
    recompui_sha1_hex(digest, hex);
    SDL_free(data);
    return true;
}

/* A ROM that brings a new language also selects it. Expects the list of
 * languages from before the import. */
static void SelectNewLanguage(const char *name) {
    const bool is_new = !Lufia2LanguageAvailable(name);
    if (is_new)
        Lufia2LanguageSelect(name);
    Lufia2LanguageRefresh(LUFIA2_GAME_DATA_DIRECTORY);
    PersistText("Lufia2Features", "Language", Lufia2LanguageSelected());
}

/* The ROM is needed once. Later starts read the exported files. */
static bool LoadGameImage(char *path, size_t capacity,
                          uint8_t **image, uint32_t *size) {
    char exported[1024];

    if (IsGameData(path)) {
        if (Lufia2GameDataLoad(LUFIA2_GAME_DATA_DIRECTORY, image, size))
            return true;
        fprintf(stderr, "[game-data] the exported files are incomplete; "
                        "select the ROM again\n");
        return false;
    }
    if (!LoadVerifiedRom(path, image, size, false)) {
        fprintf(stderr,
#if defined(LUFIA2_HAVE_JAPANESE_PROGRAM)
            "\nThe game needs an unchanged US, German, Spanish, Dutch or Japanese ROM.\n");
#else
            "\nThe game needs an unchanged US, German, Spanish or Dutch ROM.\n"
            "This build does not include the Japanese release.\n");
#endif
        return false;
    }
    Lufia2LanguageRefresh(LUFIA2_GAME_DATA_DIRECTORY);
    char hash[33];
    Lufia2AchievementsHashRom(hash, *image, *size);
    const char *language = NULL;
    const bool imported = Lufia2GameDataImport(
        LUFIA2_GAME_DATA_DIRECTORY, *image, *size, &language);
    if (language) {
        free(*image);
        *image = NULL;
        if (imported) {
            Lufia2AchievementsStoreHash(language, hash);
            SelectNewLanguage(language);
        }
        if (!imported || !GameDataPath(exported, sizeof(exported)) ||
            !Lufia2GameDataLoad(LUFIA2_GAME_DATA_DIRECTORY, image, size)) {
            fprintf(stderr, "[game-data] could not write the data files\n");
            return false;
        }
        snprintf(path, capacity, "%s", exported);
        return true;
    }
    if ((Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_81) ||
         Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_82) ||
         Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_FOOMY)) &&
        !Lufia2FruePrepare(LUFIA2_GAME_DATA_DIRECTORY, *image, *size))
        fprintf(stderr, "[frue-lufia] could not prepare all installed patches\n");
    if (!Lufia2ShrineGraphicsApply(image, size)) {
        fprintf(stderr, "[rom] Could not repair the US shrine graphics.\n");
        free(*image);
        return false;
    }
    if (Lufia2GameDataExport(LUFIA2_GAME_DATA_DIRECTORY, *image, *size) &&
        GameDataPath(exported, sizeof(exported))) {
        uint8_t *data = NULL;
        uint32_t data_size = 0;
        Lufia2AchievementsStoreHash("", hash);
        SelectNewLanguage("");
        if (Lufia2GameDataLoad(LUFIA2_GAME_DATA_DIRECTORY, &data, &data_size)) {
            free(*image);
            *image = data;
            *size = data_size;
            snprintf(path, capacity, "%s", exported);
            return true;
        }
    }
    fprintf(stderr, "[game-data] could not write the data files; "
                    "the ROM stays in use\n");
    return true;
}

static int LauncherRendererFromOutputMethod(int output_method) {
#if SNESRECOMP_PLATFORM_HAS_VULKAN
    if (s_output_vulkan)
        return LUFIA2_LAUNCHER_RENDERER_VULKAN;
#endif
    switch (output_method) {
    case kOutputMethod_SDLSoftware:
        return LUFIA2_LAUNCHER_RENDERER_SDL_SOFTWARE;
#if !defined(__ANDROID__)
    case kOutputMethod_OpenGL:
        return LUFIA2_LAUNCHER_RENDERER_OPENGL;
#endif
    case kOutputMethod_SDL:
    default:
        return LUFIA2_LAUNCHER_RENDERER_SDL;
    }
}

static uint8 OutputMethodFromLauncherRenderer(int renderer) {
#if SNESRECOMP_PLATFORM_HAS_VULKAN
    s_output_vulkan = renderer == LUFIA2_LAUNCHER_RENDERER_VULKAN;
    if (s_output_vulkan) {
        /* The stored enum keeps OpenGL, the fallback if Vulkan cannot start; the
         * Vulkan spelling is written over it afterwards. */
        return kOutputMethod_OpenGL;
    }
#endif
    switch (renderer) {
    case LUFIA2_LAUNCHER_RENDERER_SDL_SOFTWARE:
        return kOutputMethod_SDLSoftware;
#if !defined(__ANDROID__)
    case LUFIA2_LAUNCHER_RENDERER_OPENGL:
        return kOutputMethod_OpenGL;
#endif
    case LUFIA2_LAUNCHER_RENDERER_SDL:
    default:
        return kOutputMethod_SDL;
    }
}

static PlayerInputSource PlayerInputSourceFromLauncher(int source) {
    switch (source) {
    case PLAYER_INPUT_NONE:
        return PLAYER_INPUT_NONE;
    case PLAYER_INPUT_GAMEPAD:
        return PLAYER_INPUT_GAMEPAD;
    case PLAYER_INPUT_KEYBOARD:
    default:
        return PLAYER_INPUT_KEYBOARD;
    }
}

static void LauncherFrame(void *context, void *model, void *platform, unsigned phase) {
    (void)context;
    (void)model;
    (void)platform;
    if (phase == 0)
        Lufia2AchievementsIdle();
}

static bool ResolveRomWithLauncher(int argc, char **argv,
                                   char *rom_path, size_t rom_cap) {
    char positional_abs[1024];
    positional_abs[0] = '\0';

    bool force_launcher = false;
    const char *positional = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--launcher") == 0) {
            force_launcher = true;
        } else if (strcmp(argv[i], "--help") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            PrintUsage(argv[0]);
            return false;
        } else if (argv[i][0] != '-' && positional == NULL) {
            positional = argv[i];
        }
    }

    /* Resolve relative ROM paths before changing cwd. */
    if (positional) {
        if (!snesrecomp_abspath(positional,
                                positional_abs,
                                sizeof(positional_abs))) {
            fprintf(stderr, "Could not resolve ROM path: %s\n", positional);
            return false;
        }
    }

    if (!snesrecomp_anchor_to_exe_dir()) {
        fprintf(stderr,
            "[host] warning: could not anchor cwd to executable directory\n");
    }
    RtlMigrateLegacySram("lufia2");


    if (!EnsureDefaultConfig("config.ini")) {
        fprintf(stderr,
            "[config] warning: could not create default config.ini\n");
    }

    g_config.widescreen = true;
    ParseConfigFile("config.ini");
    SDL_SetAtomicInt(&s_volume_percent, g_config.volume);
    LoadVisualConfig("config.ini");
    Lufia2SoundMenuSetFixEnabled(ReadIniBool(
        "config.ini", "Lufia2Features", "FixSoundMenu", true));
    {
        char language[64];
        ReadIniText("config.ini", "Lufia2Features", "Language",
                    language, sizeof(language));
        Lufia2LanguageSelect(language);
        Lufia2LanguageRefresh(LUFIA2_GAME_DATA_DIRECTORY);
    }
    char version[16];
    const bool prefer81 = ReadIniText("config.ini", "Lufia2Features", "FrueVersion",
                                     version, sizeof(version)) && !strcmp(version, "8.1");
    const bool has81 = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_81);
    const bool has82 = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_82);
    Lufia2FrueSelect(has81 && (prefer81 || !has82) ? LUFIA2_FRUE_81 : LUFIA2_FRUE_82);
    Lufia2FrueSetEnabled((has81 || has82) && ReadIniBool(
        "config.ini", "Lufia2Features", "FrueLufia", false));
    char achievement_key[64];
    Lufia2AchievementSetKey(ReadIniText("config.ini", "Lufia2Features",
        "AchievementKey", achievement_key, sizeof(achievement_key)) ? achievement_key : NULL);
    Lufia2UnlockSetSoundEnabled(ReadIniBool(
        "config.ini", "Lufia2Features", "AchievementSound", true));
    Lufia2FoomySetEnabled(ReadIniBool(
        "config.ini", "Lufia2Features", "WrathOfFoomy", false));
    {
        char visibility[32];
        Lufia2MapWidescreenCheckVisibilityConfig(
            ReadIniText("config.ini", "Lufia2Features",
                        "WidescreenRoomVisibility", visibility,
                        sizeof(visibility)) ? visibility : NULL);
    }
    if (!EnsureDefaultPlatformConfig("platform.ini")) {
        fprintf(stderr,
            "[config] warning: could not create platform.ini\n");
    }
    s_vsync_enabled = ReadIniBool(
        "platform.ini", "Video", "VSync", true);

    const char *no_launcher = getenv("SNESRECOMP_NO_LAUNCHER");
    bool want_launcher = !(no_launcher && *no_launcher);
    if (want_launcher)
        Lufia2AchievementsRestoreLogin();

    if (positional_abs[0]) {
        snprintf(rom_path, rom_cap, "%s", positional_abs);
        return true;
    }

    char cached[1024];
    cached[0] = '\0';
    snesrecomp_rom_cache_read(cached, sizeof(cached));
    {
        char exported[1024];
        if (GameDataPath(exported, sizeof(exported)) &&
            CachedRomIsValid(exported))
            snprintf(cached, sizeof(cached), "%s", exported);
    }

    if (want_launcher && g_config.skip_launcher && !force_launcher &&
        cached[0] && CachedRomIsValid(cached)) {
        snprintf(rom_path, rom_cap, "%s", cached);
        host_report_breadcrumb(
            "launcher skipped (SkipLauncher=1, verified cached ROM)");
        return true;
    }

    if (!want_launcher) {
        if (cached[0] && CachedRomIsValid(cached)) {
            snprintf(rom_path, rom_cap, "%s", cached);
            return true;
        }
        fprintf(stderr,
            "SNESRECOMP_NO_LAUNCHER is set but no verified cached ROM exists.\n");
        return false;
    }

    RecompLauncherCSettings ls;
    memset(&ls, 0, sizeof(ls));
    ls.output_method = g_config.output_method;
    ls.renderer =
        LauncherRendererFromOutputMethod(g_config.output_method);
    ls.window_scale = g_config.window_scale
        ? g_config.window_scale : DEFAULT_WINDOW_SCALE;
    ls.fullscreen = g_config.fullscreen;
    ls.ignore_aspect = g_config.ignore_aspect_ratio ? 1 : 0;
    ls.linear_filter = g_config.linear_filtering ? 1 : 0;
    ls.widescreen = g_config.widescreen ? 1 : 0;
    ls.sharp_filter =
        s_visual_preset == LUFIA2_VISUAL_CLEAN_HD ? 1 : 0;
    ls.affine_filter = s_hd_mode7_scale ? 1 : 0;
    /* One switch: present off the guest clock and interpolate between. */
    ls.frame_interp = (s_high_refresh && s_motion_interpolation) ? 1 : 0;
    ls.frame_interp_fps = (int)(s_present_rate_millihertz / 1000u);
    ls.enable_audio = g_config.enable_audio ? 1 : 0;
    ls.audio_freq = g_config.audio_freq ? g_config.audio_freq : 32040;
    ls.volume = g_config.volume;
    ls.player_src[0] = g_config.enable_gamepad[0]
        ? PLAYER_INPUT_GAMEPAD
        : PLAYER_INPUT_KEYBOARD;
    ls.player_src[1] = PLAYER_INPUT_NONE;
    ls.deadzone[0] = (g_config.gamepad_deadzone * 100 + 32767 / 2) / 32767;
    if (ls.deadzone[0] < 0) ls.deadzone[0] = 0;
    if (ls.deadzone[0] > 100) ls.deadzone[0] = 100;
    ls.deadzone[1] = ls.deadzone[0];
    ls.skip_launcher = g_config.skip_launcher ? 1 : 0;
    ls.msu1_enabled = 0;

    RecompLauncherCGameInfo gi;
    memset(&gi, 0, sizeof(gi));
    launcher_profile_apply("snes", &gi);

    gi.name = "Lufia II: Rise of the Sinistrals";
    gi.region = LUFIA2_ROM_COUNT > 4 ? "(USA, Europe, Japan)" : "(USA, Europe)";
    const char *known_sha1[LUFIA2_ROM_COUNT + 1];
    char data_sha1[41];
    memcpy(known_sha1, kLufia2Sha1, sizeof(kLufia2Sha1));
    gi.known_sha1_hex = known_sha1;
    gi.num_known_sha1 = LUFIA2_ROM_COUNT;
    if (IsGameData(cached) && HashFile(cached, data_sha1))
        known_sha1[gi.num_known_sha1++] = data_sha1;
    gi.sram_path = Lufia2LanguageIsJapanese()
        ? LUFIA2_JAPANESE_SAVES "/save.srm" : "saves/save.srm";
    gi.widescreen_supported = 1;
    gi.num_players = 1;
    gi.msu1_supported = 0;
    gi.config_path = "config.ini";
    gi.keybinds_path = "keybinds.ini";
    gi.has_renderer = 1;
    gi.renderer_labels = kLufia2LauncherRendererLabels;
    gi.num_renderers = LUFIA2_LAUNCHER_RENDERER_COUNT;
#if !defined(__ANDROID__)
    /* Both need the OpenGL or Vulkan presenter. */
    gi.has_sharp_filter = 1;
    gi.has_affine_filter = 1;
#endif
    gi.has_frame_interp = 1;

    host_report_breadcrumb("launcher: opening recomp-ui");

    recomp_launcher_set_host_frame_hook(LauncherFrame, NULL);
    const int action = recomp_launcher_run_window(
        "Lufia II: Rise of the Sinistrals — Launcher",
        &ls,
        &gi,
        ".",
        cached[0] ? cached : NULL,
        rom_path,
        rom_cap);
    recomp_launcher_set_host_frame_hook(NULL, NULL);
    Lufia2AchievementsClearPassword();

    host_report_breadcrumb("launcher: action=%d rom=%s",
        action, rom_path[0] ? rom_path : "(none)");

    if (action != RECOMP_LAUNCHER_RESULT_UNAVAILABLE) {
        PersistInt("Lufia2Features", "FixSoundMenu",
            Lufia2SoundMenuFixEnabled() ? 1 : 0);
        PersistText("Lufia2Features", "Language",
            Lufia2LanguageSelected());
        PersistText("Lufia2Features", "FrueVersion",
            Lufia2FrueSelected() == LUFIA2_FRUE_81 ? "8.1" : "8.2");
        PersistInt("Lufia2Features", "FrueLufia",
            Lufia2FrueEnabled() ? 1 : 0);
        PersistText("Lufia2Features", "AchievementKey", Lufia2AchievementKeyName());
        PersistInt("Lufia2Features", "AchievementSound",
            Lufia2UnlockSoundEnabled() ? 1 : 0);
        PersistInt("Lufia2Features", "WrathOfFoomy",
            Lufia2FoomyEnabled() ? 1 : 0);
    }

    if (action == RECOMP_LAUNCHER_RESULT_UNAVAILABLE) {
        fprintf(stderr,
            "[launcher] GUI unavailable; trying verified cached ROM.\n");
        if (cached[0] && CachedRomIsValid(cached)) {
            snprintf(rom_path, rom_cap, "%s", cached);
            return true;
        }
        return false;
    }

    if (action != RECOMP_LAUNCHER_RESULT_LAUNCH &&
        action != RECOMP_LAUNCHER_RESULT_QUIT)
        return false;

    g_config.output_method =
        OutputMethodFromLauncherRenderer(ls.renderer);
    g_config.window_scale =
        (uint8)(ls.window_scale > 0 ? ls.window_scale : DEFAULT_WINDOW_SCALE);
    g_config.fullscreen = (uint8)ls.fullscreen;
    g_config.ignore_aspect_ratio = ls.ignore_aspect != 0;
    g_config.linear_filtering = ls.linear_filter != 0;
    g_config.widescreen = ls.widescreen != 0;
    s_visual_preset = ls.sharp_filter
        ? LUFIA2_VISUAL_CLEAN_HD : LUFIA2_VISUAL_ORIGINAL;
    /* The checkbox toggles the enhancement, it does not pick the scale. */
    s_hd_mode7_scale = ls.affine_filter ? s_hd_mode7_preferred_scale : 0u;
    s_high_refresh = ls.frame_interp != 0;
    s_motion_interpolation = ls.frame_interp != 0;
    s_present_rate_millihertz = ls.frame_interp_fps > 0
        ? (unsigned)ls.frame_interp_fps * 1000u : 0u;
    g_config.enable_audio = ls.enable_audio != 0;
    g_config.audio_freq = (uint16)ls.audio_freq;
    g_config.player_src[0] = ls.player_src[0];
    g_config.enable_gamepad[0] =
        ls.player_src[0] == PLAYER_INPUT_GAMEPAD;
    g_config.enable_gamepad[1] = false;
    g_config.gamepad_deadzone = (ls.deadzone[0] * 32767 + 50) / 100;
    g_config.skip_launcher = ls.skip_launcher != 0;

    s_player1_source = PlayerInputSourceFromLauncher(ls.player_src[0]);
    g_config.volume = SDL_clamp(ls.volume, 0, 100);
    SDL_SetAtomicInt(&s_volume_percent, g_config.volume);

    WriteConfigFile("config.ini");

    /* These fields are not persisted by mmx_config.c at this revision. */
#if SNESRECOMP_PLATFORM_HAS_VULKAN
    if (s_output_vulkan)
        PersistText("Graphics", "OutputMethod", "Vulkan");
#endif
    PersistInt("Graphics", "Fullscreen", g_config.fullscreen);
    PersistInt("Graphics", "IgnoreAspectRatio",
               g_config.ignore_aspect_ratio ? 1 : 0);
    PersistText("Graphics", "VisualPreset",
        s_visual_preset == LUFIA2_VISUAL_CLEAN_HD
            ? "CleanHD" : "Original");
    PersistText("Graphics", "MotionInterpolation",
        s_motion_interpolation ? "On" : "Off");
    PersistText("Graphics", "PresentRate",
        s_high_refresh ? "Display" : "Guest");
    PersistInt("Graphics", "PresentRateHz",
        (int)(s_present_rate_millihertz / 1000u));
    PersistText("Graphics", "HideBottomScanline",
        s_hide_bottom_scanline ? "On" : "Off");
    PersistText("Graphics", "HDMode7",
        Lufia2HdMode7ScaleName(s_hd_mode7_scale));

    if (action != RECOMP_LAUNCHER_RESULT_LAUNCH || !rom_path[0])
        return false;

    ConfigReloadKeyMap("config.ini");

    snesrecomp_rom_cache_write(rom_path);
    return true;
}

static bool KeyDown(const uint8_t *keys, SDL_Scancode sc) {
    return keys && sc != SDL_SCANCODE_UNKNOWN && keys[sc] != 0;
}

static uint32_t ReadKeyboardInput(void) {
    if (s_player1_source != PLAYER_INPUT_KEYBOARD)
        return 0;

    const uint8_t *keys = snesrecomp_sdl_get_keyboard_state();
    const KeyBinds *binds = recompui_keybinds_get();
    if (!keys || !binds)
        return 0;

    const PlayerBinds *b = &binds->p1;
    uint32_t p = 0;

    if (KeyDown(keys, b->up))     p |= PAD_UP;
    if (KeyDown(keys, b->down))   p |= PAD_DOWN;
    if (KeyDown(keys, b->left))   p |= PAD_LEFT;
    if (KeyDown(keys, b->right))  p |= PAD_RIGHT;
    if (KeyDown(keys, b->b))      p |= PAD_B;
    if (KeyDown(keys, b->a))      p |= PAD_A;
    if (KeyDown(keys, b->y))      p |= PAD_Y;
    if (KeyDown(keys, b->x))      p |= PAD_X;
    if (KeyDown(keys, b->l))      p |= PAD_L;
    if (KeyDown(keys, b->r))      p |= PAD_R;
    if (KeyDown(keys, b->start))  p |= PAD_START;
    if (KeyDown(keys, b->select)) p |= PAD_SELECT;

    return p;
}

/* A phone has no keyboard to choose instead, so a connected pad just works. */
static bool GamepadSelected(void) {
#if defined(__ANDROID__)
    return true;
#else
    return s_player1_source == PLAYER_INPUT_GAMEPAD;
#endif
}

/* On Android this includes the touch controls. */
static uint32_t ReadGamepadInput(void) {
    uint32_t p = 0;
#if defined(__ANDROID__)
    p |= Lufia2AndroidTouchButtons();
#endif
    if (!GamepadSelected() || !s_gamepad)
        return p;

    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP))
        p |= PAD_UP;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN))
        p |= PAD_DOWN;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT))
        p |= PAD_LEFT;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT))
        p |= PAD_RIGHT;

    /* Standard SNES pad mapping. */
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_SOUTH))
        p |= PAD_B;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_EAST))
        p |= PAD_A;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_WEST))
        p |= PAD_Y;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_NORTH))
        p |= PAD_X;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))
        p |= PAD_L;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER))
        p |= PAD_R;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_START))
        p |= PAD_START;
    if (SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_BACK))
        p |= PAD_SELECT;

    int deadzone = g_config.gamepad_deadzone;
    if (deadzone < 0 || deadzone > 32767)
        deadzone = 10000;

    const Sint16 ax = SDL_GetGamepadAxis(s_gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    const Sint16 ay = SDL_GetGamepadAxis(s_gamepad, SDL_GAMEPAD_AXIS_LEFTY);

    if (ax < -deadzone) p |= PAD_LEFT;
    if (ax >  deadzone) p |= PAD_RIGHT;
    if (ay < -deadzone) p |= PAD_UP;
    if (ay >  deadzone) p |= PAD_DOWN;

    return p;
}

static bool RewindGesturePressed(void) {
    static bool was_held;
    const bool held = s_gamepad &&
        SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_BACK) &&
        SDL_GetGamepadButton(s_gamepad, SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    const bool pressed = held && !was_held;
    was_held = held;
    return pressed;
}

static void TryOpenFirstGamepad(void) {
    if (!GamepadSelected() || s_gamepad)
        return;

    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (!ids)
        return;

    if (count > 0) {
        s_gamepad = SDL_OpenGamepad(ids[0]);
        if (s_gamepad) {
            const char *name = SDL_GetGamepadName(s_gamepad);
            fprintf(stderr, "[input] gamepad: %s\n",
                    name ? name : "(unknown)");
        }
    }

    SDL_free(ids);
}

static void ApplyVolume(int16_t *samples, int sample_count) {
    const int volume = SDL_GetAtomicInt(&s_volume_percent);
    if (volume >= 100)
        return;

    for (int i = 0; i < sample_count; i++) {
        int32_t v = (int32_t)samples[i] * volume / 100;
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        samples[i] = (int16_t)v;
    }
}

static void SDLCALL AudioStreamCallback(void *userdata,
                                        SDL_AudioStream *stream,
                                        int additional_amount,
                                        int total_amount) {
    (void)userdata;
    (void)total_amount;

    if (additional_amount <= 0)
        return;

    if ((size_t)additional_amount > s_audio_scratch_size) {
        uint8_t *p = (uint8_t *)realloc(
            s_audio_scratch, (size_t)additional_amount);
        if (!p)
            return;
        s_audio_scratch = p;
        s_audio_scratch_size = (size_t)additional_amount;
    }

    memset(s_audio_scratch, 0, (size_t)additional_amount);

    const int frames = additional_amount / (2 * (int)sizeof(int16_t));
    if (frames > 0) {
        RtlRenderAudio((int16 *)s_audio_scratch, frames, 2);
        Lufia2UnlockMix((int16_t *)s_audio_scratch, frames);
        ApplyVolume((int16_t *)s_audio_scratch, frames * 2);
    }

    SDL_PutAudioStreamData(stream, s_audio_scratch, additional_amount);
}

static void UiLayoutPath(char *path, size_t size, const char *environment,
                         const char *asset) {
    const char *override = getenv(environment);
    if (override && *override)
        snprintf(path, size, "%s", override);
    else if (!snesrecomp_exe_dir_path(asset, path, size))
        snprintf(path, size, "%s", asset);
}

static void InitPresentationOverrides(const uint8_t *rom, size_t size) {
    char path[1024];
    Lufia2BattleEffectsInit(rom, size);
    UiLayoutPath(path, sizeof path, "LUFIA2_BATTLE_UI_LAYOUT", "assets/ui/battle_layout.l2ui");
    Lufia2BattleUiInit(path, getenv("LUFIA2_BATTLE_UI_PREVIEW"));
    Lufia2MenuUiInit(rom, size, getenv("LUFIA2_MENU_UI_LAYOUT"),
                     getenv("LUFIA2_MENU_UI_PREVIEW"));
    Lufia2SetNmiVideoObserver(Lufia2MenuUiLatchSprites);
}

static const SnesRecompShaderPresetInterface *PresetInterface(void) {
#if defined(__ANDROID__)
    return NULL;
#else
    return snesrecomp_glsl_shader_preset_interface();
#endif
}

static void SetFrameExtra(int extra) {
    g_ws_extra = extra;
    s_frame_width = SNES_WIDTH + 2 * extra;
}

static bool InitVideo(void) {
    int scale = g_config.window_scale
        ? g_config.window_scale : DEFAULT_WINDOW_SCALE;
    if (scale < 1) scale = 1;
    if (scale > 10) scale = 10;
    s_current_window_scale = scale;
    g_ws_active = g_config.widescreen;
    SetFrameExtra(g_ws_active ? s_display_extra : 0);

    SnesRecompPresentConfig config;
    memset(&config, 0, sizeof(config));
    config.window_title =
        "Lufia II: Rise of the Sinistrals (Recompiled)";
#if SNESRECOMP_PLATFORM_HAS_VULKAN
    if (s_output_vulkan) {
        config.backend = SNESRECOMP_PRESENT_BACKEND_VULKAN;
    } else
#endif
    if (g_config.output_method == kOutputMethod_OpenGL) {
        config.backend = SNESRECOMP_PRESENT_BACKEND_OPENGL;
    } else if (g_config.output_method == kOutputMethod_SDLSoftware) {
        config.backend = SNESRECOMP_PRESENT_BACKEND_SDL_SOFTWARE;
    } else {
        config.backend = SNESRECOMP_PRESENT_BACKEND_SDL;
    }
    config.pixel_format = SNESRECOMP_PIXEL_FORMAT_ARGB8888;
    config.frame_width = s_frame_width;
    config.frame_height = SNES_HEIGHT;
    config.window_scale = scale;
    config.vsync = s_vsync_enabled && !s_turbo && !g_config.disable_frame_delay;
    SnesDisplayAspect_GetPixelAspect(
        SnesDisplayAspect_Clamp(g_config.display_aspect),
        &config.pixel_aspect_numerator,
        &config.pixel_aspect_denominator);
    config.preserve_aspect = !g_config.ignore_aspect_ratio;
    config.linear_filtering = g_config.linear_filtering;
    config.fullscreen = g_config.fullscreen != 0;
    if (config.backend == SNESRECOMP_PRESENT_BACKEND_OPENGL) {
        config.shader_preset_path =
            s_visual_preset == LUFIA2_VISUAL_CLEAN_HD
                ? kCleanHdPresetPath : g_config.shader;
        config.shader_preset_interface = PresetInterface();
    } else if (config.backend == SNESRECOMP_PRESENT_BACKEND_VULKAN) {
        /* Clean-HD reaches Vulkan as a scaling policy, not a preset file: the
         * backend runs the same two passes natively and parses no .glslp. */
        config.scaling = s_visual_preset == LUFIA2_VISUAL_CLEAN_HD
            ? SNESRECOMP_PRESENT_SCALING_SHARP_BILINEAR
            : SNESRECOMP_PRESENT_SCALING_DEFAULT;
    }

    char error[256];
    bool created = snesrecomp_presenter_create(
        &config, &s_presenter, error, sizeof(error));

    /* Each backend is tried once, in descending capability, so a machine with
     * no usable Vulkan driver keeps HD Mode 7 and Clean-HD. */
    if (!created && config.backend == SNESRECOMP_PRESENT_BACKEND_VULKAN) {
        fprintf(stderr,
            "[video] Vulkan initialization failed: %s\n"
            "[video] Falling back to OpenGL for this session.\n",
            error);
        host_report_breadcrumb(
            "Vulkan presenter failed; OpenGL fallback: %s", error);
        config.backend = SNESRECOMP_PRESENT_BACKEND_OPENGL;
        config.scaling = SNESRECOMP_PRESENT_SCALING_DEFAULT;
        config.shader_preset_path =
            s_visual_preset == LUFIA2_VISUAL_CLEAN_HD
                ? kCleanHdPresetPath : g_config.shader;
        config.shader_preset_interface = PresetInterface();
        created = snesrecomp_presenter_create(
            &config, &s_presenter, error, sizeof(error));
    }

    if (!created) {
        if (config.backend != SNESRECOMP_PRESENT_BACKEND_OPENGL) {
            fprintf(stderr, "Presenter creation failed: %s\n", error);
            return false;
        }

        fprintf(stderr,
            "[video] OpenGL initialization failed: %s\n"
            "[video] Falling back to the SDL renderer for this session.\n",
            error);
        host_report_breadcrumb(
            "OpenGL presenter failed; SDL fallback: %s", error);
        config.backend = SNESRECOMP_PRESENT_BACKEND_SDL;
        config.shader_preset_path = NULL;
        config.shader_preset_interface = NULL;
        if (!snesrecomp_presenter_create(
                &config, &s_presenter, error, sizeof(error))) {
            fprintf(stderr,
                "SDL fallback presenter creation failed: %s\n", error);
            return false;
        }
    }

    s_fullscreen = config.fullscreen;

    host_report_breadcrumb(
        "video ready: %dx%d scale=%d method=%s fullscreen=%d linear=%d vsync=%s caps=0x%x",
        s_frame_width, SNES_HEIGHT, scale,
        snesrecomp_presenter_backend_name(s_presenter),
        g_config.fullscreen,
        g_config.linear_filtering ? 1 : 0,
        snesrecomp_vsync_state_name(
            snesrecomp_presenter_vsync_state(s_presenter)),
        (unsigned)snesrecomp_presenter_capabilities(s_presenter));
    /* Both mean the preset is doing something; an arbitrary Shader= entry is
     * still OpenGL only. */
    const SnesRecompPresentBackend active_backend =
        snesrecomp_presenter_backend(s_presenter);
    const bool preset_active =
        (active_backend == SNESRECOMP_PRESENT_BACKEND_OPENGL &&
         ((s_visual_preset == LUFIA2_VISUAL_CLEAN_HD) ||
          (g_config.shader && g_config.shader[0]))) ||
        (active_backend == SNESRECOMP_PRESENT_BACKEND_VULKAN &&
         s_visual_preset == LUFIA2_VISUAL_CLEAN_HD);
    fprintf(stderr,
        "[video] presenter ready: %s, capabilities=0x%x, VSync %s%s\n",
        snesrecomp_presenter_backend_name(s_presenter),
        (unsigned)snesrecomp_presenter_capabilities(s_presenter),
        snesrecomp_vsync_state_name(
            snesrecomp_presenter_vsync_state(s_presenter)),
        preset_active
            ? (active_backend == SNESRECOMP_PRESENT_BACKEND_VULKAN
                ? ", native Clean-HD active" : ", GLSL preset active")
            : "");
    /* Take the largest offered scale at or below the configured one. */
    if (s_hd_mode7_scale) {
        const uint32_t offered =
            snesrecomp_presenter_mode7_scales(s_presenter);
        unsigned granted = 0;
        for (unsigned candidate = s_hd_mode7_scale; candidate >= 1u;
             candidate--) {
            if (offered & (1u << candidate)) {
                granted = candidate;
                break;
            }
        }
        if (granted != s_hd_mode7_scale) {
            fprintf(stderr,
                "[video] HD Mode 7 %s is not available on %s "
                "(offers 0x%X); using %s.\n",
                Lufia2HdMode7ScaleName(s_hd_mode7_scale),
                snesrecomp_presenter_backend_name(s_presenter),
                (unsigned)offered,
                Lufia2HdMode7ScaleName(granted));
            s_hd_mode7_scale = granted;
        }
    }
    fprintf(stderr,
        "[video] visual preset=%s HD Mode 7=%s filter=%s perspective=%s\n",
        s_visual_preset == LUFIA2_VISUAL_CLEAN_HD ? "CleanHD" : "Original",
        Lufia2HdMode7ScaleName(s_hd_mode7_scale),
        s_hd_mode7_filter ? "On" : "Off",
        s_hd_mode7_perspective ? "On" : "Off");
    if (s_visual_preset == LUFIA2_VISUAL_CLEAN_HD && !preset_active) {
        fprintf(stderr,
            "[video] CleanHD requires OpenGL or Vulkan; using original "
            "presentation.\n");
    }
    if (active_backend == SNESRECOMP_PRESENT_BACKEND_VULKAN &&
        g_config.shader && g_config.shader[0]) {
        fprintf(stderr,
            "[video] Vulkan does not load GLSLP presets; `Shader = %s` is "
            "inactive.\n",
            g_config.shader);
    }
    snesrecomp_present_timeline_init(&s_present_timeline, 60u, 1u);
    ResetPresentationTimeline();
    if (s_high_refresh) {
        const unsigned reported =
            snesrecomp_presenter_display_millihertz(s_presenter);
        const unsigned display_mhz =
            s_present_rate_millihertz ? s_present_rate_millihertz : reported;
        snesrecomp_present_timeline_set_display(
            &s_present_timeline, display_mhz);
        fprintf(stderr,
            "[video] presentation timeline: display=%u.%03u Hz%s, %s\n",
            display_mhz / 1000u, display_mhz % 1000u,
            s_present_rate_millihertz ? " (configured)" : " (reported)",
            snesrecomp_present_timeline_is_decoupled(&s_present_timeline)
                ? "decoupled from the 60 Hz guest"
                : "one present per guest frame");
    }
    if (s_hd_mode7_scale &&
        !(snesrecomp_presenter_capabilities(s_presenter) &
          SNESRECOMP_PRESENT_CAP_HD_MODE7)) {
        fprintf(stderr,
            "[video] HD Mode 7 needs a backend with the HD capability; "
            "using the authentic renderer.\n");
    }
    return true;
}

static bool InitAudio(const uint8_t *image, size_t size) {
    if (!g_config.enable_audio)
        return true;

    SDL_AudioSpec want;
    SDL_AudioSpec have;
    SDL_zero(want);
    SDL_zero(have);

    int freq = g_config.audio_freq;
    if (freq < 11025 || freq > 48000)
        freq = 32040;

    want.freq = freq;
    want.format = SDL_AUDIO_S16;
    want.channels = 2;

    s_audio_stream = SDL_OpenAudioDeviceStream(
        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
        &want,
        AudioStreamCallback,
        NULL);

    if (!s_audio_stream) {
        fprintf(stderr,
            "SDL_OpenAudioDeviceStream failed: %s\n",
            SDL_GetError());
        return false;
    }

    have = want;
    SDL_GetAudioStreamFormat(s_audio_stream, &have, NULL);
    RtlSetAudioOutputRate(have.freq);
    if ((Lufia2AchievementsUser() || Lufia2AchievementsSigningIn()) &&
        !Lufia2UnlockSoundInit(have.freq, image, size))
        fprintf(stderr, "[audio] Could not load the achievement sound from game data.\n");

    if (!SDL_ResumeAudioStreamDevice(s_audio_stream)) {
        fprintf(stderr,
            "SDL_ResumeAudioStreamDevice failed: %s\n",
            SDL_GetError());
        return false;
    }

    host_report_breadcrumb(
        "audio ready: %d Hz, %d channel(s), volume=%d%%",
        have.freq, have.channels, SDL_GetAtomicInt(&s_volume_percent));
    return true;
}

static const SnesRecompOverlayFrame *BuildPresentationOverlay(
    bool include_rewind) {
    return Lufia2OverlayUiBuild(
        s_presenter, s_frame_width, SNES_HEIGHT, include_rewind);
}

static bool PresentMode7Reference(
    const SnesPpuFrameCapture *capture,
    const SnesRecompMode7Line *lines,
    const SnesRecompObjFrame *obj,
    const SnesRecompMode7MapSource *map_source,
    const SnesRecompOverlayFrame *overlay) {
    if (!snesrecomp_ppu_mode7_render_reference_argb8888_with_map(
            capture, lines, capture->visible_height, obj, map_source, 1u,
            s_present_pixels, capture->canvas_width * 4u))
        return false;

    const SnesRecompVideoFrame frame = {
        .pixels = s_present_pixels,
        .pixel_format = SNESRECOMP_PIXEL_FORMAT_ARGB8888,
        .width = capture->canvas_width,
        .height = capture->visible_height,
        .pitch = capture->canvas_width * 4,
        .overlay = overlay,
    };
    return snesrecomp_presenter_present(s_presenter, &frame);
}

/* Frames in which the ordinary presentation path never ran. A frozen picture
 * with the guest still running shows up nowhere else in the log. */
static unsigned s_present_stall;
static bool s_present_stall_reported;

static Lufia2VideoHandoffScene VideoLayoutHandoffScene(
    Lufia2VideoLayout layout) {
    switch (layout) {
    case LUFIA2_VIDEO_REGULAR_MAP:
        /* The only layout whose scroll registers move the margin pixels. */
        return LUFIA2_VIDEO_HANDOFF_SCENE_WIDE_MAP;
    case LUFIA2_VIDEO_WORLD_MAP:
    case LUFIA2_VIDEO_INTRO_MODE7:
    case LUFIA2_VIDEO_PATTERN_MENU:
        return LUFIA2_VIDEO_HANDOFF_SCENE_WIDE;
    case LUFIA2_VIDEO_BATTLE:
        return LUFIA2_VIDEO_HANDOFF_SCENE_WIDE_EFFECTS;
    case LUFIA2_VIDEO_MAP_LOADING:
        return LUFIA2_VIDEO_HANDOFF_SCENE_MAP_LOADING;
    default:
        return LUFIA2_VIDEO_HANDOFF_SCENE_OWN_FRAME;
    }
}

/* Must run after Lufia2DrawPpuFrame(): the per-line history belongs to the
   frame the renderer has just walked. */
static void ObserveHandoffRaster(void) {
    if (!Lufia2CapturePpuRasterEffects(
            0,
            s_handoff_line_scroll_x,
            s_handoff_line_scroll_y,
            s_handoff_line_mosaic,
            SNES_HEIGHT)) {
        return;
    }
    for (size_t y = 0; y < SNES_HEIGHT; y++) {
        const uint8_t mosaic = s_handoff_line_mosaic[y];
        s_handoff_line_mosaic[y] = (mosaic & 0x03u)
            ? (uint8_t)((mosaic >> 4) + 1u)
            : 1u;
    }
    Lufia2VideoHandoffObserveRaster(
        &s_video_handoff,
        s_handoff_line_scroll_x,
        s_handoff_line_scroll_y,
        s_handoff_line_mosaic,
        SNES_HEIGHT);
}

/* Guest cadence: build the picture to be shown. */
/* Extra frames only; the authoritative frame is untouched. */
typedef struct Lufia2InterpFrame {
    SnesPpuRasterBand bands[SNES_PPU_MAX_BANDS];
    SnesPpuFrameCapture capture;
    uint16_t oam[SNES_OBJ_SLOTS * 2];
    uint8_t high_oam[SNES_OBJ_SLOTS / 4];
    bool valid;
} Lufia2InterpFrame;

/* Bounded by the margin fill slack; sprites get twice that. */
enum { LUFIA2_INTERP_MAX_STEP_PX = LUFIA2_WIDE_TILE,
       LUFIA2_INTERP_OBJ_MAX_STEP_PX = 2 * LUFIA2_WIDE_TILE,
       LUFIA2_SHADOW_LAYERS = 2 };

static Lufia2InterpFrame s_interp_prev;
static Lufia2InterpFrame s_interp_cur;
static SnesBgInterpolation s_interp_state;
static SnesBgInterpolation s_interp_last;
static bool s_interp_last_valid;
static SnesObjInterpolation s_interp_obj;
static Ppu s_interp_source;
static Ppu s_interp_ppu;
static uint8_t s_interp_pixels[SNES_WIDE_WIDTH_MAX * 4 * PPU_BUFFER_HEIGHT];
static int s_interp_flags;
static bool s_interp_ready;
static bool s_interp_reported;

static void Lufia2InterpForget(void) {
    s_interp_ready = false;
    s_interp_prev.valid = false;
    s_interp_cur.valid = false;
}

/* Called once the PPU state matches the frame just rendered. */
static void Lufia2InterpNoteFrame(int ppu_flags) {
    s_interp_ready = false;
    if (!s_motion_interpolation || !s_high_refresh ||
        Lufia2VideoHandoffIsHolding(&s_video_handoff) ||
        s_current_video_layout != LUFIA2_VIDEO_REGULAR_MAP) {
        Lufia2InterpForget();
        return;
    }

    s_interp_prev = s_interp_cur;
    s_interp_prev.capture.bands = s_interp_prev.bands;
    s_interp_cur.valid = false;

    SnesPpuFrameCapture capture;
    if (!Lufia2CapturePpuFrame(&capture, (unsigned)s_frame_width,
                               (unsigned)g_ws_extra) ||
        !capture.band_count || capture.band_count > SNES_PPU_MAX_BANDS)
        return;

    memcpy(s_interp_cur.bands, capture.bands,
           capture.band_count * sizeof capture.bands[0]);
    memcpy(s_interp_cur.oam, g_ppu->oam, sizeof s_interp_cur.oam);
    memcpy(s_interp_cur.high_oam, g_ppu->highOam,
           sizeof s_interp_cur.high_oam);
    s_interp_cur.capture = capture;
    s_interp_cur.capture.bands = s_interp_cur.bands;
    s_interp_cur.valid = true;

    if (!s_interp_prev.valid)
        return;

    SnesObjCompare(s_interp_prev.oam, s_interp_prev.high_oam,
                   s_interp_cur.oam, s_interp_cur.high_oam,
                   LUFIA2_INTERP_OBJ_MAX_STEP_PX, &s_interp_obj);
    const SnesBgInterpolation last = s_interp_last;
    const bool had_last = s_interp_last_valid;
    SnesBgCompare(&s_interp_prev.capture, &s_interp_cur.capture,
                  LUFIA2_INTERP_MAX_STEP_PX, &s_interp_state);
    s_interp_last = s_interp_state;
    s_interp_last_valid = s_interp_state.verdict == SNES_BG_CONTINUOUS;
    if (s_interp_state.verdict != SNES_BG_CONTINUOUS ||
        !s_interp_state.safe_layers)
        return;

    /* A half rate parallax layer steps 0,1,0,1: require a repeat. */
    if (!had_last || last.band_count != s_interp_state.band_count) {
        s_interp_state.safe_layers = 0;
        return;
    }
    for (unsigned band = 0; band < s_interp_state.band_count; band++) {
        for (unsigned layer = 0; layer < SNES_PPU_BG_COUNT; layer++) {
            if (s_interp_state.bands[band].dx[layer] ==
                    last.bands[band].dx[layer] &&
                s_interp_state.bands[band].dy[layer] ==
                    last.bands[band].dy[layer])
                continue;
            s_interp_state.safe_layers &= (uint8_t)~(1u << layer);
        }
    }
    if (!s_interp_state.safe_layers)
        return;

    memcpy(&s_interp_source, g_ppu, sizeof s_interp_source);
    s_interp_flags = ppu_flags;
    s_interp_ready = true;
}

/* The edge column is shadow-fed; keep the camera in its tile. */
static float GuardedAlpha(float alpha, const Ppu *ppu) {
    const SnesPpuFrameCapture *cur = &s_interp_cur.capture;

    for (unsigned band = 0; band < cur->band_count; band++) {
        const SnesPpuRasterBand *state = &cur->bands[band];
        for (unsigned layer = 0; layer < LUFIA2_SHADOW_LAYERS; layer++) {
            if (!(s_interp_state.safe_layers & (1u << layer)))
                continue;
            const float bound = SnesBgTileBoundAlpha(
                state->bg[layer].h_scroll,
                s_interp_state.bands[band].dx[layer]);
            if (bound < alpha)
                alpha = bound;
        }
    }
    (void)ppu;
    return alpha;
}

/* Extrapolate the last inter-frame step, band by band. */
static bool Lufia2InterpRender(float alpha) {
    if (!s_interp_ready)
        return false;
    alpha = GuardedAlpha(alpha, NULL);
    if (alpha <= 0.0f)
        return false;

    Ppu *ppu = &s_interp_ppu;
    memcpy(ppu, &s_interp_source, sizeof *ppu);
    PpuBeginDrawing(ppu, s_interp_pixels, (size_t)s_frame_width * 4,
                    s_interp_flags);

    /* The margins are world-keyed, so their anchor has to move with the
       camera or the two halves of the picture come apart. */
    uint32_t saved_world_x[LUFIA2_SHADOW_LAYERS];
    uint32_t saved_world_y[LUFIA2_SHADOW_LAYERS];
    uint32_t saved_scroll_x[LUFIA2_SHADOW_LAYERS];
    uint32_t saved_scroll_y[LUFIA2_SHADOW_LAYERS];
    bool shadowed[LUFIA2_SHADOW_LAYERS];

    for (int bg = 0; bg < LUFIA2_SHADOW_LAYERS; bg++) {
        shadowed[bg] = WsShadowLayerActive(bg);
        if (!shadowed[bg])
            continue;
        saved_world_x[bg] = WsShadowWorldX(bg);
        saved_world_y[bg] = WsShadowWorldY(bg);
        saved_scroll_x[bg] = WsShadowScrollX(bg);
        saved_scroll_y[bg] = WsShadowScrollY(bg);
    }

    for (unsigned slot = 0; slot < SNES_OBJ_SLOTS; slot++) {
        if (!SnesObjSlotSafe(&s_interp_obj, slot))
            continue;
        const unsigned index = slot * 2u;
        const uint8_t xbit = (uint8_t)(1u << (index & 7u));
        const unsigned x = SnesObjPositionAt(
            (ppu->oam[index] & 0xffu) |
                (unsigned)((ppu->highOam[index >> 3] & xbit) ? 0x100u : 0u),
            s_interp_obj.dx[slot], alpha, SNES_OBJ_X_MODULUS);
        const unsigned y = SnesObjPositionAt(
            ppu->oam[index] >> 8, s_interp_obj.dy[slot], alpha,
            SNES_OBJ_Y_MODULUS);

        ppu->oam[index] = (uint16_t)((y << 8) | (x & 0xffu));
        if (x & 0x100u)
            ppu->highOam[index >> 3] |= xbit;
        else
            ppu->highOam[index >> 3] &= (uint8_t)~xbit;
    }

    const SnesPpuFrameCapture *cur = &s_interp_cur.capture;
    if (!s_interp_reported) {
        s_interp_reported = true;
        fprintf(stderr,
            "[video] interpolation active: layers=0x%x bands=%u sprites=%u\n",
            (unsigned)s_interp_state.safe_layers, cur->band_count,
            s_interp_obj.matched);
    }

    for (unsigned band = 0; band < cur->band_count; band++) {
        const SnesPpuRasterBand *state = &cur->bands[band];

        for (unsigned layer = 0; layer < SNES_PPU_BG_COUNT; layer++) {
            const uint16_t h = state->bg[layer].h_scroll;
            const uint16_t v = state->bg[layer].v_scroll;
            const bool safe =
                (s_interp_state.safe_layers & (1u << layer)) != 0;
            ppu->hScroll[layer] =
                safe ? SnesBgScrollAt(h, s_interp_state.bands[band].dx[layer],
                                      alpha)
                     : h;
            ppu->vScroll[layer] =
                safe ? SnesBgScrollAt(v, s_interp_state.bands[band].dy[layer],
                                      alpha)
                     : v;
        }
        for (int bg = 0; bg < LUFIA2_SHADOW_LAYERS; bg++) {
            if (!shadowed[bg])
                continue;
            const int32_t dh = SnesBgScrollDelta(
                state->bg[bg].h_scroll, (uint16_t)ppu->hScroll[bg]);
            const int32_t dv = SnesBgScrollDelta(
                state->bg[bg].v_scroll, (uint16_t)ppu->vScroll[bg]);
            WsShadowSetWorld(bg, (uint32_t)((int32_t)saved_world_x[bg] + dh),
                             (uint32_t)((int32_t)saved_world_y[bg] + dv));
            WsShadowSetScroll(bg, (uint32_t)((int32_t)saved_scroll_x[bg] + dh),
                              (uint32_t)((int32_t)saved_scroll_y[bg] + dv));
        }

        for (unsigned y = state->y_begin; y < state->y_end; y++)
            ppu_runLine(ppu, (int)(y + 1u));
    }

    for (int bg = 0; bg < LUFIA2_SHADOW_LAYERS; bg++) {
        if (!shadowed[bg])
            continue;
        WsShadowSetWorld(bg, saved_world_x[bg], saved_world_y[bg]);
        WsShadowSetScroll(bg, saved_scroll_x[bg], saved_scroll_y[bg]);
    }

    return true;
}

static void ComposeFrom(const uint8_t *pixels, bool include_rewind,
                        bool authoritative) {
    RtlWidescreenPresent(
        s_present_pixels,
        (size_t)s_frame_width * 4,
        pixels,
        s_frame_width,
        SNES_HEIGHT);
    Lufia2IntroWidescreenPaint(
        g_ppu, s_present_pixels, (size_t)s_frame_width, SNES_HEIGHT,
        g_ws_extra > 0 ? (unsigned)g_ws_extra : 0u);

    /* Margins follow the handoff. */
    if (authoritative) {
        Lufia2VideoHandoffApply(
            &s_video_handoff,
            s_present_pixels,
            s_map_handoff_pixels,
            (size_t)s_frame_width,
            SNES_HEIGHT,
            g_ws_extra > 0 ? (size_t)g_ws_extra : 0u,
            LUFIA2_MAP_STREAM_GUARD_PIXELS);
    }

    uint8_t margin_background;
    /* Recheck the battle owner before applying art. */
    const Lufia2BattleState battle = Lufia2BattleInspect(g_ram);
    if (g_ws_active && !Lufia2BattleEffectsActive(g_ppu) &&
        Lufia2BattleWidescreenMargin(
            &battle, g_ppu, &margin_background)) {
        Lufia2MarginAssetApply(
            LUFIA2_MARGIN_SCENE_BATTLE, margin_background,
            s_present_pixels, (size_t)s_frame_width, SNES_HEIGHT,
            (unsigned)PPU_brightness(g_ppu));
    }

    if (s_hide_bottom_scanline) {
        SnesRecompFrameHideBottomRows(
            s_present_pixels, (size_t)s_frame_width * 4,
            (unsigned)s_frame_width, SNES_HEIGHT, 1u);
    }

    if (!include_rewind) {
        Lufia2BattleUiCompose(s_present_pixels, (unsigned)s_frame_width,
                              SNES_HEIGHT, authoritative);
        Lufia2MenuUiCompose(s_present_pixels, (unsigned)s_frame_width,
                           SNES_HEIGHT, authoritative);
    }

    if (authoritative && !include_rewind) {
        snes_rewind_note_framebuffer(
            (const uint32_t *)s_present_pixels,
            s_frame_width,
            SNES_HEIGHT);
    }
}

static void ComposeFrame(bool include_rewind) {
    ComposeFrom(s_pixels, include_rewind, true);
}

/* Display cadence: submit the composed picture. */
static bool SubmitFrame(bool include_rewind) {
    bool frame_presented = false;
    const SnesRecompOverlayFrame *overlay =
        BuildPresentationOverlay(include_rewind);
    const bool intro_world_requested =
        s_current_video_layout == LUFIA2_VIDEO_INTRO_MODE7;
    /* Only scenes the policy calls Mode 7 may be taken over. Otherwise the HD
     * path claims any capture that satisfies the supported subset and
     * suppresses the ordinary path for the whole scene. */
    const bool mode7_layout =
        s_current_video_layout == LUFIA2_VIDEO_INTRO_MODE7 ||
        s_current_video_layout == LUFIA2_VIDEO_WORLD_MAP;
    const bool hd_requested =
        mode7_layout && s_hd_mode7_scale != 0u &&
        snesrecomp_presenter_mode7_scale_supported(
            s_presenter, s_hd_mode7_scale);
    const bool substep_was_live = s_mode7_substep_live;

    s_mode7_substep_live = false;

    if (!intro_world_requested) {
        s_last_intro_world_status = LUFIA2_INTRO_WORLD_INVALID_ARGUMENT;
        s_intro_mode7_world_active_reported = false;
    }

    if (intro_world_requested || hd_requested) {
        SnesPpuFrameCapture capture;
        SnesRecompObjFrame obj;
        SnesRecompMode7HdFrame hd_frame;
        SnesPpuUnsupported support = SNES_PPU_UNSUPPORTED_RASTER_STATE;
        const SnesRecompMode7Line *render_lines = s_hd_mode7_lines;
        const SnesRecompMode7MapSource *map_source = NULL;
        bool semantic_ready = false;
        bool wants_obj = false;
        bool used_hd = false;

        memset(&obj, 0, sizeof obj);
        memset(&hd_frame, 0, sizeof hd_frame);
        if (Lufia2CapturePpuFrame(
                &capture, (unsigned)s_frame_width, (unsigned)g_ws_extra))
            support = snesrecomp_ppu_mode7_supports(&capture);
        if (support == SNES_PPU_SUPPORTED &&
            snesrecomp_ppu_mode7_compile_lines(
                &capture, s_hd_mode7_lines, SNES_HEIGHT)) {
            semantic_ready = true;
            /* A new Mode 7 scene must not pair with the last one's camera. */
            if (!substep_was_live)
                Lufia2Mode7SubstepStateChanged();
            s_mode7_substep_live = true;
            /* Spend the sub-pixel and sub-step remainders the guest keeps but
             * cannot publish, before the world lift reads the lines. */
            Lufia2Mode7SubstepRefine(&capture, s_hd_mode7_lines,
                                     SNES_HEIGHT);
            if (intro_world_requested) {
                const Lufia2IntroMode7WorldStatus world_status =
                    Lufia2IntroMode7WorldPrepare(
                        &capture, s_hd_mode7_lines, capture.visible_height,
                        s_intro_mode7_world_lines, SNES_HEIGHT,
                        &s_intro_mode7_world_source);
                if (world_status != s_last_intro_world_status) {
                    LUFIA2_LOG("[video] Intro full-world Mode 7: %s\n",
                               Lufia2IntroMode7WorldStatusName(world_status));
                    s_last_intro_world_status = world_status;
                }
                /* Without a verified world, keep rendering through the
                 * captured ring: it repeats at the far edges, but dropping the
                 * semantic renderer leaves no widescreen shadow at all. */
                if (world_status == LUFIA2_INTRO_WORLD_READY) {
                    render_lines = s_intro_mode7_world_lines;
                    map_source = &s_intro_mode7_world_source;
                }
            }
            for (unsigned i = 0; semantic_ready && i < capture.band_count;
                 i++) {
                if (!capture.bands[i].forced_blank &&
                    ((capture.bands[i].main_enable |
                      capture.bands[i].sub_enable) & 0x10u)) {
                    wants_obj = true;
                    break;
                }
            }
            obj.slivers = s_hd_mode7_obj_slivers;
            obj.capacity = SNESRECOMP_OBJ_MAX_SLIVERS;
            obj.line_priority = s_hd_mode7_obj_line_priority;
            obj.line_capacity = SNES_HEIGHT;
            if (semantic_ready && wants_obj &&
                !snesrecomp_ppu_obj_evaluate(&capture, &obj)) {
                semantic_ready = false;
                support = SNES_PPU_UNSUPPORTED_OBJ;
            }
        } else if (support == SNES_PPU_SUPPORTED) {
            support = SNES_PPU_UNSUPPORTED_RASTER_STATE;
        }

        if (semantic_ready && hd_requested) {
            hd_frame.capture = &capture;
            hd_frame.lines = render_lines;
            hd_frame.line_count = capture.visible_height;
            hd_frame.obj = wants_obj ? &obj : NULL;
            hd_frame.map_source = map_source;
            hd_frame.scale = s_hd_mode7_scale;
            hd_frame.filter_bg = s_hd_mode7_filter;
            hd_frame.interpolate_lines = s_hd_mode7_perspective;
            hd_frame.overlay = overlay;
            frame_presented = snesrecomp_presenter_present_mode7_hd(
                s_presenter, &hd_frame);
            used_hd = frame_presented;
            if (!frame_presented && !s_hd_mode7_present_error_reported) {
                fprintf(stderr,
                    "[video] HD Mode 7 presentation failed; using "
                    "native semantic fallback: %s\n",
                    snesrecomp_presenter_last_error(s_presenter));
                s_hd_mode7_present_error_reported = true;
            }
        }
        if (semantic_ready && intro_world_requested && !frame_presented) {
            frame_presented = PresentMode7Reference(
                &capture, render_lines, wants_obj ? &obj : NULL, map_source,
                overlay);
        }
        if (frame_presented && map_source &&
            !s_intro_mode7_world_active_reported) {
            LUFIA2_LOG(
                "[video] Intro full-world Mode 7: active (%s%s)\n",
                used_hd ? "HD " : "native ",
                used_hd ? Lufia2HdMode7ScaleName(s_hd_mode7_scale) : "1x");
            s_intro_mode7_world_active_reported = true;
        }
        if (hd_requested && support != s_hd_mode7_last_reject) {
            if (support != SNES_PPU_SUPPORTED) {
                fprintf(stderr,
                    "[video] HD Mode 7 fallback: %s\n",
                    snes_ppu_unsupported_text(support));
                if (support == SNES_PPU_UNSUPPORTED_COLOUR_MATH) {
                    for (unsigned i = 0; i < capture.band_count; i++) {
                        const SnesPpuRasterBand *band = &capture.bands[i];
                        if (!band->forced_blank && (band->cgwsel & 0x01u)) {
                            LUFIA2_LOG(
                                "[video] HD Mode 7 direct-colour band: "
                                "lines=%u..%u CGWSEL=$%02X "
                                "CGADSUB=$%02X TS=$%02X\n",
                                band->y_begin, band->y_end,
                                band->cgwsel, band->cgadsub,
                                band->sub_enable);
                            break;
                        }
                    }
                }
            }
            s_hd_mode7_last_reject = support;
        }
    }

    if (!frame_presented) {
        const SnesRecompVideoFrame frame = {
            .pixels = s_present_pixels,
            .pixel_format = SNESRECOMP_PIXEL_FORMAT_ARGB8888,
            .width = s_frame_width,
            .height = SNES_HEIGHT,
            .pitch = s_frame_width * 4,
            .overlay = overlay,
        };
        if (!snesrecomp_presenter_present(s_presenter, &frame)) {
            fprintf(stderr, "Present failed: %s\n",
                    snesrecomp_presenter_last_error(s_presenter));
            return false;
        }
    }
    snes_osd_present_done();
    s_frame_repeatable = !frame_presented;
    if (!frame_presented || mode7_layout) {
        /* A Mode 7 scene is meant to hold every frame. */
        s_present_stall = 0;
    } else if (++s_present_stall == 240u && !s_present_stall_reported) {
        s_present_stall_reported = true;
        LUFIA2_LOG(
            "[video] ordinary presentation idle for %u frames "
            "(layout=%s); the Mode 7 path is holding every frame\n",
            s_present_stall, Lufia2VideoLayoutName(s_current_video_layout));
    }

    if (s_window_resize_pending) {
        if (!snesrecomp_presenter_set_window_scale(
                s_presenter, s_current_window_scale)) {
            fprintf(stderr, "Window resize failed: %s\n",
                snesrecomp_presenter_last_error(s_presenter));
        }
        s_window_resize_pending = false;
    }
    return true;
}

static bool PresentFrame(bool include_rewind) {
    ComposeFrame(include_rewind);
    return SubmitFrame(include_rewind);
}

static int FramePpuFlags(void) {
    int flags = 0;
    if (g_config.new_renderer || g_ws_active)
        flags |= kPpuRenderFlags_NewRenderer;
    /* Keep the field sprite budget while its saved picture fades out. */
    if (g_config.no_sprite_limits ||
        s_current_video_layout == LUFIA2_VIDEO_REGULAR_MAP ||
        (s_video_handoff.holding && s_video_handoff.saved_scroll_tracks))
        flags |= kPpuRenderFlags_NoSpriteLimits;
    return flags;
}

/* Follow the window or screen, from 16:9 up to 21:9. */
static void MeasureDisplay(void) {
    int width = 0, height = 0, aspect_width, aspect_height;
    if (!snesrecomp_presenter_get_drawable_size(s_presenter, &width, &height) ||
        width <= 0 || height <= 0)
        return;
    SnesDisplayAspect_GetPixelAspect(
        SnesDisplayAspect_Clamp(g_config.display_aspect),
        &aspect_width, &aspect_height);
    const int64_t column = (int64_t)height * aspect_width;
    const int64_t twice_extra =
        (int64_t)width * SNES_HEIGHT * aspect_height - SNES_WIDTH * column;
    const int64_t extra = (twice_extra + column) / (2 * column);
    s_display_extra = extra < SNES_WIDE_EXTRA ? SNES_WIDE_EXTRA
        : extra > SNES_WIDE_EXTRA_MAX ? SNES_WIDE_EXTRA_MAX : (int)extra;
}

/* Painted scenes are no wider than their artwork, and at least 16:9. */
static void LimitFrameToArt(Lufia2MarginScene scene, uint8_t scene_id) {
    const int art = ((int)Lufia2MarginAssetWidth(scene, scene_id) - SNES_WIDTH) / 2;
    const int limit = art > SNES_WIDE_EXTRA ? art : SNES_WIDE_EXTRA;
    if (g_ws_extra > limit)
        SetFrameExtra(limit);
}

static void PrepareVideoFrame(void) {
    static int s_previous_width;
    g_ws_active = g_config.widescreen;
    if (g_ws_active)
        MeasureDisplay();
    SetFrameExtra(g_ws_active ? s_display_extra : 0);

    memset(s_pixels, 0,
        (size_t)s_frame_width * 4 * PPU_BUFFER_HEIGHT);

    Lufia2MapLoadFrame();

    const uint8_t *raster_rows = NULL;
    size_t raster_stride = 0;
    const bool raster_valid =
        Lufia2PpuRasterHistory(&raster_rows, &raster_stride);
    const Lufia2IntroMode7RasterDetail intro_raster =
        Lufia2InspectIntroMode7Raster(
            raster_rows, raster_stride, LUFIA2_PPU_VISIBLE_LINES,
            raster_valid);
    const Lufia2BattleState battle = Lufia2BattleInspect(g_ram);
    /* A scene's cached margins/effect pixels cannot cross Battle ownership.
       In particular the callback can change before the PPU picture is ready. */
    Lufia2BattleWidescreenHandoff(
        &s_video_handoff, &battle, s_current_video_layout);
    const Lufia2VideoObservation observation = {
        g_ram[0x05ac],
        Lufia2ResumePc(),
        intro_raster.classification,
        battle.active,
    };

    if (Lufia2IntroMode7Candidate(&observation) &&
        intro_raster.classification == LUFIA2_INTRO_RASTER_REJECTED) {
        const uint64_t signature =
            ((uint64_t)intro_raster.reason << 56) |
            ((uint64_t)(intro_raster.line & 0xffu) << 48) |
            ((uint64_t)intro_raster.bgmode << 24) |
            ((uint64_t)intro_raster.setini << 16) |
            ((uint64_t)intro_raster.main_enable << 8) |
            intro_raster.sub_enable;
        if (signature != s_last_intro_raster_reject_signature) {
            LUFIA2_LOG(
                "[video] Intro Mode 7 raster rejected: %s at line %u "
                "(INIDISP=$%02X BGMODE=$%02X SETINI=$%02X "
                "TM=$%02X TS=$%02X)\n",
                Lufia2IntroMode7RejectReasonName(intro_raster.reason),
                intro_raster.line,
                intro_raster.inidisp,
                intro_raster.bgmode,
                intro_raster.setini,
                intro_raster.main_enable,
                intro_raster.sub_enable);
            s_last_intro_raster_reject_signature = signature;
        }
    } else {
        s_last_intro_raster_reject_signature = UINT64_MAX;
    }

    /* PpuResetLayerPolicies() clears clamp, mirror, repeat and the window
       expansion, but not the widen mask, so a mask set for one scene
       survives into the next: the menu restricts the margins to BG2, and
       the Mode 7 overworld that follows is layer 0, which the stale mask
       then excludes from the margins entirely. Publish it per frame like
       every other policy; each branch sets its own afterwards. */
    if (g_ppu) {
        PpuSetWidescreenLayerMask(g_ppu, 0);
        /* Sticky as well; only the map UI margins set it. */
        PpuSetWidescreenBg3Widen(g_ppu, 0);
    }

    Lufia2VideoLayout layout =
        Lufia2SelectVideoLayoutObserved(
            g_ppu, g_ws_active, &observation);
    if (layout == LUFIA2_VIDEO_BLANK) {
        /* Nothing reaches the screen during a fade, so hold the last
           decision and keep preparing. The map source follows the
           player through the transition and the shadow stays keyed to
           the live camera, so the fade-in shows the destination room
           instead of whatever survived the blank. */
        layout = s_held_video_layout == LUFIA2_VIDEO_INTRO_MODE7 &&
                         !Lufia2IntroMode7Candidate(&observation)
                     ? LUFIA2_VIDEO_CENTERED
                     : s_held_video_layout;
    } else {
        s_held_video_layout = layout;
    }
    bool finalize_map_widescreen = false;
    Lufia2BattleEffectsPrepare(g_ppu, false, 0, 0);
    Lufia2MenuUiReset(g_ppu);
    switch (layout) {
    case LUFIA2_VIDEO_WORLD_MAP:
        Lufia2DeactivateMapWidescreen();
        PpuSetExtraSpace(g_ppu, (uint8_t)g_ws_extra);
        PpuSetWidescreenWindowExpansion(
            g_ppu,
            LUFIA2_WORLD_WINDOW_LAYER_MASK,
            LUFIA2_OUTDOOR_WINDOW_MASK);
        break;

    case LUFIA2_VIDEO_INTRO_MODE7:
        Lufia2DeactivateMapWidescreen();
        PpuSetExtraSpace(g_ppu, (uint8_t)g_ws_extra);
        PpuSetWidescreenLayerMask(g_ppu, LUFIA2_MODE7_LAYER_MASK);
        PpuSetWidescreenWindowExpansion(
            g_ppu,
            LUFIA2_WORLD_WINDOW_LAYER_MASK,
            LUFIA2_OUTDOOR_WINDOW_MASK);
        break;

    case LUFIA2_VIDEO_BATTLE:
        Lufia2DeactivateMapWidescreen();
        LimitFrameToArt(LUFIA2_MARGIN_SCENE_BATTLE, battle.background_id);
        if (Lufia2BattleEffectsPrepare(
                g_ppu, g_ws_active, (unsigned)s_frame_width, SNES_HEIGHT)) {
            PpuSetExtraSpace(g_ppu, (uint8_t)g_ws_extra);
            /* Extend scene crops; preserve finite name windows. */
            PpuSetWidescreenWindowExpansion(g_ppu, 0x3fu, 0x02u);
        } else {
            PpuSetExtraSpaceCentered(g_ppu, (uint8_t)g_ws_extra);
        }
        break;

    case LUFIA2_VIDEO_REGULAR_MAP:
        switch (Lufia2PrepareMapWidescreen(g_ppu, g_ws_extra)) {
        case LUFIA2_MAP_WIDESCREEN_ACTIVE:
            PpuSetExtraSpace(g_ppu, (uint8_t)g_ws_extra);
            PpuSetWidescreenLayerMask(g_ppu, LUFIA2_MAP_LAYER_MASK);
            /* No map data extends the backdrop; cycle its scanline. */
            PpuSetWidescreenLayerRepeat(
                g_ppu, LUFIA2_MAP_BACKDROP_LAYER_MASK);
            PpuSetWidescreenWindowExpansion(
                g_ppu,
                LUFIA2_MAP_WINDOW_LAYER_MASK,
                LUFIA2_OUTDOOR_WINDOW_MASK);
            Lufia2UiMarginsMap(g_ppu);
            finalize_map_widescreen = true;
            break;
        case LUFIA2_MAP_WIDESCREEN_LOADING:
            /* Keep the PPU on its safe 256-pixel path; presentation holds
               the previous wide edges until the new map is readable. */
            layout = LUFIA2_VIDEO_MAP_LOADING;
            PpuSetExtraSpaceCentered(g_ppu, (uint8_t)g_ws_extra);
            break;
        case LUFIA2_MAP_WIDESCREEN_DISABLED:
        default:
            layout = LUFIA2_VIDEO_CENTERED;
            PpuSetExtraSpaceCentered(g_ppu, (uint8_t)g_ws_extra);
            break;
        }
        break;

    case LUFIA2_VIDEO_MAP_LOADING:
        /* The live center stays on the safe path behind bridged margins. */
        PpuSetExtraSpaceCentered(g_ppu, (uint8_t)g_ws_extra);
        break;

    case LUFIA2_VIDEO_PATTERN_MENU:
        Lufia2DeactivateMapWidescreen();
        PpuSetExtraSpace(g_ppu, (uint8_t)g_ws_extra);
        PpuSetWidescreenLayerMask(
            g_ppu, LUFIA2_MENU_REPEAT_LAYER_MASK);
        PpuSetWidescreenLayerRepeat(
            g_ppu, LUFIA2_MENU_REPEAT_LAYER_MASK);
        PpuSetWidescreenLayerClamp(
            g_ppu, LUFIA2_MENU_CLAMP_LAYER_MASK);
        Lufia2UiMarginsMenu(g_ppu);
        /* The menu layout belongs to the windows of the other releases. */
        Lufia2MenuUiPrepare(g_ppu,
            g_config.widescreen != 0 && !Lufia2ProgramIsJapanese(),
            (unsigned)s_frame_width);
        break;

    case LUFIA2_VIDEO_CENTERED:
        Lufia2DeactivateMapWidescreen();
        if (Lufia2IntroWidescreenIsPainted(g_ppu, observation.runtime_map))
            LimitFrameToArt(LUFIA2_MARGIN_SCENE_INTRO, 0);
        if (Lufia2IntroWidescreenPrepare(
                g_ppu, observation.runtime_map,
                g_ws_extra > 0 ? (unsigned)g_ws_extra : 0u)) {
            break;
        }
        /* A blanked or reconfigured screen during a map load is the load,
           not an unsupported scene. */
        if (Lufia2MapLoadInProgress())
            layout = LUFIA2_VIDEO_MAP_LOADING;
        PpuSetExtraSpaceCentered(g_ppu, (uint8_t)g_ws_extra);
        break;

    case LUFIA2_VIDEO_BLANK:
    case LUFIA2_VIDEO_NATIVE:
    default:
        Lufia2DeactivateMapWidescreen();
        PpuSetExtraSpace(g_ppu, 0);
        break;
    }

    /* Before WsShadowFrame: the widescreen shadow reads through
       PpuRenderVram() too, so the credit has to be bound by now or the
       margins would be sampled from a different picture than the centre. */
    Lufia2SplashCreditPrepare(g_ppu);

    if (layout != LUFIA2_VIDEO_INTRO_MODE7)
        WsShadowFrame(g_ppu);
    if (finalize_map_widescreen)
        Lufia2FinalizeMapWidescreen(g_ppu, g_ws_extra);

    if (layout != LUFIA2_VIDEO_CENTERED)
        Lufia2IntroWidescreenRelease(g_ppu);

    s_current_video_layout = layout;
    if (s_frame_width != s_previous_width) {
        s_previous_width = s_frame_width;
        Lufia2VideoHandoffReset(&s_video_handoff);
        Lufia2InterpForget();
    }
    Lufia2VideoHandoffObserve(
        &s_video_handoff,
        VideoLayoutHandoffScene(layout),
        g_ppu && !PPU_forcedBlank(g_ppu)
            ? (uint8_t)PPU_brightness(g_ppu)
            : 0u,
        g_ppu && (g_ppu->mosaic & 0x03u)
            ? (uint8_t)PPU_mosaicSize(g_ppu)
            : 1u,
        g_ppu ? g_ppu->hScroll[0] : 0u,
        g_ppu ? g_ppu->vScroll[0] : 0u);

    if (layout != s_last_video_layout) {
        LUFIA2_LOG(
            "[video] layout: %s (%dx%d, PPU mode=%u, main=$%02X, "
            "sub=$%02X, tiles=$%04X, BG maps=%u/%u, "
            "scroll=%u,%u/%u,%u/%u,%u, map=$%02X, world=%u,%u)\n",
            Lufia2VideoLayoutName(layout),
            s_frame_width, SNES_HEIGHT,
            g_ppu ? (unsigned)PPU_mode(g_ppu) : 0,
            g_ppu ? (unsigned)g_ppu->screenEnabled[0] : 0,
            g_ppu ? (unsigned)g_ppu->screenEnabled[1] : 0,
            g_ppu ? (unsigned)g_ppu->bgTileAdr : 0,
            g_ppu ? (unsigned)(g_ppu->bgXsc[0] & 3) : 0,
            g_ppu ? (unsigned)(g_ppu->bgXsc[1] & 3) : 0,
            g_ppu ? (unsigned)g_ppu->hScroll[0] : 0,
            g_ppu ? (unsigned)g_ppu->vScroll[0] : 0,
            g_ppu ? (unsigned)g_ppu->hScroll[1] : 0,
            g_ppu ? (unsigned)g_ppu->vScroll[1] : 0,
            g_ppu ? (unsigned)g_ppu->hScroll[2] : 0,
            g_ppu ? (unsigned)g_ppu->vScroll[2] : 0,
            (unsigned)g_ram[0x05ac],
            (unsigned)(g_ram[0x0594] | (g_ram[0x0595] << 8)),
            (unsigned)(g_ram[0x0596] | (g_ram[0x0597] << 8)));
        s_last_video_layout = layout;
    }
}

static void ToggleFullscreen(void) {
    const bool requested = !s_fullscreen;
    if (!snesrecomp_presenter_set_fullscreen(
            s_presenter, requested)) {
        fprintf(stderr, "Fullscreen change failed: %s\n",
                snesrecomp_presenter_last_error(s_presenter));
        return;
    }
    s_fullscreen = requested;
    g_config.fullscreen = s_fullscreen ? 1 : 0;
    PersistInt("Graphics", "Fullscreen", g_config.fullscreen);
}

static void ResizeWindow(int delta) {
    int requested_scale = s_current_window_scale + delta;
    if (requested_scale < 1)
        requested_scale = 1;
    if (requested_scale > 10)
        requested_scale = 10;

    if (!snesrecomp_presenter_set_window_scale(
            s_presenter, requested_scale)) {
        fprintf(stderr, "Window resize failed: %s\n",
                snesrecomp_presenter_last_error(s_presenter));
        return;
    }

    s_current_window_scale = requested_scale;
    g_config.window_scale = (uint8)s_current_window_scale;
    WriteConfigFile("config.ini");
}

/* RtlReset needs an HLE sound player, so a reset loads the state after the
 * first frame. The game has read neither input nor saves by then. */
static uint8_t *s_power_on_state;
static size_t s_power_on_size;

static void KeepPowerOnState(void) {
    enum { CAPACITY = 1024 * 1024 };
    uint8_t *state = (uint8_t *)malloc(CAPACITY);
    if (!state)
        return;
    s_power_on_size = RtlSaveSnapshotToMemory(state, CAPACITY);
    if (s_power_on_size) {
        s_power_on_state = (uint8_t *)realloc(state, s_power_on_size);
        if (!s_power_on_state)
            s_power_on_state = state;
    } else {
        free(state);
    }
}

static void ResetConsole(void) {
    const size_t sram_size = g_sram_size > 0 ? (size_t)g_sram_size : 0u;
    uint8_t *sram = (uint8_t *)malloc(sram_size + 1u);
    if (!sram || !s_power_on_state) {
        free(sram);
        Lufia2OverlayUiPush("Reset unavailable", 1600);
        return;
    }
    memcpy(sram, g_sram, sram_size);
    if (!RtlLoadSnapshotFromMemory(s_power_on_state, s_power_on_size))
        fprintf(stderr, "[reset] the power-on state could not be loaded\n");
    memcpy(g_sram, sram, sram_size);
    free(sram);
}

static void HandleHostCommand(int cmd, bool pressed) {
    if (cmd == kKeys_Turbo) {
        if (s_turbo == pressed)
            return;
        s_turbo = pressed;
        RtlAudioSetFastForward(s_turbo);
        snes_osd_set_turbo(s_turbo ? 1 : 0);
        if (s_presenter &&
                snesrecomp_presenter_vsync_state(s_presenter) !=
                    SNESRECOMP_VSYNC_UNSUPPORTED &&
                !snesrecomp_presenter_set_vsync(s_presenter,
                    s_vsync_enabled && !s_turbo &&
                    !g_config.disable_frame_delay)) {
            fprintf(stderr, "[video] could not update VSync for turbo: %s\n",
                snesrecomp_presenter_last_error(s_presenter));
        }
        ResetPresentationTimeline();
        return;
    }

    if (!pressed)
        return;

    /* Slots are the save-state menu's alone; the F-key ranges are dead. */
    if (cmd >= kKeys_Load && cmd <= kKeys_Save_Last)
        return;

    switch (cmd) {
    case kKeys_Fullscreen:
        ToggleFullscreen();
        break;

    case kKeys_Reset:
        ResetConsole();
        break;

    case kKeys_Pause:
    case kKeys_PauseDimmed:
        s_paused = !s_paused;
        break;

    case kKeys_WindowBigger:
        ResizeWindow(+1);
        break;

    case kKeys_WindowSmaller:
        ResizeWindow(-1);
        break;

    case kKeys_VolumeUp:
    case kKeys_VolumeDown: {
        const int change = cmd == kKeys_VolumeUp ? 5 : -5;
        const int volume = SDL_clamp(SDL_GetAtomicInt(&s_volume_percent) + change, 0, 100);
        SDL_SetAtomicInt(&s_volume_percent, volume);
        fprintf(stderr, "[audio] volume %d%%\n", volume);
        Lufia2OverlayUiNoteVolume(volume);
        break;
    }

    case kKeys_DisplayPerf:
        snes_osd_toggle_fps();
        break;

    case kKeys_Rewind:
        s_menu_requested = MENU_REWIND;
        break;

    case kKeys_SaveStateMenu:
        s_menu_requested = MENU_SAVE_STATES;
        break;

    case kKeys_ToggleRenderer:
        g_config.new_renderer = !g_config.new_renderer;
        PersistInt("Graphics", "NewRenderer",
                   g_config.new_renderer ? 1 : 0);
        fprintf(stderr,
            "[video] PPU renderer: %s\n",
            g_config.new_renderer ? "new" : "legacy");
        break;

    case kKeys_ToggleWidescreen:
        g_config.widescreen = !g_config.widescreen;
        /* The saved frame was cut for the old canvas width. */
        Lufia2VideoHandoffReset(&s_video_handoff);
        PersistInt("Graphics", "Widescreen",
                   g_config.widescreen ? 1 : 0);
        s_window_resize_pending = true;
        fprintf(stderr, "[video] widescreen: %s\n",
            g_config.widescreen ? "enabled" : "disabled");
        break;

    default:
        break;
    }
}

static void HandleDeviceEvent(const SDL_Event *event) {
#if defined(__ANDROID__)
    if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
        ResetPresentationTimeline();
    } else if (event->type == SDL_EVENT_RENDER_DEVICE_RESET) {
        /* The GL context did not survive the background. */
        snesrecomp_presenter_destroy(s_presenter);
        s_presenter = NULL;
        if (!InitVideo())
            g_fail = true;
    }
#endif
    if (event->type == SDL_EVENT_GAMEPAD_ADDED && !s_gamepad) {
        TryOpenFirstGamepad();
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED && s_gamepad &&
               SDL_GetGamepadID(s_gamepad) == event->gdevice.which) {
        SDL_CloseGamepad(s_gamepad);
        s_gamepad = NULL;
        TryOpenFirstGamepad();
    }
}

static bool HandleEvents(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT)
            return false;

        if (Lufia2AchievementShortcut(&e, s_gamepad)) {
            s_menu_requested = MENU_ACHIEVEMENTS;
            continue;
        }

        if (e.type == SDL_EVENT_KEY_DOWN ||
            e.type == SDL_EVENT_KEY_UP) {
            const bool down = e.type == SDL_EVENT_KEY_DOWN;
#ifdef LUFIA2_ENABLE_BRIDGE_AUDIT
            if (e.key.key == SDLK_F9 && (e.key.mod & SDL_KMOD_CTRL) &&
                    (e.key.mod & SDL_KMOD_SHIFT)) {
                if (down && !e.key.repeat) L2BAToggle();
                continue;
            }
#endif
#ifdef LUFIA2_ENABLE_GAMEPLAY_CAPTURE
            if (e.key.key == SDLK_F10 && (e.key.mod & SDL_KMOD_CTRL) &&
                    (e.key.mod & SDL_KMOD_SHIFT)) {
                if (down && !e.key.repeat) L2CaptureToggle();
                continue;
            }
#endif
            if (down && !e.key.repeat &&
                e.key.key == SDLK_ESCAPE) {
                return false;
            }

            const int cmd =
                FindCmdForSdlKey(e.key.key, e.key.mod);
            if (!e.key.repeat)
                HandleHostCommand(cmd, down);
        }

        HandleDeviceEvent(&e);
    }

#if defined(__ANDROID__)
    static bool turbo_held;
    if (turbo_held != Lufia2AndroidTurboHeld()) {
        turbo_held = !turbo_held;
        HandleHostCommand(kKeys_Turbo, turbo_held);
    }
    if (Lufia2AndroidTakeMenuTap())
        s_menu_requested = MENU_SAVE_STATES;
#endif

    return true;
}

#if defined(__ANDROID__)
/* The system may end the process at any time after this event. */
static bool SDLCALL SaveBeforeBackground(void *context, SDL_Event *event) {
    (void)context;
    if (event->type == SDL_EVENT_DID_ENTER_BACKGROUND)
        RtlWriteSram();
    return true;
}
#endif

static void InvalidateDerivedHostState(bool reset_rewind) {
    if (s_audio_stream)
        (void)SDL_ClearAudioStream(s_audio_stream);
    /* The picture being paced no longer exists. */
    s_frame_repeatable = false;
    ResetPresentationTimeline();
    Lufia2MapLoadStateChanged();
    Lufia2BattleUiReset();
    Lufia2MapWidescreenStateChanged();
    Lufia2Mode7SubstepStateChanged();
    Lufia2IntroMode7WorldStateChanged();
    s_last_video_layout = LUFIA2_VIDEO_LAYOUT_COUNT;
    s_held_video_layout = LUFIA2_VIDEO_CENTERED;
    s_current_video_layout = LUFIA2_VIDEO_CENTERED;
    Lufia2VideoHandoffReset(&s_video_handoff);
    s_last_intro_raster_reject_signature = UINT64_MAX;
    Lufia2IntroWidescreenRelease(g_ppu);
    s_hd_mode7_last_reject = SNES_PPU_SUPPORTED;
    s_hd_mode7_present_error_reported = false;
    s_last_intro_world_status = LUFIA2_INTRO_WORLD_INVALID_ARGUMENT;
    s_intro_mode7_world_active_reported = false;
    s_present_stall = 0;
    if (reset_rewind) {
        snes_rewind_shutdown();
        snes_rewind_configure();
    }
}

static bool s_msu_armed;

static struct {
    char directory[1024];
    FILE *inputs;
    FILE *hashes;
    uint64_t movie_id;
    uint64_t frames;
    uint64_t generation;
    bool recording;
    uint32_t run_buttons;
    unsigned run_length;
} s_movie;

enum {
    kMovieFlushFrames = 600,
    kMovieResumeFrames = 18000
};

static void MoviePath(char *path, size_t size, const char *name) {
    snprintf(path, size, "%s/%s", s_movie.directory, name);
}

static bool MovieTruncateFile(FILE *file, uint64_t size) {
    if (fflush(file) != 0)
        return false;
#if defined(_WIN32)
    const bool ok = _chsize_s(_fileno(file), (long long)size) == 0;
#else
    const bool ok = ftruncate(fileno(file), (off_t)size) == 0;
#endif
    return ok && fseek(file, 0, SEEK_END) == 0;
}

static uint64_t MovieWramHash(void) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < sizeof g_ram; ++i)
        hash = (hash ^ g_ram[i]) * UINT64_C(0x100000001b3);
    return hash;
}

static void MovieUpdateMark(void) {
    const Lufia2MovieMark mark = {
        s_movie.recording ? s_movie.movie_id : 0u,
        s_movie.recording ? s_movie.frames : 0u
    };
    Lufia2SetMovieMark(mark);
}

static bool MovieFlushRun(void) {
    if (!s_movie.run_length)
        return true;
    const bool ok = fprintf(s_movie.inputs, "%u %x\n",
        s_movie.run_length, (unsigned)s_movie.run_buttons) > 0;
    s_movie.run_length = 0;
    return ok;
}

static bool MovieFlush(void) {
    bool ok = MovieFlushRun();
    ok = fflush(s_movie.inputs) == 0 && ok;
    return fflush(s_movie.hashes) == 0 && ok;
}

static void MoviePause(const char *reason) {
    if (!s_movie.recording)
        return;
    if (!MovieFlush())
        reason = "cannot write the recording";
    s_movie.recording = false;
    MovieUpdateMark();
    fprintf(stderr, "[record] paused at frame %llu: %s\n",
        (unsigned long long)s_movie.frames, reason);
    Lufia2OverlayUiPush("Input recording paused", 2400);
}

static bool MovieReadHash(uint64_t frame, uint64_t *hash) {
    uint8_t bytes[8];
    if (fflush(s_movie.hashes) != 0 ||
        fseek(s_movie.hashes, (long)((frame - 1u) * 8u), SEEK_SET) != 0 ||
        fread(bytes, 1, sizeof bytes, s_movie.hashes) != sizeof bytes ||
        fseek(s_movie.hashes, 0, SEEK_END) != 0)
        return false;
    *hash = 0;
    for (unsigned i = 0; i < 8u; ++i)
        *hash |= (uint64_t)bytes[i] << (8u * i);
    return true;
}

static bool MovieTruncate(uint64_t frame) {
    char line[64];
    uint64_t start = 0;
    long offset;
    unsigned length = 0, buttons = 0;
    bool partial_run = false;
    if (!MovieFlushRun() || fflush(s_movie.inputs) != 0 ||
        fseek(s_movie.inputs, 0, SEEK_SET) != 0)
        return false;
    for (;;) {
        offset = ftell(s_movie.inputs);
        if (start == frame)
            break;
        if (!fgets(line, sizeof line, s_movie.inputs) || !strchr(line, '\n') ||
            sscanf(line, "%u %x", &length, &buttons) != 2 || !length)
            return false;
        if (start + length >= frame) {
            partial_run = true;
            break;
        }
        start += length;
    }
    if (offset < 0 ||
        !MovieTruncateFile(s_movie.inputs, (uint64_t)offset) ||
        !MovieTruncateFile(s_movie.hashes, frame * 8u))
        return false;
    s_movie.run_buttons = buttons;
    s_movie.run_length = partial_run ? (unsigned)(frame - start) : 0u;
    s_movie.frames = frame;
    return true;
}

static void MovieWriteResume(void) {
    char path[1100], temporary[1100];
    if (!s_movie.recording || !MovieFlush())
        return;
    MoviePath(path, sizeof path, "resume.sav");
    MoviePath(temporary, sizeof temporary, "resume.sav.tmp");
    if (!RtlSaveSnapshot(temporary)) {
        fprintf(stderr, "[record] cannot write %s\n", temporary);
        return;
    }
    remove(path);
    if (rename(temporary, path) != 0)
        fprintf(stderr, "[record] cannot replace %s\n", path);
}

static void MovieStateLoaded(void) {
    const Lufia2MovieMark mark = Lufia2LoadedMovieMark();
    uint64_t expected;
    const bool ours = mark.movie_id == s_movie.movie_id &&
        mark.frame > 0u && mark.frame <= s_movie.frames &&
        MovieReadHash(mark.frame, &expected) && expected == MovieWramHash();
    if (!ours) {
        if (s_movie.recording)
            MoviePause("state is not part of this recording");
        else
            Lufia2OverlayUiPush("State is not part of the input recording", 2400);
        return;
    }
    const bool was_recording = s_movie.recording;
    s_movie.recording = false;
    if (!MovieTruncate(mark.frame)) {
        fprintf(stderr, "[record] cannot rewind the recording to frame %llu\n",
            (unsigned long long)mark.frame);
        Lufia2OverlayUiPush("Input recording paused", 2400);
        MovieUpdateMark();
        return;
    }
    s_movie.recording = true;
    MovieUpdateMark();
    fprintf(stderr, "[record] continuing at frame %llu\n",
        (unsigned long long)mark.frame);
    if (!was_recording)
        Lufia2OverlayUiPush("Input recording continues", 2400);
}

static bool MovieCreate(void) {
    char path[1100];
    FILE *file;
    if (g_ws_active) {
        fprintf(stderr, "[record] turn Widescreen off to record input\n");
        Lufia2OverlayUiPush("Turn Widescreen off to record input", 4000);
        return false;
    }
    uint64_t seed = (uint64_t)time(NULL) ^ SDL_GetPerformanceCounter() ^
        (uint64_t)(uintptr_t)&seed;
    seed += UINT64_C(0x9e3779b97f4a7c15);
    seed = (seed ^ (seed >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    seed = (seed ^ (seed >> 27)) * UINT64_C(0x94d049bb133111eb);
    s_movie.movie_id = (seed ^ (seed >> 31)) | 1u;

    MoviePath(path, sizeof path, "movie.srm");
    if (!(file = fopen(path, "wb")))
        return false;
    const size_t size = g_sram_size > 0 ? (size_t)g_sram_size : 0u;
    bool ok = fwrite(g_sram, 1, size, file) == size;
    ok = fclose(file) == 0 && ok;
    MoviePath(path, sizeof path, "movie.id");
    if (!ok || !(file = fopen(path, "w")))
        return false;
    ok = fprintf(file, "%016llx\n", (unsigned long long)s_movie.movie_id) > 0;
    ok = fclose(file) == 0 && ok;
    MoviePath(path, sizeof path, "movie.txt");
    s_movie.inputs = ok ? fopen(path, "w+b") : NULL;
    MoviePath(path, sizeof path, "movie.wram");
    s_movie.hashes = s_movie.inputs ? fopen(path, "w+b") : NULL;
    if (!s_movie.hashes)
        return false;
    s_movie.recording = true;
    MovieUpdateMark();
    fprintf(stderr, "[record] new recording %016llx in %s\n",
        (unsigned long long)s_movie.movie_id, s_movie.directory);
    return true;
}

static bool MovieOpen(FILE *id_file) {
    char path[1100];
    unsigned long long movie_id = 0;
    const bool read = fscanf(id_file, "%llx", &movie_id) == 1 && movie_id;
    fclose(id_file);
    if (!read)
        return false;
    s_movie.movie_id = movie_id;
    MoviePath(path, sizeof path, "movie.txt");
    s_movie.inputs = fopen(path, "r+b");
    MoviePath(path, sizeof path, "movie.wram");
    s_movie.hashes = s_movie.inputs ? fopen(path, "r+b") : NULL;
    if (!s_movie.hashes || fseek(s_movie.hashes, 0, SEEK_END) != 0)
        return false;
    /* An unclean exit can leave one file ahead of the other. */
    const uint64_t hashed_frames = (uint64_t)ftell(s_movie.hashes) / 8u;
    if (!MovieTruncate(hashed_frames)) {
        uint64_t logged_frames = 0;
        unsigned length, buttons;
        char line[64];
        fseek(s_movie.inputs, 0, SEEK_SET);
        while (fgets(line, sizeof line, s_movie.inputs) && strchr(line, '\n') &&
               sscanf(line, "%u %x", &length, &buttons) == 2 && length)
            logged_frames += length;
        if (!MovieTruncate(logged_frames))
            return false;
    }
    MovieUpdateMark();
    fprintf(stderr, "[record] recording %016llx has %llu frames\n",
        movie_id, (unsigned long long)s_movie.frames);

    MoviePath(path, sizeof path, "resume.sav");
    s_movie.generation = RtlStateGeneration();
    if (!RtlLoadSnapshot(path)) {
        fprintf(stderr, "[record] no usable %s\n", path);
        Lufia2OverlayUiPush("Load a state from the input recording", 4000);
    }
    return true;
}

static void MovieStart(const char *directory) {
    char path[1100];
    /* The MSU driver changes APU RAM, which a replay does not reproduce. */
    if (s_msu_armed) {
        fprintf(stderr, "[record] turn MSU-1 off to record input\n");
        Lufia2OverlayUiPush("Turn MSU-1 off to record input", 4000);
        return;
    }
    snprintf(s_movie.directory, sizeof s_movie.directory, "%s", directory);
    s_movie.generation = RtlStateGeneration();
    MoviePath(path, sizeof path, "movie.id");
    FILE *id_file = fopen(path, "r");
    if (id_file ? MovieOpen(id_file) : MovieCreate())
        return;
    if (s_movie.inputs) fclose(s_movie.inputs);
    if (s_movie.hashes) fclose(s_movie.hashes);
    s_movie.inputs = s_movie.hashes = NULL;
    s_movie.recording = false;
    MovieUpdateMark();
    fprintf(stderr, "[record] cannot use %s; not recording\n", directory);
}

static void MovieBeforeFrame(uint32_t input) {
    if (!s_movie.inputs)
        return;
    if (RtlStateGeneration() != s_movie.generation) {
        s_movie.generation = RtlStateGeneration();
        MovieStateLoaded();
    }
    if (!s_movie.recording)
        return;
    if (g_ws_active) {
        MoviePause("widescreen is on");
        return;
    }
    if (s_movie.run_length && input == s_movie.run_buttons) {
        ++s_movie.run_length;
        return;
    }
    if (!MovieFlushRun()) {
        MoviePause("cannot write inputs");
        return;
    }
    s_movie.run_buttons = input;
    s_movie.run_length = 1;
}

static void MovieAfterFrame(void) {
    if (!s_movie.recording)
        return;
    const uint64_t hash = MovieWramHash();
    uint8_t bytes[8];
    for (unsigned i = 0; i < 8u; ++i)
        bytes[i] = (uint8_t)(hash >> (8u * i));
    if (fwrite(bytes, 1, sizeof bytes, s_movie.hashes) != sizeof bytes) {
        MoviePause("cannot write WRAM hashes");
        return;
    }
    ++s_movie.frames;
    MovieUpdateMark();
    if (s_movie.frames % kMovieResumeFrames == 0u)
        MovieWriteResume();
    else if (s_movie.frames % kMovieFlushFrames == 0u && !MovieFlush())
        MoviePause("cannot write the recording");
}

static void MovieStop(void) {
    if (!s_movie.inputs)
        return;
    MovieWriteResume();
    bool ok = MovieFlushRun();
    ok = fclose(s_movie.inputs) == 0 && ok;
    ok = fclose(s_movie.hashes) == 0 && ok;
    s_movie.inputs = s_movie.hashes = NULL;
    fprintf(stderr, "[record] closed at frame %llu%s\n",
        (unsigned long long)s_movie.frames, ok ? "" : ", WRITE FAILED");
}

static void ObserveStateGeneration(bool reset_rewind) {
    const uint64_t generation = RtlStateGeneration();
    if (generation == s_state_generation)
        return;
    InvalidateDerivedHostState(reset_rewind);
    s_state_generation = generation;
}

static bool PresentFrozenRewind(void) {
    const SnesRecompOverlayFrame *overlay =
        BuildPresentationOverlay(true);
    const SnesRecompVideoFrame frame = {
        .pixels = s_present_pixels,
        .pixel_format = SNESRECOMP_PIXEL_FORMAT_ARGB8888,
        .width = s_frame_width,
        .height = SNES_HEIGHT,
        .pitch = s_frame_width * 4,
        .overlay = overlay,
    };
    if (!snesrecomp_presenter_present(s_presenter, &frame)) {
        fprintf(stderr, "Rewind present failed: %s\n",
            snesrecomp_presenter_last_error(s_presenter));
        return false;
    }
    snes_osd_present_done();
    return true;
}

static bool PresentFrozenMenu(void) {
    const SnesRecompOverlayFrame *overlay =
        BuildPresentationOverlay(false);
    const SnesRecompVideoFrame frame = {
        .pixels = s_present_pixels,
        .pixel_format = SNESRECOMP_PIXEL_FORMAT_ARGB8888,
        .width = s_frame_width,
        .height = SNES_HEIGHT,
        .pitch = s_frame_width * 4,
        .overlay = overlay,
    };
    if (!snesrecomp_presenter_present(s_presenter, &frame)) {
        fprintf(stderr, "Overlay present failed: %s\n",
            snesrecomp_presenter_last_error(s_presenter));
        return false;
    }
    snes_osd_present_done();
    return true;
}

static bool RunMenuLoop(MenuRequest menu) {
    const bool achievements = menu == MENU_ACHIEVEMENTS;
    bool running = true;
    bool closing = false;
    int repeat_direction = 0;
    uint64_t next_repeat = 0;
    uint32_t previous = ReadKeyboardInput() | ReadGamepadInput();

    HandleHostCommand(kKeys_Turbo, false);
    while (!closing) {
        Lufia2AchievementsIdle();
        SDL_Event e;
        while (!closing && SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                running = false;
                closing = true;
            } else if (achievements) {
                closing = Lufia2AchievementShortcut(&e, s_gamepad) ||
                    (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key == SDLK_ESCAPE);
            } else if (e.type == SDL_EVENT_KEY_DOWN) {
                Lufia2SavestateMenuHandleKey((int)e.key.key, e.key.repeat);
                closing = !Lufia2SavestateMenuIsOpen();
            }
            HandleDeviceEvent(&e);
        }
#if defined(__ANDROID__)
        closing = closing || Lufia2AndroidTakeMenuTap();
#endif
        if (closing)
            break;

        uint32_t input = ReadKeyboardInput() | ReadGamepadInput();
        if (achievements) {
            const uint8_t *keys = snesrecomp_sdl_get_keyboard_state();
            if (KeyDown(keys, SDL_SCANCODE_UP)) input |= PAD_UP;
            if (KeyDown(keys, SDL_SCANCODE_DOWN)) input |= PAD_DOWN;
        }
        const int direction = (input & PAD_UP) ? -1 : (input & PAD_DOWN) ? 1 : 0;
        const uint64_t now = SDL_GetTicks();
        int move = 0;
        if (direction && (direction != repeat_direction || now >= next_repeat)) {
            move = direction;
            next_repeat = now + (direction == repeat_direction ? 90 : 350);
        }
        repeat_direction = direction;

        if (achievements) {
            if ((input & ~previous) & PAD_B)
                break;
            if (move)
                Lufia2AchievementMenuMove(move);
        } else {
            Lufia2SavestateMenuPollNav(input, move);
            if (!Lufia2SavestateMenuIsOpen())
                break;
        }
        previous = input;
        if (!PresentFrozenMenu()) {
            running = false;
            break;
        }
        SDL_Delay(8);
    }

    if (achievements)
        Lufia2AchievementMenuClose();
    else
        Lufia2SavestateMenuClose();
    const uint32_t held = ReadKeyboardInput() | ReadGamepadInput();
    s_input_release_mask |= held;
    Lufia2SavestateMenuGesturePressed(held);
    RewindGesturePressed();
    ObserveStateGeneration(true);
    ResetPresentationTimeline();
    return running && (!s_paused || PresentFrozenMenu());
}

static bool RunRewindLoop(void) {
    bool running = true;
    uint32_t previous_pad = ReadGamepadInput();
    uint64_t next_repeat = 0;
    uint32_t repeat_direction = 0;

    while (running && snes_rewind_is_open()) {
        Lufia2AchievementsIdle();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                running = false;
                snes_rewind_close();
            } else if (e.type == SDL_EVENT_KEY_DOWN) {
                if (e.key.key == SDLK_LEFT)
                    snes_rewind_step(-1);
                else if (e.key.key == SDLK_RIGHT)
                    snes_rewind_step(+1);
                else if (e.key.key == SDLK_RETURN ||
                         e.key.key == SDLK_SPACE)
                    snes_rewind_commit();
                else if (e.key.key == SDLK_ESCAPE)
                    snes_rewind_close();
            }
            HandleDeviceEvent(&e);
        }

        const uint32_t pad = ReadGamepadInput();
        const uint32_t pressed = pad & ~previous_pad;
        if (pressed & PAD_A)
            snes_rewind_commit();
        if (pressed & PAD_B)
            snes_rewind_close();

        const uint32_t direction = pad & (PAD_LEFT | PAD_RIGHT);
        const uint64_t now = SDL_GetTicks();
        if (direction == PAD_LEFT || direction == PAD_RIGHT) {
            if (direction != repeat_direction) {
                snes_rewind_step(direction == PAD_LEFT ? -1 : +1);
                repeat_direction = direction;
                next_repeat = now + 250u;
            } else if (now >= next_repeat) {
                snes_rewind_step(direction == PAD_LEFT ? -1 : +1);
                next_repeat = now + 80u;
            }
        } else {
            repeat_direction = 0;
        }
        previous_pad = pad;

        if (snes_rewind_is_open() && !PresentFrozenRewind()) {
            running = false;
            snes_rewind_close();
        }
        SDL_Delay(8);
    }

    s_input_release_mask |= ReadKeyboardInput() | ReadGamepadInput();
    ObserveStateGeneration(false);
    return running;
}

static void UpdatePerfTitle(void) {
    if (!s_display_perf || !s_presenter)
        return;

    s_perf_frames++;
    const uint64_t now = SDL_GetTicks();

    if (s_perf_last_ms == 0)
        s_perf_last_ms = now;

    const uint64_t elapsed = now - s_perf_last_ms;
    if (elapsed >= 1000) {
        const double fps =
            (double)s_perf_frames * 1000.0 / (double)elapsed;
        char title[256];
        snprintf(title, sizeof(title),
            "Lufia II: Rise of the Sinistrals (Recompiled) — %.1f FPS",
            fps);
        if (!snesrecomp_presenter_set_window_title(
                s_presenter, title)) {
            fprintf(stderr, "Window title update failed: %s\n",
                    snesrecomp_presenter_last_error(s_presenter));
        }
        s_perf_frames = 0;
        s_perf_last_ms = now;
    }
}

static void ShutdownDesktop(void) {
    L2CaptureShutdown();
    Lufia2OverlayUiShutdown();
    if (s_audio_stream) {
        SDL_PauseAudioStreamDevice(s_audio_stream);
        SDL_DestroyAudioStream(s_audio_stream);
        s_audio_stream = NULL;
    }

    free(s_audio_scratch);
    s_audio_scratch = NULL;
    s_audio_scratch_size = 0;

    if (s_gamepad) {
        SDL_CloseGamepad(s_gamepad);
        s_gamepad = NULL;
    }

    snesrecomp_presenter_destroy(s_presenter);
    s_presenter = NULL;

    LufiaDesktopDestroyAudioMutex();
    SDL_Quit();
}

int main(int argc, char **argv) {
    char rom_path[1024];
    rom_path[0] = '\0';

    /* Register early so Tier-2 reporting has the game identity. */
    RtlRegisterGame(&kLufia2GameInfo);
    Lufia2ReportBuildIdentity();

#ifdef LUFIA2_ENABLE_GAMEPLAY_CAPTURE
    host_report_init("lufia2", "desktop-gameplay-capture1");
    fprintf(stderr, "[gameplay-capture] ready; Ctrl+Shift+F10 starts/stops; original execution unchanged\n");
#else
#ifdef LUFIA2_ENABLE_NATIVE_WAIT
    host_report_init("lufia2", "desktop-native-wait-step1");
#elif defined(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD)
    host_report_init("lufia2", "desktop-frame-wait-native-dma-step1");
#elif defined(LUFIA2_ENABLE_ACTOR_EARLY_RETURN)
    host_report_init("lufia2", "desktop-actor-d508-step1");
#else
    host_report_init("lufia2", "desktop-v2-launcher");
#endif
#endif

    atexit(Lufia2AchievementsShutdown);
    if (!ResolveRomWithLauncher(
            argc, argv, rom_path, sizeof(rom_path))) {
        return 0;
    }


    s_player1_source = g_config.enable_gamepad[0]
        ? PLAYER_INPUT_GAMEPAD
        : PLAYER_INPUT_KEYBOARD;
    s_display_perf = g_config.display_perf_title;

    uint8_t *rom_data = NULL;
    uint32_t rom_size = 0;
    if (!LoadGameImage(rom_path, sizeof(rom_path), &rom_data, &rom_size))
        return 1;
    const bool japanese = IsGameData(rom_path) && Lufia2LanguageIsJapanese();
    const char *source_language = Lufia2LanguageSelected();
    Lufia2SelectJapaneseProgram(japanese);
    /* Its saves have another layout. */
    if (japanese)
        RtlSetSaveRoot(LUFIA2_JAPANESE_SAVES);
    /* Files of a European ROM are not complete without a language. */
    if (japanese) {
        /* The image is whole. */
    } else if (Lufia2LanguageSelected()[0] ||
        (IsGameData(rom_path) && !Lufia2LanguageAvailable(""))) {
        char language[128];
        snprintf(language, sizeof(language),
                 LUFIA2_GAME_DATA_DIRECTORY "/text-%s.dat",
                 Lufia2LanguageSelected());
        if (!Lufia2GameDataApplyLanguage(language, &rom_data, &rom_size)) {
            if (!Lufia2LanguageAvailable(""))
                return 1;
            Lufia2LanguageSelect("");
            source_language = "";
        }
    }
    const Lufia2FruePatch frue = Lufia2FrueEnabled()
        ? Lufia2GameDataApplyFrue(LUFIA2_GAME_DATA_DIRECTORY, &rom_data, &rom_size)
        : LUFIA2_FRUE_NONE;
    if (Lufia2FrueEnabled() && !frue) {
        const char *help = "Select US ROM next to Frue Lufia in the launcher. "
                           "If the patch is damaged, install it again.";
        fprintf(stderr, "[frue-lufia] %s\n", help);
        if (!getenv("SNESRECOMP_NO_LAUNCHER"))
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Frue Lufia", help, NULL);
        free(rom_data);
        return 1;
    }

    {
        Lufia2UiPanelAsset rom_panel = {0};
        if (!Lufia2UiAssetsExtract(rom_data, rom_size, &rom_panel)) {
            fprintf(stderr,
                    "[Lufia2 UI] ROM panel extraction failed; "
                    "the neutral fallback remains available.\n");
        } else if (!Lufia2OverlayUiInstallRomPanel(&rom_panel)) {
            fprintf(stderr,
                    "[Lufia2 UI] Could not install the ROM panel; "
                    "the neutral fallback remains available.\n");
        }
        Lufia2UiAssetsDestroy(&rom_panel);
    }
    Lufia2IntroMode7WorldInit(rom_data, rom_size);
    InitPresentationOverrides(rom_data, rom_size);
    if (!Lufia2MapNamesInit(rom_data, rom_size) && !japanese)
        fprintf(stderr, "[savestate] map names unavailable; ids only.\n");

    snesrecomp_rom_cache_write(rom_path);

    /* RtlRegisterGame already ran msu1_init() against an empty
     * environment, so re-run it once the pack is known. */
    {
        SnesRecompMsuRequest msu;
        memset(&msu, 0, sizeof(msu));
        msu.ini_path = "config.ini";
        msu.driver_present = true;
        const SnesRecompMsuStatus *m = snesrecomp_msu_resolve(&msu);
        fprintf(stderr, "[msu] directory: %s\n", m->directory);
        if (m->pack_found)
            fprintf(stderr, "[msu] pack: base=%s tracks=%d\n",
                    m->pack_base, m->track_count);
        else
            fprintf(stderr, "[msu] pack: none\n");
        fprintf(stderr, "[msu] runtime: %s; %s\n",
                m->armed ? "enabled" : "inactive", m->reason);
        s_msu_armed = m->armed;
        if (m->armed) {
            msu1_init();
            Lufia2MsuDriverInstall();
        }
    }

#if defined(LUFIA2_ENABLE_NATIVE_SPC)
    fprintf(stderr, "[spc] driver: %s\n",
            Lufia2SpcNativeInstall() ? "decompiled" : "interpreted");
#endif

    fprintf(stderr,
        "Lufia II SNESRecomp Desktop v2\n"
        "--------------------------------\n"
        "ROM:      %s\n"
        "Bytes:    %u\n"
        "Launcher: recomp-ui / SNES profile\n",
        rom_path, (unsigned)rom_size);

    if (!snesrecomp_sdl_init(
            SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        Lufia2OverlayUiShutdown();
        free(rom_data);
        return 1;
    }

    if (!LufiaDesktopCreateAudioMutex()) {
        fprintf(stderr, "SDL_CreateMutex failed: %s\n", SDL_GetError());
        SDL_Quit();
        Lufia2OverlayUiShutdown();
        free(rom_data);
        return 1;
    }

    /* Apply bindings changed in the launcher. */
    recompui_keybinds_init(NULL);

    Lufia2MapLoadInstallHooks();
    Lufia2SpriteVisibilityInstall();
    Lufia2EquipNamesInstall();
    Lufia2PlayTimeInstall();
    Lufia2PartyLimitsInstall();
    Lufia2SpellPriceInstall();
    /* The Japanese release has the right target there. */
    if (!japanese && !Lufia2SoundMenuInstall(rom_data, rom_size))
        fprintf(stderr, "[sound-menu] unsupported ROM; fix inactive\n");
    Lufia2DropTextInstall();
    Lufia2CaveEggsInstall();
    Lufia2CaveStairsInstall();
    Lufia2PortRoutinesInstall(rom_data, rom_size);
    if (frue)
        Lufia2FrueRoutinesInstall(frue == LUFIA2_FRUE_81);

    Snes *snes = SnesInit(rom_data, (int)rom_size);
    if (!snes) {
        fprintf(stderr, "SnesInit failed.\n");
        free(rom_data);
        ShutdownDesktop();
        return 1;
    }

#if defined(LUFIA2_HAVE_APU_CLOCK_STATE)
    RtlEnableExtendedFrameTiming();
#endif

    RtlEnsureSaveDir();
    RtlReadSram();

    memset(s_pixels, 0, sizeof(s_pixels));

    if (!InitVideo()) {
        snes_free(snes);
        free(rom_data);
        ShutdownDesktop();
        return 1;
    }

    if (!InitAudio(rom_data, rom_size)) {
        fprintf(stderr,
            "[audio] continuing without host playback; "
            "emulated APU still runs.\n");
    }

    TryOpenFirstGamepad();
#if defined(__ANDROID__)
    SDL_AddEventWatch(SaveBeforeBackground, NULL);
    Lufia2AndroidSetGameRunning(true);
#endif

    Lufia2AchievementsStart(source_language, Lufia2GameDataUsesUSBase(), frue, g_ram, g_sram,
                            g_sram_size > 0 ? (size_t)g_sram_size : 0, Lufia2OverlayUiPush);
    snes_rewind_configure();
    Lufia2SavestateMenuInstall();
    {
        const char *osd_fps = getenv("SNESRECOMP_OSD_FPS");
        if (osd_fps && atoi(osd_fps) != 0) {
            snes_osd_set_fps_visible(1);
        }
    }
    s_state_generation = RtlStateGeneration();
    {
        const char *record_directory = getenv("SNESRECOMP_RECORD_INPUT");
        if (record_directory && *record_directory)
            MovieStart(record_directory);
    }

    fprintf(stderr,
        "[desktop] entering main loop\n"
        "[desktop] use --launcher to force the launcher on the next start\n");

    bool running = true;
    uint32_t frame_counter = 0;

    /* Allow the set to activate before the first guest frame, even when
     * resuming a save. A slow connection can finish in the background. */
    if (Lufia2AchievementsConnecting()) {
        const Uint64 deadline = SDL_GetTicks() + 2000;
        Lufia2OverlayUiPush("Connecting to RetroAchievements", 2000);
        while (running && Lufia2AchievementsConnecting() && SDL_GetTicks() < deadline) {
            running = HandleEvents();
            Lufia2AchievementsIdle();
            if (running && !PresentFrozenMenu()) {
                g_fail = true;
                break;
            }
            SDL_Delay(4);
        }
        ResetPresentationTimeline();
    }

    while (running && !g_fail) {
        Lufia2AchievementsIdle();
        running = HandleEvents();
        ObserveStateGeneration(true);

        if (!running || g_fail)
            break;
        if (RewindGesturePressed())
            s_menu_requested = MENU_REWIND;
        if (Lufia2SavestateMenuGesturePressed(ReadKeyboardInput() | ReadGamepadInput()))
            s_menu_requested = MENU_SAVE_STATES;

        const MenuRequest menu = s_menu_requested;
        s_menu_requested = MENU_NONE;
        if (menu == MENU_REWIND) {
            if (snes_rewind_open())
                running = RunRewindLoop();
            else
                Lufia2OverlayUiPush("Rewind history unavailable", 1600);
        } else if (menu == MENU_SAVE_STATES) {
            if (Lufia2SavestateMenuOpen())
                running = RunMenuLoop(menu);
            else
                Lufia2OverlayUiPush("Load a game save first", 1800);
        } else if (menu == MENU_ACHIEVEMENTS) {
            if (Lufia2AchievementMenuOpen())
                running = RunMenuLoop(menu);
        }

        if (!running || g_fail)
            break;

        if (s_paused) {
            if (Lufia2UnlockPending() && !PresentFrozenMenu()) {
                g_fail = true;
                break;
            }
            SDL_Delay(10);
            continue;
        }

        /* Turbo and a disabled limiter pace themselves. */
        const bool timeline_paced =
            !s_turbo && !g_config.disable_frame_delay;
        SnesRecompPresentStep step;
        step.run_guest = true;
        step.present = true;
        step.carries_guest_frame = true;
        step.alpha = 0.0f;
        step.sleep_us = 0;
        if (timeline_paced)
            snesrecomp_present_timeline_step(
                &s_present_timeline, snesrecomp_now_us(), &step);

        if (step.run_guest) {
            const uint32_t raw_input =
                ReadKeyboardInput() | ReadGamepadInput();
            s_input_release_mask &= raw_input;
            const uint32_t input = raw_input & ~s_input_release_mask;

            L2CaptureFrameBegin(input);
            MovieBeforeFrame(input);
            RtlRunFrame(input);
            MovieAfterFrame();
            if (timeline_paced)
                CreditGuestFramePeriods(RtlLastFramePeriods());
            Lufia2MsuDriverFrame();
            L2CaptureGuestEnd();
            snes_osd_note_frame();

            PrepareVideoFrame();

            const int ppu_flags = FramePpuFlags();

            Lufia2BeginMapRenderOverlay(g_ppu);
            PpuBeginDrawing(
                g_ppu, s_pixels, (size_t)s_frame_width * 4, ppu_flags);
            Lufia2DrawPpuFrame();
            Lufia2BattleUiFinish(s_pixels, (size_t)s_frame_width * 4);
            Lufia2InterpNoteFrame(ppu_flags);
            Lufia2EndMapRenderOverlay(g_ppu);
            if (!g_fail && !g_watchdog_tripped)
                Lufia2AchievementsFrame();
            L2CaptureFrameEnd();
            ObserveHandoffRaster();
            Lufia2IntroWidescreenObserve(g_ppu);
            ComposeFrame(false);
            snes_rewind_note_frame();
            if (frame_counter == 0u && RtlStateGeneration() == 0u)
                KeepPowerOnState();
            Lufia2SavestateMenuNoteFrame(
                (const uint32_t *)s_present_pixels,
                s_frame_width, SNES_HEIGHT);

            frame_counter++;
            UpdatePerfTitle();
        }

        /* Mode 7 frames cannot repeat; those stay at guest cadence. */
        if (step.present &&
                (step.carries_guest_frame || s_frame_repeatable)) {
            if (!step.carries_guest_frame &&
                    Lufia2InterpRender(step.alpha))
                ComposeFrom(s_interp_pixels, false, false);
            if (!SubmitFrame(false)) {
                g_fail = true;
                break;
            }
            if (timeline_paced)
                snesrecomp_present_timeline_note_present(
                    &s_present_timeline, snesrecomp_now_us());
        }

#ifdef LUFIA2_ENABLE_RUNTIME_LOG
        if (frame_counter <= 10 || (frame_counter % 600) == 0)
            Lufia2PrintDiagnostics();
#endif

        if (timeline_paced) {
            if (step.sleep_us)
                SDL_DelayNS(step.sleep_us * 1000ull);
        } else {
            ResetPresentationTimeline();
        }
    }

    MovieStop();
    fprintf(stderr,
        "[desktop] leaving main loop: frames=%u fail=%d\n",
        frame_counter, g_fail ? 1 : 0);
    if (s_high_refresh) {
        SnesRecompPresentStats stats;
        snesrecomp_present_timeline_stats(&s_present_timeline, &stats);
        fprintf(stderr,
            "[video] timeline: guest=%llu presents=%llu repeats=%llu "
            "late=%llu worst_late=%llums resyncs=%llu "
            "last_guest=%lluus last_present=%lluus\n",
            (unsigned long long)stats.guest_frames,
            (unsigned long long)stats.presents,
            (unsigned long long)stats.extra_presents,
            (unsigned long long)stats.late_guest_frames,
            (unsigned long long)(stats.worst_guest_late_us / 1000u),
            (unsigned long long)stats.resyncs,
            (unsigned long long)stats.last_guest_interval_us,
            (unsigned long long)stats.last_present_interval_us);
    }
#ifdef LUFIA2_ENABLE_NATIVE_WAIT
    Lufia2NativePatchesSummary();
#endif
#ifdef LUFIA2_ENABLE_RUNTIME_LOG
    Lufia2PrintDiagnostics();
#endif

#if defined(__ANDROID__)
    SDL_RemoveEventWatch(SaveBeforeBackground, NULL);
#endif
    RtlWriteSram();
    Lufia2AchievementsShutdown();
    free(s_power_on_state);
    snes_rewind_shutdown();
    Lufia2SavestateMenuShutdown();
    Lufia2BattleEffectsShutdown();
    Lufia2MarginAssetsShutdown();

    if (s_audio_stream) {
        SDL_PauseAudioStreamDevice(s_audio_stream);
        SDL_DestroyAudioStream(s_audio_stream);
        s_audio_stream = NULL;
    }

    snes_free(snes);
    free(rom_data);
    ShutdownDesktop();

    return g_fail ? 1 : 0;
}
