#ifndef LUFIA2_MENU_LAYOUT_CACHE_H
#define LUFIA2_MENU_LAYOUT_CACHE_H

#include <stddef.h>

#include "lufia2_menu_ui.h"
#include "lufia2_ui_layout_internal.h"

enum { WIDTH = LUFIA2_UI_NATIVE_WIDTH, HEIGHT = LUFIA2_UI_HEIGHT,
       CANVAS = LUFIA2_UI_CANVAS_WIDTH, MAX_RECORDS = 4096,
       WINDOW = 0, TEXT = 1, SPRITE = 2, GROUP = 3, CURSOR = 4,
       CURSOR_POINT = 5, TEXT_REGION = 6, SPRITE_SLOT = 7, WINDOW_SOURCE = 8 };
enum { PARTY_HIGHLIGHT = 9 };
typedef struct MenuLayoutRecord {
    uint32_t scene, id, parent;
    int16_t x, y;
    uint16_t width, height, kind, visible;
    uint16_t source_width, source_height;
} MenuLayoutRecord;
typedef struct MenuDestination { int x, y, width, height; bool visible; } MenuDestination;

typedef struct MenuIndexedSources {
    const Lufia2MenuUiObject *objects;
    const MenuDestination *targets;
    const MenuLayoutRecord *overrides;
    const uint8_t *oam_owners;
    uint64_t generation;
    uint32_t scene;
    unsigned count;
    unsigned override_count;
    unsigned width;
    int (*find_object)(uint32_t);
} MenuIndexedSources;

extern const SnesRecompPpuMaterial lufia2_menu_materials[6];

void Lufia2MenuIndexedLayoutReset(void);
const Lufia2MenuUiIndexedLayout *Lufia2MenuBuildIndexedLayout(const MenuIndexedSources *sources);

static inline bool MenuBlitObjectEqual(const Lufia2MenuUiObject *a, const Lufia2MenuUiObject *b) {
    return a->id == b->id && a->parent == b->parent && a->x == b->x && a->y == b->y &&
        a->width == b->width && a->height == b->height && a->kind == b->kind && a->slot == b->slot;
}

static inline bool MenuBlitTargetEqual(const MenuDestination *a, const MenuDestination *b) {
    return a->x == b->x && a->y == b->y && a->width == b->width &&
        a->height == b->height && a->visible == b->visible;
}

static inline bool MenuPrimitiveObjectsEqual(const Lufia2MenuUiObject *previous,
    const Lufia2MenuUiObject *current,unsigned count) {
    for(unsigned i=0;i<count;++i)
        if(!MenuBlitObjectEqual(previous+i,current+i)) return false;
    return true;
}

static inline bool MenuPrimitiveTargetsEqual(const MenuDestination *previous,
    const MenuDestination *current,unsigned count) {
    /* Return-by-value structs have unspecified padding. Cache decisions must
     * compare destination fields, never stack bytes outside those fields. */
    for(unsigned i=0;i<count;++i)
        if(!MenuBlitTargetEqual(previous+i,current+i)) return false;
    return true;
}

static inline unsigned MenuPrimitiveMaterial(const SnesPpuRasterBand *band,unsigned plane) {
    const unsigned layer=plane==0?0:plane==1?2:4;
    const unsigned logic_offset=offsetof(Ppu,wbgobjlog)-offsetof(Ppu,inidisp);
    const unsigned logic=band->regs[logic_offset]|(unsigned)band->regs[logic_offset+1u]<<8;
    const bool isolated=((band->cgadsub&63u) || band->window_sel || logic) &&
        ((band->cgadsub&(1u<<layer)) || (band->cgwsel>>6) || band->window_sel || logic);
    return plane+(isolated?0u:3u);
}

static inline unsigned MenuFrameSliceCoordinate(unsigned x, unsigned target, unsigned source) {
    unsigned edge = source < 32 ? source / 2 : 16;
    if (x < edge) return x;
    if (x >= target - edge) return source - (target - x);
    return edge + (x - edge) % (source > edge * 2 ? source - edge * 2 : 1);
}

#endif
