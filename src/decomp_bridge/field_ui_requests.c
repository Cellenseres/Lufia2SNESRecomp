#include "field_ui_requests.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_item_notice_frame.h"
#include "boundary_opcode.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static void RunFieldStatusOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode,
    unsigned cycles, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, *pc, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

static int RunTextWindowClearCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x848328u,
        true, true, registers->xf);
}

DirectFieldCallFlow Lufia2ResumeFieldWindowTimer(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x80c21au;
    const uint32_t clear = 0x80c234u;
    const uint32_t return_site = 0x80c23cu;
    const uint16_t stack = cpu->S;
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe7u) &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 3u) == 0x8381a0u && cpu->ram[0x1d0c1u] != 1u;
    if (*pc != entry || cpu->PB != 0x80u || (cpu->DB != 0x83u && !item_notice) || !cpu->ram ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffau || lufia2_direct_continuation_runtime.owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0x78u || cpu->ram[stack + 2u] != 0x9cu)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, entry, clear))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc == clear) {
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x848328u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunTextWindowClearCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
        if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x80c237u || cpu->S != stack)
            return DIRECT_FIELD_CALL_HANDOFF;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x80c237u, return_site))
            return DIRECT_FIELD_CALL_FINISHED;
    }
    if (*pc != return_site || cpu->S != stack ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, return_site, 1u, *steps, cap))
        return DIRECT_FIELD_CALL_HANDOFF;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, return_site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, return_site, 0x60u, 1u, &offset))
        return DIRECT_FIELD_CALL_HANDOFF;
    lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x809c79u && cpu->S == stack + 2u ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

DirectFieldCallFlow Lufia2ResumeFieldMenuRequest(FieldUiRunTail run_tail, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x8383a0u || !cpu->ram || stack != 0x1ffdu ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || !cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x79u ||
        cpu->ram[stack + 2u] != 0x80u || lufia2_direct_continuation_runtime.owner_crossed(stack + 2u) ||
        (cpu->ram[0x05b5u] & 0x40u) || (cpu->ram[0x09a7u] & 2u))
        return DIRECT_FIELD_CALL_HANDOFF;

    static const DirectRomStep request_return = {0x8383dfu, 0u, 0x60u, 1u, 6u};
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8383a0u, request_return.site))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != request_return.site || cpu->S != stack)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &request_return, 1u))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x83807au && cpu->S == stack + 2u ?
        DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

static int RunStatusItemNearReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, false, true, true);
}

bool Lufia2ResumeFieldStatusRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool setup = *pc == 0x838103u;
    const bool hp = *pc == 0x838113u;
    const bool mp = *pc == 0x83811du;
    if ((!setup && !hp && !mp) || cpu->S != 0x1ffdu || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag != setup || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ffeu] != 0x91u || cpu->ram[0x1fffu] != 0x80u)
        return false;
    if (setup && lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x838103u, 0x83812du))
        return true;
    while ((*pc == 0x838113u || *pc == 0x83811du) && !cpu->x_flag && cpu->S == 0x1ffdu) {
        const uint32_t return_site = *pc + 3u;
        const uint32_t target = *pc == 0x838113u ? 0x83812eu : 0x838160u;
        const DirectFieldCallFlow recovery = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (recovery == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (recovery != DIRECT_FIELD_CALL_NEXT || *pc != return_site ||
            cpu->S != 0x1ffdu || cpu->DB != 0x83u)
            return false;
        cpu->PB = 0x83u;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, return_site, 0x83812du))
            return true;
    }
    if (*pc != 0x83812du || cpu->S != 0x1ffdu || !cpu->m_flag || !cpu->x_flag ||
        lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) || !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunFieldStatusOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        0x60u, 6u, RunStatusItemNearReturn);
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeStatusItemRequestReturn(FieldUiResumeFrame resume_frame, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    /* The paired return can leave the child's program bank cached. */
    const uint32_t site = 0x0083812bu;
    if (*pc != site || (cpu->PB != 0x83u && cpu->PB != 0x84u) ||
        cpu->DB != 0x83u || !cpu->ram ||
        !cpu->m_flag || cpu->S > 0x1ffdu ||
        cpu->ram[cpu->S + 1u] != 0x91u || cpu->ram[cpu->S + 2u] != 0x80u ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 2u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xe2u, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x10u))
        return false;
    RunFieldStatusOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        0xe2u, 3u, Lufia2DecompRunNativeRomControl);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83812du || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunFieldStatusOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        0x60u, 6u, RunStatusItemNearReturn);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return *pc == 0x838092u &&
        resume_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunStatusItemCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x84836au, true, true, false);
}


bool Lufia2ResumeFieldStatusItemRequest(FieldUiResumeFrame resume_frame, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    const DirectFieldCallFlow selected = timing->run_call(cpu, pc, 0x84836au, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunStatusItemCall);
    if (selected == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return selected == DIRECT_FIELD_CALL_NEXT &&
        ResumeStatusItemRequestReturn(resume_frame, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif
