#ifndef LUFIA2_FIELD_UI_REQUESTS_H
#define LUFIA2_FIELD_UI_REQUESTS_H

#include "direct_rom_tail.h"

typedef bool (*FieldUiRunTail)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *, const DirectRomStep *, unsigned);
typedef bool (*FieldUiResumeFrame)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

DirectFieldCallFlow Lufia2ResumeFieldWindowTimer(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
DirectFieldCallFlow Lufia2ResumeFieldMenuRequest(FieldUiRunTail run_tail,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldStatusRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static inline bool Lufia2FieldStatusItemRequestMatches(const CpuState *cpu, uint32_t pc) {
    return pc == 0x838127u && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D;
}

bool Lufia2ResumeFieldStatusItemRequest(FieldUiResumeFrame resume_frame, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
