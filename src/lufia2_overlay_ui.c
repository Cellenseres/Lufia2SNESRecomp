#include "lufia2_overlay_ui.h"
#include "lufia2_tga.h"

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "desktop/sdl_compat.h"
#include "host_paths.h"
#include "lufia2_savestate_menu.h"
#include "achievements/client.h"
#include "achievements/unlock.h"
#include "lufia2_ui_assets.h"
#include "snes_osd.h"
#include "snes_rewind.h"

typedef struct UiImage {
    uint32_t *pixels;
    size_t capacity;
    int width, height;
} UiImage;

enum {
    PANEL_TEX_SIZE = 16,
    REWIND_H = 112,
    REWIND_SOURCE_Y = 41,
    REWIND_CELL_W = 74,
    REWIND_CELL_H = 65,
    REWIND_CELL_STEP = 78,
    REWIND_CELLS = 6,
    REWIND_THUMB_GAP = 1,

    SSM_ROWS = 3,
    SSM_ROW_H = 48,
    SSM_ROW_GAP = 3,
    /* A quarter of the stored thumbnail, both axes. */
    SSM_CELL_W = LUFIA2_SAVESTATE_THUMB_W / 4,
    SSM_CELL_H = LUFIA2_SAVESTATE_THUMB_H / 4,
    SSM_PAD = 8,
    SSM_HEADER_H = 18,
    SSM_FOOTER_H = 18,
    /* Below this the slot text is unreadable. */
    SSM_MIN_W = 200,
};

_Static_assert(SSM_ROWS <= LUFIA2_SAVESTATE_SLOTS, "more rows than slots");

/* Data-driven 5x7 font. A game can replace it through the theme. */
static const char kFontChars[] =
    " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-.:/%+!?()',";
static const uint8_t kFontRows[][7] = {
    {0,0,0,0,0,0,0},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},{31,16,30,1,1,17,14},
    {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14},{7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {0,0,0,31,0,0,0},{0,0,0,0,0,12,12},
    {0,12,12,0,12,12,0},{1,2,4,8,16,0,0},
    {17,2,4,8,17,0,0},{0,4,4,31,4,4,0},
    {4,4,4,4,4,0,4},{14,17,1,2,4,0,4},
    {2,4,8,8,8,4,2},{8,4,2,2,2,4,8},
    {4,4,2,0,0,0,0},{0,0,0,0,0,4,2},
};
static const Lufia2OverlayUiFont kDefaultFont = {
    kFontChars, &kFontRows[0][0],
    (int)(sizeof(kFontRows) / sizeof(kFontRows[0])), 5, 7, 6,
};

static uint32_t s_panel_pixels[PANEL_TEX_SIZE * PANEL_TEX_SIZE];
static const Lufia2OverlayUiNineSlice kDefaultPanel = {
    s_panel_pixels, PANEL_TEX_SIZE, PANEL_TEX_SIZE, 5, 5, 5, 5, false,
};
static const Lufia2OverlayUiTheme kDefaultTheme = {
    &kDefaultFont, &kDefaultPanel,
    0xFFF2C66Du, 0xFFF7EFD9u, 0xFF9EABC5u,
    0xB0000000u, 0xFF293A60u, 1, 1.0f, 8,
    LUFIA2_OVERLAY_UI_MATCH_GAME_PIXELS, false,
};

static Lufia2OverlayUiTheme s_theme;
static Lufia2OverlayUiTheme s_default_theme;
static Lufia2OverlayUiNineSlice s_asset_panel;
static Lufia2OverlayUiNineSlice s_rom_panel;
static uint32_t *s_asset_panel_pixels;
static uint32_t *s_rom_panel_pixels;
static bool s_theme_ready, s_panel_ready, s_assets_attempted, s_user_scale_ready;
static UiImage s_rewind, s_fps, s_toast, s_volume, s_savestate, s_challenge, s_unlock;
static SnesRecompOverlayLayer s_layers[7];
static SnesRecompOverlayFrame s_frame;
static char s_toast_text[96];
static uint32_t s_toast_expire, s_volume_expire;
static int s_volume_percent;
static float s_user_scale;

static void init_panel(void) {
    if (s_panel_ready) return;
    for (int y = 0; y < PANEL_TEX_SIZE; y++) {
        for (int x = 0; x < PANEL_TEX_SIZE; x++) {
            int d = x < y ? x : y;
            int opposite = PANEL_TEX_SIZE - 1 - x < PANEL_TEX_SIZE - 1 - y
                ? PANEL_TEX_SIZE - 1 - x : PANEL_TEX_SIZE - 1 - y;
            if (opposite < d) d = opposite;
            uint32_t c = 0xE60C1730u;
            if (d == 0) c = 0xF0060B18u;
            else if (d == 1) c = 0xFFF2C66Du;
            else if (d == 2) c = 0xFF6D82B3u;
            else if (d == 3) c = 0xFF243B6Au;
            else if (d == 4) c = 0xFF101E3Du;
            s_panel_pixels[y * PANEL_TEX_SIZE + x] = c;
        }
    }
    s_panel_ready = true;
}


static bool load_slice_margins(const char *path, int width, int height,
                               int *left, int *top, int *right, int *bottom,
                               bool *tiled) {
    FILE *file = fopen(path, "r");
    if (!file) return false;
    char line[256];
    bool found = false;
    while (fgets(line, sizeof(line), file)) {
        char *p = line;
        while (isspace((unsigned char)*p)) p++;
        if (!*p || *p == '#') continue;
        char mode[16] = "";
        const int fields = sscanf(
            p, "%d %d %d %d %15s", left, top, right, bottom, mode);
        if (fields >= 4 &&
            (fields == 4 || strcmp(mode, "tile") == 0 ||
             strcmp(mode, "tiled") == 0)) {
            *tiled = strcmp(mode, "tile") == 0 ||
                     strcmp(mode, "tiled") == 0;
            found = true;
            break;
        }
    }
    fclose(file);
    return found && *left >= 0 && *top >= 0 && *right >= 0 && *bottom >= 0 &&
           *right < width && *bottom < height &&
           *left < width - *right && *top < height - *bottom;
}

