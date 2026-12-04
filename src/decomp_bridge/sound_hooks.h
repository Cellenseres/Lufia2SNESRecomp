#ifndef LUFIA2_SOUND_HOOKS_H
#define LUFIA2_SOUND_HOOKS_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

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

#endif
