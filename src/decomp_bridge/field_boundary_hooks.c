#include "field_boundary_hooks.h"

FieldBoundaryHook Lufia2FieldBoundaryHookFor(uint32_t site) {
    switch (site) {
    case 0x83a692u: case 0x83a6a6u:
        return FIELD_BOUNDARY_SCENE_SLOT_RESET;
    case 0x83a6c7u: case 0x83a6d5u:
        return FIELD_BOUNDARY_SCENE_SLOT_CLAIM;
    case 0x81e308u: case 0x81e310u: case 0x81e339u: case 0x81e33du:
    case 0x81e352u: case 0x81e369u: case 0x81e380u: case 0x81e7ecu:
        return FIELD_BOUNDARY_BATTLE_TURN_SUPPORT;
    case 0x8188e9u:
        return FIELD_BOUNDARY_BATTLE_TILEMAP;
    case 0x808922u:
        return FIELD_BOUNDARY_MENU_NUMBER;
    case 0x81b680u:
        return FIELD_BOUNDARY_SPRITE_OVERLAY;
    case 0x838007u:
        return FIELD_BOUNDARY_FIELD_FRAME;
    case 0x83a746u:
        return FIELD_BOUNDARY_ACTOR_FINE_POSITION;
    case 0x83a7cau: case 0x83a804u:
        return FIELD_BOUNDARY_FIELD_REBUILD;
    case 0x83b580u:
        return FIELD_BOUNDARY_MAP_LOAD_COMMIT;
    case 0x859ddau: case 0x859df0u:
        return FIELD_BOUNDARY_TURN_DISPLAY;
    case 0x85ecdbu: case 0x85ecdeu: case 0x85ece3u:
        return FIELD_BOUNDARY_BATTLE_QUEUE;
    case 0x85ec85u: case 0x85ec8fu: case 0x869288u:
        return FIELD_BOUNDARY_FRAME_DECISION;
    case 0x859c68u: case 0x859cc4u:
        return FIELD_BOUNDARY_BATTLE_DISPLAY;
    case 0x81d60eu:
        return FIELD_BOUNDARY_TARGET_MARKER;
    case 0x809cb8u: case 0x809cd9u: case 0x809d00u: case 0x809d35u:
    case 0x80bce4u: case 0x80bcf5u: case 0x80bd02u: case 0x80bd08u:
    case 0x80bd3cu:
        return FIELD_BOUNDARY_FIELD_TEXT;
    case 0x83823bu: case 0x838285u:
        return FIELD_BOUNDARY_FIELD_REGION;
    case 0x8381c6u: case 0x8381cfu: case 0x8381dbu: case 0x8381fau:
        return FIELD_BOUNDARY_FIELD_TRIGGER;
    case 0x80834cu:
        return FIELD_BOUNDARY_BATTLE_MULTIPLY;
    case 0x848c91u:
        return FIELD_BOUNDARY_SWIRL_RIM;
    case 0x848cddu: case 0x848ce7u: case 0x848cf3u:
        return FIELD_BOUNDARY_SWIRL_HDMA;
    case 0x848d4du:
        return FIELD_BOUNDARY_COUNTER_WAIT;
    case 0x81d593u: case 0x81d5b2u: case 0x81d5b7u: case 0x81d5e7u:
    case 0x81d603u: case 0x81d623u:
        return FIELD_BOUNDARY_TARGET_CURSOR;
    case 0x80cbaeu: case 0x80cbbdu: case 0x80cbf6u: case 0x80cbf9u:
    case 0x80cc09u:
        return FIELD_BOUNDARY_EVENT_TIMER;
    case 0x81ccecu:
        return FIELD_BOUNDARY_BATTLE_PARTY_INPUT;
    case 0x81d638u: case 0x81d648u: case 0x81d64eu:
        return FIELD_BOUNDARY_BATTLE_TARGET_INPUT;
    case 0x81d58du: case 0x81d7c5u:
        return FIELD_BOUNDARY_TARGET_NAME;
    case 0x818a8cu: case 0x818acfu:
        return FIELD_BOUNDARY_BEGIN_EFFECT_SLOT;
    case 0x818b69u: case 0x818b95u:
        return FIELD_BOUNDARY_EFFECT_BACKGROUND;
    case 0x818a76u: case 0x818ab9u: case 0x818b2du: case 0x818b3cu:
    case 0x818b4bu: case 0x818b5au: case 0x818bc1u: case 0x818bcbu:
        return FIELD_BOUNDARY_EFFECT_RETURN;
    case 0x818bfbu:
        return FIELD_BOUNDARY_EFFECT_CLEAR;
    case 0x81de88u: case 0x81de8eu: case 0x81de93u: case 0x81de95u:
    case 0x81dea2u:
        return FIELD_BOUNDARY_BATTLE_RESULT;
    case 0x83bb93u: case 0x83bba1u: case 0x83bba5u: case 0x83bbcfu:
    case 0x83bbd1u: case 0x83bbdau:
        return FIELD_BOUNDARY_ACTOR_SLOT;
    case 0x85ec9au:
        return FIELD_BOUNDARY_BATTLE_INPUT;
    case 0x818a7eu: case 0x818aaau: case 0x818ab4u: case 0x818ac1u:
    case 0x818b1bu: case 0x818b25u:
        return FIELD_BOUNDARY_EFFECT_SLOT;
    case 0x83ab4fu:
        return FIELD_BOUNDARY_ACTOR_RECORD;
    case 0x83c0efu:
        return FIELD_BOUNDARY_PLAYER_STEP;
    case 0x828b0cu:
        return FIELD_BOUNDARY_MENU_CURSOR_POLL;
    case 0x8293ccu: case 0x868b52u: case 0x868b6fu: case 0x869756u:
        return FIELD_BOUNDARY_FRAME_RESTORE;
    case 0x818a95u: case 0x818b08u:
        return FIELD_BOUNDARY_EFFECT_DISPATCH;
    case 0x81cb99u: case 0x81cbb8u: case 0x81cc93u: case 0x81ccafu:
        return FIELD_BOUNDARY_COMMAND_TILE;
    case 0x81cbb2u:
        return FIELD_BOUNDARY_BATTLE_COMMAND_LOOP;
    case 0x818b34u: case 0x818b3au: case 0x81cbf1u: case 0x81cc07u:
        return FIELD_BOUNDARY_BATTLE_COMMAND_INPUT;
    default:
        break;
    }
    if (site >= 0x8293c2u && site <= 0x8293c4u)
        return FIELD_BOUNDARY_MENU_SAVE_WAIT;
    if (site >= 0x80837eu && site < 0x80844eu && (site - 0x80837eu) % 13u == 0u)
        return FIELD_BOUNDARY_BATTLE_TURN_SUPPORT;
    if ((site >= 0x8093feu && site <= 0x809553u) ||
        (site >= 0x809911u && site <= 0x8099b1u) ||
        (site >= 0x8099fdu && site <= 0x809a33u))
        return FIELD_BOUNDARY_SOUND;
    if (site >= 0x808eefu && site <= 0x808f92u)
        return FIELD_BOUNDARY_DECOMPRESSION;
    if (site >= 0x8087fcu && site < 0x80882eu)
        return FIELD_BOUNDARY_FIELD_TILEMAP;
    return FIELD_BOUNDARY_UNOWNED;
}