static void use_lufia_panel(const Lufia2OverlayUiNineSlice *panel) {
    s_default_theme.panel = panel;
    s_default_theme.accent = 0xFF4A3110u;
    s_default_theme.text = 0xFF422921u;
    s_default_theme.muted = 0xFF7B6342u;
    s_default_theme.shadow = 0x00000000u;
    s_default_theme.track = 0xFF7B6342u;
}

bool Lufia2OverlayUiInstallRomPanel(Lufia2UiPanelAsset *asset) {
    if (!asset || !asset->pixels || asset->width <= 0 || asset->height <= 0 ||
        asset->left < 0 || asset->top < 0 ||
        asset->right < 0 || asset->bottom < 0 ||
        asset->right >= asset->width || asset->bottom >= asset->height ||
        asset->left >= asset->width - asset->right ||
        asset->top >= asset->height - asset->bottom ||
        s_assets_attempted || s_theme_ready)
        return false;

    free(s_rom_panel_pixels);
    s_rom_panel_pixels = asset->pixels;
    s_rom_panel = (Lufia2OverlayUiNineSlice){
        s_rom_panel_pixels,
        asset->width,
        asset->height,
        asset->left,
        asset->top,
        asset->right,
        asset->bottom,
        asset->tiled,
    };
    *asset = (Lufia2UiPanelAsset){0};
    return true;
}

static bool try_load_external_panel(const char *tga_path,
                                    const char *slice_path) {
    FILE *probe = fopen(tga_path, "rb");
    if (!probe)
        return false;
    fclose(probe);

    int width = 0;
    int height = 0;
    if (!Lufia2LoadTgaArgb(tga_path, &s_asset_panel_pixels, &width, &height)) {
        fprintf(stderr,
                "[Lufia2 UI] Invalid panel TGA '%s'; "
                "trying the ROM-derived skin.\n", tga_path);
        return false;
    }

    int left = width / 4;
    int right = width / 4;
    int top = height / 4;
    int bottom = height / 4;
    bool tiled = false;
    if (!load_slice_margins(slice_path, width, height,
                            &left, &top, &right, &bottom, &tiled)) {
        fprintf(stderr,
                "[Lufia2 UI] Missing/invalid '%s'; "
                "using quarter-size slices.\n", slice_path);
    }

    s_asset_panel = (Lufia2OverlayUiNineSlice){
        s_asset_panel_pixels,
        width, height, left, top, right, bottom, tiled,
    };
    use_lufia_panel(&s_asset_panel);
#ifdef LUFIA2_ENABLE_RUNTIME_LOG
    fprintf(stderr, "[Lufia2 UI] Loaded external panel skin '%s' "
            "(%dx%d; %d %d %d %d; %s).\n",
            tga_path, width, height, left, top, right, bottom,
            tiled ? "tiled" : "stretched");
#endif
    return true;
}

static void use_rom_panel(const char *slice_path) {
    if (!s_rom_panel_pixels)
        return;

    const int default_left = s_rom_panel.left;
    const int default_top = s_rom_panel.top;
    const int default_right = s_rom_panel.right;
    const int default_bottom = s_rom_panel.bottom;
    const bool default_tiled = s_rom_panel.tiled;
    int left = default_left;
    int top = default_top;
    int right = default_right;
    int bottom = default_bottom;
    bool tiled = default_tiled;

    FILE *probe = fopen(slice_path, "r");
    if (probe) {
        fclose(probe);
        if (!load_slice_margins(
                slice_path, s_rom_panel.width, s_rom_panel.height,
                &left, &top, &right, &bottom, &tiled)) {
            left = default_left;
            top = default_top;
            right = default_right;
            bottom = default_bottom;
            tiled = default_tiled;
            fprintf(stderr,
                    "[Lufia2 UI] Invalid '%s'; using canonical "
                    "ROM panel slices.\n", slice_path);
        }
    }

    s_rom_panel.left = left;
    s_rom_panel.top = top;
    s_rom_panel.right = right;
    s_rom_panel.bottom = bottom;
    s_rom_panel.tiled = tiled;
    use_lufia_panel(&s_rom_panel);
#ifdef LUFIA2_ENABLE_RUNTIME_LOG
    fprintf(stderr,
            "[Lufia2 UI] Using ROM-derived panel skin "
            "(%dx%d; %d %d %d %d; %s).\n",
            s_rom_panel.width, s_rom_panel.height,
            left, top, right, bottom,
            tiled ? "tiled" : "stretched");
#endif
}

static void load_default_assets(void) {
    if (s_assets_attempted) return;
    s_assets_attempted = true;
    s_default_theme = kDefaultTheme;

    char tga_path[1024];
    char slice_path[1024];
    const char *tga_leaf = "assets/img/lufia2_menu_panel.tga";
    const char *slice_leaf = "assets/img/lufia2_menu_panel.9slice";
    if (!snesrecomp_exe_dir_path(tga_leaf, tga_path, sizeof(tga_path)))
        snprintf(tga_path, sizeof(tga_path), "%s", tga_leaf);
    if (!snesrecomp_exe_dir_path(slice_leaf, slice_path, sizeof(slice_path)))
        snprintf(slice_path, sizeof(slice_path), "%s", slice_leaf);

    if (!try_load_external_panel(tga_path, slice_path))
        use_rom_panel(slice_path);
}

const Lufia2OverlayUiTheme *Lufia2OverlayUiDefaultTheme(void) {
    init_panel();
    load_default_assets();
    return &s_default_theme;
}

