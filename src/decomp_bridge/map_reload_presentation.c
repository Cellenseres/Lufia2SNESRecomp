#include "map_reload_presentation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "field_attribute_spans.h"
#include "field_graphics_spans.h"
#include "field_memory_spans.h"
#include "field_scene_hooks.h"
#include "inventory_span_dispatch.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_span_clock.h"
#include "render_timing_spans.h"
#include "sprite_loading_spans.h"

static bool IsDirectReloadActorSite(uint32_t pc) {
    return pc == 0x838649u || (pc >= 0x83a76du && pc <= 0x83a82du) ||
        (pc >= 0x83a9bau && pc <= 0x83ab60u) || (pc >= 0x83ab7cu && pc <= 0x83abf3u) ||
        (pc >= 0x83ac7au && pc <= 0x83acb6u) || (pc >= 0x848193u && pc <= 0x848203u);
}

static int RunDirectReloadActorSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if ((site == 0x83ac8cu && room >= 9u) || (site == 0x83aca1u && room >= 5u)) {
        long tail_steps;
        const int cycles = Lufia2DecompRunFieldOamReset(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, &tail_steps);
        if (cycles)
            *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
        return cycles;
    }
    if ((site >= 0x84819au && site <= 0x84819du) || (site >= 0x8481f6u && site <= 0x8481fbu)) {
        const int cycles = Lufia2DecompRunSpriteUploadScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if (site >= 0x83ab8au && site <= 0x83aba3u) {
        const int cycles = Lufia2DecompRunSpriteAllocationScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if (Lufia2DecompIsInventorySpritePc(site))
        return Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    return 0;
}

static bool ResumeDirectReloadActors(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    SceneActorRecordContinuation resume_record) {
    if (!cpu->ram || cpu->D || cpu->_flag_D || cpu->PB != (uint8_t)(*pc >> 16) ||
        cpu->S < 0x1fe6u || cpu->S > 0x1ffcu)
        return false;
    if (*pc == 0x838649u) {
        if (cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag)
            return false;
    } else if (cpu->S > 0x1ff8u || cpu->ram[0x1ff7u] != 0x4bu || cpu->ram[0x1ff8u] != 0x86u ||
               Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u) {
        return false;
    }
    while (IsDirectReloadActorSite(*pc)) {
        const uint32_t site = *pc;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, site, *steps, cap, result))
            return true;
        if (site == 0x83a776u || site == 0x83a787u || site == 0x83a792u ||
            site == 0x83a7c2u || site == 0x83a7cau || site == 0x83a804u) {
            if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompFieldRebuildHookOwned))
                continue;
        }
        if (resume_record && site >= 0x83ab4fu && site <= 0x83ab60u && cpu->S <= 0x1ffcu &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x83a786u) {
            if (resume_record(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    cpu->S + 3u, 0x83a787u))
                continue;
            return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
        }
        if (site == 0x83a783u) {
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83ab4fu, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT &&
                (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x83ab4fu))
                return false;
            continue;
        }
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u))))
            return false;
        if ((opcode == 0x20u || opcode == 0x22u) &&
            (site < 0x83a9bau || site > 0x83abf3u) &&
            site != 0x838649u && site != 0x83a770u && site != 0x83a78eu &&
            site != 0x83a7aeu && site != 0x83a7b1u)
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectReloadActorSpan);
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool IsDirectReloadRedrawSite(uint32_t pc) {
    return (pc >= 0x83864cu && pc < 0x838659u) ||
        (pc >= 0x8eb09cu && pc <= 0x8eb0d3u) ||
        (pc >= 0x838d42u && pc <= 0x838e31u) ||
        (pc >= 0x838e66u && pc <= 0x838e75u) ||
        (pc >= 0x80f47au && pc <= 0x80f4ecu) ||
        (pc >= 0x80f6aau && pc <= 0x80f820u);
}

static bool ReloadRedrawOwnsStack(const CpuState *cpu, uint32_t site) {
    if (!cpu->ram || cpu->D || cpu->_flag_D || cpu->PB != (uint8_t)(site >> 16) ||
        cpu->S < 0x1fe6u || cpu->S > 0x1ff8u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    if (site >= 0x83864cu && site < 0x838659u)
        return cpu->S == 0x1ff8u && cpu->DB == 0x83u;
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    if ((site >> 16) == 0x8eu || (site >= 0x838d42u && site <= 0x838e31u))
        return cpu->S <= 0x1ff5u && parent == 0x838654u;
    if ((site >> 16) == 0x80u && cpu->S > 0x1ff1u)
        return false;
    return cpu->S <= 0x1ff5u && parent == 0x838658u;
}

static int RunDirectReloadRedrawSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if ((site >= 0x80f4ccu && site <= 0x80f4ecu) ||
        (site >= 0x80f81cu && site <= 0x80f820u))
        return Lufia2DecompRunFieldRedrawFrame(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    if (site >= 0x80f734u && site < 0x80f81cu)
        return Lufia2DecompRunFieldLocate(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps, lufia2_native_span_timing.deadline);
    if (site >= 0x80f6aau && site < 0x80f6c6u)
        return Lufia2DecompRunFieldEventSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps, lufia2_native_span_timing.deadline);
    if (site >= 0x80f6c6u && site < 0x80f6dfu)
        return Lufia2DecompRunFieldRowBufferSetup(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    if (site < 0x80f6dfu || site > 0x80f72fu)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunFieldMetatile(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, room, &tail_steps);
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

static bool ResumeDirectReloadRedraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!ReloadRedrawOwnsStack(cpu, *pc))
        return false;
    while (IsDirectReloadRedrawSite(*pc)) {
        const uint32_t site = *pc;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, site, *steps, cap, result))
            return true;
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u)
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            switch (site) {
            case 0x838651u: case 0x8eb0cdu: case 0x838655u: case 0x838e6cu:
            case 0x80f4d9u: case 0x80f4e0u: case 0x80f72cu:
            case 0x80f760u: case 0x80f778u: case 0x80f7abu: case 0x80f7c7u:
                break;
            default:
                return false;
            }
        }
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectReloadRedrawSpan);
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool IsDirectReloadTilemapSite(uint32_t pc) {
    return (pc >= 0x838659u && pc <= 0x838673u) ||
        (pc >= 0x808285u && pc <= 0x808298u) ||
        (pc >= 0x8087fcu && pc <= 0x80884eu) ||
        (pc >= 0x80ed9cu && pc <= 0x80ef8du) ||
        (pc >= 0x80bfaau && pc <= 0x80bfd8u) ||
        (pc >= 0x83f9a5u && pc <= 0x83f9a8u) ||
        (pc >= 0x83a21au && pc <= 0x83a685u);
}

static bool ReloadTilemapOwnsStack(const CpuState *cpu, uint32_t site) {
    if (cpu->ram && cpu->PB == (uint8_t)(site >> 16) && !cpu->D && !cpu->_flag_D &&
        cpu->S >= 0x1feau && cpu->S <= 0x1ff9u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) == 0x83806cu) {
        const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau);
        if ((site >= 0x808285u && site <= 0x808298u) ||
            (site >= 0x8087fcu && site <= 0x80884eu))
            return parent == 0x8eb2d1u;
        if (site >= 0x80ed9cu && site <= 0x80ef8du)
            return parent == 0x8eb2e5u;
        if (site >= 0x80bfaau && site <= 0x80bfd8u)
            return parent == 0x8eb2e5u && cpu->S <= 0x1fefu &&
                Lufia2DecompStackLongReturn(cpu->ram + 0x1ff0u) == 0x80ee9cu;
        if (site >= 0x83f9a5u && site <= 0x83f9a8u)
            return parent == 0x8eb2e5u &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x80eeb8u;
        return false;
    }
    if (!cpu->ram || cpu->D || cpu->_flag_D || cpu->PB != (uint8_t)(site >> 16) ||
        cpu->S < 0x1fe6u || cpu->S > 0x1ffau ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    if (site >= 0x838659u && site <= 0x838673u)
        return cpu->S >= 0x1ff8u && (site >= 0x838671u || cpu->DB == 0x83u);
    if (cpu->S > 0x1ff5u)
        return false;
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    if (site >= 0x83a21au && site <= 0x83a685u)
        return parent == 0x838670u;
    if (site >= 0x80bfaau && site <= 0x80bfd8u)
        return parent == 0x838667u && cpu->S <= 0x1febu &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1fecu) == 0x80ee9cu;
    if (site >= 0x83f9a5u && site <= 0x83f9a8u)
        return parent == 0x838667u &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x80eeb8u;
    return parent == (site >= 0x80ed9cu ? 0x838667u : 0x838660u);
}

static int RunDirectReloadTilemapSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (site >= 0x83a21au && site <= 0x83a685u) {
        if ((site >= 0x83a29bu && site <= 0x83a2a0u) || (site >= 0x83a319u && site <= 0x83a31eu)) {
            const int cycles = Lufia2DecompRunFieldSpriteScan(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, room, steps);
            if (cycles)
                return cycles;
        }
        if (Lufia2DecompIsInventorySpritePc(site))
            return Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, room, steps);
    }
    if (site < 0x80ed9cu || site > 0x80ef8du)
        return 0;
    if ((site >= 0x80ee7bu && site <= 0x80ee82u) || (site >= 0x80eedeu && site <= 0x80eee3u)) {
        const int cycles = Lufia2DecompRunFieldPendingScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if ((site >= 0x80ef34u && site <= 0x80ef39u) || site == 0x80ef8au || site == 0x80ef8bu) {
        const int cycles = Lufia2DecompRunFieldVisibleActorScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if (site == 0x80edeau || site == 0x80edffu || site == 0x80ee05u ||
        site == 0x80ee17u || site == 0x80ee18u || site == 0x80ee2cu) {
        long tail_steps;
        const int cycles = Lufia2DecompRunFieldAttribute(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, &tail_steps);
        if (cycles) {
            *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
            return cycles;
        }
    }
    return Lufia2DecompRunFieldAttributesSpan(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, room, steps, lufia2_native_span_timing.deadline);
}

static bool ReloadOamShapeCallMatches(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site != 0x83a461u || registers->x > 6u || (registers->x & 1u))
        return false;
    unsigned offset;
    const unsigned table = 0x83a48au - 0x83a461u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, site, opcode, table + 8u, &offset);
    static const uint16_t targets[] = {0xa4a2u, 0xa4bfu, 0xa501u, 0xa534u};
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x8au) || Lufia2CodeByteDiffers(cart, offset + 2u, 0xa4u))
        return false;
    const unsigned pointer = offset + table + registers->x;
    const uint16_t target = targets[registers->x / 2u];
    return !Lufia2CodeByteDiffers(cart, pointer, (uint8_t)target) &&
        !Lufia2CodeByteDiffers(cart, pointer + 1u, target >> 8);
}

bool Lufia2ResumeDirectReloadTilemap(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!ReloadTilemapOwnsStack(cpu, *pc))
        return false;
    while (IsDirectReloadTilemapSite(*pc)) {
        const uint32_t site = *pc;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, site, *steps, cap, result))
            return true;
        if (site == 0x808290u || site == 0x808808u || site == 0x808817u || site == 0x808826u ||
            site == 0x83f9a5u) {
            const uint32_t target = site == 0x83f9a5u ? 0x83f9adu :
                site == 0x808290u ? 0x8087fcu : 0x80882eu;
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT &&
                (child != DIRECT_FIELD_CALL_HANDOFF || *pc != target))
                return false;
            continue;
        }
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || (opcode == 0xfcu && !ReloadOamShapeCallMatches(&registers, site, opcode)))
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            switch (site) {
            case 0x83865du: case 0x838664u: case 0x83866du:
            case 0x80ee30u: case 0x80ee75u: case 0x80ee99u: case 0x80eeb5u:
            case 0x83a4fau: case 0x83a4fdu:
                break;
            default:
                return false;
            }
        }
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectReloadTilemapSpan);
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeMapReloadPresentation(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    SceneActorRecordContinuation resume_record) {
    if (IsDirectReloadActorSite(*pc) && ResumeDirectReloadActors(cpu, pc, steps,
            cap, write_epoch, dynamic_epoch, result, resume_record))
        return true;
    if (IsDirectReloadRedrawSite(*pc) && ResumeDirectReloadRedraw(cpu, pc, steps,
            cap, write_epoch, dynamic_epoch, result))
        return true;
    return IsDirectReloadTilemapSite(*pc) && Lufia2ResumeDirectReloadTilemap(cpu, pc, steps,
        cap, write_epoch, dynamic_epoch, result);
}
#endif
