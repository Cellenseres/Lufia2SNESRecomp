#include "actor_record_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_item_notice_frame.h"
#include "actor_record_offsets_clock.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <assert.h>

static int RunActorRecordReturn(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, true, true, true);
}

bool Lufia2ResumeActorRecord(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack, uint32_t return_pc) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct {
        uint16_t address;
        uint8_t opcode;
        uint8_t operand;
        uint8_t length;
        uint8_t cycles;
    } record[] = {
        {0xab4fu, 0x64u, 0xa8u, 2u, 3u},
        {0xab51u, 0xa5u, 0xa7u, 2u, 3u},
        {0xab53u, 0x0au, 0u, 1u, 2u},
        {0xab54u, 0x85u, 0xa9u, 2u, 3u},
        {0xab56u, 0x64u, 0xaau, 2u, 3u},
        {0xab58u, 0x65u, 0xa7u, 2u, 3u},
        {0xab5au, 0x85u, 0xabu, 2u, 3u},
        {0xab5cu, 0x64u, 0xacu, 2u, 3u},
        {0xab5eu, 0x64u, 0xadu, 2u, 3u},
        {0xab60u, 0x6bu, 0u, 1u, 6u},
    };
    const bool index_8_bit = return_pc == 0x83bba5u || return_pc == 0x83a852u ||
        return_pc == 0x83a787u || return_pc == 0x83a692u;
    if (!cpu->ram || cpu->PB != 0x83u || cpu->S + 3u != parent_stack || !cpu->m_flag ||
        cpu->x_flag != index_8_bit || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) + 1u != return_pc)
        return false;
    timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
        Lufia2DecompActorRecordOffsetsHookOwned);
    for (unsigned i = 0; i < sizeof record / sizeof record[0]; ++i) {
        const uint32_t site = 0x830000u | record[i].address;
        if (site < *pc)
            continue;
        if (site != *pc || !timing->boundary_ready(cpu, site, record[i].length, *steps, step_cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = record[i].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(
            &registers, site, opcode, record[i].length, &offset);
        if (!cart || (record[i].length == 2u && Lufia2CodeByteDiffers(cart, offset + 1u, record[i].operand)))
            return false;

        timing->run_boundary(cpu, &registers, site, opcode, record[i].cycles, steps,
            write_epoch, dynamic_epoch, opcode == 0x6bu
                ? RunActorRecordReturn : Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    return *pc == return_pc && cpu->S == parent_stack;
}

static int RunActorRecordNearReturn(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, false, true, false);
}

void Lufia2RunActorRecordCallerTail(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } tail[] = {
        {0x83bcc1u, 0x000000u, 0xa9u, 2u, 2u},
        {0x83bcc3u, 0x7fd0aeu, 0x8fu, 4u, 5u},
        {0x83bcc7u, 0x000000u, 0x60u, 1u, 6u},
    };
    if (!cpu->ram || *pc != 0x83bcc1u || cpu->PB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffdu || timing->owner_crossed(cpu->S + 2u))
        return;

    const uint16_t stack = cpu->S;
    const uint16_t saved = cpu->ram[stack + 1u] | ((uint16_t)cpu->ram[stack + 2u] << 8);
    if (saved != 0xbc1fu)
        return;
    const long cap = timing->step_cap();
    for (unsigned i = 0; i < sizeof tail / sizeof tail[0]; ++i) {
        const uint32_t site = tail[i].site;
        if (*pc != site || !timing->boundary_ready(cpu, site, tail[i].length, *steps, cap))
            return;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site,
            tail[i].opcode, tail[i].length, &offset);
        if (!cart)
            return;
        for (unsigned byte = 1u; byte < tail[i].length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(tail[i].operand >> (8u * (byte - 1u)))))
                return;
        timing->run_boundary(cpu, &registers, site, tail[i].opcode, tail[i].cycles,
            steps, write_epoch, dynamic_epoch, tail[i].opcode == 0x60u
                ? RunActorRecordNearReturn : Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    assert(*pc == (0x830000u | (saved + 1u)) && cpu->S == stack + 2u);
}

void Lufia2ResumeNestedActorRecord(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->ram || cpu->S < 0x1f03u || cpu->S > 0x1ffcu)
        return;
    const uint16_t parent_stack = cpu->S + 3u;
    const uint32_t return_pc = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) + 1u;
    if (return_pc != 0x83bcc1u && return_pc != 0x83bb14u)
        return;

    const uint32_t caller = return_pc - 4u;
    Interp816 registers = timing->make_registers(cpu, caller);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, caller, 0x22u, 4u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x4fu) ||
        Lufia2CodeByteDiffers(cart, offset + 2u, 0xabu) || Lufia2CodeByteDiffers(cart, offset + 3u, 0x83u))
        return;
    if (Lufia2ResumeActorRecord(cpu, pc, steps, timing->step_cap(),
            write_epoch, dynamic_epoch, parent_stack, return_pc))
        Lufia2RunActorRecordCallerTail(cpu, pc, steps, write_epoch, dynamic_epoch);
}