void Lufia2OverlayUiSetTheme(const Lufia2OverlayUiTheme *theme) {
    init_panel();
    load_default_assets();
    s_theme = theme ? *theme : s_default_theme;
    if (!s_theme.font || !s_theme.font->characters || !s_theme.font->rows ||
        s_theme.font->glyph_count <= 0 || s_theme.font->glyph_width <= 0 ||
        s_theme.font->glyph_width > 8 || s_theme.font->glyph_height <= 0 ||
        s_theme.font->advance < s_theme.font->glyph_width)
        s_theme.font = &kDefaultFont;
    if (!s_theme.panel) s_theme.panel = &kDefaultPanel;
    if (s_theme.font_scale < 1) s_theme.font_scale = 1;
    if (s_theme.scale <= 0.0f) s_theme.scale = 1.0f;
    if (s_theme.margin_dp < 0) s_theme.margin_dp = 0;
    if (s_theme.scale_mode != LUFIA2_OVERLAY_UI_MATCH_GAME_PIXELS &&
        s_theme.scale_mode != LUFIA2_OVERLAY_UI_HOST_DPI) {
        s_theme.scale_mode = LUFIA2_OVERLAY_UI_MATCH_GAME_PIXELS;
    }
    s_theme_ready = true;
}

void Lufia2OverlayUiPush(const char *message, int duration_ms) {
    snprintf(s_toast_text, sizeof(s_toast_text), "%s", message ? message : "");
    s_toast_expire = SDL_GetTicks() +
        (uint32_t)(duration_ms > 0 ? duration_ms : 2000);
}

static void push_slot(int slot, const char *action) {
    char text[48];
    snprintf(text, sizeof(text), "Slot %d %s", slot + 1, action);
    Lufia2OverlayUiPush(text, 0);
}
void Lufia2OverlayUiPushSlotSaved(int slot) { push_slot(slot, "saved"); }
void Lufia2OverlayUiPushSlotLoaded(int slot) { push_slot(slot, "loaded"); }
void Lufia2OverlayUiPushSlotEmpty(int slot) { push_slot(slot, "empty"); }

void Lufia2OverlayUiNoteVolume(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    s_volume_percent = percent;
    s_volume_expire = SDL_GetTicks() + 1500u;
}

static bool image_resize(UiImage *image, int width, int height) {
    if (!image || width <= 0 || height <= 0 ||
        (size_t)width > SIZE_MAX / (size_t)height) return false;
    size_t count = (size_t)width * height;
    if (count > SIZE_MAX / sizeof(uint32_t)) return false;
    if (count > image->capacity) {
        uint32_t *p = (uint32_t *)realloc(image->pixels, count * sizeof(*p));
        if (!p) return false;
        image->pixels = p;
        image->capacity = count;
    }
    image->width = width;
    image->height = height;
    memset(image->pixels, 0, count * sizeof(uint32_t));
    return true;
}

static void pixel(UiImage *image, int x, int y, uint32_t colour) {
    if ((unsigned)x < (unsigned)image->width &&
        (unsigned)y < (unsigned)image->height)
        image->pixels[(size_t)y * image->width + x] = colour;
}

static void rect(UiImage *image, int x, int y, int w, int h, uint32_t colour) {
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++) pixel(image, xx, yy, colour);
}

static void nine_slice(UiImage *image) {
    const Lufia2OverlayUiNineSlice *s = s_theme.panel;
    if (!s || !s->pixels || s->width <= 0 || s->height <= 0 ||
        s->left < 0 || s->right < 0 || s->top < 0 || s->bottom < 0 ||
        s->left + s->right >= s->width || s->top + s->bottom >= s->height ||
        s->left + s->right >= image->width ||
        s->top + s->bottom >= image->height) s = &kDefaultPanel;
    int sw = s->width - s->left - s->right;
    int sh = s->height - s->top - s->bottom;
    int dw = image->width - s->left - s->right;
    int dh = image->height - s->top - s->bottom;
    for (int y = 0; y < image->height; y++) {
        int sy = y < s->top ? y : y >= image->height - s->bottom
            ? s->height - (image->height - y)
            : s->top + (s->tiled
                ? (y - s->top) % sh
                : (y - s->top) * sh / dh);
        for (int x = 0; x < image->width; x++) {
            int sx = x < s->left ? x : x >= image->width - s->right
                ? s->width - (image->width - x)
                : s->left + (s->tiled
                    ? (x - s->left) % sw
                    : (x - s->left) * sw / dw);
            image->pixels[(size_t)y * image->width + x] =
                s->pixels[sy * s->width + sx];
        }
    }
}

/* Status badges need the visual border, but not the two 8-pixel transition
 * tiles used by full-size Lufia windows. Sample the same panel's outer four
 * pixels and tile its clean centre so a one-line badge can be 16 pixels high. */
static void compact_nine_slice(UiImage *image) {
    const Lufia2OverlayUiNineSlice *s = s_theme.panel;
    const int border = 4;
    if (!s || !s->pixels || s->width <= border * 2 ||
        s->height <= border * 2 || s->left < border || s->top < border ||
        s->right < border || s->bottom < border ||
        s->left + s->right >= s->width ||
        s->top + s->bottom >= s->height ||
        image->width <= border * 2 || image->height <= border * 2) {
        nine_slice(image);
        return;
    }
    int sw = s->width - s->left - s->right;
    int sh = s->height - s->top - s->bottom;
    for (int y = 0; y < image->height; y++) {
        int sy = y < border ? y : y >= image->height - border
            ? s->height - (image->height - y)
            : s->top + (y - border) % sh;
        for (int x = 0; x < image->width; x++) {
            int sx = x < border ? x : x >= image->width - border
                ? s->width - (image->width - x)
                : s->left + (x - border) % sw;
            image->pixels[(size_t)y * image->width + x] =
                s->pixels[sy * s->width + sx];
        }
    }
}

