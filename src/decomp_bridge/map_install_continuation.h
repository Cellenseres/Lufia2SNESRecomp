#ifndef LUFIA2_MAP_INSTALL_CONTINUATION_H
#define LUFIA2_MAP_INSTALL_CONTINUATION_H

#include "direct_rom_tail.h"
#include "native_rom_control.h"

typedef bool (*MapEventTimerContinuation)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

static inline bool MapHeaderEventTimerFrame(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || (stack != 0x1ff5u && stack != 0x1ff0u && stack != 0x1fe4u && stack != 0x1fefu) ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x83b66au)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 6u);
    if (stack == 0x1fefu)
        return caller == 0x83863du &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 11u) == 0x8eb01cu;
    if (stack == 0x1fe4u)
        return caller == 0x83863du &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 11u) == 0x80bbd1u;
    if (stack == 0x1ff5u)
        return caller == 0x838542u;
    return caller == 0x83863du &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 11u) == 0x838599u;
}

static inline bool MapInstallEventTimerFrame(const CpuState *cpu, uint16_t stack) {
    return cpu->ram && stack == 0x1ff1u &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x80eae3u &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 6u) == 0x83b578u &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 10u) == 0x838554u;
}

bool Lufia2DirectHasMapInstallCommitHook(uint32_t site);
bool ResumeDirectMapHeaderTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapEventTimerContinuation resume_timer);
bool ResumeDirectMapTextReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool ResumeDirectMapInitialSceneRecord(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool ResumeDirectMapInstallTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapEventTimerContinuation resume_timer);

#endif
