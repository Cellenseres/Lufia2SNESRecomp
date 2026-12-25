#include "field_instruction_clock.h"
#include "code_fetch.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "field_resume.h"
#include "frame_register_boundaries.h"
#include "native_continuation.h"
#include "native_span_clock.h"
#include "native_span_host.h"
#include "nmi_resume.h"
#include "owner_runner_host.h"

#include <assert.h>

extern unsigned long long g_interp_bridge_steps;

static void BeginFieldBus(CpuState *cpu) {
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    *bus->transfer_master = 0u;
    *bus->transfer_cycles = 0u;
    *bus->timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
}

static void BeginFieldInstruction(CpuState *cpu, uint32_t site, uint8_t opcode) {
    Lufia2RecordFieldInstruction(cpu, site, opcode);
    BeginFieldBus(cpu);
}

static void RunClockedFieldBoundary(CpuState *cpu, Interp816 *registers, uint32_t site, uint8_t opcode,
    unsigned expected_cycles, uint32_t expected_return, int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    (void)expected_cycles;
    (void)expected_return;
    BeginFieldInstruction(cpu, site, opcode);
    const unsigned cycles = run_boundary(registers, site, opcode);
    *bus->timing_active = 0;
    assert(cycles && (!expected_cycles || cycles == expected_cycles));
    assert(!expected_return || Lufia2FieldResumeReturn(registers, site) == expected_return);
    const unsigned transfers = *bus->transfer_cycles;
    const unsigned internal = cycles > transfers ? cycles - transfers : 0u;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, *bus->transfer_master + (uint64_t)internal * 6u);
}

Interp816 DirectFieldRegisters(CpuState *cpu, uint32_t site) {
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    Interp816 registers = {0};
    lufia2_owner_runner_host.read_registers(cpu, &registers);
    registers.mem = cpu;
    registers.read = bus->read;
    registers.write = bus->write;
    registers.read_word = bus->read_word;
    registers.k = (uint8_t)(site >> 16);
    registers.pc = (uint16_t)site;
    return registers;
}

void Lufia2RunClockedFieldReturn(CpuState *cpu, Interp816 *registers, uint32_t site, uint32_t target) {
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    const uint8_t opcode = Lufia2FetchOpcode(cpu, site);
    const uint64_t write_epoch = *lufia2_native_span_timing.write_epoch;
    const uint64_t dynamic_epoch = *lufia2_native_span_timing.read_epoch;
    RunClockedFieldBoundary(cpu, registers, site, opcode, 6u, target, Lufia2DecompRunFrameWaitBoundary);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        bus->flush_apu(cpu);
    lufia2_owner_runner_host.write_registers(registers, cpu);
}

void RunDirectFieldBoundary(CpuState *cpu, Interp816 *registers, uint32_t site,
    uint8_t opcode, unsigned expected_cycles, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    /* Preserve the untimed lookup read made by the runtime. */
    Lufia2FetchCode(cpu, site, 1u);
    RunClockedFieldBoundary(cpu, registers, site, opcode, expected_cycles, 0u, run_boundary);
    if (Lufia2SpanProgressChanged(*dynamic_epoch, *write_epoch)) {
        *write_epoch = *lufia2_native_span_timing.write_epoch;
        *dynamic_epoch = *lufia2_native_span_timing.read_epoch;
        bus->flush_apu(cpu);
        *steps = 0;
    }
    lufia2_owner_runner_host.write_registers(registers, cpu);
}

#if defined(LUFIA2_HAVE_DIRECT_ACCOUNTED_FIELD_SPANS)
static void AccountInstructionAndSyncProgress(CpuState *cpu, unsigned cycles,
    uint64_t *dynamic_epoch, uint64_t *write_epoch, long *steps) {
    Lufia2SpanAccountInstruction(cpu, cycles);
    if (Lufia2SpanProgressChanged(*dynamic_epoch, *write_epoch)) {
        Lufia2SpanSyncProgress(cpu, dynamic_epoch, write_epoch);
        *steps = 0;
    }
}