static const uint8_t *glyph(char character) {
    const Lufia2OverlayUiFont *font = s_theme.font;
    unsigned char c = (unsigned char)character;
    if (c >= 'a' && c <= 'z') c = (unsigned char)toupper(c);
    const char *found = strchr(font->characters, c);
    if (!found) found = strchr(font->characters, '?');
    ptrdiff_t index = found ? found - font->characters : -1;
    return index >= 0 && index < font->glyph_count
        ? font->rows + index * font->glyph_height : NULL;
}

static int text_width(const char *text) {
    if (!text || !text[0]) return 0;
    const Lufia2OverlayUiFont *f = s_theme.font;
    return ((int)strlen(text) * f->advance -
            (f->advance - f->glyph_width)) * s_theme.font_scale;
}

static int tile_aligned(int value) {
    return (value + 7) & ~7;
}

static void text_pass(UiImage *image, int x, int y, const char *text,
                      uint32_t colour, int offset) {
    const Lufia2OverlayUiFont *f = s_theme.font;
    int scale = s_theme.font_scale;
    for (size_t i = 0; text && text[i]; i++) {
        const uint8_t *g = glyph(text[i]);
        if (!g) continue;
        for (int row = 0; row < f->glyph_height; row++)
            for (int col = 0; col < f->glyph_width; col++)
                if (g[row] & (1u << (f->glyph_width - 1 - col)))
                    rect(image, x + (int)i * f->advance * scale + col * scale + offset,
                         y + row * scale + offset, scale, scale, colour);
    }
}

static void text(UiImage *image, int x, int y, const char *value, uint32_t colour) {
    if (s_theme.text_shadow && (s_theme.shadow >> 24) != 0)
        text_pass(image, x, y, value, s_theme.shadow, 1);
    text_pass(image, x, y, value, colour, 0);
}

static bool text_panel(UiImage *image, const char *value, uint32_t colour) {
    int h = tile_aligned(s_theme.font->glyph_height * s_theme.font_scale + 34);
    int w = tile_aligned(text_width(value) + 36);
    if (!image_resize(image, w, h)) return false;
    nine_slice(image);
    text(image, (w - text_width(value)) / 2,
         (h - s_theme.font->glyph_height * s_theme.font_scale) / 2,
         value, colour);
    return true;
}

static bool compact_text_panel(UiImage *image, const char *value,
                               uint32_t colour) {
    int w = tile_aligned(text_width(value) + 12);
    int h = tile_aligned(
        s_theme.font->glyph_height * s_theme.font_scale + 8);
    if (w < 16) w = 16;
    if (h < 16) h = 16;
    if (!image_resize(image, w, h)) return false;
    compact_nine_slice(image);
    text(image, (w - text_width(value)) / 2,
         (h - s_theme.font->glyph_height * s_theme.font_scale) / 2,
         value, colour);
    return true;
}

static void button(UiImage *image, int x, int y, char label) {
    for (int yy = -5; yy <= 5; yy++)
        for (int xx = -5; xx <= 5; xx++)
            if (xx * xx + yy * yy <= 25) pixel(image, x + xx, y + yy, s_theme.accent);
    char value[2] = {label, 0};
    uint32_t accent = s_theme.accent;
    unsigned luminance = 54u * ((accent >> 16) & 255u) +
                         183u * ((accent >> 8) & 255u) +
                          19u * (accent & 255u);
    uint32_t label_colour = luminance < 128u * 256u
        ? 0xFFF7EFD9u : 0xFF10182Bu;
    text(image, x - text_width(value) / 2, y - 3, value, label_colour);
}

static unsigned bright_border_pixels(const uint32_t *source, int source_w,
                                     int sx, int sy) {
    unsigned score = 0;
    for (int x = 0; x < REWIND_CELL_W; x++) {
        uint32_t top = source[(size_t)sy * source_w + sx + x];
        uint32_t bottom = source[(size_t)(sy + REWIND_CELL_H - 1) *
                                 source_w + sx + x];
        if ((top & 0x00F0F0F0u) == 0x00F0F0F0u) score++;
        if ((bottom & 0x00F0F0F0u) == 0x00F0F0F0u) score++;
    }
    for (int y = 1; y < REWIND_CELL_H - 1; y++) {
        uint32_t left = source[(size_t)(sy + y) * source_w + sx];
        uint32_t right = source[(size_t)(sy + y) * source_w +
                                sx + REWIND_CELL_W - 1];
        if ((left & 0x00F0F0F0u) == 0x00F0F0F0u) score++;
        if ((right & 0x00F0F0F0u) == 0x00F0F0F0u) score++;
    }
    return score;
}

static int selected_source_cell(const uint32_t *source, int source_w) {
    int selected = REWIND_CELLS - 1;
    unsigned best = 0;
    for (int cell = 0; cell < REWIND_CELLS; cell++) {
        unsigned score = bright_border_pixels(
            source, source_w, 11 + cell * REWIND_CELL_STEP,
            REWIND_SOURCE_Y);
        if (score > best) {
            best = score;
            selected = cell;
        }
    }
    return selected;
}

