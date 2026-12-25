#include "field_text_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_item_notice_frame.h"
#include "boundary_opcode.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

bool Lufia2DecompDirectFieldTextReady(const CpuState *cpu, bool *body_ready);
bool Lufia2DecompTextStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

int Lufia2RunDirectTextOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    switch (site) {
    case 0x809c72u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x848000u, true, true, registers->xf);
    case 0x809c76u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c21au, false, true, registers->xf);
    case 0x809c91u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c81eu, false, true, true);
    case 0x80c824u:
        return Lufia2DecompRunReturn(registers, site, opcode, false, true, true);
    case 0x809d2eu:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c1fdu, false, true, false);
    case 0x809d22u: case 0x809d32u: case 0x809e2cu: case 0x80a06eu:
    case 0x809e45u: case 0x809e4eu: case 0x80b333u:
    case 0x80a82bu: case 0x80a82eu: case 0x80b92cu:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c0b7u, false, true, false);
    case 0x80b084u: case 0x80b090u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c0dau, false, true, false);
    case 0x809dcdu: case 0x80bc36u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c1dfu, true, true, false);
    case 0x809dd5u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x809ddbu, false, true, false);
    case 0x809d3bu:
        return Lufia2DecompRunIndirectControlOpcode(registers, site, opcode, 0xca14u);
    case 0x809e3fu:
    case 0x80b2fbu: case 0x80b326u:
    case 0x80a820u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c0ecu, false, true, false);
    case 0x80b934u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83f559u, true, true, false);
    case 0x80bcf2u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c56eu, false, true, false);
    case 0x80bcffu:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c0b7u, false, true, false);
    case 0x80bd05u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80bd38u, false, true, false);
    case 0x80bd38u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80c7c2u, true, true, false);
    case 0x80bd31u:
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x848766u, true, true, false);
    case 0x80c0e4u: case 0x80c0ebu:
    case 0x80c101u:
    case 0x80bd6bu:
    case 0x809df9u:
    case 0x809cb7u:
    case 0x809db2u:
        return Lufia2DecompRunReturn(registers, site, opcode,
            site == 0x809db2u || site == 0x809cb7u, registers->mf, registers->xf);
    default:
        return Lufia2DecompRunNativeRomControl(registers, site, opcode);
    }
}

bool Lufia2RunDirectTextStep(CpuState *cpu, const DirectFieldTextStep *step,
    uint32_t *pc, long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if ((step->site == 0x809dfau || step->site == 0x809dfdu ||
         (step->site >= 0x809e0bu && step->site <= 0x809e25u)) &&
        (!cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D))
        return false;
    if ((step->site == 0x809e0du || step->site == 0x809e12u || step->site == 0x809e22u) &&
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | step->operand))
        return false;
    if (step->site >= 0x809e3cu && step->site <= 0x809e42u &&
        (!cpu->m_flag || cpu->x_flag || !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x126fu)))
        return false;
    if ((step->site == 0x809e49u || step->site == 0x809e51u || step->site == 0x809e52u) && !cpu->m_flag)
        return false;
    if (step->site >= 0x809d25u && step->site <= 0x809d2bu && !cpu->m_flag)
        return false;
    if (step->site >= 0x809e54u && step->site <= 0x809e64u &&
        (!cpu->m_flag || cpu->x_flag ||
         !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x1254u)))
        return false;
    if (step->site >= 0x809e66u && step->site <= 0x809e77u &&
        (cpu->m_flag || cpu->x_flag || cpu->_flag_D ||
         !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x09b8u)))
        return false;
    if (step->site >= 0x809e79u && step->site <= 0x809e80u &&
        (!cpu->m_flag || cpu->x_flag ||
         (step->site == 0x809e7bu &&
          !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x09b9u))))
        return false;
    if (step->site >= 0x809d51u && step->site <= 0x809d66u) {
        const bool word = step->site >= 0x809d5bu && step->site <= 0x809d61u;
        if (cpu->m_flag != !word || !Lufia2DecompIsWramByte((uint32_t)cpu->DB << 16 | 0x099bu))
            return false;
    }
    if (step->site >= 0x80b30cu && step->site <= 0x80b33bu &&
        (!cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
         !Lufia2DecompIsWramByte((uint32_t)cpu->DB << 16 | 0x125fu)))
        return false;
    if ((step->site == 0x809d3bu &&
         ((cpu->X > 0xfeu && cpu->X != 0x10cu && cpu->X != 0x112u &&
           (cpu->X != 0x144u || cpu->DB != 0x8bu)) || (cpu->X & 1u))) ||
        (step->site == 0x809d4cu && !cpu->m_flag) ||
        (step->site == 0x80a812u && cpu->_flag_N) ||
        (step->site == 0x80c0edu && !cpu->_flag_N) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, step->site, step->length, *steps, step_cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, step->site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(
        &registers, step->site, step->opcode, step->length, &offset);
    if (!cart)
        return false;
    if (step->site == 0x809dfau || step->site == 0x809e15u || step->site == 0x80b31bu) {
        const uint32_t address = ((uint32_t)cpu->DB << 16) | cpu->Y;
        if (!Lufia2DecompIsWramByte(address) && !Lufia2DecompIsLoRomDataByte(cart, address))
            return false;
    }
    if (step->site == 0x809e6bu) {
        const uint32_t address = step->operand + cpu->X;
        if (!Lufia2DecompIsLoRomDataByte(cart, address) || !Lufia2DecompIsLoRomDataByte(cart, address + 1u))
            return false;
    }
    for (unsigned byte = 1u; byte < step->length; ++byte)
        if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(step->operand >> (8u * (byte - 1u)))))
            return false;
    const unsigned cycles = step->cycles +
        ((step->site == 0x809c7eu || step->site == 0x809c83u ||
          step->site == 0x809d4fu || step->site == 0x80a81eu) && cpu->_flag_Z) +
        ((step->site == 0x80b2f0u || step->site == 0x80b311u ||
          step->site == 0x809e10u) && !cpu->_flag_Z) +
        ((step->site == 0x809e25u || step->site == 0x80b2f9u ||
          step->site == 0x80b31eu || step->site == 0x80b324u) && cpu->_flag_C) +
        ((step->site == 0x809cb5u || step->site == 0x809dfdu) && cpu->_flag_N);
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, step->site, step->opcode, cycles,
        steps, write_epoch, dynamic_epoch, Lufia2RunDirectTextOpcode);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}