#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "common_cpu_infra.h"
#include "frame_return_host.h"
#include "frame_returns.h"
#include "native_span_clock.h"
#include "snes/snes.h"

bool Lufia2RunDirectFieldHook(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, bool (*owns)(uint32_t, InterpPreOpcodeHook)) {
    const FieldHookExecutionHost *host = &lufia2_field_hook_execution_host;
    const FrameReturnHost *frame = &lufia2_frame_return_host;
    const long cap = host->step_cap();
    if (*steps < 0 || cap < *steps || cap - *steps < 16 || g_snes->inIrq || *frame->bus_timing_active ||
        *host->redirect_valid || *frame->continuous_read_epoch > UINT64_MAX - 16u ||
        cpu->master_cycles >= *lufia2_native_span_timing.deadline)
        return false;
    const FrameReturnHook *registered = FindFrameReturnHook(*pc);
    if (!registered || !owns(*pc, registered->hook))
        return false;
    const InterpPreOpcodeHook hook = registered->hook;
    const int blocked = *frame->interrupt_blocked;
    const unsigned previous_budget = *frame->poll_opcode_budget;
    int previous_window = 0;
    if (host->opcode_window) {
        previous_window = *host->opcode_window;
        *host->opcode_window = 1;
    }
    const long room = cap - *steps;
    *frame->interrupt_blocked = 0;
    *frame->auto_quiescent = 1;
    *frame->batch_allowed = 1;
    *frame->poll_opcode_budget = room > LUFIA2_FRAME_POLL_MAX_OPCODES
        ? LUFIA2_FRAME_POLL_MAX_OPCODES : (unsigned)room;
    hook(cpu, *pc);
    *frame->interrupt_blocked = blocked;
    *frame->poll_opcode_budget = previous_budget;
    if (host->opcode_window)
        *host->opcode_window = previous_window;
    if (!*host->redirect_valid)
        return false;
    *pc = *host->redirect_pc;
    *host->redirect_valid = 0;
    Lufia2DecompFrameReturnContinue(steps, 1, write_epoch, dynamic_epoch);
    ++*steps;
    return true;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_SERVICES) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "actor_record_offsets_clock.h"
