#include "lufia2_splash_credit.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lufia2_log.h"
#include "lufia2_program.h"
#include "snes/ppu.h"

#define VRAM_WORDS 0x8000u
#define TILE_INDEX_COUNT 0x400u
#define TILEMAP_COLUMNS 32u
#define TILEMAP_ROWS 32u
/* Rows 28-31 are off-screen. */
#define VISIBLE_ROWS 28u
#define GLYPH_SIZE 8u
#define SPLASH_BG 0u
#define SPLASH_BG_BIT 0x01u
/* Anchor line: "LICENSED BY NINTENDO". */
#define ANCHOR_CELLS 20u
/* One blank row, matching the logo gap. */
#define CREDIT_ROW_GAP 2u
/* Above the 160 tiles the splash uploads. */
#define CREDIT_TILE_BASE 0x0100u
#define MAX_CREDIT_TILES 32u
#define STRIP_WIDTH (MAX_CREDIT_TILES * GLYPH_SIZE)

static const char kCreditText[] = "RECOMPILED BY CELLENSERES";

#define CREDIT_LENGTH ((unsigned)(sizeof kCreditText - 1u))

static const uint8_t kGlyph[][GLYPH_SIZE] = {
    /* L */ { 0x00, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xFE },
    /* I */ { 0x00, 0x38, 0x10, 0x10, 0x10, 0x10, 0x10, 0x38 },
    /* C */ { 0x00, 0x7C, 0x82, 0x80, 0x80, 0x80, 0x82, 0x7C },
    /* E */ { 0x00, 0xFE, 0x80, 0x80, 0xFC, 0x80, 0x80, 0xFE },
    /* N */ { 0x00, 0x82, 0xC2, 0xA2, 0x92, 0x8A, 0x86, 0x82 },
    /* S */ { 0x00, 0x7C, 0x82, 0x80, 0x7C, 0x02, 0x82, 0x7C },
    /* D */ { 0x00, 0xF8, 0x84, 0x82, 0x82, 0x82, 0x84, 0xF8 },
    /* B */ { 0x00, 0xFC, 0x82, 0x82, 0xFC, 0x82, 0x82, 0xFC },
    /* Y */ { 0x00, 0x82, 0x44, 0x28, 0x10, 0x10, 0x10, 0x10 },
    /* T */ { 0x00, 0xFE, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10 },
    /* O */ { 0x00, 0x7C, 0x82, 0x82, 0x82, 0x82, 0x82, 0x7C },
    /* The splash never spells these three. */
    /* R */ { 0x00, 0xFC, 0x82, 0x82, 0xFC, 0x88, 0x84, 0x82 },
    /* M */ { 0x00, 0x82, 0xC6, 0xAA, 0x92, 0x82, 0x82, 0x82 },
    /* P */ { 0x00, 0xFC, 0x82, 0x82, 0xFC, 0x80, 0x80, 0x80 }
};

enum {
    GLYPH_L = 0, GLYPH_I, GLYPH_C, GLYPH_E, GLYPH_N,
    GLYPH_S, GLYPH_D, GLYPH_B, GLYPH_Y, GLYPH_T, GLYPH_O,
    GLYPH_R, GLYPH_M, GLYPH_P
};

/* Cell layout of the anchor line; -1 is a space. */
static const int8_t kAnchorCell[ANCHOR_CELLS] = {
    GLYPH_L, GLYPH_I, GLYPH_C, GLYPH_E, GLYPH_N, GLYPH_S, GLYPH_E, GLYPH_D,
    -1,
    GLYPH_B, GLYPH_Y,
    -1,
    GLYPH_N, GLYPH_I, GLYPH_N, GLYPH_T, GLYPH_E, GLYPH_N, GLYPH_D, GLYPH_O
};

/* Same order as kGlyph. */
static const char kGlyphLetters[] = "LICENSDBYTORMP";

/* Japan has no licence line, only this logo. The credit goes below its
 * lettering and shares the palette, so both fade together. */
#define LOGO_LAYERS 0x0Fu
#define LOGO_ROW 18u
#define LOGO_COLUMN 10u
#define LOGO_CELLS 12u
#define LOGO_FIRST_ENTRY 0x0428u
#define LOGO_LAST_ROW 20u

static uint16_t s_shadow_vram[VRAM_WORDS];
static bool s_reported;

