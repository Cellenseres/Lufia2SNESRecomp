#include "nmi_call_boundaries.h"
#include "rom_code_guard.h"

#include <assert.h>

#include "direct_nmi_runtime.h"
#include "native_span_bus.h"
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
#include "frame_register_boundaries.h"
#endif
#include "lufia2/nmi_calls.h"
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES) || defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
#include "frame_returns.h"
#endif

extern uint32_t g_interp816_cur_pc;

#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
int Lufia2DecompRunNmiTilemapReadback(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    if ((pc != 0x80880bu && pc != 0x80881au) || opcode != 0xa5u || !registers->mf || registers->xf || !g_snes->cart)
        return 0;

    const Cart *cart = g_snes->cart;
    const uint32_t offset = pc & 0x7fffu;
    if (cart->type != CART_LOROM || !cart->rom || cart->romSize <= offset + 1u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1 ||
        Lufia2CodeByteDiffers(cart, offset, opcode))
        return 0;

    registers->cyclesUsed = 0;
    (void)registers->read(registers->mem, 0x800000u | registers->pc++);
    g_interp816_cur_pc = pc;
    registers->cyclesUsed = 3;
    const uint8_t operand = registers->read(registers->mem, 0x800000u | registers->pc++);
    registers->cyclesUsed += (registers->dp & 0xffu) != 0u;
    const uint8_t value = registers->read(registers->mem, (uint16_t)(registers->dp + operand));
    registers->a = (registers->a & 0xff00u) | value;
    registers->n = (value & 0x80u) != 0u;
    registers->z = value == 0u;
    return registers->cyclesUsed;
}
#endif

int Lufia2DecompNmiRunCallBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode,
    int interrupt_owner, int auto_quiescent, int observed) {
    if (!interrupt_owner || auto_quiescent || !g_snes ||
        registers->e || registers->k != 0x80u || registers->pc != (uint16_t)pc ||
        registers->waiting || registers->stopped || registers->nmiWanted ||
        registers->irqWanted || registers->sp < 0x1f02u || registers->sp > 0x1ffcu)
        return 0;
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
    if ((pc == 0x8087ccu || pc == 0x8087f0u || pc == 0x808808u ||
         pc == 0x80880bu || pc == 0x808702u || pc == 0x80882du) &&
        (observed ||
         !Lufia2DecompFrameRangeQuiet(pc, pc + (opcode == 0x20u ? 3u :
             opcode == 0xa5u ? 2u : 1u))))
        return 0;
#else
    (void)observed;
#endif
    unsigned cycles;
    switch (pc) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
    case 0x80880bu:
        if (!g_snes->inNmi || g_snes->inIrq)
            return 0;
        return Lufia2DecompRunNmiTilemapReadback(registers, pc, opcode);
    case 0x8087ccu: case 0x808808u:
        if (!g_snes->inNmi || g_snes->inIrq)
            return 0;
        return Lufia2DecompRunDirectCallWithWidths(registers, pc, opcode,
            pc == 0x808808u ? 0x80882eu : 0x80884fu, false, true, false);
    case 0x8087f0u:
#endif
    case 0x808649u:
    case 0x808650u:
    case 0x808657u:
    case 0x80865eu:
    case 0x808661u:
        if (!g_snes->inNmi || opcode != 0x20u || registers->sp == 0x1ffcu)
            return 0;
        cycles = 6u;
        break;
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
    case 0x808702u: case 0x80882du:
        if (!g_snes->inNmi || opcode != 0x60u)
            return 0;
        cycles = 6u;
        break;
#endif
    case 0x8086bfu:
        if (opcode != 0x40u)
            return 0;
        cycles = 7u;
        break;
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES)
    case 0x800067u:
    case 0x80006cu:
        if (opcode != 0x22u || registers->sp == 0x1ffcu)
            return 0;
        cycles = 8u;
        break;
    case 0x80006bu:
    case 0x800070u:
        if (opcode != 0x60u || registers->sp == 0x1ffcu)
            return 0;
        cycles = 6u;
        break;