static bool rewind_panel(int max_width) {
    const uint32_t *source = NULL;
    int source_w = 0, source_h = 0;
    if (!snes_rewind_overlay_image(&source, &source_w, &source_h) || !source ||
        source_w < 480 || source_h < REWIND_SOURCE_Y + REWIND_CELL_H)
        return false;

    int visible = (max_width - 32 + REWIND_THUMB_GAP) /
                  (REWIND_CELL_W + REWIND_THUMB_GAP);
    if (visible > REWIND_CELLS) visible = REWIND_CELLS;
    if (visible < 1) return false;
    int content_w = visible * REWIND_CELL_W +
                    (visible - 1) * REWIND_THUMB_GAP;
    int panel_w = tile_aligned(content_w + 32);
    if (panel_w > max_width ||
        !image_resize(&s_rewind, panel_w, REWIND_H)) return false;

    nine_slice(&s_rewind);
    text(&s_rewind, 16, 12, "REWIND", s_theme.text);
    char time_value[32];
    float seconds = snes_rewind_selected_seconds();
    if (seconds < 0.05f) snprintf(time_value, sizeof(time_value), "NOW");
    else {
        int whole = (int)seconds;
        int tenths = (int)((seconds - whole) * 10.0f + 0.5f);
        if (tenths > 9) { whole++; tenths = 0; }
        snprintf(time_value, sizeof(time_value), "-%d.%d S", whole, tenths);
    }
    text(&s_rewind, panel_w - 16 - text_width(time_value), 12,
         time_value, s_theme.text);

    int selected = selected_source_cell(source, source_w);
    int first = selected - visible / 2;
    if (first < 0) first = 0;
    if (first + visible > REWIND_CELLS)
        first = REWIND_CELLS - visible;
    int start_x = (panel_w - content_w) / 2;
    for (int cell = 0; cell < visible; cell++) {
        int source_cell = first + cell;
        int sx = 11 + source_cell * REWIND_CELL_STEP;
        int dx = start_x + cell *
            (REWIND_CELL_W + REWIND_THUMB_GAP);
        for (int y = 0; y < REWIND_CELL_H; y++) {
            memcpy(&s_rewind.pixels[(size_t)(24 + y) * panel_w + dx],
                   &source[(size_t)(REWIND_SOURCE_Y + y) * source_w + sx],
                   REWIND_CELL_W * sizeof(uint32_t));
        }
    }
    rect(&s_rewind, 16, 93, panel_w - 32, 1, s_theme.track);
    button(&s_rewind, 20, 102, 'A');
    text(&s_rewind, 29, 99, "SELECT", s_theme.text);
    button(&s_rewind, 82, 102, 'B');
    text(&s_rewind, 91, 99, "BACK", s_theme.text);
    return true;
}

static void stroke(UiImage *image, int x, int y, int w, int h,
                   uint32_t colour) {
    rect(image, x, y, w, 1, colour);
    rect(image, x, y + h - 1, w, 1, colour);
    rect(image, x, y, 1, h, colour);
    rect(image, x + w - 1, y, 1, h, colour);
}

/* Box average; two nearest steps left the picture aliased.
 * Forced opaque: the PPU renders XRGB, alpha zero shows through. */
static void slot_thumb(UiImage *image, int x0, int y0,
                       const uint32_t *thumb) {
    enum { FX = LUFIA2_SAVESTATE_THUMB_W / SSM_CELL_W,
           FY = LUFIA2_SAVESTATE_THUMB_H / SSM_CELL_H,
           N  = FX * FY };
    for (int y = 0; y < SSM_CELL_H; y++) {
        for (int x = 0; x < SSM_CELL_W; x++) {
            unsigned r = 0, g = 0, b = 0;
            for (int sy = 0; sy < FY; sy++) {
                const uint32_t *row = thumb +
                    (size_t)(y * FY + sy) * LUFIA2_SAVESTATE_THUMB_W + x * FX;
                for (int sx = 0; sx < FX; sx++) {
                    r += (row[sx] >> 16) & 0xFFu;
                    g += (row[sx] >> 8) & 0xFFu;
                    b += row[sx] & 0xFFu;
                }
            }
            pixel(image, x0 + x, y0 + y,
                  0xFF000000u | ((r / N) << 16) | ((g / N) << 8) | (b / N));
        }
    }
}

/* Clamp rather than wrap; wrapping would jump the view. */
static int slot_window_start(int selected) {
    int first = selected - SSM_ROWS / 2;
    if (first < 0) first = 0;
    if (first + SSM_ROWS > LUFIA2_SAVESTATE_SLOTS)
        first = LUFIA2_SAVESTATE_SLOTS - SSM_ROWS;
    return first;
}

static void slot_row(UiImage *image, int x, int y, int width, int index,
                     bool selected) {
    const Lufia2SavestateSlot *slot = Lufia2SavestateMenuSlot(index);
    int line = s_theme.font->glyph_height * s_theme.font_scale;
    int text_x = x + SSM_CELL_W + 6;
    int text_w = width - SSM_CELL_W - 6;
    char value[64];

    /* No fill: the panel is the surface, and theme.shadow is transparent
     * under the ROM skin, so filling would punch through it. */
    if (selected) {
        stroke(image, x, y, width, SSM_ROW_H, s_theme.accent);
        stroke(image, x + 1, y + 1, width - 2, SSM_ROW_H - 2, s_theme.accent);
    }

    if (slot && slot->thumbnail)
        slot_thumb(image, x + 2, y + 2, slot->thumbnail);
    else
        rect(image, x + 2, y + 2, SSM_CELL_W, SSM_CELL_H, s_theme.track);
    stroke(image, x + 2, y + 2, SSM_CELL_W, SSM_CELL_H, s_theme.accent);

    snprintf(value, sizeof(value), "SLOT %02d", index + 1);
    text(image, text_x, y + 3, value, selected ? s_theme.accent : s_theme.text);

    if (!slot || !slot->used) {
        text(image, text_x, y + 5 + line, "EMPTY", s_theme.muted);
        return;
    }

    text(image, text_x, y + 5 + line, slot->when, s_theme.muted);

    if (!slot->has_meta)
        snprintf(value, sizeof(value), "NO SLOT DATA");
    else if (slot->map_name)
        snprintf(value, sizeof(value), "%s", slot->map_name);
    else
        snprintf(value, sizeof(value), "MAP %02X", slot->map_id);
    if (text_width(value) <= text_w)
        text(image, text_x, y + 7 + line * 2, value, s_theme.muted);
}

