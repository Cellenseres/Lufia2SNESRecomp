#ifndef LUFIA2_DECOMP_FIELD_REGION_OWNER_H
#define LUFIA2_DECOMP_FIELD_REGION_OWNER_H

#include <stdbool.h>
#include <stdint.h>
#include "cpu_state.h"
#include "native_call_owner.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline bool Lufia2DecompFieldRegionEntry(uint32_t pc) {
    switch (pc) {
    case 0x838265u: case 0x838268u: case 0x83826bu:
    case 0x83827au: case 0x83827du: case 0x83827eu:
    case 0x838281u: case 0x838285u: case 0x838289u:
    case 0x838292u: case 0x83829bu:
        return true;
    default:
        return false;
    }
}

bool Lufia2DecompFieldRegionCanResume(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2DecompFieldRegionResume(
    CpuState *cpu, uint32_t entry, uint32_t *next_pc);

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
typedef enum FieldRegionOwnerFlow {
    FIELD_REGION_OWNER_DECLINED,
    FIELD_REGION_OWNER_CONTINUE,
    FIELD_REGION_OWNER_FINISHED,
} FieldRegionOwnerFlow;

static FieldRegionOwnerFlow RunNativeFieldRegionOwner(CpuState *, uint32_t *,
    long *, long, uint64_t *, uint64_t *, bool, bool, int *);
#endif

#ifdef __cplusplus
}
#endif
#endif
