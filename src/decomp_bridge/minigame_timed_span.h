#ifndef LUFIA2_MINIGAME_TIMED_SPAN_H
#define LUFIA2_MINIGAME_TIMED_SPAN_H

#include "bridge_call_frame.h"
#include "fixed_span_clock.h"
#include "lufia2/execution.h"

typedef struct MinigameTimedSpan {
    FixedSpanClock span;
    FixedSpanOpcode *opcodes;
    unsigned capacity;
    ActorPushedCall call;
    uint32_t return_pc;
    Lufia2ExecutionCheckpoint checkpoint;
    bool (*prepare)(struct MinigameTimedSpan *, uint32_t);
} MinigameTimedSpan;

typedef Lufia2ExecutionResult (*MinigameTimedFunction)(const Lufia2Memory *, Lufia2CpuState *,
                                                   Lufia2PushedChildCall, void *);

bool Lufia2PrepareMinigameTimedSpan(MinigameTimedSpan *clock, uint32_t entry);
bool Lufia2MinigameRegistersSupported(const CpuState *cpu);
void Lufia2ResetMinigameTimedSpan(MinigameTimedSpan *clock);
RecompReturn Lufia2RunMinigameTimedSpan(CpuState *cpu, uint32_t entry, MinigameTimedFunction run,
                                    MinigameTimedSpan *clock);
RecompReturn Lufia2RunMinigameTimedFrame(CpuState *cpu, uint32_t entry, ActorBridgeFrame frame,
                                      MinigameTimedFunction run, MinigameTimedSpan *clock);

static inline void Lufia2AppendMinigameOpcode(MinigameTimedSpan *clock, FixedSpanOpcode opcode) {
    assert(clock->span.count < clock->capacity);
    clock->opcodes[clock->span.count++] = opcode;
}

static inline void Lufia2AppendMinigameInstruction(MinigameTimedSpan *clock, uint16_t pc,
    uint8_t fetched, uint8_t cycles, uint8_t data_bytes) {
    Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){pc, fetched, cycles, data_bytes});
}

static inline void Lufia2AppendMinigameCall(MinigameTimedSpan *clock, uint16_t pc) {
    Lufia2AppendMinigameInstruction(clock, pc, 3u, 6u, 2u);
}

#endif