static int wrapped_text(UiImage *image, const char *value, int x, int y, int pixels,
                        int lines, int line_height, uint32_t colour) {
    char line[128];
    int width = pixels / (s_theme.font->advance * s_theme.font_scale);
    if (width < 4) return y;
    if (width >= (int)sizeof(line)) width = (int)sizeof(line) - 1;
    while (*value && lines-- > 0) {
        int n = 0;
        while (value[n] && n < width) ++n;
        if (value[n] && lines > 0) {
            int space = n;
            while (space && value[space] != ' ') --space;
            if (space) n = space;
        }
        memcpy(line, value, n);
        line[n] = 0;
        if (value[n] && !lines) memcpy(line + n - 3, "...", 3);
        if (image) text(image, x, y, line, colour);
        value += n;
        while (*value == ' ') ++value;
        y += line_height;
    }
    return y;
}

static void achievement_text(const char *value, int y, int lines, uint32_t colour) {
    wrapped_text(&s_savestate, value, 12, y, s_savestate.width - 24, lines, 11, colour);
}

static void unlock_badge(UiImage *image, const uint32_t *badge) {
    const int size = LUFIA2_BADGE_SIZE;
    const int x = 8, y = (image->height - size) / 2;
    const uint32_t gold = 0xffefb546, light = 0xffffe798;
    stroke(image, x - 2, y - 2, size + 4, size + 4, 0xff4a3110);
    stroke(image, x - 1, y - 1, size + 2, size + 2, gold);
    if (badge) {
        for (int row = 0; row < size; ++row)
            memcpy(image->pixels + (y + row) * image->width + x,
                   badge + row * size, size * sizeof(*badge));
        return;
    }
    rect(image, x, y, size, size, 0xff192345);
    stroke(image, x + 3, y + 6, 18, 6, gold);
    rect(image, x + 6, y + 5, 12, 8, gold);
    rect(image, x + 8, y + 13, 8, 2, gold);
    rect(image, x + 11, y + 15, 2, 4, gold);
    rect(image, x + 7, y + 19, 10, 2, gold);
    rect(image, x + 5, y + 4, 14, 2, light);
    rect(image, x + 8, y + 6, 2, 5, light);
    rect(image, x + 8, y + 18, 8, 1, light);
}

static bool unlock_panel(const Lufia2Unlock *card) {
    enum { WIDTH = 168, LEFT = 38, SPACE = WIDTH - LEFT - 7, LINE = 10 };
    char points[24];
    snprintf(points, sizeof(points), "%u %s", card->points, card->points == 1 ? "PT" : "PTS");
    const char *label = card->preview ? "PREVIEW" : points;
    const int title_x = LEFT + (card->preview ? 0 : 10);
    const int label_x = LEFT + SPACE - text_width(label);
    const int title_width = label_x - title_x - 5;
    const int description_y = wrapped_text(NULL, card->title, 0, 7, title_width, 2, LINE, 0) + 2;
    const int end = wrapped_text(NULL, card->description, 0, description_y, SPACE, 3, LINE, 0);
    if (!image_resize(&s_unlock, WIDTH, SDL_max(40, end + 4)))
        return false;
    compact_nine_slice(&s_unlock);
    unlock_badge(&s_unlock, card->badge);
    rect(&s_unlock, LEFT - 3, 5, SPACE + 5, description_y - 9, 0xff202748);
    if (!card->preview) {
        for (int i = 0; i < 3; ++i)
            rect(&s_unlock, LEFT + i, 10 + i, 1, 2, 0xffffd66b);
        for (int i = 1; i <= 5; ++i)
            rect(&s_unlock, LEFT + 2 + i, 12 - i, 1, 2, 0xffffd66b);
    }
    wrapped_text(&s_unlock, card->title, title_x, 7, title_width, 2, LINE, 0xffffd66b);
    text(&s_unlock, label_x, 7, label, 0xfffff4d0);
    wrapped_text(&s_unlock, card->description, LEFT, description_y, SPACE, 3, LINE, s_theme.text);
    return true;
}

static void achievement_panel(int selected) {
    const int count = (int)Lufia2AchievementsCount();
    char label[80];
    snprintf(label, sizeof(label), "RETROACHIEVEMENTS  %d/%d", selected + 1, count);
    achievement_text(label, 10, 1, s_theme.accent);
    bool preview = false;
    int first = selected - 2;
    if (first > count - 5) first = count - 5;
    if (first < 0) first = 0;
    for (int i = first; i < first + 5 && i < count; ++i) {
        Lufia2Achievement item;
        if (!Lufia2AchievementsEntry(i, &item)) continue;
        int y = 28 + (i - first) * 14;
        if (i == selected)
            rect(&s_savestate, 8, y - 3, s_savestate.width - 16, 13, s_theme.track);
        snprintf(label, sizeof(label), "%c %s", item.unlocked ? '+' : ' ', item.title);
        achievement_text(label, y, 1, i == selected ? s_theme.accent : s_theme.text);
        if (i == selected) {
            snprintf(label, sizeof(label), "%u PTS  %s  %s", item.points,
                     item.unlocked ? "UNLOCKED" : "LOCKED", item.progress);
            achievement_text(label, 104, 1, s_theme.accent);
            preview = item.unlocked;
            achievement_text(item.description, 119, 5, s_theme.text);
        }
    }
    achievement_text(preview ? "UP/DOWN SELECT  A PREVIEW  B BACK" : "UP/DOWN  SELECT    B  BACK",
                     181, 1, s_theme.muted);
}

