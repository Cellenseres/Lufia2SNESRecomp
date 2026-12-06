#ifndef LUFIA2_FIELD_PLAYER_CONTINUATION_H
#define LUFIA2_FIELD_PLAYER_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef enum FieldPlayerFlow {
    FIELD_PLAYER_DECLINED,
    FIELD_PLAYER_INCOMPLETE,
    FIELD_PLAYER_FINISHED,
} FieldPlayerFlow;

typedef struct FieldPlayerContinuationHost {
    void (*resume_probe)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    void (*finish_record_caller)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    bool (*resume_record)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
        uint16_t, uint32_t);
    DirectFieldCallFlow (*run_player_slot)(CpuState *, uint32_t *, long *, long, uint64_t *,
        uint64_t *, uint16_t, int *);
    DirectFieldCallFlow (*run_actor_slots)(CpuState *, uint32_t *, long *, long, uint64_t *,
        uint64_t *, int *);
    Interp816WriteWordHandler write_word;
} FieldPlayerContinuationHost;

extern const FieldPlayerContinuationHost lufia2_field_player_continuation_host;

static inline bool Lufia2FieldPlayerPage(uint32_t pc) {
    switch (pc >> 8) {
    case 0x83bcu: case 0x83bdu: case 0x83bfu:
    case 0x83c0u: case 0x83ddu: case 0x83f9u:
        return true;
    case 0x83c2u:
        return pc == 0x83c252u;
    default:
        return false;
    }
}

FieldPlayerFlow Lufia2DispatchFieldPlayer(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldPlayerNoticeCell(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldPlayerNoticeBody(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldPlayerNoticeFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldPlayerMovementProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static inline bool Lufia2FieldPlayerItemRegionSite(uint32_t site) {
    return site == 0x8eb63bu || site == 0x8eb653u || site == 0x8eb6e0u;
}

bool Lufia2ResumeFieldPlayerItemRegion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint32_t return_pc);
bool Lufia2ResumeFieldPlayerTerrainOffset(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldPlayerTerrainActor(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
