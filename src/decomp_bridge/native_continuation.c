#include "native_continuation_internal.h"

#include "boundary_opcode.h"
#include "buffer_span_bus.h"
#include "native_scheduler.h"
#include "native_rom_control.h"

static const ContinuationRange *FindContinuation(const Interp816 *registers, const CpuState *cpu,
    uint32_t pc, const uint8_t **code) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return NULL;
#endif
    if (!cpu || !cpu->ram || !g_snes || cpu->ram != g_snes->ram || !g_snes->cart ||
        registers->e || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)))
        return NULL;
    size_t first = 0u;
    size_t end = lufia2_native_continuation_range_count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2u;
        if (lufia2_native_continuation_ranges[middle].last < pc)
            first = middle + 1u;
        else
            end = middle;
    }
    if (first == lufia2_native_continuation_range_count ||
        lufia2_native_continuation_ranges[first].first > pc)
        return NULL;

    const Cart *cart = g_snes->cart;
    const uint32_t rom_bank = ((pc >> 16) & 0x7fu) * 0x8000u;
    if (cart->type != CART_LOROM || !cart->rom || cart->romSize < rom_bank + 0x8000u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return NULL;
    *code = cart->rom + rom_bank;
    return &lufia2_native_continuation_ranges[first];
}

int Lufia2RunNativeContinuation(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint64_t dynamic_epoch, uint64_t write_epoch, bool batched, unsigned step_budget, long *step_count) {
    const uint8_t *code;
    const ContinuationRange *range = step_budget ? FindContinuation(registers, cpu, pc, &code) : NULL;
    if (!range)
        return 0;
    Continuation run = {
        {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), batched ? step_budget : 1u, 0u, 0u, 0u, 0u},
        registers, cpu, g_snes->cart, code, pc & 0xff0000u, dynamic_epoch, write_epoch,
        batched, false};
    range->run(&run, (uint16_t)pc);
    if (!run.span.instructions)
        return 0;
    if (batched)
        *step_count = run.span.progress ? run.span.instructions - run.span.progress
                                        : *step_count + run.span.instructions - 1;
    return (int)run.span.cycles;
}

int Lufia2RunRecompiledStep(Interp816 *registers, uint32_t pc) {
    CpuState *cpu = registers->mem;
    const uint8_t *code;
    const ContinuationRange *range = FindContinuation(registers, cpu, pc, &code);
    if (!range)
        return 0;
    Continuation run = {
        .span = {.steps = 1u}, .registers = registers, .cpu = cpu, .cart = g_snes->cart,
        .code = code, .bank = pc & 0xff0000u, .caller_accounts = true};
    range->run(&run, (uint16_t)pc);
    return (int)run.span.cycles;
}

int Lufia2RunRecompiledInstruction(Interp816 *registers, uint8_t opcode) {
    const int cycles = Lufia2RunRecompiledStep(registers, (uint32_t)registers->k << 16 | registers->pc);
    return cycles ? cycles : Lufia2RunCompiledInstruction(registers, opcode);
}

int Lufia2StepCompiledBoundary(Interp816 *registers) {
    const uint32_t pc = (uint32_t)registers->k << 16 | registers->pc;
    uint8_t opcode;
    if (Lufia2FindNativeOpcode(registers->mem, pc, &opcode)) {
        if (!opcode) {
            const int rom_break = Lufia2DecompRunRomBreakBoundary(registers, pc);
            if (rom_break)
                return rom_break;
        }
        return Lufia2RunRecompiledInstruction(registers, opcode);
    }

    if (BoundarySkipsInstruction(registers))
        return Lufia2RunCompiledInstruction(registers, 0u);
    const int rom_break = Lufia2DecompRunRomBreakBoundary(registers, pc);
    return rom_break ? rom_break : -1;
}
