#ifndef LUFIA2_MARGIN_ASSETS_H
#define LUFIA2_MARGIN_ASSETS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "snesrecomp_platform/margin_pack.h"

typedef enum Lufia2MarginScene {
    LUFIA2_MARGIN_SCENE_INTRO = 0,
    LUFIA2_MARGIN_SCENE_BATTLE = 1,
} Lufia2MarginScene;

bool Lufia2MarginAssetApply(
    Lufia2MarginScene scene, uint8_t scene_id,
    uint8_t *frame, size_t width, size_t height,
    unsigned brightness);

void Lufia2MarginAssetsShutdown(void);

/* Width of the scene's artwork, or 0 without one. */
unsigned Lufia2MarginAssetWidth(Lufia2MarginScene scene, uint8_t scene_id);

/* Composites artwork at least as wide as the frame, cropped to its middle. */
bool Lufia2MarginAssetComposite(const SnesRecompMarginAsset *asset,
                                const SnesRecompMarginComposite *destination);

/* Borrowed asset; valid until shutdown. */
bool Lufia2MarginAssetFind(Lufia2MarginScene scene, uint8_t scene_id,
                         SnesRecompMarginAsset *asset);

#endif