#include "battle_command_tile_opcode.h"
#include "battle_input_clock.h"
#include "battle_round_outcome.h"
#include "battle_target_continuation.h"
#include "effect_dispatch_clock.h"
#include "effect_frame_clock.h"
#include "field_scene_boundaries.h"
#include "field_scene_hooks.h"
#include "frame_decision_clock.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "host_events.h"
#include "lufia2_map_load.h"
#include "menu_and_sound_wait_spans.h"
#include "menu_control_spans.h"
#include "menu_timing_hooks.h"
#include "native_wait.h"
#include "session_actor_runtime.h"

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
#include "lufia2/battle_effect_slot_steps.h"
#endif
#if defined(LUFIA2_FIELD_RUNTIME_BATTLE_TARGET_MARKER_CLOCK)
#include "battle_target_marker_clock.h"
#endif
#if defined(LUFIA2_FIELD_RUNTIME_BATTLE_TARGET_NAME_CLOCK)
#include "battle_target_name_clock.h"
#endif
#if defined(LUFIA2_FIELD_RUNTIME_EFFECT_CLEAR_CLOCK)
#include "effect_clear_clock.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
bool Lufia2DecompBattleQueueHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
bool Lufia2DecompTurnDisplayRegionHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

bool Lufia2DecompActorFinePositionHookOwned(uint32_t, InterpPreOpcodeHook);

bool Lufia2DecompDecompressHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompTilemapStepHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompBattleCommandLoopHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompSpriteOverlayHookOwned(uint32_t, InterpPreOpcodeHook);
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
bool Lufia2DecompBattleDisplayHookOwned(uint32_t, InterpPreOpcodeHook);
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
bool Lufia2DecompTextStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

bool Lufia2DecompBattleMultiplyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompBattleTilemapHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompSoundBoundaryHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompBattleTurnSupportHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
bool Lufia2DecompSceneSlotResetHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompSceneClaimStepHookOwned(uint32_t, InterpPreOpcodeHook);
#endif

static bool MapLoadCommitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x83b580u && hook == Lufia2DecompMapLoadCommitBoundary;
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
bool Lufia2MenuWindowNumberHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x808922u && hook == Lufia2DecompMenuNumber;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
bool Lufia2BattleEffectReturnHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x818bc1u || pc == 0x818bcbu || pc == 0x818a76u || pc == 0x818ab9u ||
            pc == 0x818b2du || pc == 0x818b3cu || pc == 0x818b4bu || pc == 0x818b5au) &&
        Lufia2DecompEffectFrameHookEnd(pc, hook) != 0u;
}
#endif

