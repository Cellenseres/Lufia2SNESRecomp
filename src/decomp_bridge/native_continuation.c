#define LUFIA2_NATIVE_CPU_ONLY 1
#include "cpu_reference.h"
#include "native_continuation_steps.h"

#include "boundary_opcode.h"
#include "buffer_span_bus.h"
#include "native_opcode_fetch.h"
#include "native_scheduler.h"
#include "plain_rom_cart.h"

#include <stdio.h>
#include <string.h>

static const ContinuationRange *FindContinuation(const CpuState *cpu, uint32_t pc, const uint8_t **code) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return NULL;
#endif
    if (!cpu || !cpu->ram || !g_snes || cpu->ram != g_snes->ram || !g_snes->cart)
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
    if (!step_budget || registers->e || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)))
        return 0;
    const uint8_t *code;
    const ContinuationRange *range = FindContinuation(cpu, pc, &code);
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

static int RunInterruptOrIdle(Interp816 *registers) {
    registers->cyclesUsed = 0;
    if (registers->stopped || (!registers->nmiWanted && !registers->irqWanted))
        return 1;
    const uint16_t vector = registers->nmiWanted ? 0xffeau : 0xffeeu;
    if (registers->nmiWanted)
        registers->nmiWanted = false;
    else
        registers->irqWanted = false;
    registers->waiting = false;
    ContinuationPush(registers, registers->k);
    ContinuationPushWord(registers, registers->pc);
    ContinuationPush(registers, interp816_getFlags(registers));
    registers->i = true;
    registers->d = false;
    registers->k = 0u;
    registers->pc = Lufia2DecompReadData(registers, vector, vector + 1u, true);
    registers->cyclesUsed = 8;
    return registers->cyclesUsed;
}

/* The game installs these few instructions in RAM and only changes their targets. */
static int RunRamThunk(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    const uint32_t bank = pc & 0xff0000u;
    BeginNativeOpcode(registers, pc);
    if (opcode == 0x60u) {
        registers->pc = (uint16_t)(ContinuationPullWord(registers) + 1u);
        registers->cyclesUsed = 6;
        return registers->cyclesUsed;
    }
    uint8_t operands[3] = {0};
    const unsigned count = opcode == 0x22u ? 3u : 2u;
    for (unsigned index = 0u; index < count; ++index)
        operands[index] = registers->read(registers->mem, bank | registers->pc++);
    if (opcode == 0x54u) {
        ContinuationMoveByte(registers, (uint16_t)pc, opcode, operands[0], operands[1]);
        registers->cyclesUsed = 7;
        return registers->cyclesUsed;
    }
    ContinuationPush(registers, registers->k);
    ContinuationPushWord(registers, (uint16_t)(registers->pc - 1u));
    registers->pc = operands[0] | (uint16_t)operands[1] << 8;
    registers->k = operands[2];
    registers->cyclesUsed = 8;
    return registers->cyclesUsed;
}

/* Cartridge BRK uses the guest vector even when bridge markers are enabled. */
static int RunRomBreak(Interp816 *registers, uint32_t pc) {
    BeginNativeOpcode(registers, pc);
    (void)registers->read(registers->mem, (pc & 0xff0000u) | registers->pc++);
    if (!registers->e)
        ContinuationPush(registers, registers->k);
    ContinuationPushWord(registers, registers->pc);
    ContinuationPush(registers, interp816_getFlags(registers) | (registers->e ? 0x10u : 0u));
    registers->i = true;
    registers->d = false;
    registers->k = 0u;
    const uint16_t vector = registers->e ? 0xfffeu : 0xffe6u;
    registers->pc = Lufia2DecompReadData(registers, vector, vector + 1u, true);
    registers->cyclesUsed = 7;
    return registers->cyclesUsed;
}

static int RunResetJump(Interp816 *registers, uint32_t pc) {
    BeginNativeOpcode(registers, pc);
    for (unsigned index = 0u; index < 3u; ++index)
        (void)registers->read(registers->mem, registers->pc++);
    registers->k = 0x80u;
    registers->pc = 0x8000u;
    registers->cyclesUsed = 4;
    return registers->cyclesUsed;
}

static int RunRomBoundary(Interp816 *registers, uint32_t pc) {
    static const uint8_t reset_jump[] = {0x5cu, 0x00u, 0x80u, 0x80u};
    const unsigned bank = pc >> 16;
    if ((uint16_t)pc < 0x8000u || bank == 0x7eu || bank == 0x7fu)
        return 0;
    const Cart *cart = Lufia2PlainLoRomCart();
    const unsigned offset = (bank & 0x7fu) * 0x8000u + (pc & 0x7fffu);
    if (!cart || offset >= cart->romSize)
        return 0;
    if (pc == 0x00ffaau)
        return cart->romSize - offset >= sizeof reset_jump &&
            !memcmp(cart->rom + offset, reset_jump, sizeof reset_jump) ? RunResetJump(registers, pc) : 0;
    return cart->rom[offset] == 0x00u ? RunRomBreak(registers, pc) : 0;
}

int Lufia2RunRecompiledStep(Interp816 *registers, uint32_t pc) {
    if (BoundarySkipsInstruction(registers))
        return 0;
    /* A masked IRQ still ends WAI. */
    registers->waiting = false;
    CpuState *cpu = registers->mem;
    if (!(pc & 0x8000u)) {
        uint8_t opcode;
        return Lufia2FindNativeOpcode(cpu, pc, &opcode) ? RunRamThunk(registers, pc, opcode) : 0;
    }
    const uint8_t *code;
    const uint32_t mirrored = pc >> 16 < 0x40u ? pc | 0x800000u : pc;
    const ContinuationRange *range = FindContinuation(cpu, mirrored, &code);
    if (range) {
        Continuation run = {
            .span = {.steps = 1u}, .registers = registers, .cpu = cpu, .cart = g_snes->cart,
            .code = code, .bank = pc & 0xff0000u, .caller_accounts = true};
        range->run(&run, (uint16_t)pc);
        if (run.span.instructions)
            return (int)run.span.cycles;
    }
    return RunRomBoundary(registers, pc);
}

int Lufia2StepCompiledBoundary(Interp816 *registers) {
#if defined(LUFIA2_HAVE_CPU_REFERENCE)
    uint8_t opcode;
    if (Lufia2FindNativeOpcode(registers->mem, (uint32_t)registers->k << 16 | registers->pc, &opcode))
        return interp816_runOpcode(registers);
#endif
    if (BoundarySkipsInstruction(registers))
        return RunInterruptOrIdle(registers);
    const int cycles = Lufia2RunRecompiledStep(registers, (uint32_t)registers->k << 16 | registers->pc);
    return cycles ? cycles : -1;
}

int Lufia2RunRecompiledInstruction(Interp816 *registers) {
    const int cycles = Lufia2StepCompiledBoundary(registers);
    if (cycles > 0)
        return cycles;
    extern bool g_fail;
    if (!g_fail)
        fprintf(stderr, "[lufia2] missing native CPU instruction at $%02X:%04X\n",
            (unsigned)registers->k, (unsigned)registers->pc);
    g_fail = true;
    registers->stopped = true;
    return 1;
}
