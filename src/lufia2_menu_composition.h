#ifndef LUFIA2_MENU_COMPOSITION_H
#define LUFIA2_MENU_COMPOSITION_H

#include "lufia2_menu_layout_cache.h"

typedef struct MenuCompositionSources {
    const Lufia2MenuUiObject *objects;
    const MenuDestination *targets;
    const uint32_t (*planes)[HEIGHT][WIDTH];
    const uint16_t (*priority)[HEIGHT][WIDTH];
    const uint16_t (*background)[WIDTH];
    const uint8_t (*coverage)[HEIGHT][WIDTH];
    const uint8_t (*sprite_owner)[WIDTH];
    const uint16_t (*text_owner)[WIDTH];
    const uint8_t *oam_owners;
    const uint32_t (*highlight)[kPpuBufWidth];
    uint64_t region_generation;
    unsigned count;
    unsigned width;
    bool native_base;
    bool move_highlight;
    uint64_t (*clock)(void);
    uint64_t *check_time;
    uint64_t *resolve_time;
    uint64_t *compile_time;
    void (*resolve_targets)(void);
} MenuCompositionSources;

const SnesRecompBlitPlan *Lufia2MenuBuildBlitPlan(const MenuCompositionSources *sources,
                                                  bool (*resolve_rows)(uint32_t *, uint32_t, size_t,
                                                                       SnesRecompPpuJobImage[4], uint16_t *,
                                                                       unsigned, unsigned),
                                                  bool (*resolve_all)(uint32_t *, uint32_t, size_t,
                                                                      SnesRecompPpuJobImage[4], uint16_t *));
const Lufia2MenuUiPrimitivePlan *Lufia2MenuBuildPrimitives(const MenuCompositionSources *sources,
                                                           const SnesRecompPpuFrame *graphics);

void Lufia2MenuBlitStats(Lufia2MenuUiCacheStats *stats);
void Lufia2MenuPrimitiveStats(Lufia2MenuUiCacheStats *stats);
void Lufia2MenuBlitSourceRegionsChanged(void);

#endif
