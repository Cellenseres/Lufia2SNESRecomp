#include "map_install_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <assert.h>

#include "host_events.h"
#include "lufia2_map_load.h"
#include "native_span_bus.h"

bool ResumeDirectMapHeaderTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapEventTimerContinuation resume_timer) {
    if (*pc != 0x80cbaeu || cpu->PB != 0x80u || cpu->DB != 0x7eu ||
        !MapHeaderEventTimerFrame(cpu, cpu->S))
        return false;
    const uint16_t header_stack = cpu->S + 3u;
    const uint32_t header_return = Lufia2DecompStackLongReturn(cpu->ram + header_stack + 3u);
    if (resume_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x83b66bu || cpu->PB != 0x83u || cpu->S != header_stack ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != header_return)
        return false;

    static const uint8_t opcodes[] = {0xabu, 0x28u, 0x6bu};
    for (unsigned index = 0u; index < sizeof opcodes; ++index) {
        const uint32_t site = 0x83b66bu + index;
        const uint8_t opcode = opcodes[index];
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, site, opcode, 1u, &offset))
            return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, opcode, index == 2u ? 6u : 4u,
            steps, write_epoch, dynamic_epoch,
            index == 2u ? Lufia2RunDirectRomStep : Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    assert(*pc == header_return + 1u && cpu->S == header_stack + 5u);
    return false;
}

bool ResumeDirectMapTextReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x809db0u || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        cpu->S != 0x1ff2u || !cpu->ram || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != 0x80bef7u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 9u) != 0x83854cu)
        return false;

    static const DirectRomStep tail[] = {
        {0x809db0u, 0x0000u, 0x28u, 1u, 4u},
        {0x809db1u, 0x0000u, 0xabu, 1u, 4u},
        {0x809db2u, 0x0000u, 0x6bu, 1u, 6u},
        {0x80bef8u, 0x099bu, 0x9cu, 3u, 4u, 0x099eu},
        {0x80befbu, 0x099cu, 0x9cu, 3u, 4u},
        {0x80befeu, 0x0020u, 0xc2u, 2u, 3u},
        {0x80bf00u, 0x0000u, 0x68u, 1u, 5u},
        {0x80bf01u, 0x099eu, 0x8du, 3u, 5u},
        {0x80bf04u, 0x0020u, 0xe2u, 2u, 3u},
        {0x80bf06u, 0x0000u, 0xabu, 1u, 4u},
        {0x80bf07u, 0x0000u, 0x6bu, 1u, 6u},
    };
    return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

bool ResumeDirectMapInitialSceneRecord(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x809db0u || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        cpu->S != 0x1fecu || !cpu->ram || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != 0x80bea7u ||
        cpu->ram[cpu->S + 6u] != 0x5au || cpu->ram[cpu->S + 7u] != 0xbeu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 15u) != 0x838550u)
        return false;
    static const DirectRomStep tail[] = {
        {0x809db0u, 0x0000u, 0x28u, 1u, 4u},
        {0x809db1u, 0x0000u, 0xabu, 1u, 4u},
        {0x809db2u, 0x0000u, 0x6bu, 1u, 6u},
        {0x80bea8u, 0x099bu, 0x9cu, 3u, 4u, 0x099eu},
        {0x80beabu, 0x099cu, 0x9cu, 3u, 4u},
        {0x80beaeu, 0x0000u, 0x60u, 1u, 6u},
        {0x80be5bu, 0x0000u, 0x28u, 1u, 4u},
        {0x80be5cu, 0x0000u, 0xabu, 1u, 4u},
        {0x80be5du, 0x0000u, 0x7au, 1u, 5u},
        {0x80be5eu, 0x0000u, 0xfau, 1u, 5u},
        {0x80be5fu, 0x0000u, 0x68u, 1u, 4u},
        {0x80be60u, 0x0000u, 0x6bu, 1u, 6u},
    };
    return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

static bool ResumeDirectMapInstallCommit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83b580u;
    if (*pc != site || !cpu->ram || cpu->S != 0x1ffau ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x838554u ||
        !Lufia2MapLoadCanCommitDirectly() ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
        return false;

    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;

    if (Lufia2DirectHasMapInstallCommitHook(site))
        Lufia2DecompMapLoadCommitBoundary(cpu, site);
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2RunDirectRomStep);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    assert(*pc == 0x838555u && cpu->S == 0x1ffdu);
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

bool ResumeDirectMapInstallTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapEventTimerContinuation resume_timer) {
    if (*pc != 0x80cbaeu || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        !MapInstallEventTimerFrame(cpu, cpu->S))
        return false;
    if (resume_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x80eae4u || cpu->PB != 0x80u || cpu->S != 0x1ff4u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != 0x83b578u)
        return false;

    static const DirectRomStep object_return[] = {
        {0x80eae4u, 0u, 0xabu, 1u, 4u},
        {0x80eae5u, 0u, 0x28u, 1u, 4u},
        {0x80eae6u, 0u, 0x6bu, 1u, 6u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            object_return, sizeof object_return / sizeof object_return[0]))
        return true;
    if (*pc != 0x83b579u || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 2u) != 0x838554u)
        return false;

    DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x8386eau, 2u, steps, cap,
        write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b57cu || cpu->S != 0x1ff9u)
        return false;
    child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x838728u, 2u, steps, cap,
        write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b57fu || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 2u) != 0x838554u)
        return false;

    static const DirectRomStep map_return[] = {
        {0x83b57fu, 0u, 0x28u, 1u, 4u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            map_return, sizeof map_return / sizeof map_return[0]))
        return true;
    return ResumeDirectMapInstallCommit(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif
