#include "native_span_clock.h"

#include "code_fetch.h"
#include "native_continuation.h"
#include "native_opcode_fetch.h"
#include "native_span_host.h"
#include "nmi_resume.h"

#include <stdio.h>
#include <stdlib.h>

extern unsigned long long g_interp_bridge_steps;

bool Lufia2LatchCode(CpuState *cpu, uint32_t pc, unsigned length) {
    const uint32_t last = pc + length - 1u;
    const unsigned entry = Lufia2NativeDispatchEntry(last);
    if (!entry)
        return false;
    const uint8_t value = (uint8_t)(entry & LUFIA2_DISPATCH_OPERAND ? entry : entry - 1u);
#if defined(LUFIA2_VERIFY_ROM_CODE)
    if (cpu_read8(cpu, (uint8_t)(last >> 16), (uint16_t)last) != value) {
        fprintf(stderr, "[lufia2] wrong code byte at $%06X\n", (unsigned)last);
        abort();
    }
#endif
    cpu->open_bus = value;
    cart_note_cpu_bus(g_snes->cart, (uint8_t)(last >> 16), (uint16_t)last);
    return true;
}

void Lufia2FetchCode(CpuState *cpu, uint32_t pc, unsigned length) {
    if (!Lufia2LatchCode(cpu, pc, length)) {
        for (unsigned byte = 0u; byte < length; ++byte)
            (void)lufia2_native_span_bus.read(cpu, pc + byte);
        return;
    }
    if (*lufia2_native_span_bus.timing_active) {
        *lufia2_native_span_bus.transfer_cycles += length;
        *lufia2_native_span_bus.transfer_master += length * cpu_region_speed(pc);
    }
}

void Lufia2SpanFlushApu(CpuState *cpu) {
    lufia2_native_span_bus.flush_apu(cpu);
}

void Lufia2SpanEnableWordWrites(Interp816 *registers) {
    registers->write_word = lufia2_native_span_bus.write_word;
}

bool Lufia2SpanUsesBridgeBus(const Interp816 *registers) {
    return registers->read == lufia2_native_span_bus.read && registers->write == lufia2_native_span_bus.write;
}

void Lufia2SpanFetchDirect(CpuState *cpu, uint32_t pc, unsigned length, unsigned speed, bool probe) {
    (void)probe;
    if (!Lufia2LatchCode(cpu, pc, length))
        for (unsigned byte = 0u; byte < length; ++byte)
            (void)cpu_read8(cpu, (uint8_t)(pc >> 16), (uint16_t)(pc + byte));
    g_interp816_cur_pc = pc;
    *lufia2_native_span_bus.transfer_cycles += length;
    *lufia2_native_span_bus.transfer_master += length * speed;
}

void Lufia2SpanAccountInstruction(CpuState *cpu, unsigned cycles) {
    *lufia2_native_span_bus.timing_active = 0;
    const unsigned transfers = *lufia2_native_span_bus.transfer_cycles;
    const unsigned internal = cycles > transfers ? cycles - transfers : 0u;
    const uint64_t master = *lufia2_native_span_bus.transfer_master + (uint64_t)internal * 6u;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, master);
    *lufia2_native_span_bus.transfer_master = 0u;
    *lufia2_native_span_bus.transfer_cycles = 0u;
    *lufia2_native_span_bus.timing_active = 1;
}

/* Preserve the bridge lookup read without charging it to guest time. */
void Lufia2SpanProbeOpcode(Interp816 *registers, uint32_t pc) {
    *lufia2_native_span_bus.timing_active = 0;
    Lufia2FetchCode(registers->mem, pc, 1u);
    *lufia2_native_span_bus.timing_active = 1;
}

void Lufia2SpanFetch(Interp816 *registers, uint32_t pc, unsigned length, bool probe) {
    if (probe)
        Lufia2SpanProbeOpcode(registers, pc);
    Lufia2FetchCode(registers->mem, pc, length);
    g_interp816_cur_pc = pc;
}

void Lufia2SpanSyncProgress(CpuState *cpu, uint64_t *dynamic_epoch,
                                   uint64_t *write_epoch) {
    if (Lufia2SpanProgressChanged(*dynamic_epoch, *write_epoch)) {
        *dynamic_epoch = *lufia2_native_span_timing.read_epoch;
        *write_epoch = *lufia2_native_span_timing.write_epoch;
        lufia2_native_span_bus.flush_apu(cpu);
    }
}

void Lufia2SpanNearReturn(Interp816 *registers, CpuState *cpu, uint32_t pc) {
    Lufia2SpanFetch(registers, pc, 1u, true);
    uint16_t target = registers->read(registers->mem, ++registers->sp);
    target |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    registers->pc = (uint16_t)(target + 1u);
    registers->cyclesUsed = 6u;
    Lufia2SpanAccountInstruction(cpu, 6u);
}

void NativeSpanStep(NativeSpanState *span, Interp816 *registers,
                           CpuState *cpu, unsigned cycles, uint16_t next) {
    Lufia2SpanAccountInstruction(cpu, cycles);
    registers->cyclesUsed = cycles;
    registers->pc = next;
    span->cycles += cycles;
    ++span->instructions;
}

void NativeSpanSyncProgress(NativeSpanState *span, CpuState *cpu,
    uint64_t *dynamic_epoch, uint64_t *write_epoch) {
    if (Lufia2SpanProgressChanged(*dynamic_epoch, *write_epoch))
        span->progress = span->instructions;
    Lufia2SpanSyncProgress(cpu, dynamic_epoch, write_epoch);
}
