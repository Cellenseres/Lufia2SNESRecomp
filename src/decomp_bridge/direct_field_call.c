#include "direct_field_call.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <assert.h>

static bool TimedFieldCallHasContinuation(uint32_t site, uint32_t target) {
    switch (site) {
    case 0x80efafu:
        return target == 0x80f2f3u;
    case 0x80f058u:
    case 0x80f24bu:
        return target == 0x808e9du;
    case 0x80f2e5u:
        return target == 0x80f338u;
    case 0x818bc7u:
        return target == 0x85ec81u;
    case 0x81a6d5u:
        return target == 0x85dd63u;
    case 0x81b62fu:
        return target == 0x81b705u;
    case 0x828b1cu:
        return target == 0x828b4bu;
    case 0x828b36u:
        return target == 0x829313u;
    case 0x828b39u:
        return target == 0x82c627u;
    case 0x828b3cu:
    case 0x829392u:
    case 0x8297f4u:
    case 0x868b27u:
    case 0x868b3du:
        return target == 0x868b55u;
    case 0x829327u:
        return target == 0x808878u;
    case 0x829a6au:
        return target == 0x868f45u;
    case 0x829a6eu:
        return target == 0x868f6fu;
    case 0x829a72u:
        return target == 0x8690c0u;
    case 0x829a76u:
        return target == 0x8690e6u;
    case 0x829a7au:
        return target == 0x8690f9u;
    case 0x829a7eu:
        return target == 0x86911fu;
    case 0x829a8cu:
        return target == 0x828069u;
    case 0x83863eu:
        return target == 0x8eba81u;
    case 0x838642u:
        return target == 0x83ab61u;
    case 0x838645u:
        return target == 0x80ef8eu;
    case 0x83afddu:
        return target == 0x83aeb5u;
    case 0x858a74u:
        return target == 0x858c27u;
    case 0x858a7du:
        return target == 0x858d2eu;
    case 0x858ba4u:
    case 0x858c18u:
        return target == 0x81bd47u;
    case 0x858db0u:
        return target == 0x81be54u;
    default:
        return false;
    }
}

DirectFieldCallFlow Lufia2RunDirectFieldCall(const DirectFieldCallHost *host, CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    const uint32_t site = *pc;
    const uint8_t opcode = frame_size == 2u ? 0x20u : 0x22u;
    const unsigned length = frame_size + 1u;
    const uint32_t return_pc = site + length;
    if (!DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap) ||
        host->target_excluded(target) || !cpu_dispatch_has_entry(cpu, target) ||
        cpu_dispatch_inline_arg_bytes(target))
        return DIRECT_FIELD_CALL_DECLINED;

    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &rom_offset);
    if (!cart || cart->rom[rom_offset + 1u] != (uint8_t)target ||
        cart->rom[rom_offset + 2u] != (uint8_t)(target >> 8) ||
        (frame_size == 3u && cart->rom[rom_offset + 3u] != (uint8_t)(target >> 16)))
        return DIRECT_FIELD_CALL_DECLINED;

    Interp816 called = registers;
    called.sp -= frame_size;
    called.k = (uint8_t)(target >> 16);
    called.pc = (uint16_t)target;
    const bool timed = Lufia2DecompNeedsTimedCall(site, target, &called);
    if (timed && !TimedFieldCallHasContinuation(site, target))
        return DIRECT_FIELD_CALL_DECLINED;

    RunDirectFieldBoundary(cpu, &registers, site, opcode, frame_size == 2u ? 6u : 8u,
        steps, write_epoch, dynamic_epoch, run_boundary);
    assert(registers.k == called.k && registers.pc == called.pc && registers.sp == called.sp);
    if (timed) {
        *pc = target;
        ++*steps;
        return DIRECT_FIELD_CALL_HANDOFF;
    }

    return host->dispatch(cpu, pc, target, return_pc, frame_size, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif
