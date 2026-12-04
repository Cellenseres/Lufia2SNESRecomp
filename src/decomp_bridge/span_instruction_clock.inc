#include "native_span_bus.h"
#include "native_span_clock.h"

const NativeSpanTiming lufia2_native_span_timing = {
    .deadline = &s_lle_master_deadline,
    .read_epoch = &s_interp_dynamic_progress_epoch,
    .write_epoch = &g_interp_bridge_write_epoch,
};

void Lufia2SpanFlushApu(CpuState *cpu) {
    bridge_apu_flush(cpu);
}

void Lufia2SpanEnableWordWrites(Interp816 *registers) {
    registers->write_word = bridge_bus_write_word;
}

bool Lufia2SpanUsesBridgeBus(const Interp816 *registers) {
    return registers->read == bridge_bus_read && registers->write == bridge_bus_write;
}

void Lufia2SpanFetchDirect(CpuState *cpu, uint32_t pc, unsigned length, unsigned speed, bool probe) {
    const uint8_t bank = (uint8_t)(pc >> 16);
    const uint16_t address = (uint16_t)pc;
    if (probe)
        (void)cpu_read8(cpu, bank, address);
    (void)cpu_read8(cpu, bank, address);
    g_interp816_cur_pc = pc;
    for (unsigned byte = 1u; byte < length; ++byte)
        (void)cpu_read8(cpu, bank, (uint16_t)(address + byte));
    s_interp_bus_cycles += length;
    s_interp_bus_master += length * speed;
}

void Lufia2SpanAccountInstruction(CpuState *cpu, unsigned cycles) {
    s_interp_bus_timing_active = 0;
    const unsigned internal = cycles > s_interp_bus_cycles
        ? cycles - s_interp_bus_cycles : 0u;
    const uint64_t master = s_interp_bus_master + (uint64_t)internal * 6u;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, master);
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
}

/* Preserve the bridge lookup read without charging it to guest time. */
void Lufia2SpanProbeOpcode(Interp816 *registers, uint32_t pc) {
    s_interp_bus_timing_active = 0;
    (void)registers->read(registers->mem, pc);
    s_interp_bus_timing_active = 1;
}

void Lufia2SpanFetch(Interp816 *registers, uint32_t pc, unsigned length, bool probe) {
    if (probe)
        Lufia2SpanProbeOpcode(registers, pc);
    (void)registers->read(registers->mem, pc);
    g_interp816_cur_pc = pc;
    for (unsigned i = 1; i < length; ++i)
        (void)registers->read(registers->mem, pc + i);
}

void Lufia2SpanSyncProgress(CpuState *cpu, uint64_t *dynamic_epoch,
                                   uint64_t *write_epoch) {
    if (*dynamic_epoch != s_interp_dynamic_progress_epoch ||
        *write_epoch != g_interp_bridge_write_epoch) {
        *dynamic_epoch = s_interp_dynamic_progress_epoch;
        *write_epoch = g_interp_bridge_write_epoch;
        bridge_apu_flush(cpu);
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