#endif
    default:
        return 0;
    }
    Lufia2CpuState state = {0};
    state.stack = registers->sp;
    state.program_bank = registers->k;
    state.x = registers->x;
    state.y = registers->y;
    const Lufia2Memory memory = {
        registers->read, registers->write, registers->mem, NULL, NULL};
    (void)registers->read(registers->mem, pc);
    g_interp816_cur_pc = pc;
    Lufia2ExecutionResult result;
    if (opcode == 0x20u) {
        (void)registers->read(registers->mem, pc + 1u);
        (void)registers->read(registers->mem, pc + 2u);
        result = Lufia2NmiBeginChild(&memory, &state, pc);
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES)
    } else if (opcode == 0x22u) {
        result = Lufia2NmiInvokeCallback(&memory, &state, pc);
    } else if (opcode == 0x60u && (pc == 0x80006bu || pc == 0x800070u)) {
        result = Lufia2NmiReturnCallback(&memory, &state, pc);
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
    } else if (opcode == 0x60u) {
        result = Lufia2NmiReturnChild(&memory, &state, pc);
#endif
    } else {
        result = Lufia2NmiReturnInterrupt(&memory, &state);
        registers->x = state.x;
        registers->y = state.y;
        registers->c = state.carry;
        registers->z = state.zero;
        registers->n = state.negative;
        registers->v = state.overflow;
        registers->d = state.decimal;
        registers->i = state.irq_disable;
        registers->mf = state.accumulator_is_8_bit;
        registers->xf = state.index_is_8_bit;
    }
    registers->sp = state.stack;
    registers->k = state.program_bank;
    registers->pc = (uint16_t)result.pc;
    registers->cyclesUsed = (uint8_t)cycles;
    return (int)cycles;
}

#if defined(LUFIA2_HAVE_DIRECT_NMI_CALLBACKS) && defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2RunDirectNmiUploadRegister(CpuState *cpu, uint32_t *pc, long *steps) {
    static const struct {
        uint16_t site;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
        uint16_t operand;
    } controls[] = {
        {0x8703u, 0x08u, 1u, 3u, 0u},
        {0x8704u, 0xc2u, 2u, 3u, 0x10u},
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
        {0x8731u, 0xa9u, 2u, 2u, 0x40u},
        {0x8733u, 0x8du, 3u, 4u, 0x420bu},
        {0x8760u, 0xa9u, 2u, 2u, 0x40u},
        {0x8762u, 0x8du, 3u, 4u, 0x420bu},
#endif
        {0x876bu, 0xc2u, 2u, 3u, 0x20u},
        {0x876du, 0xa2u, 3u, 3u, 0x0002u},
        {0x87a5u, 0x28u, 1u, 4u, 0u},
        {0x87a6u, 0x60u, 1u, 6u, 0u},
    };
    const uint32_t site = *pc;
    unsigned index = 0u;
    while (index < sizeof controls / sizeof controls[0] &&
           site != (0x800000u | controls[index].site))
        ++index;
    if (index == sizeof controls / sizeof controls[0] ||
        !DirectNmiStackReady(cpu) || cpu->PB != 0x80u ||
        cpu->S < 0x1f02u || cpu->S >= 0x1ffcu || *steps >= lufia2_direct_nmi_runtime.step_cap())
        return false;

    const uint8_t opcode = controls[index].opcode;
    const unsigned length = controls[index].length;
    if (((opcode == 0xa9u || opcode == 0x8du) && cpu->m_flag != 1u) ||
        (opcode == 0xa2u && cpu->x_flag) ||
        !Lufia2DecompFrameRangeQuiet(site, site + length))
        return false;
    if (site == 0x8087a6u &&
        (cpu->ram[cpu->S + 1u] != 0x4bu || cpu->ram[cpu->S + 2u] != 0x86u))
        return false;

    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, site, true);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &rom_offset);
    if (!cart)
        return false;
    for (unsigned byte = 1u; byte < length; ++byte)
        if (Lufia2CodeByteDiffers(cart, rom_offset + byte, (uint8_t)(controls[index].operand >> (8u * (byte - 1u)))))
            return false;

    const uint8_t fetched_opcode = lufia2_direct_nmi_runtime.begin_opcode(cpu, site);
    const unsigned cycles = Lufia2DecompRunFrameRegisterBoundary(&registers, site, fetched_opcode);
    assert(cycles == controls[index].cycles);
    lufia2_direct_nmi_runtime.finish_opcode(cpu, &registers, cycles);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_NMI_CALLBACKS) && defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2RunDirectNmiTilemapReadback(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t site = *pc;
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x80u || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->D || cpu->S < 0x1f02u || cpu->S > 0x1ffcu ||
        *steps >= lufia2_direct_nmi_runtime.step_cap() || !Lufia2DecompFrameRangeQuiet(site, site + 2u))
        return false;

    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, site, false);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xa5u, 2u, &rom_offset);
    if (!cart || Lufia2CodeByteDiffers(cart, rom_offset + 1u, 0x74u))
        return false;

    const uint8_t opcode = lufia2_direct_nmi_runtime.begin_opcode(cpu, site);
    const unsigned cycles = Lufia2DecompRunNmiTilemapReadback(&registers, site, opcode);
    assert(cycles == 3u);
    lufia2_direct_nmi_runtime.finish_opcode(cpu, &registers, cycles);
    *pc = 0x800000u | registers.pc;
    ++*steps;
    return true;
}
#endif
