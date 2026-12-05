#include "map_graphics_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_rom_tail.h"
#include "field_graphics_spans.h"
#include "field_memory_spans.h"
#include "native_rom_control.h"
#include "native_span_clock.h"
#include "sprite_loading_spans.h"

static bool ResumeDirectMapGraphicsIndex(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapDecompressionContinuation resume_decompression) {
    if (*pc != 0x80efb3u || cpu->S != 0x1feeu || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u) != 0x838648u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x80efb3u, 0x80f058u))
        return true;
    if (*pc != 0x80f058u || cpu->S != 0x1feeu || cpu->PB != 0x80u || cpu->DB != 0x80u)
        return false;
    const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x808e9du, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x808e9du || cpu->S != 0x1febu)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x808e9du, 0x808eefu))
        return true;
    if (*pc >= 0x808eefu && *pc <= 0x808f92u &&
        resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return Lufia2ResumeDirectMapTilesetUpload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeDirectMapTilesetUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc < 0x80f05cu || *pc >= 0x80f081u ||
        cpu->PB != 0x80u || cpu->DB != 0x80u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    return lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, 0x80f05cu, 0x80f081u);
}

static bool ResumeDirectMapObjectTileBase(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc < 0x83abe9u || *pc > 0x83abf3u || cpu->PB != 0x83u || cpu->DB != 0x7eu ||
        !cpu->ram || cpu->S < 0x1f05u || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x80f0e6u ||
        lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u))
        return false;
    while (*pc >= 0x83abe9u && *pc <= 0x83abf3u) {
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, *pc, &registers, &opcode) ||
            (opcode == 0x6bu && *pc != 0x83abf3u))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunSpriteVramBase);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeDirectMapObjectPass(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != (uint8_t)(*pc >> 16) || cpu->S < 0x1f05u || cpu->S > 0x1ff9u ||
        !cpu->ram || cpu->D || cpu->_flag_D)
        return false;
    while (true) {
        if (ResumeDirectMapObjectTileBase(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc < 0x80f081u || *pc > 0x80f1eeu)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x80f081u, 0x80f1efu))
            return true;
        uint32_t target;
        unsigned frame_size = 3u;
        switch (*pc) {
        case 0x80f0d4u: target = 0x83ab7cu; break;
        case 0x80f0e3u: target = 0x83abe9u; break;
        case 0x80f105u: target = 0x83f9eeu; break;
        case 0x80f14au: target = 0x80f35bu; frame_size = 2u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT &&
            (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x83abe9u))
            return false;
    }
}

static bool ResumeDirectMapReloadGraphics(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapDecompressionContinuation resume_decompression) {
    if (*pc != 0x838645u || cpu->S != 0x1ff8u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x80ef8eu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80ef8eu ||
        cpu->S != 0x1ff5u || Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u) != 0x838648u)
        return false;
    static const DirectRomStep prologue[] = {
        {0x80ef8eu, 0x0u, 0x48u, 1u, 3u},
        {0x80ef8fu, 0x0u, 0xdau, 1u, 4u},
        {0x80ef90u, 0x0u, 0x5au, 1u, 4u},
        {0x80ef91u, 0x0u, 0x8bu, 1u, 3u},
        {0x80ef92u, 0x0u, 0x08u, 1u, 3u},
        {0x80ef93u, 0x0u, 0x4bu, 1u, 3u},
        {0x80ef94u, 0x0u, 0xabu, 1u, 4u},
        {0x80ef95u, 0x30u, 0xc2u, 2u, 3u},
        {0x80ef97u, 0x5acu, 0xadu, 3u, 5u},
        {0x80ef9au, 0x0u, 0x0au, 1u, 2u},
        {0x80ef9bu, 0x2au, 0x85u, 2u, 4u},
        {0x80ef9du, 0xffffu, 0xa9u, 3u, 3u},
        {0x80efa0u, 0x7fd0c9u, 0x8fu, 4u, 6u},
        {0x80efa4u, 0x20u, 0xe2u, 2u, 3u},
        {0x80efa6u, 0x0u, 0x7bu, 1u, 2u},
        {0x80efa7u, 0x7fd0f7u, 0x8fu, 4u, 5u},
        {0x80efabu, 0x9a9u, 0x8fu, 4u, 5u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            prologue, sizeof prologue / sizeof prologue[0]))
        return true;
    if (*pc != 0x80efafu || cpu->S != 0x1feeu || cpu->PB != 0x80u || cpu->DB != 0x80u)
        return false;
    child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x80f2f3u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80f2f3u ||
        cpu->S != 0x1febu || !cpu->m_flag)
        return false;
    static const DirectRomStep select[] = {
        {0x80f2f3u, 0x7f0001u, 0xafu, 4u, 5u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            select, sizeof select / sizeof select[0]))
        return true;
    if (*pc != 0x80f2f7u)
        return false;
    const DirectRomStep branch = {0x80f2f7u, 0x28u, 0xf0u, 2u, cpu->_flag_Z ? 3u : 2u};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &branch, 1u))
        return true;
    static const DirectRomStep custom_display[] = {
        {0x80f2f9u, 0x212cu, 0x8du, 3u, 4u},
        {0x80f2fcu, 0x7f0002u, 0xafu, 4u, 5u},
        {0x80f300u, 0x212du, 0x8du, 3u, 4u},
        {0x80f303u, 0x7f0003u, 0xafu, 4u, 5u},
        {0x80f307u, 0x2130u, 0x8du, 3u, 4u},
        {0x80f30au, 0x7f0004u, 0xafu, 4u, 5u},
        {0x80f30eu, 0x2131u, 0x8du, 3u, 4u},
        {0x80f311u, 0xe0u, 0xa9u, 2u, 2u},
        {0x80f313u, 0x2132u, 0x8du, 3u, 4u},
        {0x80f316u, 0x7f0005u, 0xafu, 4u, 5u},
        {0x80f31au, 0x2132u, 0x8du, 3u, 4u},
        {0x80f31du, 0x2106u, 0x9cu, 3u, 4u},
        {0x80f320u, 0x0u, 0x6bu, 1u, 6u},
    };
    static const DirectRomStep default_display[] = {
        {0x80f321u, 0x1fu, 0xa9u, 2u, 2u},
        {0x80f323u, 0x212cu, 0x8du, 3u, 4u},
        {0x80f326u, 0x212du, 0x9cu, 3u, 4u},
        {0x80f329u, 0x2131u, 0x9cu, 3u, 4u},
        {0x80f32cu, 0x2130u, 0x9cu, 3u, 4u},
        {0x80f32fu, 0x2106u, 0x9cu, 3u, 4u},
        {0x80f332u, 0xe0u, 0xa9u, 2u, 2u},
        {0x80f334u, 0x2132u, 0x8du, 3u, 4u},
        {0x80f337u, 0x0u, 0x6bu, 1u, 6u},
    };
    if (*pc == 0x80f2f9u &&
        Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            custom_display, sizeof custom_display / sizeof custom_display[0]))
        return true;
    if (*pc == 0x80f321u &&
        Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            default_display, sizeof default_display / sizeof default_display[0]))
        return true;
    return ResumeDirectMapGraphicsIndex(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        resume_decompression);
}

static int RunDirectFieldRestoreSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count) {
    return Lufia2DecompRunFieldRestoreSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
        step_budget, step_count, lufia2_native_span_timing.deadline);
}

bool Lufia2ResumeDirectMapReloadClears(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapDecompressionContinuation resume_decompression) {
    if (*pc != 0x83863eu || cpu->S != 0x1ff8u || !cpu->ram ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    static const struct {
        uint32_t site, target, last;
        uint8_t frame_size;
        DirectAccountedSpan span;
    } calls[] = {
        {0x83863eu, 0x8eba81u, 0x8ebae6u, 3u, RunDirectFieldRestoreSpan},
        {0x838642u, 0x83ab61u, 0x83ab7bu, 2u, Lufia2DecompRunWorkMemorySpan},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        const uint32_t site = calls[index].site;
        if (*pc != site || cpu->S != 0x1ff8u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
            !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
            return false;
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != calls[index].target)
            return false;
        while (*pc >= calls[index].target && *pc <= calls[index].last) {
            if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
                return false;
            Interp816 registers;
            uint8_t opcode;
            if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, *pc, &registers, &opcode))
                return false;
            lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, calls[index].span);
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
    }
    return ResumeDirectMapReloadGraphics(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        resume_decompression);
}
#endif
