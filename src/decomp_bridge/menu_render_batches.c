#include "menu_frame_continuation.h"

#include "glyph_render_spans.h"
#include "menu_branch_spans.h"
#include "menu_control_spans.h"
#include "native_span_clock.h"
#include "render_prep.h"
#include "render_transfer_spans.h"
#include "sprite_loading_spans.h"
#include "sprite_render_spans.h"
#include "sprite_slot_operations.h"

int Lufia2RunMenuSpriteBatch(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if (site == 0x868b77u || site == 0x868bffu || site == 0x868c10u) {
        const SpriteSlotScanResult span = Lufia2DecompRunSpriteSlotScan(
            registers, cpu, site, opcode, budget, true, dynamic_epoch);
        if (!span.instructions)
            return 0;
        if (span.progress)
            *steps = 0;
        *steps += span.instructions - 1u;
        return (int)span.cycles;
    }
    if (site == 0x868bdau || site == 0x868beau) {
        const int cycles = Lufia2DecompRunSpriteOamClearSpan(registers, cpu, site, opcode, true);
        if (cycles)
            *steps = 4;
        return cycles;
    }
    if (site == 0x868cbfu) {
        const int cycles = Lufia2DecompRunSpriteOamRotateSpan(registers, cpu, site, opcode, true);
        if (cycles)
            *steps = 1;
        return cycles;
    }
    if (site >= 0x868cdau && site < 0x868cf5u)
        return Lufia2DecompRunSpriteSetTableSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, steps);
    return 0;
}

int Lufia2RunMenuWindowStringBatch(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    int cycles = 0;
    switch (site) {
    case 0x8088aau: case 0x8088adu:
        if (budget >= (site == 0x8088aau ? 5u : 4u))
            cycles = Lufia2DecompRunMenuStringRead(registers, cpu, site, opcode, dynamic_epoch, &tail_steps);
        break;
    case 0x8088b4u:
        if (budget >= 2u)
            cycles = Lufia2DecompRunMenuGlyphCall(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x808db3u: case 0x808dbeu:
        if (budget >= 6u)
            cycles = Lufia2DecompRunMenuGlyph(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, budget, &tail_steps);
        break;
    case 0x808922u: case 0x808926u: case 0x808949u: case 0x80894cu: case 0x8089a3u:
        cycles = Lufia2DecompRunMenuNumberEntry(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, &tail_steps);
        break;
    case 0x8088ddu:
        cycles = Lufia2DecompRunRenderPrep(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, &tail_steps);
        break;
    }
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}