int Lufia2RunDirectTextSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)opcode;
    return lufia2_direct_continuation_runtime.run_continuation(registers, cpu, pc, dynamic_epoch, write_epoch, true, budget, steps);
}

static bool RunDirectTextLoopPrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    uint32_t next;
    switch (entry) {
    case 0x809cb8u: next = 0x809cd9u; break;
    case 0x809cd9u: next = 0x809d00u; break;
    case 0x809d00u: next = 0x809d32u; break;
    default: return false;
    }
    return lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, entry, next);
}

DirectFieldCallFlow Lufia2RunDirectFieldText(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const DirectFieldTextStep local[] = {
        {0x809c79u, 0x099bu, 0xadu, 3u, 4u},
        {0x809c7cu, 0x000au, 0x29u, 2u, 2u},
        {0x809c7eu, 0x0032u, 0xf0u, 2u, 2u},
        {0x809c80u, 0x1265u, 0xadu, 3u, 4u},
        {0x809c83u, 0x000au, 0xf0u, 2u, 2u},
        {0x809cb2u, 0x099bu, 0xadu, 3u, 4u},
        {0x809cb5u, 0x0001u, 0x30u, 2u, 2u},
        {0x809cb7u, 0u, 0x6bu, 1u, 6u},
        {0x80bd05u, 0xbd38u, 0x20u, 3u, 6u},
        {0x80bd6bu, 0x0000u, 0x60u, 1u, 6u},
        {0x80bd35u, 0xe078u, 0x82u, 3u, 4u},
        {0x809d25u, 0x0000u, 0x38u, 1u, 2u},
        {0x809d26u, 0x0080u, 0xe9u, 2u, 2u},
        {0x809d28u, 0x0000u, 0xebu, 1u, 3u},
        {0x809d29u, 0x0002u, 0xa9u, 2u, 2u},
        {0x809d2bu, 0x0126u, 0x82u, 3u, 4u},
        {0x809dd1u, 0xffdcu, 0x82u, 3u, 4u},
        {0x809dd5u, 0x9ddbu, 0x20u, 3u, 6u},
        {0x809dd8u, 0xff25u, 0x82u, 3u, 4u},
        {0x809df9u, 0x0000u, 0x60u, 1u, 6u},
        {0x809dfau, 0x0000u, 0xb9u, 3u, 5u},
        {0x809dfdu, 0x000cu, 0x30u, 2u, 2u},
        {0x809e0bu, 0x0008u, 0xa9u, 2u, 2u},
        {0x809e0du, 0x099cu, 0x0cu, 3u, 6u},
        {0x809e10u, 0x0003u, 0xd0u, 2u, 2u},
        {0x809e12u, 0x126fu, 0x9cu, 3u, 4u},
        {0x809e15u, 0x0000u, 0xb9u, 3u, 5u},
        {0x809e18u, 0x007fu, 0x29u, 2u, 2u},
        {0x809e1au, 0x0000u, 0x0au, 1u, 2u},
        {0x809e1bu, 0x0054u, 0x85u, 2u, 3u},
        {0x809e1du, 0x0000u, 0x0au, 1u, 2u},
        {0x809e1eu, 0x0000u, 0x0au, 1u, 2u},
        {0x809e1fu, 0x0000u, 0x18u, 1u, 2u},
        {0x809e20u, 0x0054u, 0x65u, 2u, 3u},
        {0x809e22u, 0x126fu, 0xcdu, 3u, 4u},
        {0x809e25u, 0x0015u, 0xb0u, 2u, 2u},
        {0x809e48u, 0u, 0xebu, 1u, 3u},
        {0x809e49u, 0u, 0xa9u, 2u, 2u},
        {0x809e4bu, 0x0006u, 0x82u, 3u, 4u},
        {0x809e51u, 0u, 0xebu, 1u, 3u},
        {0x809e52u, 1u, 0xa9u, 2u, 2u},
        {0x809e54u, 0x09b0u, 0x8du, 3u, 4u},
        {0x809e57u, 0x0000u, 0xebu, 1u, 3u},
        {0x809e58u, 0x09afu, 0x8du, 3u, 4u},
        {0x809e5bu, 0x1252u, 0x8cu, 3u, 5u},
        {0x809e5eu, 0x09b9u, 0xadu, 3u, 4u},
        {0x809e61u, 0x1254u, 0x8du, 3u, 4u},
        {0x809e64u, 0x0020u, 0xc2u, 2u, 3u},
        {0x809e66u, 0x09afu, 0xadu, 3u, 5u},
        {0x809e69u, 0u, 0x0au, 1u, 2u},
        {0x809e6au, 0u, 0xaau, 1u, 2u},
        {0x809e6bu, 0x008eea00u, 0xbfu, 4u, 6u},
        {0x809e6fu, 0u, 0x18u, 1u, 2u},
        {0x809e70u, 0xea00u, 0x69u, 3u, 3u},
        {0x809e73u, 0x09b7u, 0x8du, 3u, 5u},
        {0x809e76u, 0u, 0xa8u, 1u, 2u},
        {0x809e77u, 0x20u, 0xe2u, 2u, 3u},
        {0x809e79u, 0x8eu, 0xa9u, 2u, 2u},
        {0x809e7bu, 0x09b9u, 0x8du, 3u, 4u},
        {0x809e7eu, 0u, 0x48u, 1u, 3u},
        {0x809e7fu, 0u, 0xabu, 1u, 4u},
        {0x809e80u, 0xfe7du, 0x82u, 3u, 4u},
        {0x809d31u, 0x0000u, 0x7bu, 1u, 2u},
        {0x809d3bu, 0xca14u, 0x7cu, 3u, 6u},
        {0x809e3cu, 0x126fu, 0xeeu, 3u, 6u},
        {0x809e3fu, 0xc0ecu, 0x20u, 3u, 6u},
        {0x809e42u, 0xff6bu, 0x82u, 3u, 4u},
        {0x809d4cu, 0x1254u, 0xadu, 3u, 4u},
        {0x809d4fu, 0x0018u, 0xf0u, 2u, 2u},
        {0x809d51u, 0x09b9u, 0x8du, 3u, 4u},
        {0x809d54u, 0x0010u, 0xa9u, 2u, 2u},
        {0x809d56u, 0x099bu, 0x1cu, 3u, 6u},
        {0x809d59u, 0x0020u, 0xc2u, 2u, 3u},
        {0x809d5bu, 0x1252u, 0xadu, 3u, 5u},
        {0x809d5eu, 0x09b7u, 0x8du, 3u, 5u},
        {0x809d61u, 0x0020u, 0xe2u, 2u, 3u},
        {0x809d63u, 0x1254u, 0x9cu, 3u, 4u},
        {0x809d66u, 0xff70u, 0x82u, 3u, 4u},
        {0x80a80fu, 0x1269u, 0xadu, 3u, 4u},
        {0x80a812u, 0x0020u, 0x30u, 2u, 2u},
        {0x80a814u, 0x0000u, 0x7bu, 1u, 2u},
        {0x80a815u, 0x1269u, 0xadu, 3u, 4u},
        {0x80a818u, 0x0000u, 0xaau, 1u, 2u},
        {0x80a819u, 0x0622u, 0xbdu, 3u, 5u},
        {0x80a81cu, 0x0088u, 0x29u, 2u, 2u},
        {0x80a81eu, 0x0006u, 0xf0u, 2u, 2u},
        {0x80a820u, 0xc0ecu, 0x20u, 3u, 6u},
        {0x80c0ecu, 0x0000u, 0x88u, 1u, 2u},
        {0x80c0edu, 0x0012u, 0x30u, 2u, 3u},
        {0x80c101u, 0x0000u, 0x60u, 1u, 6u},
        {0x80a823u, 0xf58au, 0x82u, 3u, 4u},
        {0x80b2ebu, 0x0020u, 0xa9u, 2u, 2u},
        {0x80b2edu, 0x099bu, 0x0cu, 3u, 6u},
        {0x80b2f0u, 0x0002u, 0xd0u, 2u, 2u},
        {0x80b2f2u, 0x0042u, 0x64u, 2u, 3u},
        {0x80b2f4u, 0x0042u, 0xa5u, 2u, 3u},
        {0x80b2f6u, 0x0000u, 0xd9u, 3u, 5u},
        {0x80b2f9u, 0x0006u, 0xb0u, 2u, 2u},
        {0x80b2fbu, 0xc0ecu, 0x20u, 3u, 6u},
        {0x80b2feu, 0xeaafu, 0x82u, 3u, 4u},
        {0x80b304u, 0x0020u, 0xa9u, 2u, 2u},
        {0x80b306u, 0x099bu, 0x1cu, 3u, 6u},
        {0x80b309u, 0xe9f4u, 0x82u, 3u, 4u},
        {0x80b30cu, 0x0020u, 0xa9u, 2u, 2u},
        {0x80b30eu, 0x099bu, 0x0cu, 3u, 6u},
        {0x80b311u, 0x0005u, 0xd0u, 2u, 2u},
        {0x80b313u, 0x0042u, 0x64u, 2u, 3u},
        {0x80b315u, 0x125fu, 0x9cu, 3u, 4u},
        {0x80b318u, 0x125fu, 0xadu, 3u, 4u},
        {0x80b31bu, 0x0000u, 0xd9u, 3u, 5u},
        {0x80b31eu, 0x0013u, 0xb0u, 2u, 2u},
        {0x80b320u, 0x0042u, 0xa5u, 2u, 3u},
        {0x80b322u, 0x003cu, 0xc9u, 2u, 2u},
        {0x80b324u, 0x0006u, 0xb0u, 2u, 2u},
        {0x80b326u, 0xc0ecu, 0x20u, 3u, 6u},
        {0x80b329u, 0xea84u, 0x82u, 3u, 4u},
        {0x80b32cu, 0x0042u, 0x64u, 2u, 3u},
        {0x80b32eu, 0x125fu, 0xeeu, 3u, 6u},
        {0x80b331u, 0x00e5u, 0x80u, 2u, 3u},
        {0x80b336u, 0x0020u, 0xa9u, 2u, 2u},
        {0x80b338u, 0x099bu, 0x1cu, 3u, 6u},
        {0x80b33bu, 0xe9c2u, 0x82u, 3u, 4u},
        {0x809db0u, 0x0000u, 0x28u, 1u, 4u},
        {0x809db1u, 0x0000u, 0xabu, 1u, 4u},
        {0x809db2u, 0x0000u, 0x6bu, 1u, 6u},
    };
    static const struct {
        uint32_t site;
        uint32_t target;
        uint8_t frame_size;
    } calls[] = {
        {0x809d22u, 0x80c0b7u, 2u}, {0x809d2eu, 0x80c1fdu, 2u},
        {0x809d32u, 0x80c0b7u, 2u}, {0x809e2cu, 0x80c0b7u, 2u},
        {0x809e45u, 0x80c0b7u, 2u}, {0x809dcdu, 0x80c1dfu, 3u},
        {0x809e4eu, 0x80c0b7u, 2u}, {0x80b301u, 0x80c0b7u, 2u}, {0x80b333u, 0x80c0b7u, 2u},
        {0x80bcf2u, 0x80c56eu, 2u}, {0x80bcffu, 0x80c0b7u, 2u},
        {0x80bd38u, 0x80c7c2u, 3u}, {0x80bd31u, 0x848766u, 3u},
        {0x80a82bu, 0x80c0b7u, 2u}, {0x80a82eu, 0x80c0b7u, 2u},
        {0x80b92cu, 0x80c0b7u, 2u}, {0x80b934u, 0x83f559u, 3u}
    };

    if (!cpu->ram || cpu->S < 0x1f08u || cpu->S > 0x1ffcu)
        return DIRECT_FIELD_CALL_HANDOFF;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe9u) && caller == 0x8381a0u;
    const bool idle_tick = *pc == 0x809c79u &&
        (caller == 0x838076u || caller == 0x8381a0u) &&
        cpu->PB == 0x80u && (cpu->DB == 0x83u || item_notice) && cpu->m_flag && cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && !(cpu->ram[0x099bu] & 0x8au);
    bool body_ready = true;
    if (!idle_tick && (caller != 0x838076u || !Lufia2DecompDirectFieldTextReady(cpu, &body_ready)))
        return DIRECT_FIELD_CALL_HANDOFF;
    const bool prompt_tick = !idle_tick && (cpu->ram[0x099bu] & 0x0au) != 0u;
    const uint16_t field_stack = cpu->S;
    bool page_advance = false;
    bool actor_motion_complete = false;

    for (;;) {
        if (*pc == 0x80b301u && cpu->S == field_stack - 2u)
            page_advance = true;
        if (*pc == caller + 1u)
            return DIRECT_FIELD_CALL_NEXT;
        if (idle_tick && !((*pc >= 0x809c79u && *pc <= 0x809c7eu) ||
                           (*pc >= 0x809cb2u && *pc <= 0x809cb7u)))
            return DIRECT_FIELD_CALL_HANDOFF;
        if (*pc == 0x809cb7u && ((!idle_tick && !prompt_tick) || cpu->S != field_stack ||
            Lufia2DecompStackLongReturn(cpu->ram + field_stack + 1u) != caller))
            return DIRECT_FIELD_CALL_HANDOFF;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
        if (!body_ready && *pc == 0x809cb8u) {
            do {
                if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                        Lufia2DecompTextStepHookOwned)) {
                    const uint32_t prior = *pc;
                    if (RunDirectTextLoopPrefix(cpu, pc, steps, step_cap,
                            write_epoch, dynamic_epoch, result))
                        return DIRECT_FIELD_CALL_FINISHED;
                    if (*pc == prior)
                        break;
                }
                if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
                    return DIRECT_FIELD_CALL_FINISHED;
            } while (*pc == 0x809cd9u || *pc == 0x809d00u);
            if (*pc == 0x80bce4u && cpu->S == field_stack - 2u)
                continue;
            if (*pc != 0x809d22u && *pc != 0x809d2eu && *pc != 0x809d32u)
                return DIRECT_FIELD_CALL_HANDOFF;
        }
        if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompTextStepHookOwned))
            continue;
        const uint32_t previous_pc = *pc;
        if (*pc == 0x80b938u && cpu->PB == 0x83u && cpu->DB == 0x87u &&
            cpu->S == field_stack - 5u && cpu->ram[cpu->S + 3u] == 0x87u)
            cpu->PB = 0x80u;
        if (RunDirectTextLoopPrefix(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return DIRECT_FIELD_CALL_FINISHED;
        if (*pc != previous_pc)
            continue;

        if (cpu->S == field_stack - 2u && cpu->PB == 0x80u && cpu->m_flag &&
            !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
            uint32_t glyph_end = 0u;
            switch (*pc) {
            case 0x80bce4u: glyph_end = 0x80bcf2u; break;
            case 0x80bcf5u: glyph_end = 0x80bd02u; break;
            case 0x80bd02u: glyph_end = 0x80bd05u; break;
            case 0x80bd08u: glyph_end = 0x80bd38u; break;
            }
            if (glyph_end) {
                if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                        write_epoch, dynamic_epoch, result, previous_pc, glyph_end))
                    return DIRECT_FIELD_CALL_FINISHED;
                if (*pc != previous_pc)
                    continue;
            }
        }
        if (*pc == 0x80bd3cu && cpu->S == field_stack - 4u && cpu->PB == 0x80u &&
            cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
            cpu->ram[cpu->S + 1u] == 0x07u && cpu->ram[cpu->S + 2u] == 0xbdu) {
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result, 0x80bd3cu, 0x80bd6bu))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc != 0x80bd3cu)
                continue;
        }

        if (prompt_tick && ((*pc >= 0x809c85u && *pc < 0x809ca2u) ||
                            (*pc >= 0x809ca8u && *pc < 0x809cb2u))) {
            const uint32_t initial_pc = *pc;
            const uint32_t limit = *pc < 0x809ca2u ? 0x809ca2u : 0x809cb2u;
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result, initial_pc, limit))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc != initial_pc)
                continue;
        }

        if (prompt_tick && *pc == 0x809c91u && cpu->S == field_stack) {
            static const DirectFieldTextStep button_call = {0x809c91u, 0xc81eu, 0x20u, 3u, 6u};
            if (!Lufia2RunDirectTextStep(cpu, &button_call, pc, steps, step_cap, write_epoch, dynamic_epoch) ||
                *pc != 0x80c81eu)
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        }
        if (prompt_tick && *pc >= 0x80c81eu && *pc <= 0x80c824u &&
            cpu->S == field_stack - 2u &&
            cpu->ram[cpu->S + 1u] == 0x93u && cpu->ram[cpu->S + 2u] == 0x9cu) {
            const uint32_t button_site = *pc;
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result, button_site, 0x80c824u))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc == 0x80c824u) {
                static const DirectFieldTextStep button_return = {0x80c824u, 0u, 0x60u, 1u, 6u};
                if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) ||
                    !Lufia2RunDirectTextStep(cpu, &button_return, pc, steps, step_cap, write_epoch, dynamic_epoch) ||
                    *pc != 0x809c94u)
                    return DIRECT_FIELD_CALL_HANDOFF;
                continue;
            }
            if (*pc != button_site)
                continue;
        }

        if ((prompt_tick || page_advance || actor_motion_complete) &&
            cpu->S == field_stack - 2u && cpu->PB == 0x80u &&
            cpu->DB == 0x87u && cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
            *pc >= 0x809d3eu && *pc <= 0x809d49u) {
            const uint32_t path = *pc;
            if (path == 0x809d43u || path == 0x809d46u) {
                const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc,
                    path == 0x809d43u ? 0x80c652u : 0x80c23du, 2u,
                    steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
                if (flow == DIRECT_FIELD_CALL_NEXT)
                    continue;
                return flow;
            }
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result, path, path < 0x809d43u ? 0x809d43u : 0x809d4cu))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc != path)
                continue;
        }

        if ((prompt_tick || page_advance || actor_motion_complete) && cpu->S == field_stack - 2u &&
            cpu->PB == 0x80u && cpu->DB == 0x87u && cpu->m_flag && !cpu->x_flag &&
            !cpu->D && !cpu->_flag_D) {
            const uint32_t path = *pc;
            if (path == 0x80bc19u || path == 0x80bc33u || path == 0x80bc3au || path == 0x80a071u) {
                uint32_t end = 0x80bc36u;
                if (path == 0x80a071u || path == 0x80bc3au)
                    end = path + 3u;
                if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                        write_epoch, dynamic_epoch, result, path, end))
                    return DIRECT_FIELD_CALL_FINISHED;
                if (*pc != path)
                    continue;
            }
            if (path == 0x80a06eu || path == 0x80bc36u) {
                const bool preview = path == 0x80bc36u;
                const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc,
                    preview ? 0x80c1dfu : 0x80c0b7u, preview ? 3u : 2u,
                    steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunDirectTextOpcode);
                if (flow == DIRECT_FIELD_CALL_NEXT)
                    continue;
                return flow;
            }
        }

        if (page_advance && cpu->S == field_stack - 2u && cpu->PB == 0x80u &&
            cpu->DB == 0x87u && cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
            const uint32_t path = *pc;
            if (path == 0x80b078u || path == 0x80b07bu || path == 0x80b081u || path == 0x80b08du) {
                const bool preview = path == 0x80b07bu;
                const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc,
                    preview ? 0x80bf92u : 0x80c0b7u, preview ? 3u : 2u,
                    steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
                if (flow == DIRECT_FIELD_CALL_NEXT)
                    continue;
                return flow;
            }
            if (path == 0x80b084u || path == 0x80b090u) {
                const DirectFieldTextStep call = {path, 0xc0dau, 0x20u, 3u, 6u};
                if (!Lufia2RunDirectTextStep(cpu, &call, pc, steps, step_cap, write_epoch, dynamic_epoch))
                    return DIRECT_FIELD_CALL_HANDOFF;
                continue;
            }
            const uint32_t end = path == 0x80b07fu ? 0x80b081u :
                path == 0x809ed6u ? 0x809ef0u : 0u;
            if (end && lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result, path, end))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc != path)
                continue;
        }

        if (page_advance && cpu->PB == 0x80u && cpu->DB == 0x87u && !cpu->x_flag &&
            !cpu->D && !cpu->_flag_D) {
            const uint32_t path = *pc;
            if (cpu->S == field_stack - 4u && path >= 0x80c0dau && path <= 0x80c0ebu &&
                ((cpu->ram[cpu->S + 1u] == 0x86u || cpu->ram[cpu->S + 1u] == 0x92u) &&
                 cpu->ram[cpu->S + 2u] == 0xb0u)) {
                if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                        write_epoch, dynamic_epoch, result, 0x80c0dau, 0x80c0ecu))
                    return DIRECT_FIELD_CALL_FINISHED;
                if (*pc == 0x80c0e4u || *pc == 0x80c0ebu) {
                    const DirectFieldTextStep ret = {*pc, 0u, 0x60u, 1u, 6u};
                    if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) ||
                        !Lufia2RunDirectTextStep(cpu, &ret, pc, steps, step_cap, write_epoch, dynamic_epoch))
                        return DIRECT_FIELD_CALL_HANDOFF;
                    continue;
                }
            }
            if (cpu->S == field_stack - 2u && (path == 0x80b087u || path == 0x80b093u)) {
                if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                        write_epoch, dynamic_epoch, result, path,
                        path == 0x80b087u ? 0x80b08du : 0x80b0bdu))
                    return DIRECT_FIELD_CALL_FINISHED;
                if (*pc != path)
                    continue;
            }
        }

        if (cpu->PB == 0x80u && cpu->DB == 0x87u && cpu->m_flag &&
            !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
            uint32_t tail_end = 0u;
            if (cpu->S == field_stack - 2u) {
                switch (*pc) {
                case 0x80a826u: case 0x80a828u: tail_end = 0x80a82bu; break;
                case 0x80a831u: tail_end = 0x80a834u; break;
                case 0x80b92fu: tail_end = 0x80b934u; break;
                }
            } else if (cpu->S == field_stack - 5u && *pc == 0x80b938u) {
                tail_end = 0x80b93du;
            }
            if (tail_end) {
                if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, step_cap,
                        write_epoch, dynamic_epoch, result, previous_pc, tail_end))
                    return DIRECT_FIELD_CALL_FINISHED;
                if (*pc != previous_pc)
                    continue;
            }
        }

        unsigned call = 0;
        for (; call < sizeof calls / sizeof calls[0] && calls[call].site != *pc; ++call) {}
        if (call < sizeof calls / sizeof calls[0]) {
            const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc,
                calls[call].target, calls[call].frame_size, steps, step_cap,
                write_epoch, dynamic_epoch, result, Lufia2RunDirectTextOpcode);
            if (flow == DIRECT_FIELD_CALL_NEXT)
                continue;
            return flow;
        }

        if (*pc == 0x809db3u || *pc == 0x809dcau || *pc == 0x809ddbu ||
            *pc == 0x809e27u || *pc == 0x809e2fu) {
            uint8_t opcode;
            if (!cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
                !Lufia2DecompIsWramByte((uint32_t)cpu->DB << 16 | 0x1251u) ||
                !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, step_cap) ||
                !lufia2_direct_continuation_runtime.find_opcode(cpu, *pc, &opcode))
                return DIRECT_FIELD_CALL_HANDOFF;
            Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
            if (BoundarySkipsInstruction(&registers))
                return DIRECT_FIELD_CALL_HANDOFF;
            Lufia2SpanEnableWordWrites(&registers);
            lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, step_cap,
                write_epoch, dynamic_epoch, Lufia2RunDirectTextSpan);
            continue;
        }

        unsigned step = 0;
        for (; step < sizeof local / sizeof local[0] && local[step].site != *pc; ++step) {}
        if (step == sizeof local / sizeof local[0])
            return DIRECT_FIELD_CALL_HANDOFF;
        if (*pc == 0x80c101u) {
            if (cpu->S != field_stack - 4u)
                return DIRECT_FIELD_CALL_HANDOFF;
            const uint16_t saved_return = cpu->ram[cpu->S + 1u] |
                (uint16_t)cpu->ram[cpu->S + 2u] << 8;
            if (saved_return != 0x9e41u && saved_return != 0xa822u &&
                saved_return != 0xb2fdu && saved_return != 0xb328u)
                return DIRECT_FIELD_CALL_HANDOFF;
        }
        const bool dispatch_only = *pc == 0x809d3bu && cpu->X != 0x66u && cpu->X != 0x6eu;
        const bool completes_motion_wait = *pc == 0x80a81eu && cpu->_flag_Z;
        if ((*pc == 0x809db0u && cpu->S != field_stack - 2u) ||
            (*pc == 0x809db1u && cpu->S != field_stack - 1u) ||
            (*pc == 0x809db2u && (cpu->S != field_stack ||
              Lufia2DecompStackLongReturn(cpu->ram + field_stack + 1u) != 0x838076u)) ||
            (*pc == 0x809df9u && (cpu->S != field_stack - 4u ||
              cpu->ram[cpu->S + 1u] != 0xd7u || cpu->ram[cpu->S + 2u] != 0x9du)) ||
            (*pc == 0x80bd6bu && (cpu->S != field_stack - 4u ||
              cpu->ram[cpu->S + 1u] != 0x07u || cpu->ram[cpu->S + 2u] != 0xbdu)) ||
            !Lufia2RunDirectTextStep(cpu, &local[step], pc, steps, step_cap, write_epoch, dynamic_epoch))
            return DIRECT_FIELD_CALL_HANDOFF;
        actor_motion_complete |= completes_motion_wait;
        if (dispatch_only && *pc != 0x809d4cu && *pc != 0x809db3u && *pc != 0x809dd5u &&
            *pc != 0x809e3cu && *pc != 0x809e45u &&
            *pc != 0x809e4eu && *pc != 0x809dfau && *pc != 0x80b30cu && *pc != 0x80b92cu &&
            !((prompt_tick || page_advance || actor_motion_complete) && (*pc == 0x80bc19u || *pc == 0x80a06eu)) &&
            !(page_advance && (*pc == 0x80b078u || *pc == 0x809ed6u))) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
                return DIRECT_FIELD_CALL_FINISHED;
            return DIRECT_FIELD_CALL_HANDOFF;
        }
    }
}

static bool ContinueFieldAfterText(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return *pc == 0x838077u && cpu->S == 0x1fffu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        lufia2_direct_continuation_runtime.run_services(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

static bool FieldTextSavedCallerMatches(const CpuState *cpu) {
    return cpu->ram && cpu->S == 0x1ffau &&
        cpu->ram[0x1ffbu] == 0x37u && cpu->ram[0x1ffcu] == 0x83u;
}

bool Lufia2ResumeDirectFieldTextExpiry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    const bool choice_script = *pc == 0x80b4c4u && FieldTextSavedCallerMatches(cpu);
    const bool object_script = cpu->DB == 0x8bu &&
        (*pc == 0x80afe7u || *pc == 0x80ab1du || (*pc == 0x809d3bu && cpu->X == 0x144u));
    const bool object_frame = cpu->DB == 0x8bu && (object_script || choice_script);
    if (!cpu->ram || cpu->S != 0x1ffau || cpu->PB != 0x80u || (cpu->DB != 0x87u && !object_frame) ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838076u)
        return false;

    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x809d2eu, 0x80c1fdu, 2u}, {0x809d32u, 0x80c0b7u, 2u},
        {0x809dacu, 0x80ef2fu, 3u},
        {0x80a27cu, 0x80c0b7u, 2u}, {0x80a27fu, 0x80c0b7u, 2u},
        {0x80a288u, 0x80c0b7u, 2u}, {0x80a28bu, 0x80be1eu, 2u},
        {0x80a293u, 0x80c0b7u, 2u}, {0x80a296u, 0x80c0b7u, 2u},
        {0x80a077u, 0x80c0b7u, 2u}, {0x80a0afu, 0x80c0b7u, 2u},
        {0x80a0b2u, 0x80be1eu, 2u}, {0x80a0c1u, 0x80c0b7u, 2u},
        {0x80a0c4u, 0x80be1eu, 2u}, {0x80a3c6u, 0x80c0d0u, 2u},
        {0x80a3d7u, 0x80c102u, 2u}, {0x809d43u, 0x80c652u, 2u},
        {0x809d46u, 0x80c23du, 2u},
        {0x80a834u, 0x80c195u, 3u}, {0x80a838u, 0x80c0b7u, 2u},
        {0x80a83du, 0x80c0b7u, 2u}, {0x80a842u, 0x80bf6fu, 3u},
        {0x80bfe0u, 0x80bfaau, 3u}, {0x80a880u, 0x80bf6fu, 3u},
        {0x80a898u, 0x83fa12u, 3u}, {0x80b887u, 0x80c0b7u, 2u},
        {0x80b892u, 0x80969fu, 3u}, {0x80b896u, 0x848311u, 3u},
        {0x80a946u, 0x83d350u, 3u}, {0x80a986u, 0x80c0b7u, 2u},
        {0x80a989u, 0x80bf6fu, 3u}, {0x80a98du, 0x80c0b7u, 2u},
        {0x80afe7u, 0x80c0b7u, 2u}, {0x80afeau, 0x80bf6fu, 3u},
        {0x80ab1du, 0x80c0b7u, 2u},
        {0x80b4c4u, 0x80c0b7u, 2u}, {0x80b4c9u, 0x80c0b7u, 2u},
        {0x80b50au, 0x80c0b7u, 2u}, {0x80b51fu, 0x80c05cu, 3u},
    };
    for (;;) {
        const uint32_t site = *pc;
        if ((site == 0x809d00u || site == 0x809d35u) &&
            lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTextStepHookOwned)) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        const bool prefix = site >= 0x809d00u && site < 0x809db0u;
        const bool glyph_check = site >= 0x80b5e6u && site <= 0x80b62au;
        const bool page_copy = site >= 0x80c11cu && site <= 0x80c12du;
        const bool choice = choice_script && site >= 0x80b4c4u && site < 0x80b592u;
        const bool update_choice = choice_script && site >= 0x80b592u && site <= 0x80b5bdu &&
            cpu->S == 0x1ff8u &&
            ((cpu->ram[0x1ff9u] == 0x11u || cpu->ram[0x1ff9u] == 0x33u || cpu->ram[0x1ff9u] == 0x7bu) &&
             cpu->ram[0x1ffau] == 0xb5u);
        const bool refresh_page = (site >= 0x80a277u && site <= 0x80a299u) ||
            (site >= 0x80a074u && site < 0x80a126u) ||
            (site >= 0x80a3c6u && site <= 0x80a3dcu);
        const bool command = (site >= 0x80a80fu && site <= 0x80a8f2u) ||
            (site >= 0x80b887u && site <= 0x80b89cu);
        const bool position_actor = (site >= 0x80a936u && site <= 0x80a950u);
        const bool position_arguments = site >= 0x80a986u && site <= 0x80a99cu;
        if (position_arguments && (cpu->S != 0x1ff8u ||
                cpu->ram[0x1ff9u] != 0x38u || cpu->ram[0x1ffau] != 0xa9u))
            break;
        const bool wait_object = object_script && site >= 0x80ab1du && site <= 0x80ab44u;
        const bool request_actor = site >= 0x80afe7u && site <= (object_script ? 0x80b004u : 0x80b002u);
        const bool number = site >= 0x80bfd9u && site <= 0x80bfe6u;
        const bool scroll = site >= 0x80c0ecu && site <= 0x80c101u;
        const bool restore = site >= 0x809db0u && site <= 0x809db2u;
        if ((!prefix && !refresh_page && !glyph_check && !page_copy && !command && !position_actor &&
            !position_arguments && !request_actor && !wait_object && !number && !scroll && !restore &&
            !choice && !update_choice) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            break;
        if (glyph_check || page_copy) {
            const bool saved_status = page_copy && site > 0x80c11cu && site < 0x80c12du;
            const uint16_t caller = cpu->ram[0x1ff9u] | (uint16_t)cpu->ram[0x1ffau] << 8;
            if (cpu->S + saved_status != 0x1ff8u ||
                (caller != (glyph_check ? 0x9d97u : 0x9da8u) && !(choice_script && glyph_check && caller == 0xb544u)))
                break;
        }
        if (wait_object && site >= 0x80ab33u && (cpu->S != 0x1ff8u ||
                cpu->ram[0x1ff9u] != 0x24u || cpu->ram[0x1ffau] != 0xabu))
            break;
        if (number || scroll) {
            if (cpu->S != 0x1ff8u)
                break;
            const uint16_t caller = cpu->ram[0x1ff9u] | (uint16_t)cpu->ram[0x1ffau] << 8;
            const bool object_wait = object_script && (caller == 0xab2cu || caller == 0xab2fu);
            const bool choice_scroll = choice_script &&
                (caller == 0xb4f4u || caller == 0xb4f7u || caller == 0xb4fau);
            if ((number && caller != 0xa864u) ||
                (scroll && caller != 0xa822u && caller != 0xa8eeu && caller != 0xa8f1u &&
                    caller != 0xb001u && !object_wait && !choice_scroll))
                break;
        }
        if (restore && cpu->S != 0x1ffau + (site - 0x809db0u))
            break;

        unsigned index = 0u;
        for (; index < sizeof calls / sizeof calls[0] && calls[index].site != site; ++index) {}
        if (index < sizeof calls / sizeof calls[0]) {
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, calls[index].target,
                calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
                Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        if (site == 0x809d3bu) {
            static const DirectFieldTextStep dispatch = {0x809d3bu, 0xca14u, 0x7cu, 3u, 6u};
            if (!Lufia2RunDirectTextStep(cpu, &dispatch, pc, steps, cap, write_epoch, dynamic_epoch) ||
                (*pc != 0x809d4cu && *pc != 0x80a277u && *pc != 0x80a074u && *pc != 0x80a3c6u &&
                 *pc != 0x809d3eu && *pc != 0x80a80fu && *pc != 0x80b887u && *pc != 0x80afe7u && *pc != 0x80a936u && (!object_frame || *pc != 0x80ab1du)))
                return false;
        } else {
            Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
            Lufia2SpanEnableWordWrites(&registers);
            uint8_t opcode;
            if (BoundarySkipsInstruction(&registers) || !lufia2_direct_continuation_runtime.find_opcode(cpu, site, &opcode) ||
                (opcode == 0x20u && site != 0x80a936u && site != 0x809d95u && site != 0x809da6u &&
                    site != 0x80a820u && site != 0x80a862u &&
                    site != 0x80a8ecu && site != 0x80a8efu && site != 0x80afffu &&
                    (!wait_object || (site != 0x80ab22u && site != 0x80ab2au && site != 0x80ab2du)) &&
                    (!choice || (site != 0x80b4f2u && site != 0x80b4f5u && site != 0x80b4f8u &&
                        site != 0x80b50fu && site != 0x80b531u && site != 0x80b542u && site != 0x80b579u))) ||
                (opcode == 0x60u && (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) ||
                    (site != 0x80a99cu && site != 0x80bfe6u && site != 0x80c101u && site != 0x80b62au && site != 0x80c12du &&
                        (!wait_object || site != 0x80ab44u) && (!update_choice || site != 0x80b5bdu)))) ||
                (opcode == 0x6bu && site != 0x809db2u) ||
                opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u)
                break;
            lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, page_copy ? Lufia2RunDirectTextSpan : NULL);
        }
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return ContinueFieldAfterText(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeDirectFieldTextCountdown(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (!cpu->ram || cpu->S != 0x1ffau || cpu->PB != 0x80u ||
        (cpu->DB != 0x87u && (cpu->DB != 0x8bu || !FieldTextSavedCallerMatches(cpu))) ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838076u)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const bool subroutine = site >= 0x80c0ecu && site <= 0x80c101u;
        const bool restore = site >= 0x809db0u && site <= 0x809db2u;
        if ((!subroutine && !restore && (site < 0x80b89du || site > 0x80b8aeu)) ||
            (subroutine && (cpu->S != 0x1ff8u ||
                cpu->ram[0x1ff9u] != 0xadu || cpu->ram[0x1ffau] != 0xb8u)) ||
            (restore && cpu->S != 0x1ffau + (site - 0x809db0u)) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            break;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        Lufia2SpanEnableWordWrites(&registers);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !lufia2_direct_continuation_runtime.find_opcode(cpu, site, &opcode) ||
            (opcode == 0x20u && site != 0x80b8abu) ||
            (opcode == 0x60u && site != 0x80c101u) ||
            (opcode == 0x6bu && site != 0x809db2u) ||
            opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u)
            break;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }

    return ContinueFieldAfterText(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