static const FieldBoundaryHookOwned field_boundary_hooks[FIELD_BOUNDARY_HOOK_COUNT] = {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    [FIELD_BOUNDARY_MENU_SAVE_WAIT] = Lufia2DecompMenuWaitSaveHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
    [FIELD_BOUNDARY_SCENE_SLOT_RESET] = Lufia2DecompSceneSlotResetHookOwned,
    [FIELD_BOUNDARY_SCENE_SLOT_CLAIM] = Lufia2DecompSceneClaimStepHookOwned,
#endif
    [FIELD_BOUNDARY_BATTLE_TURN_SUPPORT] = Lufia2DecompBattleTurnSupportHookOwned,
    [FIELD_BOUNDARY_SOUND] = Lufia2DecompSoundBoundaryHookOwned,
    [FIELD_BOUNDARY_BATTLE_TILEMAP] = Lufia2DecompBattleTilemapHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    [FIELD_BOUNDARY_MENU_NUMBER] = Lufia2MenuWindowNumberHookOwned,
#endif
    [FIELD_BOUNDARY_SPRITE_OVERLAY] = Lufia2DecompSpriteOverlayHookOwned,
    [FIELD_BOUNDARY_DECOMPRESSION] = Lufia2DecompDecompressHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
    [FIELD_BOUNDARY_FIELD_FRAME] = Lufia2DecompFieldFrameHookOwned,
#endif
    [FIELD_BOUNDARY_ACTOR_FINE_POSITION] = Lufia2DecompActorFinePositionHookOwned,
    [FIELD_BOUNDARY_FIELD_REBUILD] = Lufia2DecompFieldRebuildHookOwned,
    [FIELD_BOUNDARY_FIELD_TILEMAP] = Lufia2DecompTilemapStepHookOwned,
    [FIELD_BOUNDARY_MAP_LOAD_COMMIT] = MapLoadCommitHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    [FIELD_BOUNDARY_TURN_DISPLAY] = Lufia2DecompTurnDisplayRegionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
    [FIELD_BOUNDARY_BATTLE_QUEUE] = Lufia2DecompBattleQueueHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    [FIELD_BOUNDARY_FRAME_DECISION] = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
    [FIELD_BOUNDARY_BATTLE_DISPLAY] = Lufia2DecompBattleDisplayHookOwned,
#endif
#if defined(LUFIA2_FIELD_RUNTIME_BATTLE_TARGET_MARKER_CLOCK)
    [FIELD_BOUNDARY_TARGET_MARKER] = Lufia2DecompTargetMarkerHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    [FIELD_BOUNDARY_FIELD_TEXT] = Lufia2DecompTextStepHookOwned,
#endif
    [FIELD_BOUNDARY_FIELD_REGION] = Lufia2DecompFieldRegionHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    [FIELD_BOUNDARY_FIELD_TRIGGER] = Lufia2DecompFieldTriggerFrontHookOwned,
#endif
    [FIELD_BOUNDARY_BATTLE_MULTIPLY] = Lufia2DecompBattleMultiplyHookOwned,
    [FIELD_BOUNDARY_SWIRL_RIM] = Lufia2DecompSwirlRimHookOwned,
    [FIELD_BOUNDARY_SWIRL_HDMA] = Lufia2DecompSwirlHdmaHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    [FIELD_BOUNDARY_COUNTER_WAIT] = Lufia2NativeCounterWaitHookOwned,
#endif
    [FIELD_BOUNDARY_TARGET_CURSOR] = Lufia2DecompTargetCursorHookOwned,
    [FIELD_BOUNDARY_EVENT_TIMER] = Lufia2DecompEventTimerStepHookOwned,
    [FIELD_BOUNDARY_BATTLE_PARTY_INPUT] = Lufia2DecompBattlePartyInputHookOwned,
    [FIELD_BOUNDARY_BATTLE_TARGET_INPUT] = Lufia2DecompBattleTargetInputHookOwned,
#if defined(LUFIA2_FIELD_RUNTIME_BATTLE_TARGET_NAME_CLOCK)
    [FIELD_BOUNDARY_TARGET_NAME] = Lufia2DecompTargetNameHookOwned,
#endif
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    [FIELD_BOUNDARY_BEGIN_EFFECT_SLOT] = Lufia2DecompEffectBeginSlotHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    [FIELD_BOUNDARY_EFFECT_BACKGROUND] = Lufia2DecompEffectBackgroundHookOwned,
    [FIELD_BOUNDARY_EFFECT_RETURN] = Lufia2BattleEffectReturnHookOwned,
#endif
#if defined(LUFIA2_FIELD_RUNTIME_EFFECT_CLEAR_CLOCK)
    [FIELD_BOUNDARY_EFFECT_CLEAR] = Lufia2DecompEffectClearHookOwned,
#endif
    [FIELD_BOUNDARY_BATTLE_RESULT] = Lufia2DecompBattleResultHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    [FIELD_BOUNDARY_ACTOR_SLOT] = Lufia2DecompActorSlotPhaseHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    [FIELD_BOUNDARY_BATTLE_INPUT] = Lufia2DecompBattleInputHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    [FIELD_BOUNDARY_EFFECT_SLOT] = Lufia2DecompEffectSlotHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    [FIELD_BOUNDARY_ACTOR_RECORD] = Lufia2DecompActorRecordOffsetsHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    [FIELD_BOUNDARY_PLAYER_STEP] = Lufia2DecompPlayerStepHookOwned,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    [FIELD_BOUNDARY_MENU_CURSOR_POLL] = Lufia2DecompCursorPollHookOwned,
#endif
    [FIELD_BOUNDARY_FRAME_RESTORE] = Lufia2DecompFrameRestoreHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    [FIELD_BOUNDARY_EFFECT_DISPATCH] = Lufia2DecompEffectDispatchHookOwned,
#endif
    [FIELD_BOUNDARY_COMMAND_TILE] = Lufia2DecompCommandTileHookOwned,
    [FIELD_BOUNDARY_BATTLE_COMMAND_LOOP] = Lufia2DecompBattleCommandLoopHookOwned,
    [FIELD_BOUNDARY_BATTLE_COMMAND_INPUT] = Lufia2DecompBattleCommandInputHookOwned,
};

FieldBoundaryHookOwned Lufia2FindDirectFieldBoundaryOwner(uint32_t site) {
    return field_boundary_hooks[Lufia2FieldBoundaryHookFor(site)];
}
#endif
