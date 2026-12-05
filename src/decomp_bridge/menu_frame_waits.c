#include "menu_frame_waits.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "native_span_bus.h"
#include "native_rom_control.h"
#include "patches/native_patches.h"

static void RunWaitRegisterOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode,
    unsigned cycles) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, *pc, opcode, cycles,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

bool Lufia2RunMenuWait(const MenuFrameWaitHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!host->scheduler_ready(cpu))
        return false;

    static const uint32_t entries[] = {0x868b48u, 0x868b49u, 0x868b4au, 0x868b4cu, 0x868b4eu};
    for (unsigned i = 0; i + 1u < sizeof entries / sizeof entries[0]; ++i) {
        if (*pc != entries[i])
            continue;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        bool (*owns)(uint32_t, InterpPreOpcodeHook) = *pc == 0x868b4cu
            ? host->world_owned : host->save_owned;
        if (!Lufia2DecompFrameRangeAllows(*pc, entries[i + 1u], owns) ||
            !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns))
            return false;
        if (*pc != entries[i + 1u])
            break;
    }
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (*pc != 0x868b4eu ||
        !host->has_hook(0x868b4eu, host->world_owned) ||
        !host->has_hook(0x868b50u, host->world_owned) ||
        !Lufia2DecompFrameRangeAllows(0x868b4eu, 0x868b52u, host->world_owned))
        return false;

    do {
        if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->world_owned))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    } while (*pc == 0x868b4eu || *pc == 0x868b50u);
    return false;
}

void Lufia2RestoreWaitRegisters(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const uint8_t menu_pulls[] = {0x28u, 0x68u};
    static const uint8_t sprite_pulls[] = {0x28u, 0xfau, 0x7au};
    static const uint8_t world_pulls[] = {0x68u};
    const uint32_t entry = *pc;
    const bool sprite = entry == 0x868b6fu;
    const bool world = entry == 0x869756u;
    if ((!sprite && !world && entry != 0x868b52u && entry != 0x8293ccu && entry != 0x8293cdu) ||
        cpu->S > (sprite ? 0x1ff7u : 0x1ffau))
        return;
    const uint8_t *pulls = menu_pulls;
    unsigned count = sizeof menu_pulls;
    if (sprite) {
        pulls = sprite_pulls;
        count = sizeof sprite_pulls;
    } else if (world) {
        pulls = world_pulls;
        count = sizeof world_pulls;
    } else if (entry == 0x8293cdu) {
        ++pulls;
        --count;
    }
    for (unsigned index = 0; index < count; ++index) {
        const uint32_t site = entry + index;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, step_cap))
            return;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        const uint8_t opcode = pulls[index];
        const bool wide = opcode == 0x68u ? !registers.mf : opcode != 0x28u && !registers.xf;
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, site, opcode, 1u, &offset))
            return;
        RunWaitRegisterOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch, opcode, 4u + wide);
    }
}

bool Lufia2RunSpriteWaitReturn(const SpriteWaitReturnHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x868b6fu && *pc != 0x868b72u) ||
        g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;

    if (*pc == 0x868b6fu) {
        if (!Lufia2DecompFrameRangeAllows(*pc, 0x868b72u, Lufia2DecompFrameRestoreHookOwned))
            return false;
        if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFrameRestoreHookOwned))
            Lufia2RestoreWaitRegisters(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    if (*pc != 0x868b72u || cpu->S > 0x1ffcu ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, step_cap))
        return false;

    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &rom_offset))
        return false;
    RunWaitRegisterOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch, 0x6bu, 6u);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (host->horizontal_slide && *pc == 0x828b06u) {
        if (host->vertical_slide) {
            if ((cpu->DB == 0x83u || cpu->DB == 0x86u || cpu->DB == 0x8bu) &&
                host->vertical_slide(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x828b06u)
                return false;
        }
        return host->horizontal_slide(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    }
    if (host->countdown && *pc == 0x82934cu)
        return host->countdown(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
    return host->menu_input &&
        host->menu_input(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2RunNameEntryCounterWait(const NameEntryCounterWaitHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if ((*pc != 0x8293c8u && *pc != 0x8293cau) || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || !host->scheduler_ready(cpu))
        return false;
    const uint16_t stack = cpu->S;
    if ((stack != 0x1ff4u && stack != 0x1ff6u) ||
        cpu->ram[stack + 1u] != 0xa5u || cpu->ram[stack + 2u] != 0x88u ||
        (stack == 0x1ff4u ?
            (cpu->ram[0x1ff7u] != 0xb3u || cpu->ram[0x1ff8u] != 0x83u ||
             cpu->ram[0x1ff9u] != 0xc2u || cpu->ram[0x1ffau] != 0xe8u) :
            (cpu->ram[0x1ff9u] != 0xc5u || cpu->ram[0x1ffau] != 0xe8u)) ||
        cpu->ram[0x1ffbu] != 0x75u || cpu->ram[0x1ffcu] != 0xe7u ||
        !Lufia2DecompFrameRangeAllows(0x8293c8u, 0x8293ccu, host->world_owned))
        return false;
    while (*pc == 0x8293c8u || *pc == 0x8293cau) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->world_owned))
            return false;
    }
    if (*pc == 0x8293ccu)
        return host->frame_return(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeMenuFrameCountdown(const MenuFrameCountdownHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x82934cu || cpu->PB != 0x82u || !cpu->ram || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag || cpu->S < 0x1f20u || cpu->S > 0x1ffbu)
        return false;
    const uint16_t stack = cpu->S;
    for (;;) {
        const uint32_t site = *pc;
        if (site == 0x829336u || site == 0x829348u) {
            const uint32_t target = site == 0x829336u ? 0x828b4bu : 0x868b55u;
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x829348u) {
                if (host->sprite_frame && *pc == 0x868b55u)
                    return host->sprite_frame(cpu, pc, steps, cap,
                        write_epoch, dynamic_epoch, result);
                if (host->menu_wait && *pc == 0x868b48u && cpu->S == stack - 10u &&
                    cpu->ram[cpu->S + 1u] == 0x6eu && cpu->ram[cpu->S + 2u] == 0x8bu &&
                    Lufia2DecompStackLongReturn(cpu->ram + stack - 2u) == 0x82934bu)
                    return host->menu_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            }
            return false;
        }
        const bool countdown = site == 0x82934cu && cpu->S == stack;
        const bool buttons = site == 0x82933au && cpu->S == stack;
        const bool scalar = ((site >= 0x82933du && site < 0x829348u) ||
            (site > 0x82934cu && site < 0x829350u) || site == 0x829335u);
        if ((!countdown && !buttons && !scalar) ||
            !timing->boundary_ready(cpu, site, buttons ? 14u : countdown ? 4u : 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x6bu || opcode == 0x60u || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, countdown || buttons ? host->poll : NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

#endif
