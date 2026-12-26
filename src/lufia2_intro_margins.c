#include "lufia2_intro_margins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lufia2_margin_assets.h"

static uint32_t *s_pixels;
static int s_width;
static int s_height;
static bool s_attempted;

static void LoadOnce(size_t width, size_t height) {
    SnesRecompMarginAsset asset;

    s_attempted = true;
    if (!Lufia2MarginAssetFind(LUFIA2_MARGIN_SCENE_INTRO, 0, &asset)) {
        fprintf(stderr, "[intro-margins] not in the margin pack\n");
        return;
    }
    if (asset.canvas_width != width || asset.canvas_height != height) {
        fprintf(stderr,
            "[intro-margins] art is %ux%u; the wide frame is %zux%zu\n",
            asset.canvas_width, asset.canvas_height, width, height);
        return;
    }

    uint32_t *const pixels = calloc(width * height, sizeof *pixels);
    if (!pixels)
        return;
    /* Compositing onto transparent black yields premultiplied ARGB. */
    const SnesRecompMarginComposite canvas = {
        .pixels = (uint8_t *)pixels,
        .pitch = width * sizeof *pixels,
        .width = asset.canvas_width,
        .height = asset.canvas_height,
        .brightness = 15u,
    };
    if (!snesrecomp_margin_asset_composite_argb8888(&asset, &canvas)) {
        free(pixels);
        return;
    }
    s_pixels = pixels;
    s_width = (int)width;
    s_height = (int)height;
}

static uint32_t LoadPixel(const uint8_t *address) {
    uint32_t pixel;
    memcpy(&pixel, address, sizeof pixel);
    return pixel;
}

static void StorePixel(uint8_t *address, uint32_t pixel) {
    memcpy(address, &pixel, sizeof pixel);
}

/* Premultiplied, so a plain source-over. */
static uint32_t Over(uint32_t source, uint32_t destination) {
    const uint32_t alpha = source >> 24;
    if (alpha == 0xffu)
        return source;
    if (alpha == 0u)
        return destination;
    const uint32_t inverse = 255u - alpha;
    uint32_t out = 0xff000000u;
    for (unsigned shift = 0; shift < 24u; shift += 8u) {
        const uint32_t s = (source >> shift) & 0xffu;
        const uint32_t d = (destination >> shift) & 0xffu;
        out |= (((s + (d * inverse + 127u) / 255u) & 0xffu) << shift);
    }
    return out;
}

/* Follow the guest's fade, or the art pops in. */
static uint32_t Dim(uint32_t pixel, unsigned brightness) {
    if (brightness >= 15u)
        return pixel;
    uint32_t out = pixel & 0xff000000u;
    for (unsigned shift = 0; shift < 24u; shift += 8u) {
        const uint32_t c = (pixel >> shift) & 0xffu;
        out |= ((c * brightness / 15u) & 0xffu) << shift;
    }
    return out;
}

const uint32_t *Lufia2IntroMarginsBorrowArt(size_t width, size_t height) {
    if (!width || !height)
        return NULL;
    if (!s_attempted)
        LoadOnce(width, height);
    if (!s_pixels || width != (size_t)s_width || height != (size_t)s_height)
        return NULL;
    return s_pixels;
}

void Lufia2IntroMarginsApply(
    uint8_t *frame, size_t width, size_t height, size_t margin_width,
    unsigned brightness) {
    if (!frame || !margin_width || width <= margin_width * 2u || !height)
        return;
    if (!brightness)
        return;
    const uint32_t *const art = Lufia2IntroMarginsBorrowArt(width, height);
    if (!art)
        return;

    const size_t pitch = width * sizeof(uint32_t);
    /* The top-left margin pixel is backdrop. */
    const uint32_t backdrop = LoadPixel(frame);

    for (size_t y = 0; y < height; y++) {
        for (size_t i = 0; i < margin_width; i++) {
            const size_t columns[2] = {i, width - 1u - i};
            for (unsigned side = 0; side < 2u; side++) {
                const size_t x = columns[side];
                uint8_t *const at = frame + y * pitch + x * sizeof(uint32_t);
                const uint32_t there = LoadPixel(at);
                /* Backdrop or cleared: the PPU drew nothing here. */
                if (there != backdrop && (there & 0x00ffffffu) != 0u)
                    continue;
                StorePixel(at, Over(
                    Dim(art[y * width + x], brightness),
                    there));
            }
        }
    }
}
