#ifndef LUFIA2_FRAME_OWNER_BOUNDARY_H
#define LUFIA2_FRAME_OWNER_BOUNDARY_H

#include <stdint.h>

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
#include "world_frame_owner.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
#include "field_region_owner.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
#include "battle_upkeep_owner.h"
#endif

typedef enum NativeFrameOwner {
    FRAME_OWNER_NONE,
    FRAME_OWNER_WORLD_FRAME,
    FRAME_OWNER_FIELD_REGION,
    FRAME_OWNER_BATTLE_UPKEEP,
} NativeFrameOwner;

static inline NativeFrameOwner Lufia2FrameOwnerAt(uint32_t pc) {
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
    if (Lufia2DecompWorldFrameEntry(pc))
        return FRAME_OWNER_WORLD_FRAME;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    if (Lufia2DecompFieldRegionEntry(pc))
        return FRAME_OWNER_FIELD_REGION;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
    if (Lufia2DecompBattleUpkeepEntry(pc))
        return FRAME_OWNER_BATTLE_UPKEEP;
#endif
    return FRAME_OWNER_NONE;
}

#endif