/* Whole words: "on" and "off" share a letter. */
static bool ChoiceIs(const char *choice, const char *name) {
    for (; *choice && *name; choice++, name++) {
        const char lower = (*choice >= 'A' && *choice <= 'Z')
            ? (char)(*choice + ('a' - 'A'))
            : *choice;
        if (lower != *name)
            return false;
    }
    return !*choice && !*name;
}

static bool CreditEnabled(void) {
    static int s_enabled = -1;

    if (s_enabled >= 0)
        return s_enabled != 0;

    const char *choice = getenv("LUFIA2_SPLASH_CREDIT");
    if (!choice || !*choice)
        s_enabled = 1;
    else if (ChoiceIs(choice, "off") || ChoiceIs(choice, "0") ||
             ChoiceIs(choice, "no") || ChoiceIs(choice, "n") ||
             ChoiceIs(choice, "false"))
        s_enabled = 0;
    else if (ChoiceIs(choice, "on") || ChoiceIs(choice, "1") ||
             ChoiceIs(choice, "yes") || ChoiceIs(choice, "y") ||
             ChoiceIs(choice, "true"))
        s_enabled = 1;
    else {
        /* A typo must not silently read as off. */
        fprintf(stderr,
            "[splash] LUFIA2_SPLASH_CREDIT=%s not understood; "
            "keeping the credit on\n", choice);
        s_enabled = 1;
    }
    return s_enabled != 0;
}

static unsigned TileWord(unsigned char_words, unsigned tile) {
    return (char_words + tile * 16u) & (VRAM_WORDS - 1u);
}

static unsigned MapWord(unsigned map_words, unsigned row, unsigned column) {
    return (map_words + row * TILEMAP_COLUMNS + column) & (VRAM_WORDS - 1u);
}

/* Set/clear is all the font uses. */
static uint8_t TileRowMask(
    const uint16_t *vram, unsigned char_words, unsigned tile, unsigned y) {
    const unsigned base = TileWord(char_words, tile);
    const uint16_t p01 = vram[(base + y) & (VRAM_WORDS - 1u)];
    const uint16_t p23 = vram[(base + 8u + y) & (VRAM_WORDS - 1u)];
    return (uint8_t)((p01 | (p01 >> 8) | p23 | (p23 >> 8)) & 0xFFu);
}

static void TileRowPixels(
    const uint16_t *vram, unsigned char_words, unsigned tile, unsigned y,
    uint8_t out[GLYPH_SIZE]) {
    const unsigned base = TileWord(char_words, tile);
    const uint16_t p01 = vram[(base + y) & (VRAM_WORDS - 1u)];
    const uint16_t p23 = vram[(base + 8u + y) & (VRAM_WORDS - 1u)];

    for (unsigned x = 0; x < GLYPH_SIZE; x++) {
        const unsigned bit = 7u - x;
        out[x] = (uint8_t)(((p01 >> bit) & 1u) |
                           (((p01 >> (8u + bit)) & 1u) << 1) |
                           (((p23 >> bit) & 1u) << 2) |
                           (((p23 >> (8u + bit)) & 1u) << 3));
    }
}

static bool TileMatches(
    const uint16_t *vram, unsigned char_words, unsigned tile,
    const uint8_t *want) {
    for (unsigned y = 0; y < GLYPH_SIZE; y++) {
        if (TileRowMask(vram, char_words, tile, y) != want[y])
            return false;
    }
    return true;
}

typedef struct AnchorLine {
    unsigned row;
    unsigned centre;
    unsigned palette;
    unsigned colour;
} AnchorLine;

typedef struct CreditLayout {
    unsigned row;
    unsigned first_column;
    unsigned shift;
    unsigned tile_count;
} CreditLayout;

static bool AnchorLineAt(
    const uint16_t *vram, unsigned map_words, unsigned char_words,
    unsigned row, unsigned column, AnchorLine *out) {
    static const uint8_t kBlank[GLYPH_SIZE];
    AnchorLine found;
    unsigned first_tile = 0;
    bool have_palette = false;

    memset(&found, 0, sizeof found);
    for (unsigned i = 0; i < ANCHOR_CELLS; i++) {
        const uint16_t entry = vram[MapWord(map_words, row, column + i)];

        if (kAnchorCell[i] < 0) {
            /* Europe uses a coloured blank tile here. */
            if (!TileMatches(vram, char_words, entry & 0x3FFu, kBlank))
                return false;
            continue;
        }
        /* Flip or other palette: a different screen. */
        if (entry & 0xC000u)
            return false;
        if (!have_palette) {
            found.palette = (entry >> 10) & 7u;
            first_tile = entry & 0x3FFu;
            have_palette = true;
        } else if (((entry >> 10) & 7u) != found.palette) {
            return false;
        }
        if (!TileMatches(vram, char_words, entry & 0x3FFu,
                kGlyph[kAnchorCell[i]]))
            return false;
    }
    if (!have_palette)
        return false;

    uint8_t first_row[GLYPH_SIZE];
    found.row = row;
    found.centre = (column * 2u + ANCHOR_CELLS) * GLYPH_SIZE / 2u;
    /* One colour; read it from L. */
    TileRowPixels(vram, char_words, first_tile, 1u, first_row);
    found.colour = first_row[0];
    if (!found.colour)
        return false;

    *out = found;
    return true;
}