int Lufia2RunTimedFieldSpan(DirectDeadlineSpan run_span, Interp816 *registers, CpuState *cpu,
    uint32_t site, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *steps) {
    const int cycles = run_span(registers, cpu, site, opcode, *lufia2_native_span_timing.deadline);
    if (cycles)
        AccountInstructionAndSyncProgress(cpu, (unsigned)cycles, &dynamic_epoch, &write_epoch, steps);
    return cycles;
}

void Lufia2RunDirectAccountedSpan(CpuState *cpu, Interp816 *registers, uint32_t *pc, uint8_t opcode,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectAccountedSpan run_span) {
    const uint32_t site = *pc;
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    Lufia2FetchCode(cpu, site, 1u);
    BeginFieldInstruction(cpu, site, opcode);
    if (!run_span || !run_span(registers, cpu, site, opcode, *dynamic_epoch,
            *write_epoch, (unsigned)(cap - *steps), steps)) {
        const unsigned cycles = Lufia2RunRecompiledInstruction(registers);
        AccountInstructionAndSyncProgress(cpu, cycles, dynamic_epoch, write_epoch, steps);
    }
    *bus->timing_active = 0;
    *dynamic_epoch = *lufia2_native_span_timing.read_epoch;
    *write_epoch = *lufia2_native_span_timing.write_epoch;
    lufia2_owner_runner_host.write_registers(registers, cpu);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

typedef struct DirectSpanClock {
    uint64_t coprocessor;
    uint64_t bus_master;
    unsigned bus_cycles;
} DirectSpanClock;

static DirectSpanClock BeginDirectSpan(CpuState *cpu) {
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    const DirectSpanClock previous = {
        cpu->coprocessor_master_cycles, *bus->transfer_master, *bus->transfer_cycles,
    };
    BeginFieldBus(cpu);
    return previous;
}

static bool FinishDirectSpan(CpuState *cpu, Interp816 *registers, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectSpanClock previous, int cycles,
    const long *tail_steps) {
    const NativeSpanBusHost *bus = &lufia2_native_span_bus;
    *bus->timing_active = 0;
    if (!cycles) {
        cpu->coprocessor_master_cycles = previous.coprocessor;
        *bus->transfer_master = previous.bus_master;
        *bus->transfer_cycles = previous.bus_cycles;
        return false;
    }
    *write_epoch = *lufia2_native_span_timing.write_epoch;
    *dynamic_epoch = *lufia2_native_span_timing.read_epoch;
    *steps = Lufia2SpanStepsSinceProgress(*steps, *tail_steps) + 1;
    lufia2_owner_runner_host.write_registers(registers, cpu);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    return true;
}

bool RunDirectSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectSpanRunner span) {
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    const DirectSpanClock previous = BeginDirectSpan(cpu);
    long tail_steps;
    const int cycles = span(&registers, cpu, *pc, opcode, *dynamic_epoch, *write_epoch, &tail_steps, true);
    return FinishDirectSpan(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        previous, cycles, &tail_steps);
}

bool Lufia2RunDirectBudgetedSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectBudgetedSpanRunner span) {
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    const DirectSpanClock previous = BeginDirectSpan(cpu);
    long tail_steps;
    const int cycles = span(&registers, cpu, *pc, opcode, *dynamic_epoch, *write_epoch, cap - *steps, &tail_steps, true);
    return FinishDirectSpan(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        previous, cycles, &tail_steps);
}

bool Lufia2ReadDirectAccountedOpcode(CpuState *cpu, uint32_t pc, Interp816 *registers, uint8_t *opcode) {
    *registers = DirectFieldRegisters(cpu, pc);
    registers->write_word = lufia2_native_span_bus.write_word;
    return !BoundarySkipsInstruction(registers) && Lufia2FindNativeOpcode(cpu, pc, opcode);
}

bool Lufia2RunDirectInstructions(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint32_t begin, uint32_t end) {
    while (*pc >= begin && *pc < end) {
        if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!Lufia2ReadDirectAccountedOpcode(cpu, *pc, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x6bu || opcode == 0x40u)
            return false;
        Lufia2RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif
#endif
