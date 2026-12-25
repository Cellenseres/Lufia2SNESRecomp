#include "direct_rom_tail.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"
#include "native_span_bus.h"

int Lufia2RunDirectRomStep(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x60u || opcode == 0x6bu)
        return Lufia2DecompRunReturn(registers, site, opcode, opcode == 0x6bu, registers->mf, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

bool Lufia2RunDirectRomTail(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const DirectRomStep *tail, unsigned count) {
    for (unsigned index = 0u; index < count; ++index) {
        const uint32_t site = tail[index].site;
        const unsigned length = tail[index].length;
        const uint8_t opcode = tail[index].opcode;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        const uint16_t wram_byte = tail[index].required_wram_byte;
        if (wram_byte && (!cpu->m_flag || cpu->x_flag ||
            !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | wram_byte)))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(tail[index].operand >> (8u * (byte - 1u)))))
                return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, opcode, tail[index].cycles,
            steps, write_epoch, dynamic_epoch,
            Lufia2RunDirectRomStep);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif
