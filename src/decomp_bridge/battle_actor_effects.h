#ifndef LUFIA2_BATTLE_ACTOR_EFFECTS_H
#define LUFIA2_BATTLE_ACTOR_EFFECTS_H

#include "direct_continuation_runtime.h"
#include "sprite_loop_runtime.h"

typedef struct BattleActorEffectsHost {
    bool (*write_word)(void *, uint32_t, uint32_t, uint16_t, bool);
    int (*run_vector_call)(Interp816 *, uint32_t, uint8_t);
    int (*run_effect_step)(Interp816 *, uint32_t, uint8_t);
    bool (*run_span)(CpuState *, uint32_t *, uint8_t, long *, uint64_t *, uint64_t *, DirectSpanRunner);
    bool (*resume_slot_command)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*run_effect_tail)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*resume_effect_slots)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*resume_frame_wait)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool timed_multiply;
} BattleActorEffectsHost;

bool Lufia2ResumeBattleActorMotion(const BattleActorEffectsHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleActorRandomParameter(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
uint32_t Lufia2BattleActorLeafReturnSite(uint32_t entry);
bool Lufia2ResumeBattleActorLeaf(const BattleActorEffectsHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint32_t return_site);
bool Lufia2ResumeBattleActorPackedDraw(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleActorCommands(const BattleActorEffectsHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleActorSpawn(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleActorSound(CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleDecelerationVector(CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
