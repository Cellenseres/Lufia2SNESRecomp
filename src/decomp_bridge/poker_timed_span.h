#ifndef LUFIA2_POKER_TIMED_SPAN_H
#define LUFIA2_POKER_TIMED_SPAN_H

#include "bridge_call_frame.h"
#include "fixed_span_clock.h"
#include "lufia2/execution.h"

typedef struct PokerTimedSpan {
    FixedSpanClock span;
    FixedSpanOpcode *opcodes;
    unsigned capacity;
    ActorPushedCall call;
    uint32_t return_pc;
    Lufia2ExecutionCheckpoint checkpoint;
    bool (*prepare)(struct PokerTimedSpan *, uint32_t);
} PokerTimedSpan;

typedef Lufia2ExecutionResult (*PokerTimedFunction)(const Lufia2Memory *, Lufia2CpuState *,
                                                   Lufia2PushedChildCall, void *);

bool Lufia2PreparePokerTimedSpan(PokerTimedSpan *clock, uint32_t entry);
void Lufia2ResetPokerTimedSpan(PokerTimedSpan *clock);
RecompReturn Lufia2RunPokerTimedSpan(CpuState *cpu, uint32_t entry, PokerTimedFunction run,
                                    PokerTimedSpan *clock);

static inline void Lufia2AppendPokerOpcode(PokerTimedSpan *clock, FixedSpanOpcode opcode) {
    assert(clock->span.count < clock->capacity);
    clock->opcodes[clock->span.count++] = opcode;
}

#endif