static void RunDirectActorProbeBody(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct {
        uint16_t address;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
    } probe[] = {
        {0xc0efu, 0x06bau, 0xadu, 3u},
        {0xc0f2u, 0x008fu, 0x85u, 2u},
        {0xc0f4u, 0x06e2u, 0xadu, 3u},
        {0xc0f7u, 0x0091u, 0x85u, 2u},
    };
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe7u) &&
        cpu->ram[0x1fe8u] == 0x80u && cpu->ram[0x1fe9u] == 0x82u;
    if (!cpu->m_flag || (cpu->DB != 0x83u && !item_notice) || cpu->D)
        return;
    for (unsigned i = 0; i < sizeof probe / sizeof probe[0]; ++i) {
        const uint32_t site = 0x830000u | probe[i].address;
        const unsigned length = probe[i].length;
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, probe[i].opcode, length, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, (uint8_t)probe[i].operand) ||
            (length == 3u && Lufia2CodeByteDiffers(cart, offset + 2u, (uint8_t)(probe[i].operand >> 8))))
            return;
        timing->run_boundary(cpu, &registers, site, probe[i].opcode, length + 1u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = 0x830000u | registers.pc;
        ++*steps;
    }
}

static int RunActorProbeReturn(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, false, true, true);
}

static bool RunActorProbeReturnSequence(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t stack, uint32_t landing,
    int (*run_return)(Interp816 *, uint32_t, uint8_t)) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompPlayerStepHookOwned))
        RunDirectActorProbeBody(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
    if (*pc != 0x83c0f9u || cpu->S != stack || !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    timing->run_boundary(cpu, &registers, *pc, 0x60u, 6u, steps, write_epoch, dynamic_epoch, run_return);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    assert(*pc == landing && cpu->S == stack + 2u);
    ++*steps;
    return true;
}

void Lufia2ResumeFieldPlayerProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->ram || cpu->PB != 0x83u || !cpu->m_flag || cpu->D ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffdu)
        return;
    const uint16_t stack = cpu->S;
    const uint32_t landing = 0x830000u |
        ((uint16_t)((cpu->ram[stack + 2u] << 8 | cpu->ram[stack + 1u]) + 1u));
    const bool item_notice = landing == 0x838281u && Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe7u);
    if (!item_notice && landing != 0x83822du &&
        landing != 0x83be04u && landing != 0x83bd2bu && landing != 0x83bc64u &&
        landing != 0x83c252u && landing != 0x83c2b9u &&
        landing != 0x83c41au && landing != 0x83c3e6u &&
        landing != 0x83c01fu && landing != 0x83c033u &&
        landing != 0x83bf36u && landing != 0x83bda2u &&
        landing != 0x83bf41u && landing != 0x83bcf2u && landing != 0x838526u &&
        landing != 0x83859du)
        return;
    const uint32_t caller = landing - 3u;
    Interp816 caller_registers = timing->make_registers(cpu, caller);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&caller_registers, caller, 0x20u, 3u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xefu) || Lufia2CodeByteDiffers(cart, offset + 2u, 0xc0u))
        return;
    const long cap = timing->step_cap();
    RunActorProbeReturnSequence(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        stack, landing, RunActorProbeReturn);
}

void Lufia2RunActorPlayerProbe(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t probe_stack = cpu->S;
    if (!cpu->ram || cpu->PB != 0x83u || parent_stack > 0x1ffcu ||
        probe_stack < 0x1f03u || probe_stack > parent_stack - 2u ||
        Lufia2DecompStackLongReturn(cpu->ram + parent_stack + 1u) != 0x838080u ||
        cpu->ram[probe_stack + 1u] != 0xf1u || cpu->ram[probe_stack + 2u] != 0xc1u)
        return;
    if (RunActorProbeReturnSequence(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch,
            probe_stack, 0x83c1f2u, Lufia2DecompRunAotCallSite))
        timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompPlayerStepHookOwned);
}
#endif
