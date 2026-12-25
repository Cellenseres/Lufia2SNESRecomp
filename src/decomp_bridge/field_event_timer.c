#include "field_event_timer.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_event_script_continuation.h"
#include "frame_returns.h"
#include "map_install_continuation.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <string.h>

static void RunEventTimerOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    uint32_t site, uint8_t opcode, unsigned cycles, long *steps, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, site, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

static void RunDirectEventTimerPrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } prefix[] = {
        {0x80cbaeu, 0x0000u, 0x8bu, 1u, 3u},
        {0x80cbafu, 0x0000u, 0x08u, 1u, 3u},
        {0x80cbb0u, 0x0010u, 0xc2u, 2u, 3u},
        {0x80cbb2u, 0x1273u, 0x9cu, 3u, 4u},
        {0x80cbb5u, 0x0002u, 0xa9u, 2u, 2u},
        {0x80cbb7u, 0x05b5u, 0x1cu, 3u, 6u},
        {0x80cbbau, 0x0000u, 0xa2u, 3u, 3u},
    };
    if (cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x1273u))
        return;

    for (unsigned index = 0u; index < sizeof prefix / sizeof prefix[0]; ++index) {
        const uint32_t site = prefix[index].site;
        const unsigned length = prefix[index].length;
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, prefix[index].opcode, length, &offset);
        if (!cart)
            return;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(prefix[index].operand >> (8u * (byte - 1u)))))
                return;
        RunEventTimerOpcode(cpu, &registers, pc, site, prefix[index].opcode, prefix[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    }
}

static bool RunDirectEventTimerLoad(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x80cbbdu || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag ||
        cpu->X >= 8u || !timing->boundary_ready(cpu, *pc, 4u, *steps, step_cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xbfu, 4u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x8cu) ||
        Lufia2CodeByteDiffers(cart, offset + 2u, 0xd1u) || Lufia2CodeByteDiffers(cart, offset + 3u, 0x7fu))
        return false;
    RunEventTimerOpcode(cpu, &registers, pc, *pc, 0xbfu, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (*pc != 0x80cbc1u || !timing->boundary_ready(cpu, *pc, 2u, *steps, step_cap))
        return false;
    registers = timing->make_registers(cpu, *pc);
    cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x10u, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x2du))
        return false;
    RunEventTimerOpcode(cpu, &registers, pc, *pc, 0x10u, 2u + !cpu->_flag_N,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
}

static bool RunDirectActiveEventTimerSlot(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = 0x80cbc3u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->X >= 8u ||
        cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {0x3au, 0x9fu, 0x8cu, 0xd1u, 0x7fu, 0x29u, 0x7fu, 0xd0u, 0x24u};
    static const uint8_t lengths[] = {1u, 4u, 2u, 2u};
    static const uint8_t cycles[] = {2u, 5u, 2u, 2u};
    Interp816 registers = timing->make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        registers = timing->make_registers(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == 0x80cbcau && !registers.z);
        RunEventTimerOpcode(cpu, &registers, pc, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        position += length;
    }
    return false;
}

static bool RunDirectEventTimerLoopTail(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = 0x80cbf0u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->X >= 8u)
        return false;
    static const uint8_t signature[] = {0xe8u, 0xe0u, 0x08u, 0x00u, 0x90u, 0xc7u};
    static const unsigned lengths[] = {1u, 3u, 2u};
    static const unsigned cycles[] = {2u, 3u, 2u};
    Interp816 registers = timing->make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        registers = timing->make_registers(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == 0x80cbf4u && !cpu->_flag_C);
        RunEventTimerOpcode(cpu, &registers, pc, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        position += length;
    }
    return false;
}

static bool RunDirectEventTimerScan(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if ((*pc != 0x80cbf6u && (*pc != 0x80cbf9u || cpu->X >= 8u)) ||
        cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x05b5u))
        return false;
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } scan[] = {
        {0x80cbf6u, 0x00000007u, 0xa2u, 3u, 3u},
        {0x80cbf9u, 0x007fd18cu, 0xbfu, 4u, 5u},
        {0x80cbfdu, 0x00000007u, 0x10u, 2u, 2u},
        {0x80cbffu, 0x00000002u, 0xa9u, 2u, 2u},
        {0x80cc01u, 0x000005b5u, 0x0cu, 3u, 6u},
        {0x80cc04u, 0x00000003u, 0x80u, 2u, 3u},
        {0x80cc06u, 0x00000000u, 0xcau, 1u, 2u},
        {0x80cc07u, 0x000000f0u, 0x10u, 2u, 2u},
    };
    for (unsigned index = 0u; index < sizeof scan / sizeof scan[0]; ++index) {
        const uint32_t site = scan[index].site;
        if (*pc != site)
            continue;
        const unsigned length = scan[index].length;
        if (!timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = scan[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(scan[index].operand >> (8u * (byte - 1u)))))
                return false;
        const unsigned cycles = scan[index].cycles + (opcode == 0x10u && !cpu->_flag_N);
        RunEventTimerOpcode(cpu, &registers, pc, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (scan[index].site == 0x80cbf6u)
            break;
    }
    return false;
}

static int RunEventTimerLongReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, registers->mf, true);
}

bool Lufia2SceneTransitionEventTimerFrame(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram)
        return false;
    if (stack != 0x1ff9u && stack != 0x1ffau)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 1u);
    if (stack == 0x1ff9u)
        return caller == 0x8eb2aeu &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) == 0x83806cu;
    return stack == 0x1ffau && (caller == 0x838533u || caller == 0x8385acu);
}

static bool RunDirectEventTimerReturn(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t site = 0x80cc25u;
    if (*pc != site || !cpu->ram || cpu->S < 0x1f03u || cpu->S > 0x1ffcu)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
    const bool field_return = caller == 0x8381ceu ||
        (!cpu->x_flag && Lufia2SceneTransitionEventTimerFrame(cpu, cpu->S)) || MapHeaderEventTimerFrame(cpu, cpu->S) || MapInstallEventTimerFrame(cpu, cpu->S);
    const bool region_return = caller == 0x0083823au && !cpu->x_flag &&
        !timing->owner_crossed(cpu->S + 3u);
    if (cpu->PB != 0x80u || !timing->boundary_ready(cpu, site, 1u, *steps, step_cap) ||
        (!field_return && !region_return))
        return false;
    Interp816 registers = timing->make_registers(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;
    RunEventTimerOpcode(cpu, &registers, pc, site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, RunEventTimerLongReturn);
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (region_return && host->resume_region_trigger)
        return host->resume_region_trigger(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    return false;
}

static int RunDirectEventTimerActorCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83ab4fu, true, true, false);
}

static bool FieldRedrawEventTimerFrame(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || stack != 0x1ff7u || cpu->DB != 0x8fu ||
        cpu->ram[stack + 2u] != 0x83u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 6u) != 0x808eb5u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 3u);
    return caller == 0x8381ceu || caller == 0x83823au;
}

static int RunDirectDueEventScriptCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80cc35u, false, true, false);
}

static bool RunDirectDueEventActorResume(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = 0x80cbd3u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f05u || cpu->S > 0x1ffau)
        return false;
    if (cpu->DB != 0x83u && !FieldRedrawEventTimerFrame(cpu, cpu->S + 2u) &&
        (cpu->DB != 0x80u || !MapInstallEventTimerFrame(cpu, cpu->S + 4u)))
        return false;
    const unsigned record = cpu->ram[0xabu] | (unsigned)cpu->ram[0xacu] << 8;
    if (record > 0xffffu - 0xd136u)
        return false;
    static const struct {
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } restore[] = {
        {0x20u, 0xc2u, 2u, 3u},
        {0xabu, 0xa6u, 2u, 4u},
        {0x7fd134u, 0xbfu, 4u, 6u},
        {0x7fd197u, 0x8fu, 4u, 6u},
        {0u, 0xa8u, 1u, 2u},
        {0x20u, 0xe2u, 2u, 3u},
        {0x7fd136u, 0xbfu, 4u, 5u},
        {0x7fd199u, 0x8fu, 4u, 5u},
        {0u, 0x48u, 1u, 3u},
        {0u, 0xabu, 1u, 4u},
    };
    uint32_t site = entry;
    for (unsigned index = 0u; index < sizeof restore / sizeof restore[0]; ++index) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        const unsigned length = restore[index].length;
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = restore[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(restore[index].operand >> (8u * (byte - 1u)))))
                return false;
        RunEventTimerOpcode(cpu, &registers, pc, site, opcode, restore[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        site += length;
    }
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t call = 0x0080cbecu;
    if (*pc != call || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D ||
        cpu->_flag_D || !host->yield_bounce_enabled())
        return false;
    const bool redraw_script = FieldRedrawEventTimerFrame(cpu, cpu->S + 2u);
    const DirectFieldCallFlow flow = timing->run_call(cpu, pc, 0x80cc35u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectDueEventScriptCall);
    if (flow == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t pull = 0x0080cbefu;
    if (flow == DIRECT_FIELD_CALL_HANDOFF && redraw_script &&
        Lufia2ResumeFieldEventSoundReply(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result))
        return true;
    if ((flow != DIRECT_FIELD_CALL_NEXT && !redraw_script) || *pc != pull ||
        cpu->PB != 0x80u || cpu->x_flag ||
        cpu->S > 0x1ffdu || !timing->boundary_ready(cpu, pull, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, pull);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, pull, 0xfau, 1u, &offset))
        return false;
    RunEventTimerOpcode(cpu, &registers, pc, pull, 0xfau, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2RunDueFieldEventTimerSlot(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = 0x80cbccu;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || cpu->X >= 8u ||
        cpu->S < 0x1f05u || cpu->S > 0x1ffau)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u);
    const bool map_install = cpu->DB == 0x80u && MapInstallEventTimerFrame(cpu, cpu->S + 2u);
    if (!map_install && !FieldRedrawEventTimerFrame(cpu, cpu->S) && (cpu->DB != 0x83u || (caller != 0x008381ceu && caller != 0x0083823au &&
        !Lufia2SceneTransitionEventTimerFrame(cpu, cpu->S + 2u))))
        return false;
    static const uint8_t signature[] = {0xdau, 0x86u, 0xa7u};
    static const uint8_t lengths[] = {1u, 2u};
    Interp816 registers = timing->make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !timing->boundary_ready(cpu, site, lengths[index], *steps, cap))
            return false;
        registers = timing->make_registers(cpu, site);
        RunEventTimerOpcode(cpu, &registers, pc, site, signature[position], 4u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    if (*pc != 0x80cbcfu)
        return false;
    const uint16_t stack = cpu->S;
    const DirectFieldCallFlow actor = timing->run_call(cpu, pc, 0x83ab4fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectEventTimerActorCall);
    if (actor == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (actor == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu && host->resume_actor_record &&
        host->resume_actor_record(cpu, pc, steps, cap, write_epoch, dynamic_epoch, stack, 0x80cbd3u)) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        return RunDirectDueEventActorResume(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    return false;
}

static void RunDirectEventTimerRestore(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x80cc09u || cpu->PB != 0x80u || !cpu->ram || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D || cpu->S < 0x1f05u || cpu->S > 0x1ffau ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x1273u))
        return;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u);
    if (caller != 0x8381ceu && caller != 0x0083823au &&
        !Lufia2SceneTransitionEventTimerFrame(cpu, cpu->S + 2u) &&
        !MapHeaderEventTimerFrame(cpu, cpu->S + 2u) && !MapInstallEventTimerFrame(cpu, cpu->S + 2u))
        return;

    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } restore[] = {
        {0x80cc09u, 0x1273u, 0xadu, 3u, 4u},
        {0x80cc0cu, 0x0015u, 0xf0u, 2u, 2u},
        {0x80cc23u, 0u, 0x28u, 1u, 4u},
        {0x80cc24u, 0u, 0xabu, 1u, 4u},
    };
    for (unsigned index = 0u; index < sizeof restore / sizeof restore[0]; ++index) {
        const uint32_t site = restore[index].site;
        const unsigned length = restore[index].length;
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, cap))
            return;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = restore[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(restore[index].operand >> (8u * (byte - 1u)))))
                return;
        const unsigned cycles = restore[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        RunEventTimerOpcode(cpu, &registers, pc, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    }
}

static bool RunDirectEventTimerRedraw(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (!FieldRedrawEventTimerFrame(cpu, stack) || cpu->PB != 0x80u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || timing->owner_crossed(stack + 5u))
        return false;

    const DirectFieldCallFlow request = timing->run_call(cpu, pc, 0x80cc26u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (request == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (request != DIRECT_FIELD_CALL_NEXT || *pc != 0x80cc12u || cpu->S != stack)
        return false;

    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x80cc12u, 0x80cc25u))
        return true;
    if (*pc == 0x80cc1au && cpu->S == stack) {
        const DirectFieldCallFlow upload = timing->run_call(cpu, pc, 0x808285u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (upload == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (upload != DIRECT_FIELD_CALL_NEXT || *pc != 0x80cc1eu || cpu->S != stack)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x80cc1eu, 0x80cc25u))
            return true;
    }

    return *pc == 0x80cc25u &&
        RunDirectEventTimerReturn(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2RunFieldEventTimerBody(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, bool owned_active_slot, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    enum { EVENT_TIMER_SLOTS = 8u, EVENT_TIMER_REDRAW_PHASES = EVENT_TIMER_SLOTS * 4u + 1u };
    /* A redraw can visit the load, decrement, script and increment in every slot. */
    unsigned phases = owned_active_slot ? 18u : 17u;
    for (unsigned phase = 0u; phase < phases; ++phase) {
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        const uint32_t site = *pc;
        const uint64_t clock = cpu->master_cycles;
        if (site == 0x80cc25u)
            return RunDirectEventTimerReturn(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (site == 0x80cc0eu)
            return RunDirectEventTimerRedraw(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (owned_active_slot && site == 0x80cbc3u) {
            if (RunDirectActiveEventTimerSlot(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (cpu->master_cycles == clock)
                return false;
            continue;
        }
        if (site == 0x80cbccu) {
            if (Lufia2RunDueFieldEventTimerSlot(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x80cbf0u)
                return false;
            if (FieldRedrawEventTimerFrame(cpu, cpu->S)) {
                owned_active_slot = true;
                phases = EVENT_TIMER_REDRAW_PHASES;
            }
            continue;
        }
        if (site == 0x80cbf0u) {
            if (RunDirectEventTimerLoopTail(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (cpu->master_cycles == clock)
                return false;
            continue;
        }
        if (site != 0x80cbbdu && site != 0x80cbf6u && site != 0x80cbf9u && site != 0x80cc09u)
            return false;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEventTimerStepHookOwned)) {
            if (site == 0x80cbbdu &&
                RunDirectEventTimerLoad(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if ((site == 0x80cbf6u || site == 0x80cbf9u) &&
                RunDirectEventTimerScan(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (site == 0x80cc09u)
                RunDirectEventTimerRestore(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
        }
        if (cpu->master_cycles == clock)
            return false;
    }
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    /* Use the eight-slot scan limit at the phase boundary. */
    if (*pc == 0x80cbf9u) {
        for (unsigned slot = 0u; slot < 8u && *pc == 0x80cbf9u; ++slot) {
            const uint64_t clock = cpu->master_cycles;
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompEventTimerStepHookOwned) &&
                RunDirectEventTimerScan(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
                return true;
            if (clock == cpu->master_cycles)
                break;
        }
        if (*pc != 0x80cc09u)
            return false;
    }
    if (*pc == 0x80cc09u &&
        !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEventTimerStepHookOwned))
        RunDirectEventTimerRestore(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (*pc == 0x80cc0eu)
        return RunDirectEventTimerRedraw(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    if (*pc != 0x80cc25u)
        return false;
    return RunDirectEventTimerReturn(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeFieldEventTimer(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const bool field_contact = cpu->DB == 0x83u && cpu->ram && cpu->S == 0x1ff9u &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x83823au &&
        cpu->ram[0x1ffeu] == 0x8eu && cpu->ram[0x1fffu] == 0x80u;
    const bool owned_active_slot = field_contact || Lufia2SceneTransitionEventTimerFrame(cpu, cpu->S) ||
        (cpu->DB == 0x80u && MapInstallEventTimerFrame(cpu, cpu->S));
    if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEventTimerStepHookOwned))
        RunDirectEventTimerPrefix(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
    return *pc != 0x80cbaeu &&
        Lufia2RunFieldEventTimerBody(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, owned_active_slot, result);
}
#endif