static bool savestate_panel(int max_width) {
    if (!Lufia2SavestateMenuIsOpen()) return false;

    int panel_w = tile_aligned(max_width - 16);
    if (panel_w > max_width) panel_w = max_width;
    if (panel_w < SSM_MIN_W) return false;

    int rows_h = SSM_ROWS * SSM_ROW_H + (SSM_ROWS - 1) * SSM_ROW_GAP;
    int panel_h = tile_aligned(
        SSM_PAD * 2 + SSM_HEADER_H + SSM_FOOTER_H + rows_h);
    if (!image_resize(&s_savestate, panel_w, panel_h)) return false;

    nine_slice(&s_savestate);
    int achievement = Lufia2SavestateMenuAchievement();
    if (achievement >= 0) {
        achievement_panel(achievement);
        return true;
    }
    char heading[40];
    snprintf(heading, sizeof(heading), "SAVE STATES  FILE %d",
             Lufia2SavestateMenuGameSlot() + 1);
    text(&s_savestate, SSM_PAD + 4, SSM_PAD, heading, s_theme.text);

    const char *status = Lufia2SavestateMenuStatus();
    if (status && status[0] &&
        text_width(status) <=
            panel_w - SSM_PAD * 2 - 8 - text_width(heading) - 8)
        text(&s_savestate, panel_w - SSM_PAD - 4 - text_width(status),
             SSM_PAD, status, s_theme.accent);

    int selected = Lufia2SavestateMenuSelected();
    int first = slot_window_start(selected);
    int row_w = panel_w - SSM_PAD * 2;
    for (int i = 0; i < SSM_ROWS; i++) {
        int index = first + i;
        int row_y = SSM_PAD + SSM_HEADER_H + i * (SSM_ROW_H + SSM_ROW_GAP);
        slot_row(&s_savestate, SSM_PAD, row_y, row_w, index,
                 index == selected);
        if (i + 1 < SSM_ROWS)
            rect(&s_savestate, SSM_PAD, row_y + SSM_ROW_H + 1, row_w, 1,
                 s_theme.track);
    }

    int footer_y = SSM_PAD + SSM_HEADER_H + rows_h + 8;
    button(&s_savestate, SSM_PAD + 10, footer_y, 'A');
    text(&s_savestate, SSM_PAD + 19, footer_y - 3, "LOAD", s_theme.text);
    button(&s_savestate, SSM_PAD + 62, footer_y, 'X');
    text(&s_savestate, SSM_PAD + 71, footer_y - 3, "SAVE", s_theme.text);
    button(&s_savestate, SSM_PAD + 114, footer_y, 'B');
    text(&s_savestate, SSM_PAD + 123, footer_y - 3, "BACK", s_theme.text);
    if (Lufia2AchievementsCount()) {
        button(&s_savestate, SSM_PAD + 166, footer_y, 'Y');
        text(&s_savestate, SSM_PAD + 175, footer_y - 3, "RA", s_theme.accent);
    }
    return true;
}

static bool volume_panel(void) {
    if (!image_resize(&s_volume, 48, 88)) return false;
    nine_slice(&s_volume);
    rect(&s_volume, 21, 17, 6, 43, s_theme.track);
    int level = 43 * s_volume_percent / 100;
    rect(&s_volume, 21, 60 - level, 6, level, s_theme.accent);
    char value[16];
    snprintf(value, sizeof(value), "%d%%", s_volume_percent);
    text(&s_volume, (s_volume.width - text_width(value)) / 2, 68,
         value, s_theme.text);
    return true;
}

static float ui_scale(void) {
    if (!s_user_scale_ready) {
        const char *value = getenv("SNESRECOMP_UI_SCALE");
        char *end = NULL;
        float parsed = value ? strtof(value, &end) : 1.0f;
        if (!value || end == value || parsed < 0.5f || parsed > 3.0f) parsed = 1.0f;
        s_user_scale = parsed;
        s_user_scale_ready = true;
    }
    return s_user_scale;
}

static float snap(float value) {
    if (value < 0.5f) value = 0.5f;
    if (value > 4.0f) value = 4.0f;
    return (float)((int)(value * 2.0f + 0.5f)) * 0.5f;
}

static int scaled(int value, float scale) {
    int result = (int)(value * scale + 0.5f);
    return result > 0 ? result : 1;
}

static float fit(float preferred, UiImage *image, int w, int h) {
    float sx = (float)w / image->width, sy = (float)h / image->height;
    if (preferred > sx) preferred = sx;
    if (preferred > sy) preferred = sy;
    return preferred > 0.0f ? preferred : 0.0f;
}

static void layer(UiImage *image, int x, int y, float scale) {
    SnesRecompOverlayLayer *out = &s_layers[s_frame.layer_count++];
    *out = (SnesRecompOverlayLayer){
        image->pixels, SNESRECOMP_PIXEL_FORMAT_ARGB8888,
        image->width, image->height, image->width * (int)sizeof(uint32_t),
        x, y, scaled(image->width, scale), scaled(image->height, scale), false,
    };
}

const SnesRecompOverlayFrame *Lufia2OverlayUiBuild(
    SnesRecompPresenter *presenter, int frame_width, int frame_height,
    bool include_rewind) {
    int dw = 0, dh = 0;
    if (!presenter || !(snesrecomp_presenter_capabilities(presenter) &
                       SNESRECOMP_PRESENT_CAP_OVERLAYS) ||
        !snesrecomp_presenter_get_drawable_size(presenter, &dw, &dh) ||
        dw <= 0 || dh <= 0) return NULL;
    if (!s_theme_ready) Lufia2OverlayUiSetTheme(NULL);
    const bool match_game = s_theme.scale_mode ==
        LUFIA2_OVERLAY_UI_MATCH_GAME_PIXELS &&
        frame_width > 0 && frame_height > 0;
    if (match_game) {
        dw = frame_width;
        dh = frame_height;
    }
    s_frame = (SnesRecompOverlayFrame){
        s_layers, 0,
        match_game ? SNESRECOMP_OVERLAY_SPACE_FRAME
                   : SNESRECOMP_OVERLAY_SPACE_PRESENTATION,
        dw, dh,
    };
    float dpi = match_game ? 1.0f :
        snesrecomp_presenter_display_scale(presenter);
    float preferred = match_game
        ? (float)((int)(s_theme.scale * ui_scale() + 0.5f))
        : snap(dpi * s_theme.scale * ui_scale());
    if (preferred < 1.0f) preferred = 1.0f;
    int margin = scaled(s_theme.margin_dp, dpi);
    int aw = dw - 2 * margin, ah = dh - 2 * margin;
    int bottom = margin;
    int fps_right_margin = margin;

    if (savestate_panel(dw)) {
        float scale = match_game ? 1.0f : fit(preferred, &s_savestate, aw, ah);
        if (scale > 0.0f) {
            int w = scaled(s_savestate.width, scale);
            int h = scaled(s_savestate.height, scale);
            layer(&s_savestate, (dw - w) / 2, (dh - h) / 2, scale);
        }
    }

    if (include_rewind && rewind_panel(dw)) {
        /* The rewind core has already rasterised each framed preview cell.
         * Never resample those pixels a second time in the Lufia skin. */
        float scale = match_game ? 1.0f : fit(preferred, &s_rewind, aw, ah);
        if (scale > 0.0f) {
            int w = scaled(s_rewind.width, scale), h = scaled(s_rewind.height, scale);
            int x = (dw - w) / 2;
            layer(&s_rewind, x, dh - margin - h, scale);
            fps_right_margin = dw - x - w;
            bottom += h + margin / 2;
        }
    }
    uint32_t now = SDL_GetTicks();
    if (s_toast_text[0] && (int32_t)(s_toast_expire - now) > 0 &&
        text_panel(&s_toast, s_toast_text, s_theme.text)) {
        float scale = fit(preferred, &s_toast, aw, dh - bottom - margin);
        if (scale > 0.0f) {
            int w = scaled(s_toast.width, scale), h = scaled(s_toast.height, scale);
            layer(&s_toast, (dw - w) / 2, dh - bottom - h, scale);
        }
    } else if (s_toast_text[0] && (int32_t)(s_toast_expire - now) <= 0) {
        s_toast_text[0] = 0;
    }
    unsigned challenges = Lufia2AchievementsChallenges();
    if (challenges && !Lufia2SavestateMenuIsOpen() && !include_rewind) {
        char label[32];
        snprintf(label, sizeof(label), "RA  %u ACTIVE", challenges);
        if (compact_text_panel(&s_challenge, label, s_theme.accent))
            layer(&s_challenge, margin, margin, fit(preferred, &s_challenge, aw, ah));
    }
    char fps[48] = "";
    if (snes_osd_fps_visible())
        snprintf(fps, sizeof(fps), "%d FPS%s", (int)(snes_osd_fps() + 0.5f),
                 snes_osd_turbo() ? "  TURBO" : "");
    else if (snes_osd_turbo()) snprintf(fps, sizeof(fps), "TURBO");
    if (fps[0] && compact_text_panel(&s_fps, fps, s_theme.text)) {
        float scale = fit(preferred, &s_fps, aw, ah);
        if (scale > 0.0f) {
            int w = scaled(s_fps.width, scale);
            layer(&s_fps, dw - fps_right_margin - w, margin, scale);
        }
    }
    const Lufia2Unlock *card = Lufia2UnlockCurrent();
    if (card && unlock_panel(card)) {
        const int offset = (challenges || fps[0]) ? scaled(18, preferred) : 0;
        const float scale = fit(preferred, &s_unlock, aw, ah - offset);
        if (scale > 0.0f) {
            const unsigned remaining = LUFIA2_UNLOCK_MS - card->elapsed_ms;
            const unsigned fade = SDL_min(256u, SDL_min(card->elapsed_ms * 256 / 180, remaining));
            if (fade < 256) {
                uint8_t *pixels = (uint8_t *)s_unlock.pixels;
                for (int i = 0; i < s_unlock.width * s_unlock.height * 4; ++i)
                    pixels[i] = (uint8_t)((pixels[i] * fade) >> 8);
            }
            int y = margin + offset - (int)((256 - fade) * 8 * scale / 256);
            layer(&s_unlock, (dw - scaled(s_unlock.width, scale)) / 2, y, scale);
        }
    }
    if ((int32_t)(s_volume_expire - now) > 0 && volume_panel()) {
        float scale = fit(preferred, &s_volume, aw, ah);
        if (scale > 0.0f) {
            int w = scaled(s_volume.width, scale), h = scaled(s_volume.height, scale);
            layer(&s_volume, dw - margin - w, (dh - h) / 2, scale);
        }
    }
    return s_frame.layer_count ? &s_frame : NULL;
}

void Lufia2OverlayUiShutdown(void) {
    free(s_rewind.pixels); free(s_fps.pixels);
    free(s_toast.pixels); free(s_volume.pixels);
    free(s_savestate.pixels);
    free(s_challenge.pixels); free(s_unlock.pixels);
    s_rewind = (UiImage){0}; s_fps = (UiImage){0};
    s_toast = (UiImage){0}; s_volume = (UiImage){0};
    s_savestate = (UiImage){0};
    s_challenge = (UiImage){0}; s_unlock = (UiImage){0};
    free(s_asset_panel_pixels);
    s_asset_panel_pixels = NULL;
    s_asset_panel = (Lufia2OverlayUiNineSlice){0};
    free(s_rom_panel_pixels);
    s_rom_panel_pixels = NULL;
    s_rom_panel = (Lufia2OverlayUiNineSlice){0};
    s_frame = (SnesRecompOverlayFrame){0};
    memset(s_layers, 0, sizeof(s_layers));
    s_toast_text[0] = '\0';
    s_toast_expire = 0;
    s_volume_expire = 0;
    s_volume_percent = 0;
    s_user_scale = 0.0f;
    s_user_scale_ready = false;
    s_assets_attempted = false;
    s_theme_ready = false;
}