/* Found by its own pixels, not at a fixed address. */
static bool FindAnchorLine(
    const uint16_t *vram, unsigned map_words, unsigned char_words,
    AnchorLine *out) {
    for (unsigned row = 0; row < VISIBLE_ROWS; row++) {
        for (unsigned column = 0;
             column + ANCHOR_CELLS <= TILEMAP_COLUMNS; column++) {
            if (AnchorLineAt(vram, map_words, char_words, row, column, out))
                return true;
        }
    }
    return false;
}

static bool SplashLayerReady(
    const Ppu *ppu, unsigned mode, unsigned layers) {
    return PPU_mode(ppu) == mode &&
           ppu->screenEnabled[0] == (uint8_t)layers &&
           ppu->screenEnabled[1] == 0u &&
           ppu->hScroll[SPLASH_BG] == 0u &&
           ppu->vScroll[SPLASH_BG] == 0u &&
           !PPU_bgTilemapWider(ppu, SPLASH_BG) &&
           !PPU_bgTilemapHigher(ppu, SPLASH_BG);
}

static bool FindLogo(
    const uint16_t *vram, unsigned map_words, AnchorLine *out) {
    for (unsigned i = 0; i < LOGO_CELLS; i++) {
        if (vram[MapWord(map_words, LOGO_ROW, LOGO_COLUMN + i)] !=
            LOGO_FIRST_ENTRY + i)
            return false;
    }
    *out = (AnchorLine){
        .row = LOGO_LAST_ROW,
        .centre = TILEMAP_COLUMNS * GLYPH_SIZE / 2u,
        .palette = LOGO_FIRST_ENTRY >> 10,
        .colour = 1u,
    };
    return true;
}

static bool PlanCredit(
    const Ppu *ppu, unsigned map_words, const AnchorLine *anchor,
    CreditLayout *out) {
    const unsigned half = (CREDIT_LENGTH * GLYPH_SIZE) / 2u;

    if (anchor->centre < half)
        return false;

    /* 25 chars do not centre on the 8px grid. */
    const unsigned left_pixel = anchor->centre - half;
    out->first_column = left_pixel / GLYPH_SIZE;
    out->shift = left_pixel % GLYPH_SIZE;
    out->tile_count =
        (out->shift + CREDIT_LENGTH * GLYPH_SIZE + GLYPH_SIZE - 1u) /
        GLYPH_SIZE;
    out->row = anchor->row + CREDIT_ROW_GAP;

    if (out->tile_count > MAX_CREDIT_TILES ||
        out->first_column + out->tile_count > TILEMAP_COLUMNS ||
        out->row >= VISIBLE_ROWS ||
        CREDIT_TILE_BASE + out->tile_count > TILE_INDEX_COUNT)
        return false;

    /* Borders mirror the far end of the row. */
    const unsigned left_cells = ((unsigned)ppu->extraLeftCur + 7u) / 8u;
    const unsigned right_cells = ((unsigned)ppu->extraRightCur + 7u) / 8u;
    if (left_cells >= TILEMAP_COLUMNS ||
        out->first_column < right_cells ||
        out->first_column + out->tile_count > TILEMAP_COLUMNS - left_cells)
        return false;

    /* Must not cover what the screen shows. */
    for (unsigned i = 0; i < out->tile_count; i++) {
        if (ppu->vram[MapWord(map_words, out->row, out->first_column + i)])
            return false;
    }
    for (unsigned i = 0; i < TILEMAP_COLUMNS * TILEMAP_ROWS; i++) {
        const unsigned tile =
            ppu->vram[(map_words + i) & (VRAM_WORDS - 1u)] & 0x3FFu;
        if (tile >= CREDIT_TILE_BASE &&
            tile < CREDIT_TILE_BASE + out->tile_count)
            return false;
    }
    return true;
}

