#include "field_return_runtime.h"

#include "actor_record_offsets_clock.h"
#include "battle_display_spans.h"
#include "battle_effect_commands.h"
#include "battle_effect_opcodes.h"
#include "battle_input_clock.h"
#include "boot_nmi_wait.h"
#include "buffer_spans.h"
#include "display_opcode_spans.h"
#include "effect_dispatch_clock.h"
#include "effect_frame_clock.h"
#include "field_scene_boundaries.h"
#include "frame_decision_clock.h"
#include "frame_owner_boundary.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "logo_wait_clock.h"
#include "menu_and_sound_wait_spans.h"
#include "menu_branch_spans.h"
#include "menu_control_spans.h"
#include "native_continuation.h"
#include "native_span_clock.h"
#include "native_wait.h"
#include "owner_runner_host.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(LUFIA2_FIELD_RUNTIME_ACTION_CLEAR_CLOCK)
#include "action_clear_clock.h"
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

#include "frame_return_host.h"
#include "field_instruction_clock.h"
#include "scheduler_admission.h"
#include "host_events.h"
#include "lufia2_map_load.h"

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
#include "lufia2/battle_effect_slot_steps.h"
#endif

#include "battle_command_continuation.h"
#include "battle_display_continuation.h"
#include "battle_effect_slot_flow.h"
#include "battle_input_continuation.h"
#include "battle_command_selection.h"
#include "battle_command_draw.h"
#include "battle_queue_transfer.h"
#include "battle_target_input.h"
#include "field_ui_requests.h"
#include "menu_panel_slide.h"
#include "battle_upload_requests.h"
#include "menu_window_request.h"
#include "menu_input_resume.h"
#include "battle_effect_dispatch.h"
#include "battle_script_frames.h"
#include "menu_redraw.h"
#include "menu_frame_waits.h"
#include "field_frame_wait_return.h"
#include "field_frame_tail.h"
#include "field_frame_services.h"
#include "field_map_routes.h"
#include "field_text_recovery.h"
#include "menu_palette_panel.h"
#include "frame_counter_wait.h"
#include "battle_party_command_tiles.h"
#include "battle_input_routes.h"
#include "battle_effect_routes.h"
#include "battle_effect_frame.h"
#include "shop_menu_resume.h"
#include "field_boundary_hooks.h"
#include "menu_selection_return.h"
#include "name_entry_return.h"
#include "battle_frame_render.h"
#include "battle_frame_upkeep.h"
#include "battle_prepared_display.h"
#include "battle_opening.h"
#include "battle_result_continuation.h"
#include "battle_round_outcome.h"
#include "battle_script_steps.h"
#include "field_fade_continuation.h"
#include "map_fade_recovery.h"
#include "field_map_recovery.h"
#include "field_contact_continuation.h"
#include "field_region_continuation.h"
#include "field_player_continuation.h"
#include "battle_target_continuation.h"
#include "battle_target_hooks.h"
#include "field_text_continuation.h"
#include "map_install_continuation.h"
#include "map_graphics_continuation.h"
#include "map_reload_presentation.h"
#include "menu_map_reload.h"
#include "menu_frame_continuation.h"
#include "menu_counter_caller.h"
#include "palette_counter_continuation.h"
#include "menu_status_continuation.h"
#include "save_and_name_menu.h"
#include "field_scene_hooks.h"
#include "scene_actor_continuation.h"
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
#include "battle_sprite_continuation.h"
#endif

bool Lufia2DecompRunDirectFieldReturn(CpuState *cpu, uint32_t *pc, long *steps, int *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)result;
    return false;
#else
    return Lufia2RunDirectFieldReturn(&lufia2_field_return_runtime, cpu, pc, steps, result);
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)

void Lufia2DecompRunDirectFieldPreparation(CpuState *cpu, uint32_t *pc, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
#else
    uint64_t write_epoch, dynamic_epoch;
    Lufia2RunDirectFieldHook(cpu, pc, steps, &write_epoch, &dynamic_epoch,
        Lufia2DecompFieldFrameHookOwned);
#endif
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static void RunDirectActorSlotEntry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (cpu->PB != 0x83u || g_snes->inNmi ||
        !Lufia2RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorSlotPhaseHookOwned))
        return;
    if (*pc == 0x83bba1u)
        Lufia2RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorSlotPhaseHookOwned);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_SERVICES)
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
bool Lufia2DecompBattleQueueHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
bool Lufia2DecompTurnDisplayRegionHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

bool Lufia2DecompDecompressHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompBattleCommandLoopHookOwned(uint32_t, InterpPreOpcodeHook);
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
bool Lufia2DecompBattleDisplayHookOwned(uint32_t, InterpPreOpcodeHook);
#endif

bool Lufia2DecompBattleMultiplyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompBattleTilemapHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompSoundBoundaryHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompBattleTurnSupportHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
bool Lufia2DecompSceneSlotResetHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompSceneClaimStepHookOwned(uint32_t, InterpPreOpcodeHook);
#endif

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN)
bool Lufia2DecompSelectResumeHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

DirectFieldCallFlow RunDirectFieldCall(CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    static const DirectFieldCallHost host = {
        .target_excluded = Lufia2FieldBridgeBounceTargetExcluded,
        .dispatch = Lufia2DispatchPairedFieldCall,
    };
    return Lufia2RunDirectFieldCall(&host, cpu, pc, target, frame_size, steps,
        step_cap, write_epoch, dynamic_epoch, result, run_boundary);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "actor_record_continuation.h"

#include "actor_slot_traversal.h"
#include "field_player_slot.h"

static DirectFieldCallFlow RunDirectActorSlotCalls(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const ActorSlotTraversalHost host = {
        .resume_record = Lufia2ResumeActorRecord,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
        .resume_probe = Lufia2RunActorPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
        .resume_player = Lufia2RunPlayerSlotContinuation,
        .resume_nested_record = Lufia2ResumeNestedActorRecord,
#endif
    };
    return Lufia2RunActorSlotTraversal(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
#include "field_event_timer.h"

static bool ResumeDirectFieldEventTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static bool RunDirectFieldIdleBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

#include "field_trigger_continuation.h"

static const FieldTriggerHost field_trigger = {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .resume_idle = RunDirectFieldIdleBody,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .resume_graphics = true,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    .resume_region_script = Lufia2RunFieldRegionScriptCall,
#endif
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .resume_return = true,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    .resume_player_probe = Lufia2ResumeFieldPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    .resume_region_owner = RunNativeFieldRegionOwner,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    .resume_region_children = true,
#endif
};

static DirectFieldCallFlow RunDirectFieldContactTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack,
    uint16_t return_word, int *result) {
    return Lufia2RunFieldContactTail(&field_trigger, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, parent_stack, return_word, result);
}

static DirectFieldCallFlow RunDirectFieldTriggerFront(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t return_word, int *result) {
    return Lufia2RunFieldTriggerFront(&field_trigger, cpu, pc, steps, cap, write_epoch, dynamic_epoch, return_word, result);
}

#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool FieldFrameWaitDeadlineReached(const CpuState *cpu) {
    return cpu->master_cycles >= *lufia2_native_span_timing.deadline;
}

static bool RunDirectFieldWait(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldFramePollHost host = {
        .deadline_reached = FieldFrameWaitDeadlineReached,
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2RunFieldFrameWait(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

static bool ResumeDirectFieldFrameTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldFrameTailHost host = {
        .status_request = Lufia2ResumeFieldStatusRequest,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        .resume_wait = RunDirectFieldWait,
#endif
    };
    return Lufia2ResumeFieldFrameTail(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool MenuWorldWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x8293c6u || pc == 0x8293c8u || pc == 0x8293cau ||
        pc == 0x868b4cu || pc == 0x868b4eu || pc == 0x868b50u ||
        pc == 0x869752u || pc == 0x869754u) &&
        Lufia2DecompFramePollHookIsNative(hook);
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)

static bool RunDirectMenuWait(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuFrameWaitHost host = {
        .scheduler_ready = Lufia2MenuWaitSchedulerReady,
        .has_hook = Lufia2SchedulerWaitHasHook,
        .world_owned = MenuWorldWaitHookOwned,
        .save_owned = Lufia2DecompMenuWaitSaveHookOwned,
    };
    return Lufia2RunMenuWait(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static bool ResumeDirectMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

static bool RunDirectMenuWindowRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuWindowRequestHost host = {
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .run_span = RunDirectSpan,
        .string_call_frame = RunMenuStringCallFrame,
        .string_begin = RunMenuStringStart,
        .resume_string = ResumeDirectMenuWindowString,
        .resume_request = ResumeDirectMenuWindowRequestReturn,
#endif
    };
    return Lufia2RunMenuWindowRequest(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool ResumeDirectMenuNameEntryChoice(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectShopChoice(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

static bool RunDirectMenuRedraw(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuRedrawHost host = {
        .name_choice = ResumeDirectMenuNameEntryChoice,
        .shop_choice = ResumeDirectShopChoice,
        .window_request = RunDirectMenuWindowRequest,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .run_span = RunDirectSpan,
        .blink = RunMenuCursorBlink,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .menu_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
        .sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
#endif
    };
    return Lufia2RunMenuRedraw(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectMenuButtonSpan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, bool returning) {
    if (returning)
        return RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch, RunMenuButtonBoundary);
    return Lufia2RunDirectBudgetedSpan(cpu, pc, 0xa9u, steps, cap,
        write_epoch, dynamic_epoch, RunMenuButtonMasks);
}

#endif

static const MenuInputResumeHost menu_input_resume = {
    .ready = Lufia2MenuInputSchedulerReady,
    .cursor_owned = Lufia2DecompCursorPollHookOwned,
    .redraw = RunDirectMenuRedraw,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .button_span = RunDirectMenuButtonSpan,
#endif
};

static bool RunDirectMenuButtonsReset(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunMenuButtonsReset(&menu_input_resume, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}

static bool RunDirectMenuInputResume(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunMenuInputResume(&menu_input_resume, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
static bool ResumeDirectHorizontalMenuSlide(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectVerticalMenuSlide(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
static bool ResumeDirectMenuFrameCountdown(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
static bool RunDirectSpriteWaitReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const SpriteWaitReturnHost host = {
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
        .horizontal_slide = ResumeDirectHorizontalMenuSlide,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .vertical_slide = ResumeDirectVerticalMenuSlide,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
        .countdown = ResumeDirectMenuFrameCountdown,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        .menu_input = RunDirectMenuInputResume,
#endif
    };
    return Lufia2RunSpriteWaitReturn(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif

bool Lufia2DecompMenuFadeHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool ResumeDirectMenuCounterCaller(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectSelectFieldReload(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectSelectPoll(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuSelectionHost host = {
        .boundary_ready = Lufia2DirectFieldBoundaryReadyWithHook,
        .owns_hook = Lufia2DecompSelectResumeHookOwned,
        .menu_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .resume_field_reload = ResumeDirectSelectFieldReload,
#endif
    };
    return Lufia2ResumeMenuSelection(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
static WorldFrameOwnerFlow RunWorldWaitOwner(CpuState *cpu, uint32_t *pc, long *steps, long cap, int *result) {
    if (!Lufia2WorldFrameOwnerAvailable() || *steps < 0)
        return WORLD_FRAME_OWNER_DECLINED;
    return Lufia2RunWorldFrameOwnerBounded(RunNativeWorldFrameOwner, cpu, pc, steps, cap, result);
}
#endif

static bool RunDirectFrameWaitReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldFrameWaitHost host = {
        .field_return_ready = Lufia2FieldFrameReturnReady,
        .cave_swirl = Lufia2RunBattleSwirlFramePrefix,
        .menu_counter = ResumeDirectMenuCounterCaller,
#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .select_poll = ResumeDirectSelectPoll,
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
        .world_wait = true,
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
        .decision_owned = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
        .run_world_owner = RunWorldWaitOwner,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
        .sprite_return = RunDirectSpriteWaitReturn,
#endif
    };
    return Lufia2RunFieldFrameWaitReturn(&host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
#include "lufia2/battle_effect_slot_steps.h"

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN)

static bool RunDirectBattleEffectCommandTail(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleEffectTailHost host = {
        .run_span = RunDirectSpan,
        .return_command = RunBattleEffectDispatchReturn,
        .displacement_setup = RunBattleEffectDisplacementSetup,
        .repeat = RunBattleEffectRepeat,
    };
    return Lufia2RunBattleEffectCommandTail(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}

#endif

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
static bool RunDirectEffectCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunEffectCommand(Lufia2DecompRunEffectCommandStep, cpu, pc,
        steps, step_cap, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)

static bool ResumeDirectBattleSlotCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleSlotCommand(Lufia2DecompEffectDispatchHookOwned,
        RunDirectEffectCommand, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) || defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
static const BattleEffectSlotsHost battle_effect_slots = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .frame_return_owned = Lufia2BattleEffectReturnHookOwned,
#endif
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    .begin_slot_owned = Lufia2DecompEffectBeginSlotHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    .dispatch_owned = Lufia2DecompEffectDispatchHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .command_matches = Lufia2BattleSlotCommandCallerMatches,
    .resume_command = ResumeDirectBattleSlotCommand,
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .run_command = RunDirectEffectCommand,
#endif
};
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
static bool RunDirectBattleEffectSlots(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleEffectSlots(&battle_effect_slots, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
static bool RunDirectBattleSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleSlotStart(&battle_effect_slots, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
int Lufia2DirectSpriteOwnerCrossed(uint16_t stack_after_return) {
    return Lufia2FieldBridgeOwnerCrossed(stack_after_return);
}

int Lufia2DirectSpriteBounceEnabled(void) {
    return Lufia2FieldBridgeBounceEnabled();
}
#endif

static const BattleScriptFrameHost battle_script_frame = {
    .command_opcode = Lufia2DecompRunEffectCommandStep,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    .dispatch_owned = Lufia2DecompEffectDispatchHookOwned,
    .resume_dispatch = Lufia2ResumeBattleEffectDispatch,
    .resume_command = RunDirectEffectCommand,
    .resume_sprites = Lufia2ResumeBattleSpriteRebuild,
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .run_span = RunDirectSpan,
    .yield = RunBattleEffectYield,
    .return_command = RunBattleEffectDispatchReturn,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    .resume_slots = RunDirectBattleEffectSlots,
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    .resume_slot_start = RunDirectBattleSlotStart,
#endif
#endif
#endif
};

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectBattleScriptYield(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleScriptYield(&battle_script_frame, cpu,
        pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectBattleEffectCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleEffectCommand(&battle_script_frame, cpu,
        pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool RunDirectBattleQueueRows(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)

static const BattleUploadRequestsHost battle_upload_requests = {
    .frame_return_owned = Lufia2BattleEffectReturnHookOwned,
    .background_owned = Lufia2DecompEffectBackgroundHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
    .command_input_owned = Lufia2DecompBattleCommandInputHookOwned,
    .display_opcode = Lufia2DecompRunBattleDisplayOpcode,
    .write_word = Lufia2FieldBridgeWriteWord,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .queue_rows = RunDirectBattleQueueRows,
#endif
#endif
};

#endif

static bool RunDirectBattleInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleInputHost host = {
        .scheduler_ready = Lufia2BattleInputSchedulerReady,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        .frame_return_owned = Lufia2BattleEffectReturnHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
        .slot_owned = Lufia2DecompEffectSlotHookOwned,
        .run_slot_head = Lufia2RunBattleEffectSlotHead,
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
        .begin_slot_owned = Lufia2DecompEffectBeginSlotHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
        .dispatch_owned = Lufia2DecompEffectDispatchHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
        .run_effect_command = RunDirectEffectCommand,
#endif
#endif
#endif
#endif
#endif
    };
    return Lufia2RunBattleInput(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

#endif

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER) && !defined(SNES_COSIM) &&     !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectResultBattleUpkeep(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!Lufia2DecompBattleUpkeepEntry(*pc) || !Lufia2WorldFrameOwnerAvailable() ||
        Lufia2SchedulerObserversActive() || *lufia2_field_admission_host.pc_trace ||
        lufia2_field_admission_host.trace_enabled() || *steps < 0 || cap - *steps < 32)
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    const BattleUpkeepOwnerFlow flow = RunNativeBattleUpkeepOwner(cpu, &registers,
        pc, steps, write_epoch, dynamic_epoch, cap, false, true, result);
    if (flow != BATTLE_UPKEEP_OWNER_CONTINUE)
        return flow == BATTLE_UPKEEP_OWNER_FINISHED;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool RunDirectBattleTargetName(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleTargetNameHost host = {
        .cursor_owned = Lufia2DecompTargetCursorHookOwned,
#if defined(LUFIA2_FIELD_RUNTIME_BATTLE_TARGET_NAME_CLOCK)
        .name_owned = Lufia2DecompTargetNameHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .cursor_tail = ResumeDirectBattleTargetCursorTail,
#endif
    };
    return Lufia2RunBattleTargetName(&host, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

static bool ResumeDirectBattleCommandDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectSecondBattleQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool RunDirectBattleQueueSearch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleQueueSearch(Lufia2DecompBattleQueueHookOwned, cpu, pc, steps,
        cap, write_epoch, dynamic_epoch, result);
}

#endif

static bool RunDirectPartyCommandTileLoop(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const PartyCommandTileHost host = {
        .tile_owned = Lufia2DecompCommandTileHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
        .queue_owned = Lufia2DecompBattleQueueHookOwned,
        .queue_search = RunDirectBattleQueueSearch,
        .queue_return = Lufia2RunBattleQueueReturn,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .queue_rows = RunDirectBattleQueueRows,
#endif
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        .turn_display_owned = Lufia2DecompTurnDisplayRegionHookOwned,
        .first_upload = Lufia2RunBattleFirstUpload,
        .second_upload_call = Lufia2RunBattleSecondUploadJsl,
        .resume_second_queue = ResumeDirectSecondBattleQueue,
#endif
#endif
    };
    return Lufia2RunPartyCommandTileLoop(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
static int RunDirectMenuCursorPixel(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)dynamic_epoch;
    (void)write_epoch;
    (void)budget;
    (void)steps;
    return Lufia2DecompRunCursorPixelSpan(registers, cpu, site, opcode, *lufia2_native_span_timing.deadline, Lufia2SpanAccountInstruction);
}

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)

static int RunDirectCursorSlideSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (site == 0x828a75u || site == 0x828a81u || site == 0x828a9bu ||
        site == 0x828aa6u || site == 0x828ab2u || site == 0x828ad6u)
        return RunDirectMenuCursorPixel(registers, cpu, site, opcode, dynamic_epoch,
            write_epoch, room, steps);
    return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch,
        write_epoch, true, room, steps);
}

static bool ResumeDirectVerticalMenuSlide(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeVerticalMenuSlide(RunDirectCursorSlideSpan,
        ResumeDirectMenuSpriteFrame,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        RunDirectMenuWait,
#else
        NULL,
#endif
        cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectHorizontalMenuSlide(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuHorizontalSlideHost host = {
        .shop_span = RunDirectMenuCursorPixel,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .panel_span = RunDirectCursorSlideSpan,
        .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .resume_shop_wait = RunDirectMenuWait,
#endif
    };
    return Lufia2ResumeHorizontalMenuSlide(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectShopQuantityLimit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeShopQuantity(
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        RunDirectMenuWait,
#else
        NULL,
#endif
        cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
static bool ResumeDirectNameEntryLayerReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectSaveLayerReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectNameEntryFieldReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeMapReloadDecompression(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);

#if !defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static const DirectContinuationRuntime menu_continuation_timing = {
    .boundary_ready = DirectFieldBoundaryReady,
    .make_registers = DirectFieldRegisters,
    .run_call = RunDirectFieldCall,
    .run_hook = Lufia2RunDirectFieldHook,
    .run_accounted_span = Lufia2RunDirectAccountedSpan,
    .finish_wait = FinishDirectWait,
    .owner_crossed = Lufia2FieldBridgeOwnerCrossed,
    .read_accounted_opcode = Lufia2ReadDirectAccountedOpcode,
};
#endif

static const PaletteCounterHost palette_counter_host = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .timing = &lufia2_direct_continuation_runtime,
#else
    .timing = &menu_continuation_timing,
#endif
    .resume_decompression = ResumeMapReloadDecompression,
    .frame_return = RunDirectFrameWaitReturn,
    .world_wait_hook = MenuWorldWaitHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .save_wait_hook = Lufia2DecompMenuWaitSaveHookOwned,
#endif
};

static bool RunDirectPaletteCounterChild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunPaletteCounterChild(&palette_counter_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectPaletteCounterCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumePaletteCounterCaller(&palette_counter_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
void Lufia2SoundMenuCorrectTarget(CpuState *, uint32_t);

static bool PalettePanelDispatchHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x82803du && hook == Lufia2SoundMenuCorrectTarget;
}

static void CorrectPalettePanelSoundTarget(CpuState *cpu, uint32_t site) {
    if (Lufia2SchedulerWaitHasHook(site, PalettePanelDispatchHookOwned))
        Lufia2SoundMenuCorrectTarget(cpu, site);
}

static bool ResumeDirectPalettePanel(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuPalettePanelHost host = {
        .boundary_ready_with_hook = Lufia2DirectFieldBoundaryReadyWithHook,
        .correct_sound_target = CorrectPalettePanelSoundTarget,
        .owns_panel = PalettePanelDispatchHookOwned,
        .owns_sound = Lufia2DecompSoundBoundaryHookOwned,
        .owns_save_wait = Lufia2DecompMenuWaitSaveHookOwned,
        .owns_world_wait = MenuWorldWaitHookOwned,
        .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
        .resume_wait = RunDirectMenuWait,
        .frame_return = RunDirectFrameWaitReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        .resume_input = RunDirectMenuInputResume,
        .redraw = RunDirectMenuRedraw,
#endif
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
        .resume_slide = ResumeDirectHorizontalMenuSlide,
        .cursor_span = RunDirectCursorSlideSpan,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .owns_window_number = Lufia2MenuWindowNumberHookOwned,
#endif
    };
    return Lufia2ResumeMenuPalettePanel(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif

static bool ResumeDirectMenuMapReload(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectStatusLayer(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectMenuCounterCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuCounterHost host = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .timing = &lufia2_direct_continuation_runtime,
#else
        .timing = &menu_continuation_timing,
#endif
        .counter_child = RunDirectPaletteCounterChild,
        .palette_caller = ResumeDirectPaletteCounterCaller,
        .shop_quantity = ResumeDirectShopQuantityLimit,
        .world_wait_hook = MenuWorldWaitHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .save_wait_hook = Lufia2DecompMenuWaitSaveHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .palette_panel = ResumeDirectPalettePanel,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .status_layer = ResumeDirectStatusLayer,
#endif
        .map_reload = ResumeDirectMenuMapReload,
        .save_layer = ResumeDirectSaveLayerReturn,
        .name_layer = ResumeDirectNameEntryLayerReturn,
        .name_field = ResumeDirectNameEntryFieldReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .menu_wait = RunDirectMenuWait,
#endif
#endif
    };
    return Lufia2ResumeMenuCounterCaller(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
static bool ResumeDirectShopChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeShopChoice(
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        RunDirectMenuWait,
#else
        NULL,
#endif
        cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool RunDirectNameEntryCounterWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const NameEntryCounterWaitHost host = {
        .scheduler_ready = Lufia2NameEntryCounterReady,
        .world_owned = MenuWorldWaitHookOwned,
        .frame_return = RunDirectFrameWaitReturn,
    };
    return Lufia2RunNameEntryCounterWait(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectSaveLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const SaveMenuWaits waits = {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .save_hook = Lufia2DecompMenuWaitSaveHookOwned,
        .world_hook = MenuWorldWaitHookOwned,
        .resume_wait = RunDirectMenuWait,
#else
        .resume_wait = NULL,
#endif
    };
    return Lufia2ResumeSaveLayerReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        &waits);
}

static bool ResumeDirectNameEntryLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryLayerReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        RunDirectNameEntryCounterWait);
}

static const NameEntryReturnHost name_entry_return_host = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .timing = &lufia2_direct_continuation_runtime,
#else
    .timing = &menu_continuation_timing,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .menu_wait = RunDirectMenuWait,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .field_wait = RunDirectFieldWait,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
    .resume_actor_record = Lufia2ResumeActorRecord,
    .slot_reset_owned = Lufia2DecompSceneSlotResetHookOwned,
    .scene_claim_owned = Lufia2DecompSceneClaimStepHookOwned,
#endif
    .counter_wait = RunDirectNameEntryCounterWait,
};

static bool ResumeDirectMenuNameEntryChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryChoice(&name_entry_return_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectNameEntryFieldReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryFieldReturn(&name_entry_return_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectMenuNameEntryParent(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryParent(&name_entry_return_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
static int RunDirectMenuFrameCountdownPoll(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    return Lufia2RunTimedFieldSpan(Lufia2DecompRunMenuWaitPoll, registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, steps);
}

static bool ResumeDirectMenuFrameCountdown(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuFrameCountdownHost host = {
        .poll = RunDirectMenuFrameCountdownPoll,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .sprite_frame = ResumeDirectMenuSpriteFrame,
        .menu_wait = RunDirectMenuWait,
#endif
    };
    return Lufia2ResumeMenuFrameCountdown(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
static bool ResumeDirectReloadCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

#include "field_screen_continuation.h"

static const FieldScreenHost field_screen;

#include "map_reload_decompression.h"

static bool ResumeMapReloadDecompression(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MapReloadDecompressionHost host = {
        .ready = Lufia2MapReloadDecompressionReady,
        .owns_hook = Lufia2DecompDecompressHookOwned,
    };
    return Lufia2ResumeMapReloadDecompression(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleFrameUpkeep(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *, uint16_t, uint32_t, uint8_t);
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

static bool BattleEffectFrameBounceReady(void) {
    return Lufia2FieldBridgeBounceEnabled() != 0;
}

static const BattleEffectFrameHost battle_effect_frame = {
    .upload_requests = &battle_upload_requests,
    .bounce_ready = BattleEffectFrameBounceReady,
    .effect_call = Lufia2DecompRunEffectDirectCall,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
    .owner_upkeep = RunDirectResultBattleUpkeep,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .frame_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
};

static bool RunDirectActorEffectsToFrameWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleEffectFrame(&battle_effect_frame, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_actor_effects.h"
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
static const BattleActorEffectsHost battle_actor_effects = {
    .write_word = Lufia2FieldBridgeWriteWord,
    .run_vector_call = Lufia2RunBattleDecelerationVectorCall,
    .run_span = RunDirectSpan,
    .run_effect_step = Lufia2DecompRunEffectCommandStep,
    .resume_slot_command = ResumeDirectBattleSlotCommand,
    .resume_effect_slots = RunDirectBattleEffectSlots,
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    .run_effect_tail = RunDirectBattleEffectCommandTail,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .resume_frame_wait = RunDirectActorEffectsToFrameWait,
#endif
};
#endif
#endif

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_effect_presentation.h"

static int RunDirectBattleEffectPopupSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count) {
    return Lufia2DecompRunBattleEffectPopupSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
        step_budget, step_count, lufia2_native_span_timing.deadline);
}

static bool ResumeDirectBattleScriptLeaf(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    const DirectContinuationRuntime *const runtime = &lufia2_direct_continuation_runtime;
#else
    static const DirectContinuationRuntime battle_runtime = {
        .boundary_ready = DirectFieldBoundaryReady,
        .run_accounted_span = Lufia2RunDirectAccountedSpan,
        .finish_wait = FinishDirectWait,
        .owner_crossed = Lufia2FieldBridgeOwnerCrossed,
        .read_accounted_opcode = Lufia2ReadDirectAccountedOpcode,
    };
    const DirectContinuationRuntime *const runtime = &battle_runtime;
#endif
    return Lufia2ResumeBattleScriptLeaf(runtime, RunDirectBattleEffectPopupSpan,
        cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunDirectBattleEffectCallersSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count) {
    return Lufia2DecompRunBattleEffectCallersSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
        step_budget, step_count, lufia2_native_span_timing.deadline);
}

static int RunDirectBattleTargetStateSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count) {
    return Lufia2DecompRunBattleTargetStateSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
        step_budget, step_count, lufia2_native_span_timing.deadline);
}

static const BattleEffectPresentationHost battle_effect_presentation = {
    .run_effect_caller = RunDirectBattleEffectCallersSpan,
    .run_target_state = RunDirectBattleTargetStateSpan,
    .owns_turn_support = Lufia2DecompBattleTurnSupportHookOwned,
    .owns_multiply = Lufia2DecompBattleMultiplyHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    .owns_turn_display = Lufia2DecompTurnDisplayRegionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
    .owns_queue = Lufia2DecompBattleQueueHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    .owns_counter_wait = Lufia2NativeCounterWaitHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .resume_effect = ResumeDirectBattleEffectCommand,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
};

static bool RunDirectBattleRefreshTurnSpan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t exit_site, uint32_t return_site) {
    return Lufia2RunBattleRefreshTurnSpan(&battle_effect_presentation, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, stack, exit_site, return_site);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RecoveryFrameWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x80bf0bu || pc == 0x80bf0du || pc == 0x80bf0fu) &&
        Lufia2DecompFramePollHookIsNative(hook);
}

static bool ResumeDirectTextRecoveryWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldTextRecoveryHost host = {
        .observers_active = Lufia2SchedulerObserversActive,
        .owns_recovery_wait = RecoveryFrameWaitHookOwned,
        .run_wait_boundary = Lufia2DecompRunFrameWaitBoundary,
        .run_instructions = Lufia2RunDirectInstructions,
    };
    return Lufia2ResumeFieldTextRecovery(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT) && defined(LUFIA2_HAVE_LOGO_WAIT_BATCH)
static bool RunFrameCounterLogoBatch(CpuState *cpu, uint32_t site, long *steps, long cap) {
    Interp816 registers = DirectFieldRegisters(cpu, site);
    if (!Lufia2RunLogoWaitBatch(cpu, &registers, steps, cap))
        return false;
    lufia2_owner_runner_host.write_registers(&registers, cpu);
    return true;
}
#endif

static const FrameCounterWaitHost frame_counter_wait = {
    .wait_ready = Lufia2FrameCounterSchedulerReady,
    .interrupts_idle = Lufia2SchedulerInterruptsIdle,
    .has_hook = Lufia2SchedulerWaitHasHook,
    .world_owned = MenuWorldWaitHookOwned,
    .frame_return = RunDirectFrameWaitReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    .save_layer_caller = Lufia2SaveLayerCaller,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .status_layer_caller = Lufia2StatusLayerCaller,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
    .sprite_return = RunDirectSpriteWaitReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .window_caller = Lufia2MenuWindowCounterCaller,
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .field_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT) && defined(LUFIA2_HAVE_LOGO_WAIT_BATCH)
    .logo_owned = Lufia2DecompBootNmiWaitHookOwned,
    .logo_batch = RunFrameCounterLogoBatch,
#endif
};
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeBattleInputSelection(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleCommandSelection(ResumeDirectBattleCommandDraw, cpu,
        pc, steps, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeBattleInputUpkeep(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return cpu->ram && cpu->S <= 0x1ffcu &&
        ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x81dea1u, cpu->DB);
}
#define LUFIA2_HAVE_BATTLE_INPUT_UPKEEP
#elif defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
static bool ResumeBattleInputUpkeep(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return *pc == 0x85ec81u &&
        RunDirectResultBattleUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#define LUFIA2_HAVE_BATTLE_INPUT_UPKEEP
#endif
#endif

static const BattleInputRouteHost battle_input_route = {
    .command_selection = ResumeBattleInputSelection,
    .target_input = Lufia2RunBattleTargetInput,
    .result_input = Lufia2RunBattleResultInput,
    .party_input_owned = Lufia2DecompBattlePartyInputHookOwned,
    .tile_owned = Lufia2DecompCommandTileHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
    .target_name = RunDirectBattleTargetName,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .tile_loop = RunDirectPartyCommandTileLoop,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
    .result_call = true,
#if defined(LUFIA2_HAVE_BATTLE_INPUT_UPKEEP)
    .result_upkeep = ResumeBattleInputUpkeep,
#undef LUFIA2_HAVE_BATTLE_INPUT_UPKEEP
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#endif
};
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static bool ResumeBattleRouteTargetStatus(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleScriptTargetStatus(&battle_effect_presentation, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeBattleRouteActorCommands(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, bool timed_multiply) {
    if (!timed_multiply)
        return Lufia2ResumeBattleActorCommands(&battle_actor_effects, cpu, pc, steps,
            write_epoch, dynamic_epoch, result);
    BattleActorEffectsHost actors = battle_actor_effects;
    actors.timed_multiply = true;
    return Lufia2ResumeBattleActorCommands(&actors, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
#endif

static const BattleEffectRouteHost battle_effect_routes = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .frame_return_owned = Lufia2BattleEffectReturnHookOwned,
    .setup_slot = Lufia2RunBattleScriptSlotSetup,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    .resume_slots = RunDirectBattleEffectSlots,
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    .start_slot = RunDirectBattleSlotStart,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .frame_wait = RunDirectActorEffectsToFrameWait,
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN)
    .command_tail = RunDirectBattleEffectCommandTail,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .resume_command = ResumeDirectBattleEffectCommand,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    .slot_command_matches = Lufia2BattleSlotCommandCallerMatches,
    .resume_slot_command = ResumeDirectBattleSlotCommand,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .resume_yield = ResumeDirectBattleScriptYield,
#endif
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    .resume_target_status = ResumeBattleRouteTargetStatus,
    .resume_spawn = Lufia2ResumeBattleActorSpawn,
    .resume_script_leaf = ResumeDirectBattleScriptLeaf,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .resume_actor_commands = ResumeBattleRouteActorCommands,
#endif
#endif
#endif
#endif
#endif
};
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeSchedulerPaletteUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumePaletteUpload(&palette_counter_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeSchedulerScenePalette(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeScenePalette(&field_screen, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static const FieldMapRouteHost field_map_routes = {
    .resume_decompression = ResumeMapReloadDecompression,
    .resume_palette_upload = ResumeSchedulerPaletteUpload,
    .resume_scene_palette = ResumeSchedulerScenePalette,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    .resume_reload_caller = ResumeDirectReloadCaller,
#endif
};
#endif

static bool RunDirectSchedulerWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)write_epoch;
    (void)dynamic_epoch;
    (void)result;
    return false;
#else
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    if ((*pc == 0x8eb552u || *pc == 0x8eb554u) &&
        Lufia2ResumeFieldPlayerNoticeFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    static const FieldSchedulerWaitHost waits = {
        .field_map = &field_map_routes,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
        .resume_text_recovery = ResumeDirectTextRecoveryWait,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
        .resume_battle_input = RunDirectBattleInput,
        .battle_input = &battle_input_route,
        .battle_effect = &battle_effect_routes,
#endif
        .counter_wait = &frame_counter_wait,
        .cave_swirl = Lufia2RunBattleSwirlFramePrefix,
        .frame_return = RunDirectFrameWaitReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        .menu_input = RunDirectMenuInputResume,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .menu_wait = RunDirectMenuWait,
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL)
        .world_ready = Lufia2WorldSchedulerWaitReady,
        .run_world_owner = RunNativeWorldFrameOwner,
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
        .run_world_boundary = Lufia2DecompRunFrameRegisterBoundary,
#endif
#endif
    };
    return Lufia2RunFieldSchedulerWait(&waits, cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
}

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
const DirectContinuationRuntime lufia2_direct_continuation_runtime = {
    .boundary_ready = DirectFieldBoundaryReady,
    .make_registers = DirectFieldRegisters,
    .run_boundary = RunDirectFieldBoundary,
    .run_call = RunDirectFieldCall,
    .run_hook = Lufia2RunDirectFieldHook,
    .run_accounted_span = Lufia2RunDirectAccountedSpan,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .run_instructions = Lufia2RunDirectInstructions,
#endif
    .finish_wait = FinishDirectWait,
    .owner_crossed = Lufia2FieldBridgeOwnerCrossed,
    .step_cap = Lufia2FieldBridgeStepCap,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .run_services = Lufia2DecompRunDirectFieldServices,
#endif
    .find_opcode = Lufia2FindNativeOpcode,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) || defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    .run_continuation = Lufia2RunNativeContinuation,
#endif
    .read_accounted_opcode = Lufia2ReadDirectAccountedOpcode,
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
static bool ResumeDirectBattleTargetFrame(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
static bool ResumeDirectBattleFrameLoop(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static const BattleFrameRenderHost battle_frame_render = {
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    .run_sprite_batch = Lufia2DecompRunBattleSpriteBatch,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    .decision_owned = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    .sprite_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .swirl_wait_owned = Lufia2NativeCounterWaitHookOwned,
    .run_wait_boundary = Lufia2DecompRunFrameWaitBoundary,
#endif
};

static bool ResumeDirectBattleFrameSprites(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleFrameSprites(&battle_frame_render, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL) && \
    defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "world_frame_transitions.h"

static const WorldFrameTransitionHost world_frame_transitions = {
    .transition_owner_ready = Lufia2WorldFrameOwnerAvailable,
    .resume_scheduler_wait = RunDirectSchedulerWait,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .owns_counter_wait = Lufia2NativeCounterWaitHookOwned,
#endif
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool ResumeDirectBattleEffectDisplayCommand(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleDisplayChildren children = {
        .resume_effect = ResumeDirectBattleEffectCommand,
        .run_effect_tail = RunDirectBattleEffectCommandTail,
        .queue_rows = RunDirectBattleQueueRows,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2ResumeBattleEffectDisplayCommand(cpu, pc, steps, write_epoch, dynamic_epoch, result,
        &children);
}

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool ResumeDirectBattleDisplayMode(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleDisplayChildren children = {
        .queue_rows = RunDirectBattleQueueRows,
        .second_upload = Lufia2RunBattleSecondUploadJsl,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2ResumeBattleDisplayMode(cpu, pc, steps, write_epoch, dynamic_epoch, result,
        &children);
}

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static const BattleDisplayChildren battle_sprite_upload = {
    .queue_rows = RunDirectBattleQueueRows,
    .frame_upkeep = ResumeDirectBattleFrameUpkeep,
    .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#if defined(LUFIA2_FIELD_RUNTIME_EFFECT_CLEAR_CLOCK)
    .effect_clear_owned = Lufia2DecompEffectClearHookOwned,
#endif
};

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_DIRECT_MUSIC_CACHE_SPANS)
static int RunDirectBattleMusicCacheSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    return Lufia2RunTimedFieldSpan(Lufia2DecompRunMusicCacheSpan, registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, steps);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectBattlePartyGrid(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    return RunDirectSpan(cpu, pc, 0x9cu, steps, write_epoch, dynamic_epoch, Lufia2RunBattlePartyGridFill);
}
#endif

static const BattlePreparedDisplayHost battle_prepared_display = {
    .queue_rows = RunDirectBattleQueueRows,
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
    .resume_decompression = ResumeMapReloadDecompression,
    .resume_sprites = ResumeDirectBattleFrameSprites,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .resume_sprite_records = Lufia2ResumeBattleSpriteRecords,
    .fill_party_grid = RunDirectBattlePartyGrid,
#endif
};

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static const BattleResultHost battle_result_host = {
    .run_queue_rows = RunDirectBattleQueueRows,
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
    .run_command_boundary = Lufia2RunBattleCommandBoundary,
    .sound_hook_owned = Lufia2DecompSoundBoundaryHookOwned,
    .tilemap_hook_owned = Lufia2DecompBattleTilemapHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MUSIC_CACHE_SPANS)
    .music_cache_span = RunDirectBattleMusicCacheSpan,
#endif
};

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "menu_presentation.h"
#include "menu_timing_hooks.h"

static const MenuPresentationHost menu_presentation = {
    .boundary_ready_with_hook = Lufia2DirectFieldBoundaryReadyWithHook,
    .resume_wait = RunDirectMenuWait,
    .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
    .run_fade_boundary = Lufia2RunMenuDisplayFadeBoundary,
    .owns_fade_hook = Lufia2DecompMenuFadeHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    .resume_input = RunDirectMenuInputResume,
    .redraw = RunDirectMenuRedraw,
    .run_palette_panel = Lufia2RunMenuPalettePanelSpan,
    .resume_palette_panel = ResumeDirectPalettePanel,
    .owns_sound_hook = Lufia2DecompSoundBoundaryHookOwned,
    .owns_rectangle_hook = Lufia2DecompMenuRectangleHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN)
    .owns_select_hook = Lufia2DecompSelectResumeHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .owns_window_number_hook = Lufia2MenuWindowNumberHookOwned,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
    .poll_sprite_motion = RunDirectMenuFrameCountdownPoll,
    .reset_buttons = RunDirectMenuButtonsReset,
#endif
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) || defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
#include "name_dialog_continuation.h"

#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && defined(LUFIA2_HAVE_SAVE_BUFFER_SPANS)
static int RunDirectNameSaveBuffer(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    return Lufia2RunTimedFieldSpan(Lufia2DecompRunSaveBufferSpan, registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, steps);
}
#endif

#if defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)

static int RunDirectMenuFieldBufferSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    return Lufia2RunTimedFieldSpan(Lufia2DecompRunMenuBufferSpan, registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, steps);
}
#endif

static const NameDialogHost name_dialog = {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .resume_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
    .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
#if defined(LUFIA2_HAVE_SAVE_BUFFER_SPANS)
    .run_save_buffer = RunDirectNameSaveBuffer,
#endif
#endif
#if defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
    .menu_buffer_observed = Lufia2SchedulerObserved,
    .run_menu_buffer = RunDirectMenuFieldBufferSpan,
#endif
};
#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
#include "field_scene_return.h"

static const FieldSceneDisplayHost field_scene_display = {
    .resume_field_wait = RunDirectFieldWait,
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .write_word = Lufia2FieldBridgeWriteWord,
};
#endif

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectBattleCommandQueue(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

bool Lufia2DecompBackgroundWordHookOwned(uint32_t, InterpPreOpcodeHook);

static const BattleOpeningHost battle_opening = {
    .queue_rows = RunDirectBattleQueueRows,
    .resume_decompression = ResumeMapReloadDecompression,
    .background_boundary_ready = Lufia2DirectFieldBoundaryReadyWithHook,
    .owns_background_hook = Lufia2DecompBackgroundWordHookOwned,
    .frame_upkeep = ResumeDirectBattleFrameUpkeep,
    .resume_sprites = ResumeDirectBattleFrameSprites,
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    .refresh_turn = RunDirectBattleRefreshTurnSpan,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    .command_queue = ResumeDirectBattleCommandQueue,
#endif
#endif
};

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2DecompCommandRenderingHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static const BattleCommandContinuation battle_command_runtime = {
    .resume_presentation = Lufia2ResumeBattlePresentationReturn,
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
    .run_queue_rows = RunDirectBattleQueueRows,
    .run_tile_block = Lufia2RunBattleTimedTileBlock,
    .resume_command_draw = ResumeDirectBattleCommandDraw,
    .boundary_ready = Lufia2DirectFieldBoundaryReadyWithHook,
    .owns_multiply = Lufia2DecompBattleMultiplyHookOwned,
#if defined(LUFIA2_FIELD_RUNTIME_ACTION_CLEAR_CLOCK)
    .owns_action_clear = Lufia2DecompActionClearStepHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    .owns_turn_display = Lufia2DecompTurnDisplayRegionHookOwned,
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    .is_turn_refresh_site = Lufia2BattleRefreshTurnSite,
#endif
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_scheduler.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeBattleSchedulerPartyTiles(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const unsigned return_offset = *pc == 0x81cc93u ? 1u : 3u;
    if (!cpu->ram || stack < 0x1f08u || stack > 0x1ffbu ||
        cpu->ram[stack + return_offset] != 0xbfu || cpu->ram[stack + return_offset + 1u] != 0xcau ||
        Lufia2FieldBridgeOwnerCrossed(stack + return_offset + 1u))
        return false;
    return Lufia2RouteBattleInput(&battle_input_route, cpu, pc, steps, write_epoch, dynamic_epoch, result) ==
        BATTLE_INPUT_ROUTE_FINISHED;
}
#endif

static const BattleSchedulerHost battle_scheduler = {
    .render = &battle_frame_render,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_RECORD_STEPS)
    .target_record_owned = Lufia2BattleTargetRecordHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .resume_party_tiles = ResumeBattleSchedulerPartyTiles,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .resume_target_cursor = RunDirectBattleTargetName,
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    .effects = {
        .presentation = &battle_effect_presentation,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
        .actors = &battle_actor_effects,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
        .resume_script_leaf = ResumeDirectBattleScriptLeaf,
        .resume_effect_command = ResumeDirectBattleEffectCommand,
        .run_command_tail = RunDirectBattleEffectCommandTail,
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .resume_script_actor_commands = true,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        .resume_actor_frame_wait = RunDirectActorEffectsToFrameWait,
#endif
#endif
    },
    .resume_actor = Lufia2ResumeBattleActorScheduler,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .resume_target_toggle = Lufia2RunBattleTargetToggle,
    .resume_script = Lufia2RunBattleScriptScheduler,
#endif
#endif
    .display = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .resume_frame_loop = ResumeDirectBattleFrameLoop,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .resume_target_frame = ResumeDirectBattleTargetFrame,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        .resume_second_queue = ResumeDirectSecondBattleQueue,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
        .resume_command_draw = ResumeDirectBattleCommandDraw,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .actor_frame = &battle_effect_frame,
        .resume_actor_prelude = Lufia2ResumeBattleActorPrelude,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        .resume_display_command = ResumeDirectBattleEffectDisplayCommand,
#endif
    },
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .result = {
        .result = &battle_result_host,
        .command = &battle_command_runtime,
        .prepared_display = &battle_prepared_display,
        .sprite_upload = &battle_sprite_upload,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && \
    defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        .resume_display_mode = ResumeDirectBattleDisplayMode,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .resume_display_command = true,
#endif
    },
#endif
};
#endif

#include "field_scheduler_continuation.h"

bool Lufia2DecompRunDirectSchedulerWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
    static const FieldSchedulerContinuationHost scheduler = {
        .run_wait = RunDirectSchedulerWait,
        .resume_decompression = ResumeMapReloadDecompression,
        .battle = &battle_scheduler,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        .name_counter = RunDirectNameEntryCounterWait,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
        .scene_display = &field_scene_display,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) || defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
        .name_dialog = &name_dialog,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .battle_opening = &battle_opening,
        .battle_command = &battle_command_runtime,
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL) && \
    defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
        .world = &world_frame_transitions,
        .resume_world = Lufia2ResumeWorldTransition,
#endif
        .menu_fade = {
            .display = {
                .owns_fade_hook = Lufia2DecompMenuFadeHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
                .resume_wait = RunDirectMenuWait,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
                .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
            },
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            .palette = &menu_presentation,
            .resume_palette_panel = ResumeDirectPalettePanel,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
            .resume_name_choice = ResumeDirectMenuNameEntryChoice,
            .resume_name_parent = ResumeDirectMenuNameEntryParent,
#endif
        },
    };
    return Lufia2RunFieldSchedulerContinuation(&scheduler, cpu, pc, steps, write_epoch, dynamic_epoch, result);
#else
    return RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static const FieldScreenHost field_screen = {
    .resume_decompression = ResumeMapReloadDecompression,
    .resume_window_timer = Lufia2ResumeFieldWindowTimer,
    .bounce_target_excluded = Lufia2FieldBridgeBounceTargetExcluded,
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static DirectFieldCallFlow ResumeDirectFieldMenuRequest(CpuState *, uint32_t *, long *,
    long, uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectServicesScreenTick(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunFieldScreenTick(&field_screen, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static const FieldFrameServicesHost field_frame_services = {
    .frame_boundary = Lufia2DecompRunFieldFrameBoundary,
    .finish_frame = Lufia2RunFieldFrameEnd,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    .resume_status = Lufia2ResumeFieldStatusRequest,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY)
    .resume_actor_slots = RunDirectActorSlotCalls,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .run_instructions = Lufia2RunDirectInstructions,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .resume_menu = ResumeDirectFieldMenuRequest,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .resume_window_timer = Lufia2ResumeFieldWindowTimer,
    .resume_idle_effects = Lufia2ResumeIdleScreenEffects,
    .resume_text = Lufia2RunDirectFieldText,
    .screen_tick = RunDirectServicesScreenTick,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY)
    .enter_actor_slots = RunDirectActorSlotEntry,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    .run_trigger = RunDirectFieldTriggerFront,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .wait = RunDirectFieldWait,
#endif
};
#endif

bool Lufia2DecompRunDirectFieldServices(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)write_epoch;
    (void)dynamic_epoch;
    (void)result;
    return false;
#else
    if (getenv("SNESRECOMP_YIELD_STACK_DIAG"))
        return false;
    return Lufia2RunFieldFrameServices(&field_frame_services, cpu, pc, steps, Lufia2FieldBridgeStepCap(),
        write_epoch, dynamic_epoch, result);
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
static bool ResumeDirectFieldRegionTrigger(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldRegionTrigger(&field_trigger, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static const FieldEventTimerHost field_event_timer = {
    .yield_bounce_enabled = Lufia2FieldBridgeBounceEnabled,
    .resume_actor_record = Lufia2ResumeActorRecord,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .resume_region_trigger = ResumeDirectFieldRegionTrigger,
#endif
};

static bool ResumeDirectFieldEventTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldEventTimer(&field_event_timer, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool RunDirectEventTimerBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, bool owned_active_slot, int *result) {
    return Lufia2RunFieldEventTimerBody(&field_event_timer, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, owned_active_slot, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
static const BattleQueueTransferHost battle_queue_transfer = {
    .owns_hook = Lufia2DecompBattleQueueHookOwned,
    .run_tail = Lufia2RunDirectRomTail,
};

static bool RunDirectBattleQueueRows(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleQueueRows(&battle_queue_transfer, cpu, pc, steps,
        cap, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectSecondBattleQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleQueueUploadHost host = {
        .queue = &battle_queue_transfer,
        .owns_display_hook = Lufia2DecompTurnDisplayRegionHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
        .resume_owner = RunDirectResultBattleUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .resume_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
        .owns_frame_decision = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .owns_counter_wait = Lufia2NativeCounterWaitHookOwned,
#endif
        .frame_opcode = Lufia2DecompRunFrameRegisterBoundary,
    };
    return Lufia2ResumeSecondBattleQueue(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
static bool ResumeDirectUpkeepStatusIcons(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleFrameStatusIcons(&battle_result_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectBattleFrameUpkeep(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address, uint8_t data_bank) {
    static const BattleFrameUpkeepHost host = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
        .resume_owner = RunDirectResultBattleUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .resume_status_icons = ResumeDirectUpkeepStatusIcons,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
        .decision_owned = Lufia2DecompFrameDecisionHookOwned,
#else
        .decision_owned = NULL,
#endif
    };
    return Lufia2ResumeBattleFrameUpkeep(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, stack, return_address, data_bank);
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectBattleTargetFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleTargetFrameHost host = {
        .queue_rows = RunDirectBattleQueueRows,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
        .battle_input = RunDirectBattleInput,
        .display_hook = Lufia2DecompBattleDisplayHookOwned,
        .counter_hook = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2ResumeBattleTargetFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result, &host);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static const BattleFrameLoopHost battle_frame_loop = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
    .queue_rows = RunDirectBattleQueueRows,
#endif
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
    .counter_owned = Lufia2NativeCounterWaitHookOwned,
    .resume_scheduler = RunDirectSchedulerWait,
};

static bool ResumeDirectBattleFrameLoop(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x85ec81u)
        return Lufia2ResumeBattlePartyFrameWait(&battle_frame_loop, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    if (*pc == 0x81b001u || Lufia2BattleRenderCountdownSite(*pc))
        return Lufia2ResumeBattlePreparedFrames(&battle_frame_loop, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    return Lufia2ResumeBattleFadeFrame(&battle_frame_loop, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectTargetDisplayUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleQueueUploadHost host = {
        .queue = &battle_queue_transfer,
        .owns_display_hook = Lufia2DecompBattleDisplayHookOwned,
        .frame_opcode = Lufia2DecompRunFrameRegisterBoundary,
    };
    return Lufia2ResumeTargetDisplayUpload(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleTargetCursorHost host = {
        .frame_opcode = Lufia2DecompRunFrameRegisterBoundary,
        .cursor_hook = Lufia2DecompTargetCursorHookOwned,
        .input_hook = Lufia2DecompBattleTargetInputHookOwned,
#if defined(LUFIA2_FIELD_RUNTIME_BATTLE_TARGET_MARKER_CLOCK)
        .marker_hook = Lufia2DecompTargetMarkerHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
        .display_upload = ResumeDirectTargetDisplayUpload,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .counter_hook = Lufia2NativeCounterWaitHookOwned,
#endif
#endif
    };
    return Lufia2ResumeBattleTargetCursorTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &host);
}
#endif

bool Lufia2DirectHasMapInstallCommitHook(uint32_t site) {
    return FindFrameReturnHook(site) != NULL;
}

static DirectFieldCallFlow ResumeDirectFieldMenuRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldMenuRequest(Lufia2RunDirectRomTail, cpu, pc, steps,
        cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectBattleCommandQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleCommandQueueHost host = {
        .queue_rows = RunDirectBattleQueueRows,
        .queue_return = Lufia2RunBattleQueueReturn,
        .first_upload = Lufia2RunBattleFirstUpload,
        .second_upload = Lufia2RunBattleSecondUploadJsl,
        .turn_display_owned = Lufia2DecompTurnDisplayRegionHookOwned,
    };
    return Lufia2ResumeBattleCommandQueue(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectBattleCommandDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleCommandDrawHost host = {
        .tile_owned = Lufia2DecompCommandTileHookOwned,
        .loop_owned = Lufia2DecompBattleCommandLoopHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        .resume_queue = ResumeDirectBattleCommandQueue,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .resume_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
    };
    return Lufia2ResumeBattleCommandDraw(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
static bool MenuSpritePanelCaller(const CpuState *cpu, uint16_t stack) {
    return Lufia2PanelVerticalSlideCaller(cpu, stack) || Lufia2PanelHorizontalSlideCaller(cpu, stack);
}
#endif

static bool ResumeDirectMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const MenuSpriteFrameHost host = {
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
        .panel_caller = MenuSpritePanelCaller,
#endif
        .resume_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        .batch = Lufia2RunMenuSpriteBatch,
#endif
    };
    return Lufia2ResumeMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        &host);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)

bool Lufia2DecompItemRecordHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool EquipmentListDrawHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x82a3b4u || pc == 0x82a3f0u) && hook == Lufia2DecompEquipmentListDraw;
}

static bool ResumeDirectStatusLayer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuStatusHost host = {
        .boundary_ready = Lufia2DirectFieldBoundaryReadyWithHook,
        .has_hook = Lufia2SchedulerWaitHasHook,
        .number_hook = Lufia2MenuWindowNumberHookOwned,
        .item_hook = Lufia2DecompItemRecordHookOwned,
        .equipment_hook = EquipmentListDrawHookOwned,
        .write_word = Lufia2FieldBridgeWriteWord,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .palette_hook = PalettePanelDispatchHookOwned,
        .correct_palette_sound = Lufia2SoundMenuCorrectTarget,
#endif
    };
    return Lufia2ResumeMenuStatusLayer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &host);
}

static bool ResumeDirectMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const MenuWindowFrameHost host = {
        .has_hook = Lufia2SchedulerWaitHasHook,
        .number_hook = Lufia2MenuWindowNumberHookOwned,
        .write_word = Lufia2FieldBridgeWriteWord,
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        .batch = Lufia2RunMenuWindowStringBatch,
#endif
    };
    return Lufia2ResumeMenuWindowString(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        &host);
}

static bool ResumeDirectMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeMenuWindowRequestReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectMenuMapReload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeMenuMapReload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        ResumeMapReloadDecompression, ResumeDirectFieldEventTimer);
}

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectSelectFieldReload(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeSelectFieldReload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        ResumeMapReloadDecompression,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
        ResumeDirectFieldEventTimer
#else
        NULL
#endif
    );
}
#endif

static const MapFadeRecoveryHost map_fade_recovery = {
    .resume_record = Lufia2ResumeActorRecord,
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .resume_decompression = ResumeMapReloadDecompression,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    .resume_probe = Lufia2ResumeFieldPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS)
    .resume_rebuild = Lufia2ResumeDirectSceneActorRebuild,
    .resume_fine_position = Lufia2ResumeDirectSceneFinePosition,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .resume_wait = RunDirectFieldWait,
#endif
};

static const FieldMapRecoveryHost field_map_recovery = {
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    .resume_item_notice = Lufia2ResumeFieldPlayerNoticeBody,
    .resume_item_notice_cell = Lufia2ResumeFieldPlayerNoticeCell,
#endif
    .fade = &map_fade_recovery,
    .run_actor_slots = RunDirectActorSlotCalls,
    .owns_actor_slot = Lufia2DecompActorSlotPhaseHookOwned,
    .run_trigger_front = RunDirectFieldTriggerFront,
    .timer_frame_matches = Lufia2SceneTransitionEventTimerFrame,
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .run_event_timer_body = RunDirectEventTimerBody,
#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    .owns_map_poll = Lufia2DecompMapTransitionPollHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    .resume_probe = Lufia2ResumeFieldPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .resume_wait = Lufia2ResumeMapRecoveryWait,
#endif
};

static bool ResumeDirectRecoveryActorSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeRecoveryActorSlotStart(&field_map_recovery, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectReloadCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldReloadCaller(&field_map_recovery, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#endif

#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
const FieldPlayerContinuationHost lufia2_field_player_continuation_host = {
    .resume_probe = Lufia2ResumeFieldPlayerProbe,
    .write_word = Lufia2FieldBridgeWriteWord,
    .resume_record = Lufia2ResumeActorRecord,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    .finish_record_caller = Lufia2RunActorRecordCallerTail,
    .run_player_slot = Lufia2RunPlayerSlotContinuation,
    .run_actor_slots = RunDirectActorSlotCalls,
#endif
};
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
const FieldRegionContinuationHost lufia2_field_region_continuation_host = {
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    .run_owner = RunNativeFieldRegionOwner,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .trigger_exit = Lufia2RunFieldTriggerExitStep,
    .resume_frame = ResumeDirectFieldFrameTail,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#endif
#else
    .run_owner = NULL,
#endif
};
#endif

#if !defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static const DirectContinuationRuntime field_contact_runtime = {
    .boundary_ready = DirectFieldBoundaryReady,
    .make_registers = DirectFieldRegisters,
    .run_boundary = RunDirectFieldBoundary,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    .run_hook = Lufia2RunDirectFieldHook,
    .run_instructions = Lufia2RunDirectInstructions,
#endif
    .finish_wait = FinishDirectWait,
    .owner_crossed = Lufia2FieldBridgeOwnerCrossed,
    .run_call = RunDirectFieldCall,
    .step_cap = Lufia2FieldBridgeStepCap,
};
#endif

static const FieldContactRuntime field_contact = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .timing = &lufia2_direct_continuation_runtime,
#else
    .timing = &field_contact_runtime,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    .contact_tail = RunDirectFieldContactTail,
    .owns_trigger_hook = Lufia2DecompFieldTriggerFrontHookOwned,
    .frame_tail = ResumeDirectFieldFrameTail,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .region_trigger = ResumeDirectFieldRegionTrigger,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    .region_tail = Lufia2ResumeFieldRegionTail,
#endif
#endif
#endif
};

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
static bool RunDirectContactTimerSlot(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunDueFieldEventTimerSlot(&field_event_timer, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool RunDirectFieldIdleBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunFieldIdleBody(&field_contact, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
static bool ResumeDirectPreludeSceneDisplay(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldSceneDisplay(&field_scene_display, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#include "field_continuation.h"

bool Lufia2DecompRunDirectFieldContinuation(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldContinuationHost field = {
        .prelude = {
            .services = &field_frame_services,
            .step_cap = Lufia2FieldBridgeStepCap,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
            .resume_scene_display = ResumeDirectPreludeSceneDisplay,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
            .resume_text_countdown = Lufia2ResumeDirectFieldTextCountdown,
            .resume_text_expiry = Lufia2ResumeDirectFieldTextExpiry,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
            .run_instructions = Lufia2RunDirectInstructions,
            .run_services = Lufia2DecompRunDirectFieldServices,
#endif
        },
        .region = {
            .contact = &field_contact,
            .frame_tail = ResumeDirectFieldFrameTail,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
            .run_script_call = Lufia2RunFieldRegionScriptCall,
            .owns_region_hook = Lufia2DecompFieldRegionHookOwned,
            .run_region_hook = Lufia2RunDirectFieldHook,
            .run_region_boundary = Lufia2DecompRunFrameRegisterBoundary,
#endif
        },
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .route_fade = Lufia2RouteFieldFade,
        .fade = {
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
            .wait = RunDirectFieldWait,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
            .region_tail = Lufia2ResumeFieldRegionTail,
#endif
#else
            .wait = NULL,
#endif
        },
        .run_screen = Lufia2RunFieldScreenRoutes,
        .screen = {
            .screen = &field_screen,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
            .resume_actor_slots = ResumeDirectRecoveryActorSlotStart,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
            .resume_reward = Lufia2ResumeRewardRecovery,
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
            .resume_region = Lufia2ResumeFieldRegionTail,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
            .resume_player_probe = Lufia2ResumeFieldPlayerProbe,
            .resume_movement_probe = Lufia2ResumeFieldPlayerMovementProbe,
#endif
        },
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
        .contact = {
            .contact = &field_contact,
            .event_timer_slot = RunDirectContactTimerSlot,
            .resume_event_timer = ResumeDirectFieldEventTimer,
            .select_contact = Lufia2RunFieldContactSelection,
            .contact_opcode = Lufia2RunFieldContactOpcode,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
            .owns_region_hook = Lufia2DecompFieldRegionHookOwned,
            .run_region_script = Lufia2RunFieldRegionScriptCall,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
            .region_tail = Lufia2ResumeFieldRegionTail,
#endif
#endif
        },
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .resume_status_item = Lufia2ResumeFieldStatusItemRequest,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
        .dispatch_player = Lufia2DispatchFieldPlayer,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
        .resume_player_epilogue = Lufia2ResumePlayerSlotEpilogue,
        .run_actor_slots = RunDirectActorSlotCalls,
        .resume_frame_services = Lufia2DecompRunDirectFieldServices,
#endif
    };
    return Lufia2RunFieldContinuation(&field, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
#endif
