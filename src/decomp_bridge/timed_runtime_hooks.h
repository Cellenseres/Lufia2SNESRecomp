#ifndef LUFIA2_TIMED_RUNTIME_HOOKS_H
#define LUFIA2_TIMED_RUNTIME_HOOKS_H

#include "boot_nmi_wait.h"
#include "frame_decision_clock.h"
#include "snes/interp_bridge.h"

void Lufia2FrameReturnHook(CpuState *cpu, uint32_t entry);
void Lufia2SelectResumeHook(CpuState *cpu, uint32_t entry);
void Lufia2FramePollStepHook(CpuState *cpu, uint32_t entry);
void Lufia2CounterWaitHook(CpuState *cpu, uint32_t pc);
void Lufia2BootNmiWaitHook(CpuState *cpu, uint32_t entry);
void Lufia2TransitionPollHook(CpuState *cpu, uint32_t entry);
void Lufia2SceneWaitHook(CpuState *cpu, uint32_t pc);
void Lufia2PrepareCursorPollHook(CpuState *cpu, uint32_t entry);
void Lufia2FrameSaveStepHook(CpuState *cpu, uint32_t entry);
void Lufia2MenuRectangleStepHook(CpuState *cpu, uint32_t entry);
void Lufia2SoundPollHook(CpuState *cpu, uint32_t entry);
void Lufia2SoundUploadHook(CpuState *cpu, uint32_t entry);
void Lufia2SoundBranchHook(CpuState *cpu, uint32_t entry);
void Lufia2BootSoundHook(CpuState *cpu, uint32_t entry);
void Lufia2SoundPollRunHook(CpuState *cpu, uint32_t entry);
void Lufia2SoundTransferOpcodeHook(CpuState *cpu, uint32_t entry);
void Lufia2SoundBeginPayloadHook(CpuState *cpu, uint32_t entry);
void Lufia2SoundSourcePairHook(CpuState *cpu, uint32_t entry);
bool Lufia2SoundTimingHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2SoundSourceHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2TransitionPollHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2RuntimeTimingWindowSupported(const CpuState *cpu, uint32_t entry,
                                            unsigned stack_limit, unsigned budget);
extern const unsigned lufia2_frame_save_hook_count;
uint32_t Lufia2FrameSaveHookEntry(unsigned index);
extern const unsigned lufia2_menu_rectangle_hook_count;
uint32_t Lufia2MenuRectangleHookEntry(unsigned index);
extern const unsigned lufia2_scene_wait_hook_count;
uint32_t Lufia2SceneWaitHookEntry(unsigned index);
extern const unsigned lufia2_frame_poll_hook_count;
uint32_t Lufia2FramePollHookEntry(unsigned index);
extern const unsigned lufia2_sound_poll_hook_count;
uint32_t Lufia2SoundPollHookEntry(unsigned index);
extern const unsigned lufia2_sound_upload_hook_count;
uint32_t Lufia2SoundUploadHookEntry(unsigned index);
extern const unsigned lufia2_sound_branch_hook_count;
uint32_t Lufia2SoundBranchHookEntry(unsigned index);
extern const unsigned lufia2_boot_sound_hook_count;
uint32_t Lufia2BootSoundHookEntry(unsigned index);
extern const unsigned lufia2_sound_transfer_hook_count;
uint32_t Lufia2SoundTransferHookEntry(unsigned index);
extern const unsigned lufia2_sound_source_hook_count;
uint32_t Lufia2SoundSourceHookEntry(unsigned index);

void Lufia2ResetEntryHook(CpuState *cpu, uint32_t pc);
bool Lufia2RunNativeResetEntry(CpuState *cpu, uint32_t entry, unsigned *progress);
void Lufia2FrameDecisionHook(CpuState *cpu, uint32_t entry);

#endif