static bool ComposeStrip(
    unsigned colour, unsigned shift, uint8_t strip[GLYPH_SIZE][STRIP_WIDTH]) {
    memset(strip, 0, GLYPH_SIZE * STRIP_WIDTH);

    for (unsigned k = 0; k < CREDIT_LENGTH; k++) {
        if (kCreditText[k] == ' ')
            continue;
        const char *const letter = strchr(kGlyphLetters, kCreditText[k]);
        if (!letter)
            return false;

        const uint8_t *const glyph = kGlyph[letter - kGlyphLetters];
        const unsigned x0 = shift + k * GLYPH_SIZE;
        for (unsigned y = 0; y < GLYPH_SIZE; y++) {
            for (unsigned x = 0; x < GLYPH_SIZE; x++) {
                if ((glyph[y] >> (7u - x)) & 1u)
                    strip[y][x0 + x] = (uint8_t)colour;
            }
        }
    }
    return true;
}

static void WriteTile(
    uint16_t *vram, unsigned char_words, unsigned tile, unsigned tile_words,
    const uint8_t strip[GLYPH_SIZE][STRIP_WIDTH], unsigned x0) {
    const unsigned base = char_words + tile * tile_words;

    for (unsigned y = 0; y < GLYPH_SIZE; y++) {
        uint16_t p01 = 0;
        uint16_t p23 = 0;
        for (unsigned x = 0; x < GLYPH_SIZE; x++) {
            const unsigned value = strip[y][x0 + x];
            const unsigned bit = 7u - x;
            p01 = (uint16_t)(p01 | ((value & 1u) << bit) |
                             (((value >> 1) & 1u) << (8u + bit)));
            p23 = (uint16_t)(p23 | (((value >> 2) & 1u) << bit) |
                             (((value >> 3) & 1u) << (8u + bit)));
        }
        vram[(base + y) & (VRAM_WORDS - 1u)] = p01;
        if (tile_words > GLYPH_SIZE)
            vram[(base + 8u + y) & (VRAM_WORDS - 1u)] = p23;
    }
}

static bool BuildCredit(Ppu *ppu) {
    AnchorLine anchor;
    CreditLayout layout;
    uint8_t strip[GLYPH_SIZE][STRIP_WIDTH];

    const bool japanese = Lufia2ProgramIsJapanese();
    const unsigned tile_words = japanese ? 8u : 16u;

    if (japanese ? !SplashLayerReady(ppu, 0u, LOGO_LAYERS)
                 : !SplashLayerReady(ppu, 1u, SPLASH_BG_BIT))
        return false;

    const unsigned map_words = (unsigned)PPU_bgTilemapAdr(ppu, SPLASH_BG);
    const unsigned char_words = (unsigned)PPU_bgTileAdr(ppu, SPLASH_BG);

    if (!(japanese
            ? FindLogo(ppu->vram, map_words, &anchor)
            : FindAnchorLine(ppu->vram, map_words, char_words, &anchor)) ||
        !PlanCredit(ppu, map_words, &anchor, &layout) ||
        !ComposeStrip(anchor.colour, layout.shift, strip))
        return false;

    /* Drawing only; the guest never reads this. */
    memcpy(s_shadow_vram, ppu->vram, sizeof s_shadow_vram);
    for (unsigned i = 0; i < layout.tile_count; i++) {
        const unsigned tile = CREDIT_TILE_BASE + i;
        WriteTile(s_shadow_vram, char_words, tile, tile_words,
            strip, i * GLYPH_SIZE);
        s_shadow_vram[
            MapWord(map_words, layout.row, layout.first_column + i)] =
                (uint16_t)((anchor.palette << 10) | tile);
    }
    ppu->renderVram = s_shadow_vram;

    if (!s_reported) {
        LUFIA2_LOG(
            "[splash] credit \"%s\" at row %u column %u "
            "(anchor row %u, palette %u, colour %u)\n",
            kCreditText, layout.row, layout.first_column,
            anchor.row, anchor.palette, anchor.colour);
        s_reported = true;
    }
    return true;
}

void Lufia2SplashCreditRelease(Ppu *ppu) {
    if (ppu && ppu->renderVram == s_shadow_vram)
        ppu->renderVram = NULL;
}

void Lufia2SplashCreditPrepare(Ppu *ppu) {
    if (!ppu)
        return;
    if (!CreditEnabled() || !BuildCredit(ppu))
        Lufia2SplashCreditRelease(ppu);
}
