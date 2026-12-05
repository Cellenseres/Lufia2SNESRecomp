#include "battle_script_steps.h"

#include "battle_color_hdma_spans.h"
#include "battle_effect_commands.h"
#include "inventory_span_dispatch.h"
#include "native_rom_control.h"
#include "native_span_clock.h"
#include "wram_port_spans.h"

static int RunDirectBattleScriptMode(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if (budget < 6u)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleEffectSetMode(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

static int RunDirectBattleScriptPortraitCopy(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleWramPort(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, budget, &tail_steps);
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

static int RunDirectBattleScriptLoopStart(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if (budget < 10u)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleEffectLoopStart(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

static int RunDirectBattleBrightnessSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    int (*run)(Interp816 *, CpuState *, uint32_t, uint8_t, uint64_t, uint64_t, long *);
    unsigned required;
    switch (site) {
    case 0x819853u: case 0x819935u: run = Lufia2DecompRunBrightnessCommandRead; required = 10u; break;
    case 0x819947u: run = Lufia2DecompRunBrightnessCommandClamp; required = 11u; break;
    case 0x81995fu: run = Lufia2DecompRunBrightnessCommandApply; required = 3u; break;
    case 0x81b396u: run = Lufia2DecompRunPaletteBrightnessFrame; required = 11u; break;
    case 0x81b3f3u: run = Lufia2DecompRunPaletteBrightnessFrame; required = 2u; break;
    case 0x81b3c9u: case 0x81b3d3u: case 0x81b3f1u:
        run = Lufia2DecompRunPaletteBrightnessFrame; required = 1u; break;
    case 0x81b3a7u: case 0x81b3abu: case 0x81b3cbu:
        run = Lufia2DecompRunPaletteBrightnessLevel; required = 5u; break;
    case 0x81b3b1u: case 0x81b3beu: case 0x81b3d5u: case 0x81b3e4u:
    case 0x81b3f8u: case 0x81b414u: case 0x81b42du:
        run = NULL; required = 0u; break;
    case 0x81986cu: case 0x81986du: case 0x819966u: case 0x819967u: case 0x81b3f7u:
        run = Lufia2DecompRunBattleEffectDispatchReturn; required = 1u; break;
    default: return 0;
    }
    if (budget < required)
        return 0;
    long tail_steps;
    const int cycles = run ? run(registers, cpu, site, opcode, dynamic_epoch, write_epoch, &tail_steps)
        : Lufia2DecompRunBattleColorScale(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, &tail_steps);
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

bool Lufia2EffectLeafUsesTimedMultiply(uint32_t entry) {
    return entry == 0x8196feu || entry == 0x81a40bu || entry == 0x819a54u;
}

bool Lufia2ResumeBattleScriptLeaf(const DirectContinuationRuntime *runtime, DirectAccountedSpan popup_span,
    CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const uint16_t stack = cpu->S + (entry == 0x819ba1u ? 2u : 0u);
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || runtime->owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0xa6u || cpu->ram[stack + 2u] != 0x8au ||
        cpu->ram[stack + 3u] != 0xa8u || cpu->ram[stack + 4u] != 0x8au)
        return false;
    DirectAccountedSpan span = Lufia2DecompRunInventorySpriteSpan;
    uint32_t return_site;
    if (entry == 0x819853u || entry == 0x819935u) {
        return_site = entry == 0x819853u ? 0x81986du : 0x819967u;
        span = RunDirectBattleBrightnessSpan;
    } else if (entry == 0x81986eu) {
        return_site = 0x819934u;
        span = NULL;
    } else if (entry == 0x81a3e9u) {
        return_site = 0x81a40au;
        span = NULL;
    } else if (entry == 0x8196feu || entry == 0x81a40bu) {
        return_site = entry == 0x8196feu ? 0x819737u : 0x81a430u;
        span = NULL;
    } else if (entry == 0x819976u) {
        return_site = 0x819997u;
        span = NULL;
    } else if (entry == 0x819a54u) {
        return_site = 0x819ab0u;
        span = NULL;
    } else if (entry == 0x81918fu)
        return_site = 0x819197u;
    else if (entry == 0x81917fu)
        return_site = 0x81918eu;
    else if (entry == 0x819198u)
        return_site = 0x8191acu;
    else if (entry == 0x8191adu)
        return_site = 0x8191b6u;
    else if (entry == 0x81a588u)
        return_site = 0x81a597u;
    else if (entry == 0x81a5d5u || entry == 0x81a5edu)
        return_site = 0x81915au;
    else if (entry == 0x8192e9u)
        return_site = 0x819392u;
    else if (entry == 0x819e22u) {
        return_site = 0x819f38u;
        span = popup_span;
    } else if (Lufia2BattleEffectLoopStartSite(entry)) {
        return_site = entry + 20u;
        span = RunDirectBattleScriptLoopStart;
    } else if (entry == 0x819af7u)
        return_site = 0x819b55u;
    else if (entry == 0x819b56u)
        return_site = 0x819b7du;
    else if (entry == 0x819ba1u)
        return_site = 0x819ba2u;
    else if (entry == 0x819bacu)
        return_site = 0x819bbdu;
    else if (entry == 0x819cccu)
        return_site = 0x819d0au;
    else if (entry == 0x819393u)
        return_site = 0x81940du;
    else if (entry == 0x81940eu)
        return_site = 0x8194c9u;
    else if (entry == 0x8194cau)
        return_site = 0x8194eau;
    else if (entry == 0x81920fu)
        return_site = 0x81929du;
    else if (entry == 0x819dc9u)
        return_site = 0x819df5u;
    else if (entry >= 0x81a605u && entry <= 0x81a655u && (entry - 0x81a605u) % 10u == 0u) {
        return_site = entry + 9u;
        span = entry <= 0x81a62du ? RunDirectBattleScriptMode : NULL;
    } else
        return false;

    const bool portrait = entry == 0x819b56u || entry == 0x819cccu || entry == 0x819dc9u;
    const bool brightness = entry == 0x819853u || entry == 0x819935u;
    const uint16_t palette_caller = entry == 0x819853u ? 0x986bu : 0x9965u;
    for (;;) {
        const uint32_t site = *pc;
        const bool copy = portrait && site >= 0x81bb75u && site <= 0x81bbdfu;
        const bool palette = brightness && site >= 0x81b396u && site <= 0x81b443u;
        const bool battler = entry == 0x819cccu && site >= 0x81b2b5u && site <= 0x81b2dau;
        const bool preset = (entry == 0x81a5d5u || entry == 0x81a5edu) &&
            ((site >= entry && site <= entry + 21u) || (site >= 0x81912cu && site <= return_site));
        const bool popup = entry == 0x819e22u;
        const bool popup_child = popup && site >= 0x819f39u && site <= 0x819f8au;
        const bool popup_search = popup && site >= 0x818f91u && site <= 0x818faau;
        const bool saved_actor = entry == 0x8192e9u;
        const bool current_target = entry == 0x819393u;
        const bool target_coordinates = current_target && site >= 0x81b80au && site <= 0x81b841u;
        const bool target_slot = current_target && site >= 0x818fabu && site <= 0x818fc4u;
        const bool enemy_script = entry == 0x81940eu;
        const bool target_spawn = entry == 0x81920fu;
        const bool early_return = (entry == 0x8194cau && site == 0x8194e9u) ||
            (entry == 0x819a54u && (site == 0x819a90u || site == 0x819a97u)) ||
            (entry == 0x81986eu && site == 0x819933u);
        const bool enemy_target = enemy_script && site >= 0x81b2b5u && site <= 0x81b2dau;
        const bool enemy_slot = (enemy_script || target_spawn) && site >= 0x818fabu && site <= 0x818fc4u;
        const bool saved_child = saved_actor && ((site >= 0x818fabu && site <= 0x818fc4u) ||
            (site >= 0x81b7d9u && site <= 0x81b841u));
        if ((!copy && !palette && !battler && !preset && !popup_child && !popup_search && !saved_child &&
             !enemy_target && !enemy_slot && !target_coordinates && !target_slot &&
             (site < entry || site > return_site)) || cpu->S > stack ||
            ((site == return_site || early_return) && cpu->S != stack) ||
            !runtime->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if (battler && (site == 0x81b2b5u || site == 0x81b2dau) &&
            (cpu->S != stack - 5u ||
             Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819cf3u ||
             runtime->owner_crossed(cpu->S + 3u)))
            return false;
        if (site == 0x81bb75u) {
            const uint16_t caller = cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8;
            if (cpu->S != stack - 5u ||
                (caller != 0x9b75u && caller != 0x9d02u && caller != 0x9dedu))
                return false;
        }
        if (site == 0x81b396u && (cpu->S != stack - 4u ||
            (cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8) != palette_caller))
            return false;
        if (site == 0x81b3f8u && (cpu->S != stack - 6u || cpu->ram[cpu->S + 2u] != 0xb3u ||
            (cpu->ram[cpu->S + 1u] != 0xbdu && cpu->ram[cpu->S + 1u] != 0xe3u)))
            return false;
        const bool enemy_lookup = enemy_script && (site == 0x81943fu || site == 0x819456u);
        const bool enemy_allocate = (enemy_script && site == 0x819466u) ||
            (target_spawn && site == 0x819241u);
        if (enemy_target && (cpu->S != stack - 7u ||
            (Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819442u &&
             Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819459u)))
            return false;
        if (enemy_slot) {
            const uint16_t slot_return = target_spawn ? 0x9243u : 0x9468u;
            if (cpu->S != stack - 4u ||
                (cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8) != slot_return)
                return false;
        }
        if ((site == 0x81b2dau || site == 0x818fc4u) &&
            (enemy_target || enemy_slot) && runtime->owner_crossed(cpu->S + (enemy_target ? 3u : 2u)))
            return false;
        const bool target_call = current_target && (site == 0x8193a8u || site == 0x8193abu);
        if ((target_coordinates && (site == 0x81b80au || site == 0x81b841u)) ||
            (target_slot && (site == 0x818fabu || site == 0x818fc4u))) {
            const uint16_t expected = target_coordinates ? 0x93aau : 0x93adu;
            if (cpu->S != stack - 4u ||
                (cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8) != expected)
                return false;
        }
        const bool saved_call = saved_actor &&
            (site == 0x8192fbu || site == 0x81932fu || site == 0x819373u);
        bool child_return = ((enemy_slot || target_slot) && site == 0x818fc4u) ||
            (target_coordinates && site == 0x81b841u);
        uint16_t caller = 0u;
        if (popup_child && site == 0x819f8au) {
            child_return = true;
        } else if (popup_search && site == 0x818faau) {
            child_return = true;
            caller = 0x9f3cu;
        } else if (saved_child) {
            switch (site) {
            case 0x818fc4u: caller = 0x92fdu; break;
            case 0x81b7e7u: case 0x81b7eeu: case 0x81b809u: caller = 0x9375u; break;
            case 0x81b841u: caller = 0x9331u; break;
            }
            child_return = caller != 0u;
        }
        if (caller && (cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8) != caller)
            return false;
        const bool portrait_call = portrait && (site == 0x819b73u ||
            site == 0x819d00u || site == 0x819debu);
        Interp816 registers;
        uint8_t opcode;
        if (!runtime->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x20u && !portrait_call && !popup && !saved_call && !target_call && !enemy_allocate && !(brightness &&
                (site == 0x819869u || site == 0x819963u || site == 0x81b3bbu || site == 0x81b3e1u))) ||
            (opcode == 0x22u && !enemy_lookup &&
                (entry != 0x819cccu || site != 0x819cf0u)) || opcode == 0xfcu ||
            (opcode == 0x60u && !child_return &&
                site != return_site && !early_return && site != 0x81bbdfu &&
                site != 0x81b3f7u && site != 0x81b443u) ||
            (opcode == 0x6bu && ((!enemy_target && !battler) || site != 0x81b2dau)) || opcode == 0x40u ||
            (opcode == 0x60u && runtime->owner_crossed(cpu->S + 2u)))
            return false;
        runtime->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, copy ? RunDirectBattleScriptPortraitCopy : span);
        if (runtime->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}
