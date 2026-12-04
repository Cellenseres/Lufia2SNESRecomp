#ifndef LUFIA2_FRAME_WAIT_HOOKS_H
#define LUFIA2_FRAME_WAIT_HOOKS_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

void Lufia2FrameReturnHook(CpuState *cpu, uint32_t entry);
bool Lufia2FrameReturnWindowSupported(const CpuState *cpu, uint32_t entry);
void Lufia2FramePollStepHook(CpuState *cpu, uint32_t entry);
void Lufia2CounterWaitHook(CpuState *cpu, uint32_t pc);
void Lufia2BootNmiWaitHook(CpuState *cpu, uint32_t entry);
void Lufia2TransitionPollHook(CpuState *cpu, uint32_t entry);
void Lufia2SceneWaitHook(CpuState *cpu, uint32_t pc);
void Lufia2FrameSaveStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2TransitionPollHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
extern const unsigned lufia2_frame_save_hook_count;
uint32_t Lufia2FrameSaveHookEntry(unsigned index);
extern const unsigned lufia2_scene_wait_hook_count;
uint32_t Lufia2SceneWaitHookEntry(unsigned index);
extern const unsigned lufia2_frame_poll_hook_count;
uint32_t Lufia2FramePollHookEntry(unsigned index);
void Lufia2FrameDecisionHook(CpuState *cpu, uint32_t entry);

typedef enum Lufia2FrameWaitEntry {
    LUFIA2_FRAME_WAIT_PRESERVE_STATUS,
    LUFIA2_FRAME_WAIT_TEXT,
    LUFIA2_FRAME_WAIT_MENU_CHANGE,
    LUFIA2_FRAME_WAIT_FIELD,
    LUFIA2_FRAME_WAIT_FIELD_SELECTION,
    LUFIA2_FRAME_WAIT_ANCIENT_CAVE,
    LUFIA2_FRAME_WAIT_PRESERVE_ACCUMULATOR,
    LUFIA2_FRAME_WAIT_FIELD_DIAGNOSTICS,
    LUFIA2_FRAME_WAIT_MENU,
    LUFIA2_FRAME_WAIT_WORLD,
    LUFIA2_FRAME_WAIT_TRANSITION,
    LUFIA2_FRAME_WAIT_ITEM_REGION,
} Lufia2FrameWaitEntry;

RecompReturn Lufia2RunNativeFrameWait(CpuState *cpu, Lufia2FrameWaitEntry entry);

#endif
