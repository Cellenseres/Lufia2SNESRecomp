#ifndef LUFIA2_POKER_TIMED_SPAN_H
#define LUFIA2_POKER_TIMED_SPAN_H

#include "bridge_call_frame.h"
#include "fixed_span_clock.h"
#include "lufia2/execution.h"

enum { POKER_TIMING_CAPACITY = 256u };

typedef struct PokerTimedSpan {
    FixedSpanClock span;
    FixedSpanOpcode opcodes[POKER_TIMING_CAPACITY];
    ActorPushedCall call;
    uint32_t return_pc;
    bool (*prepare)(struct PokerTimedSpan *, uint32_t);
} PokerTimedSpan;

typedef Lufia2ExecutionResult (*PokerTimedFunction)(const Lufia2Memory *, Lufia2CpuState *,
                                                   Lufia2PushedChildCall, void *);

bool Lufia2PreparePokerTimedSpan(PokerTimedSpan *clock, uint32_t entry);
RecompReturn Lufia2RunPokerTimedSpan(CpuState *cpu, uint32_t entry, PokerTimedFunction run,
                                    bool (*prepare)(PokerTimedSpan *, uint32_t));

static inline void Lufia2AppendPokerOpcode(PokerTimedSpan *clock, FixedSpanOpcode opcode) {
    assert(clock->span.count < POKER_TIMING_CAPACITY);
    clock->opcodes[clock->span.count++] = opcode;
}

#endif
