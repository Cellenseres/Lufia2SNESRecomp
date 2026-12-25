#include "menu_window_request.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <assert.h>

#include "native_rom_control.h"
#include "native_span_bus.h"

static int RunMenuWindowRequestOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x82932fu)
        return Lufia2DecompRunReturn(registers, site, opcode, false, true, false);
    if (site == 0x829327u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x808878u, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool RunMenuWindowStringSetup(const MenuWindowRequestHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x808878u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->ram || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x0082932au ||
        cap - *steps < 8 || !lufia2_direct_continuation_runtime.boundary_ready(cpu, entry, 17u, *steps, cap))
        return false;

    if (!host->run_span(cpu, pc, 0x08u, steps,
            write_epoch, dynamic_epoch, host->string_call_frame))
        return false;
    assert(*pc == 0x80888cu);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cap - *steps < 7L || !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 11u, *steps, cap) ||
        !host->run_span(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch, host->string_begin))
        return false;
    assert(*pc == 0x808897u);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cap - *steps < 9L || !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 19u, *steps, cap) ||
        !host->run_span(cpu, pc, 0xc2u, steps, write_epoch, dynamic_epoch, host->string_begin))
        return false;
    assert(*pc == 0x8088aau);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return host->resume_string(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2RunMenuWindowRequest(const MenuWindowRequestHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x829313u || cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag ||
        !cpu->ram || cpu->S > 0x1ffdu || cpu->ram[cpu->S + 1u] != 0x38u || cpu->ram[cpu->S + 2u] != 0x8bu ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x156au))
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } request[] = {
        {0x829313u, 0x156au, 0xadu, 3u, 4u},
        {0x829316u, 0x17u, 0xf0u, 2u, 2u},
        {0x829318u, 0x20u, 0xa9u, 2u, 2u},
        {0x82931au, 0x0564u, 0x8du, 3u, 4u},
        {0x82931du, 0x8eu, 0xa9u, 2u, 2u},
        {0x82931fu, 0x5fu, 0x85u, 2u, 3u},
        {0x829321u, 0xd4deu, 0xa0u, 3u, 3u},
        {0x829324u, 0x35e0u, 0xa2u, 3u, 3u},
        {0x82932fu, 0u, 0x60u, 1u, 6u},
    };
    for (unsigned index = 0u; index < sizeof request / sizeof request[0]; ++index) {
        const uint32_t site = request[index].site;
        const unsigned length = request[index].length;
        if (*pc == 0x82932fu && site != *pc)
            continue;
        if (*pc == 0x829327u) {
            const DirectFieldCallFlow drawn = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x808878u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunMenuWindowRequestOpcode);
            if (drawn == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (host->run_span && drawn == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x808878u) {
                if (RunMenuWindowStringSetup(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
                    host->resume_request(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x82932fu && site != *pc)
                    continue;
            }
            if (*pc != site)
                return false;
        }
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, request[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(request[index].operand >> (8u * (byte - 1u)))))
                return false;
        const unsigned cycles = request[index].cycles +
            (site == 0x829316u && cpu->_flag_Z) +
            (request[index].opcode == 0x85u && (cpu->D & 0xffu) != 0u);
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, request[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, RunMenuWindowRequestOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#endif
