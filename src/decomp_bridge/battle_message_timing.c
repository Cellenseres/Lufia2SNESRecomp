#include "battle_message_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/battle.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

static bool MessageFitsVblank(const CpuState *cpu, uint32_t entry, uint32_t end,
    unsigned stack_limit, bool wide, unsigned room) {
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, wide,
             LUFIA2_SCANLINE_CLOCKS - 1u, room) &&
        g_snes->vPos >= 225u && g_snes->vPos < 262u &&
        (262u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos >= room &&
        Lufia2DecompFrameRangeQuiet(entry, end) && Lufia2RuntimeRefreshAligned(cpu);
}

static ActorBridgeFrame MessageCallerFrame(const CpuState *cpu) {
    const uint8_t *saved = cpu->ram + cpu->S + 1u;
    const uint16_t offset = (uint16_t)((saved[1] << 8 | saved[0]) + 1u);
    return (ActorBridgeFrame){cpu->S, cpu->host_return_valid, (uint32_t)saved[2] << 16 | offset};
}

enum { MESSAGE_COPY_CLOCK_ROOM = 6144u, MESSAGE_COPY_LENGTH = 37u };

static const FixedSpanOpcode message_copy_setup[] = {
    {0x94e7u, 1u, 3u, 1u}, {0x94e8u, 1u, 3u, 1u},
    {0x94e9u, 2u, 3u, 0u}, {0x94ebu, 1u, 4u, 2u},
    {0x94ecu, 1u, 4u, 2u}, {0x94edu, 1u, 4u, 2u},
    {0x94eeu, 2u, 3u, 0u}, {0x94f0u, 1u, 3u, 1u},
    {0x94f1u, 1u, 4u, 1u}, {0x94f2u, 3u, 3u, 0u},
    {0x94f5u, 3u, 5u, 2u}, {0x94f8u, 3u, 4u, 1u},
    {0x94fbu, 3u, 3u, 0u}
};

static const FixedSpanOpcode message_copy_loop[][5] = {
    {{0x94feu, 3u, 5u, 1u}, {0x9501u, 3u, 4u, 1u},
     {0x9504u, 1u, 2u, 0u}, {0x9505u, 1u, 2u, 0u},
     {0x9506u, 2u, 3u, 0u}},
    {{0x94feu, 3u, 5u, 1u}, {0x9501u, 3u, 4u, 1u},
     {0x9504u, 1u, 2u, 0u}, {0x9505u, 1u, 2u, 0u},
     {0x9506u, 2u, 2u, 0u}}
};

static const FixedSpanOpcode message_copy_restore[] = {
    {0x9508u, 2u, 3u, 0u}, {0x950au, 1u, 5u, 2u},
    {0x950bu, 1u, 5u, 2u}, {0x950cu, 1u, 5u, 2u},
    {0x950du, 1u, 4u, 1u}, {0x950eu, 1u, 4u, 1u}
};

typedef struct MessageCopyClock {
    FixedSpanClock span;
    unsigned copied;
    bool started;
} MessageCopyClock;

static void BeginMessageCopyOpcode(MessageCopyClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index != clock->span.count)
            return;
        if (clock->span.timing == message_copy_restore)
            return;
        if (clock->started)
            ++clock->copied;
        clock->started = true;
        clock->span.index = 0u;
        if (clock->copied == MESSAGE_COPY_LENGTH) {
            clock->span.timing = message_copy_restore;
            clock->span.count = sizeof message_copy_restore / sizeof(FixedSpanOpcode);
        } else {
            clock->span.timing = message_copy_loop[
                clock->copied + 1u == MESSAGE_COPY_LENGTH];
            clock->span.count = 5u;
        }
    }
}

static uint8_t MessageCopyRead(void *context, uint32_t address) {
    MessageCopyClock *clock = context;
    BeginMessageCopyOpcode(clock);
    return FixedSpanRead(&clock->span, address);
}

static void MessageCopyWrite(void *context, uint32_t address, uint8_t value) {
    MessageCopyClock *clock = context;
    BeginMessageCopyOpcode(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static bool MessageCopyClockSupported(const CpuState *cpu, bool parent_span) {
    if (cpu->D || cpu->_flag_D || cpu->host_return_valid != 3u ||
        cpu->S < 0x1f20u || cpu->X < 0x8000u || cpu->X > 0xffdbu ||
        (cpu->x_flag && (cpu->X > 0xffu || cpu->Y > 0xffu)) ||
        (!parent_span && !Lufia2DecompFrameReturnCpuReady() &&
         !Lufia2DecompFramePairedCallReady(cpu, 0x8594e7u)) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - MESSAGE_COPY_CLOCK_ROOM ||
        !MessageFitsVblank(cpu, 0x8594e7u, 0x859510u, 0x1ffbu, true, MESSAGE_COPY_CLOCK_ROOM))
        return false;
    return true;
}

static RecompReturn RunTimedMessageCopy(CpuState *cpu) {
    const ActorBridgeFrame frame = MessageCallerFrame(cpu);
    MessageCopyClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x850000u;
    clock.span.timing = message_copy_setup;
    clock.span.count = sizeof message_copy_setup / sizeof(FixedSpanOpcode);
    const Lufia2Memory memory = {MessageCopyRead, MessageCopyWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleCopyMessageName(&memory, &state);
    BeginMessageCopyOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x85950fu);
    assert(clock.copied == MESSAGE_COPY_LENGTH &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}

RecompReturn Lufia2TimedMessageCopy(CpuState *cpu) {
    if (MessageCopyClockSupported(cpu, false))
        return RunTimedMessageCopy(cpu);
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    return Lufia2BridgeFallback(cpu, &frame, 0x8594e7u);
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_MESSAGE_FORMAT)
enum {
    MESSAGE_FORMAT_CLOCK_ROOM = 40960u,
    MESSAGE_FORMAT_SOURCE_BYTES = 73u,
    MESSAGE_FORMAT_CYCLE_LIMIT = MESSAGE_FORMAT_SOURCE_BYTES * 47u + 36u * 24u + 64u,
    MESSAGE_FORMAT_REFRESH_LIMIT = 32u
};

_Static_assert(MESSAGE_FORMAT_CYCLE_LIMIT * 8u + MESSAGE_FORMAT_REFRESH_LIMIT * 40u
    <= MESSAGE_FORMAT_CLOCK_ROOM, "Message format clock reservation");
_Static_assert((MESSAGE_FORMAT_CYCLE_LIMIT * 8u + 1363u +
    MESSAGE_FORMAT_REFRESH_LIMIT * 40u + 1363u) / 1364u <= MESSAGE_FORMAT_REFRESH_LIMIT,
    "Message format refresh reservation");

static const FixedSpanOpcode message_format_setup[] = {
    {0xc5b5u, 3u, 3u, 0u}, {0xc5b8u, 3u, 4u, 1u},
    {0xc5bbu, 3u, 5u, 1u}
};
static const FixedSpanOpcode message_format_character[] = {
    {0xc5beu, 2u, 2u, 0u}, {0xc5c0u, 2u, 2u, 0u},
    {0xc5c2u, 2u, 2u, 0u}, {0xc5c4u, 2u, 2u, 0u},
    {0xc5c6u, 2u, 3u, 0u}, {0xc5d1u, 4u, 5u, 1u},
    {0xc5d5u, 3u, 6u, 2u}, {0xc5d8u, 1u, 2u, 0u},
    {0xc5d9u, 1u, 2u, 0u}, {0xc5dau, 2u, 3u, 0u},
    {0xc5bbu, 3u, 5u, 1u}
};
static const FixedSpanOpcode message_format_control[] = {
    {0xc5beu, 2u, 2u, 0u}, {0xc5c0u, 2u, 2u, 0u},
    {0xc5c2u, 2u, 2u, 0u}, {0xc5c4u, 2u, 2u, 0u},
    {0xc5c6u, 2u, 2u, 0u}, {0xc5c8u, 4u, 5u, 1u},
    {0xc5ccu, 1u, 2u, 0u}, {0xc5cdu, 1u, 2u, 0u},
    {0xc5ceu, 3u, 5u, 1u}
};
static const FixedSpanOpcode message_format_argument[] = {
    {0xc5d1u, 4u, 5u, 1u}, {0xc5d5u, 3u, 6u, 2u},
    {0xc5d8u, 1u, 2u, 0u}, {0xc5d9u, 1u, 2u, 0u},
    {0xc5dau, 2u, 3u, 0u}, {0xc5bbu, 3u, 5u, 1u}
};
static const FixedSpanOpcode message_format_newline[] = {
    {0xc5beu, 2u, 2u, 0u}, {0xc5c0u, 2u, 2u, 0u},
    {0xc5c2u, 2u, 3u, 0u}, {0xc5e6u, 3u, 4u, 1u}
};
static const FixedSpanOpcode message_format_end[] = {
    {0xc5beu, 2u, 3u, 0u}, {0xc5fau, 3u, 4u, 1u}
};
static const FixedSpanOpcode message_format_line_padding[] = {
    {0xc5e9u, 2u, 2u, 0u}, {0xc5ebu, 2u, 3u, 0u},
    {0xc5dcu, 2u, 2u, 0u}, {0xc5deu, 4u, 5u, 1u},
    {0xc5e2u, 1u, 2u, 0u}, {0xc5e3u, 3u, 6u, 2u},
    {0xc5e6u, 3u, 4u, 1u}
};
static const FixedSpanOpcode message_format_line_done[] = {
    {0xc5e9u, 2u, 2u, 0u}, {0xc5ebu, 2u, 2u, 0u},
    {0xc5edu, 1u, 2u, 0u}, {0xc5eeu, 2u, 3u, 0u},
    {0xc5bbu, 3u, 5u, 1u}
};
static const FixedSpanOpcode message_format_end_padding[] = {
    {0xc5fdu, 2u, 2u, 0u}, {0xc5ffu, 2u, 3u, 0u},
    {0xc5f0u, 2u, 2u, 0u}, {0xc5f2u, 4u, 5u, 1u},
    {0xc5f6u, 1u, 2u, 0u}, {0xc5f7u, 3u, 6u, 2u},
    {0xc5fau, 3u, 4u, 1u}
};
static const FixedSpanOpcode message_format_restore[] = {
    {0xc5fdu, 2u, 2u, 0u}, {0xc5ffu, 2u, 2u, 0u},
    {0xc601u, 1u, 2u, 0u}, {0xc602u, 4u, 5u, 1u},
    {0xc606u, 2u, 3u, 0u}, {0xc608u, 1u, 5u, 2u},
    {0xc609u, 1u, 5u, 2u}, {0xc60au, 1u, 5u, 2u},
    {0xc60bu, 1u, 4u, 1u}, {0xc60cu, 1u, 4u, 1u}
};

static void SetMessageFormatSpan(FixedSpanClock *clock,
    const FixedSpanOpcode *timing, unsigned count) {
    assert(clock->index == clock->count && !clock->remaining);
    clock->timing = timing;
    clock->count = count;
    clock->index = 0u;
}

static uint8_t MessageFormatRead(void *context, uint32_t address) {
    FixedSpanClock *clock = context;
    BeginFixedSpanOpcode(clock);
    const uint16_t source = clock->timing[clock->index].pc;
    const uint8_t value = FixedSpanRead(clock, address);
#define MESSAGE_FORMAT_SPAN(name) \
    SetMessageFormatSpan(clock, message_format_##name, \
        sizeof message_format_##name / sizeof(FixedSpanOpcode))
    if (source == 0xc5bbu) {
        if (!value) {
            MESSAGE_FORMAT_SPAN(end);
        } else if (value == 0x0au) {
            MESSAGE_FORMAT_SPAN(newline);
        } else if (value < 0x10u) {
            MESSAGE_FORMAT_SPAN(control);
        } else {
            MESSAGE_FORMAT_SPAN(character);
        }
    } else if (source == 0xc5ceu) {
        MESSAGE_FORMAT_SPAN(argument);
    } else if (source == 0xc5e6u) {
        if (value == 18u) {
            MESSAGE_FORMAT_SPAN(line_done);
        } else {
            MESSAGE_FORMAT_SPAN(line_padding);
        }
    } else if (source == 0xc5fau) {
        if (value == 36u) {
            MESSAGE_FORMAT_SPAN(restore);
        } else {
            MESSAGE_FORMAT_SPAN(end_padding);
        }
    }
#undef MESSAGE_FORMAT_SPAN
    return value;
}

static bool MessageFormatSourceSupported(const CpuState *cpu) {
    if ((cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        cpu->Y < 0x2000u || cpu->Y > 0xf000u - MESSAGE_FORMAT_SOURCE_BYTES)
        return false;
    const uint8_t *source = cpu->ram + (cpu->DB - 0x7eu) * 65536u + cpu->Y;
    unsigned columns = 0u;
    for (unsigned index = 0u; index < MESSAGE_FORMAT_SOURCE_BYTES;) {
        const uint8_t value = source[index++];
        if (!value)
            return true;
        if (value == 0x0au) {
            if (columns > 18u)
                return false;
            columns = 18u;
        } else {
            if (value < 0x10u && ++index > MESSAGE_FORMAT_SOURCE_BYTES)
                return false;
            if (++columns > 36u)
                return false;
        }
    }
    return false;
}

static bool MessageFormatClockSupported(const CpuState *cpu) {
    if (cpu->m_flag != 1u || cpu->x_flag || cpu->host_return_valid > 3u ||
        (cpu->host_return_valid && cpu->host_return_valid != 3u) ||
        (!Lufia2DecompFrameReturnCpuReady() &&
         !Lufia2DecompFramePairedCallReady(cpu, 0x85c5b5u)) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - MESSAGE_FORMAT_CLOCK_ROOM ||
        !MessageFitsVblank(cpu, 0x85c5b5u, 0x85c60eu, 0x1ff4u, false, MESSAGE_FORMAT_CLOCK_ROOM))
        return false;
    return MessageFormatSourceSupported(cpu);
}

RecompReturn Lufia2TimedMessageFormat(CpuState *cpu) {
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    if (!MessageFormatClockSupported(cpu))
        return Lufia2BridgeFallback(cpu, &frame, 0x85c5b5u);
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x850000u;
    clock.timing = message_format_setup;
    clock.count = sizeof message_format_setup / sizeof(FixedSpanOpcode);
    const Lufia2Memory memory = {MessageFormatRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleFormatResourceMessage(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x85c60du);
    assert(clock.timing == message_format_restore &&
        clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedLongCall(cpu, NULL, result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_FIXED_MESSAGE_WAITS)
enum { FIXED_MESSAGE_CLOCK_ROOM = 256u };

static const FixedSpanOpcode fixed_message_first_message[] = {
    {0xad96u, 3u, 3u, 0u}, {0xad99u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_first_display[] = {
    {0xad9du, 3u, 3u, 0u}, {0xada0u, 3u, 5u, 2u},
    {0xada3u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_first_wait[] = {
    {0xada7u, 2u, 2u, 0u}, {0xada9u, 1u, 3u, 1u},
    {0xadaau, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_first_input[] = {
    {0xadaeu, 2u, 2u, 0u}, {0xadb0u, 4u, 5u, 1u},
    {0xadb4u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_first_done[] = {
    {0xadb8u, 1u, 4u, 1u}, {0xadb9u, 1u, 2u, 0u},
    {0xadbau, 2u, 2u, 0u}, {0xadbcu, 2u, 3u, 0u}
};

static const FixedSpanOpcode fixed_message_first_repeat[] = {
    {0xadb8u, 1u, 4u, 1u}, {0xadb9u, 1u, 2u, 0u},
    {0xadbau, 2u, 3u, 0u}, {0xadd5u, 1u, 3u, 1u},
    {0xadd6u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_repeat_input[] = {
    {0xaddau, 2u, 2u, 0u}, {0xaddcu, 4u, 5u, 1u},
    {0xade0u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_repeat_wait[] = {
    {0xade4u, 1u, 4u, 1u}, {0xade5u, 1u, 2u, 0u},
    {0xade6u, 2u, 3u, 0u}, {0xadd5u, 1u, 3u, 1u},
    {0xadd6u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_repeat_done[] = {
    {0xade4u, 1u, 4u, 1u}, {0xade5u, 1u, 2u, 0u},
    {0xade6u, 2u, 2u, 0u}, {0xade8u, 3u, 3u, 0u},
    {0xadebu, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_second_display[] = {
    {0xadefu, 3u, 3u, 0u}, {0xadf2u, 3u, 5u, 2u},
    {0xadf5u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_second_wait[] = {
    {0xadf9u, 2u, 2u, 0u}, {0xadfbu, 1u, 3u, 1u},
    {0xadfcu, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_second_input[] = {
    {0xae00u, 2u, 2u, 0u}, {0xae02u, 4u, 5u, 1u},
    {0xae06u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_second_repeat[] = {
    {0xae0au, 1u, 4u, 1u}, {0xae0bu, 1u, 2u, 0u},
    {0xae0cu, 2u, 3u, 0u}, {0xadfbu, 1u, 3u, 1u},
    {0xadfcu, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_second_done[] = {
    {0xae0au, 1u, 4u, 1u}, {0xae0bu, 1u, 2u, 0u},
    {0xae0cu, 2u, 2u, 0u}
};

static const FixedSpanOpcode fixed_message_single_message[] = {
    {0xaeeau, 3u, 3u, 0u}, {0xaeedu, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_single_display[] = {
    {0xaef1u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_single_wait[] = {
    {0xaef5u, 2u, 2u, 0u}, {0xaef7u, 1u, 3u, 1u},
    {0xaef8u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_single_input[] = {
    {0xaefcu, 2u, 2u, 0u}, {0xaefeu, 4u, 5u, 1u},
    {0xaf02u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_single_repeat[] = {
    {0xaf06u, 1u, 4u, 1u}, {0xaf07u, 1u, 2u, 0u},
    {0xaf08u, 2u, 3u, 0u}, {0xaef7u, 1u, 3u, 1u},
    {0xaef8u, 4u, 8u, 3u}
};

static const FixedSpanOpcode fixed_message_single_done[] = {
    {0xaf06u, 1u, 4u, 1u}, {0xaf07u, 1u, 2u, 0u},
    {0xaf08u, 2u, 2u, 0u}, {0xaf0au, 2u, 3u, 0u}
};

typedef struct FixedMessageWaitClock {
    FixedSpanClock span;
    ActorPushedCall call;
    uint32_t entry;
    uint32_t return_pc;
} FixedMessageWaitClock;

static bool FixedMessageClockSupported(const CpuState *cpu, uint32_t entry) {
    const unsigned fence = g_snes && !g_snes->hdmaBeamOff &&
        g_snes->vPos < 225u ? LUFIA2_HDMA_START_POSITION : LUFIA2_SCANLINE_CLOCKS;
    if (cpu->D || cpu->_flag_D || cpu->DB != 0x97u || cpu->x_flag ||
        cpu->m_flag != 1u || cpu->host_return_valid != 3u || cpu->S < 0x1f20u ||
        (!Lufia2DecompFrameReturnCpuReady() &&
         !Lufia2DecompFramePairedCallReady(cpu, entry)) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - FIXED_MESSAGE_CLOCK_ROOM ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x810000u, 0x1ffbu, false,
            fence - 1u, FIXED_MESSAGE_CLOCK_ROOM) || g_snes->vPos >= 262u ||
        fence - g_snes->hPos < FIXED_MESSAGE_CLOCK_ROOM)
        return false;
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareFixedMessageClock(FixedMessageWaitClock *clock, uint32_t landing) {
    CpuState *cpu = clock->call.cpu;
    if (!FixedMessageClockSupported(cpu, clock->entry))
        return false;
    const bool expires = cpu->ram[cpu->S + 1u] == 1u;
    const FixedSpanOpcode *timing = NULL;
    unsigned count = 0u;
    clock->return_pc = 0u;
#define FIXED_MESSAGE_PLAN(name) \
    timing = fixed_message_##name; \
    count = sizeof fixed_message_##name / sizeof(FixedSpanOpcode)
    switch (landing) {
    case 0x81ad96u: FIXED_MESSAGE_PLAN(first_message); break;
    case 0x81ad9du: FIXED_MESSAGE_PLAN(first_display); break;
    case 0x81ada7u: FIXED_MESSAGE_PLAN(first_wait); break;
    case 0x81adaeu: FIXED_MESSAGE_PLAN(first_input); break;
    case 0x81adb8u:
        if (expires) {
            FIXED_MESSAGE_PLAN(first_done);
            clock->return_pc = 0x81ae0eu;
        } else {
            FIXED_MESSAGE_PLAN(first_repeat);
        }
        break;
    case 0x81addau: FIXED_MESSAGE_PLAN(repeat_input); break;
    case 0x81ade4u:
        if (expires) {
            FIXED_MESSAGE_PLAN(repeat_done);
        } else {
            FIXED_MESSAGE_PLAN(repeat_wait);
        }
        break;
    case 0x81adefu: FIXED_MESSAGE_PLAN(second_display); break;
    case 0x81adf9u: FIXED_MESSAGE_PLAN(second_wait); break;
    case 0x81ae00u: FIXED_MESSAGE_PLAN(second_input); break;
    case 0x81ae0au:
        if (expires) {
            FIXED_MESSAGE_PLAN(second_done);
            clock->return_pc = 0x81ae0eu;
        } else {
            FIXED_MESSAGE_PLAN(second_repeat);
        }
        break;
    case 0x81aeeau: FIXED_MESSAGE_PLAN(single_message); break;
    case 0x81aef1u: FIXED_MESSAGE_PLAN(single_display); break;
    case 0x81aef5u: FIXED_MESSAGE_PLAN(single_wait); break;
    case 0x81aefcu: FIXED_MESSAGE_PLAN(single_input); break;
    case 0x81af06u:
        if (expires) {
            FIXED_MESSAGE_PLAN(single_done);
            clock->return_pc = 0x81af36u;
        } else {
            FIXED_MESSAGE_PLAN(single_repeat);
        }
        break;
    default: return false;
    }
#undef FIXED_MESSAGE_PLAN
    uint32_t first = landing, end = clock->return_pc ? clock->return_pc + 1u : landing;
    for (unsigned i = 0u; i < count; ++i) {
        const uint32_t pc = 0x810000u | timing[i].pc;
        if (pc < first) first = pc;
        if (pc + timing[i].fetched > end) end = pc + timing[i].fetched;
    }
    if (!Lufia2DecompFrameRangeQuiet(first, end))
        return false;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x810000u;
    clock->span.timing = timing;
    clock->span.count = count;
    return true;
}

static uint8_t FixedMessageChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    FixedMessageWaitClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    assert(frame_size == 3u &&
        (0x810000u | clock->span.timing[clock->span.count - 1u].pc) == site);
    /* Inherit readiness only across the accepted parent span. */
    bool copied = false;
    if (target == 0x8594e7u) {
        CpuState *cpu = clock->call.cpu;
        Lufia2BridgeStoreCpuState(cpu, state);
        cpu->PB = 0x85u;
        if (MessageCopyClockSupported(cpu, true)) {
            const RecompReturn result = RunTimedMessageCopy(cpu);
            assert(result == RECOMP_RETURN_NORMAL);
            (void)result;
            Lufia2BridgeLoadCpuState(cpu, state);
            copied = true;
        }
    }
    if (!copied &&
        !Lufia2BridgeEffectEngineChild(&clock->call, state, target, site, frame_size))
        return 0u;
    if (PrepareFixedMessageClock(clock, site + 4u))
        return 1u;
    const RecompReturn result = interp_tier_dispatch_tail(clock->call.cpu,
        site + 4u, site, clock->call.frame.entry_s, clock->call.frame.hrv);
    clock->call.unwound = (RecompReturn)((int)result + 1);
    return 0u;
}

RecompReturn Lufia2TimedFixedMessageWait(CpuState *cpu, uint32_t entry) {
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    FixedMessageWaitClock clock = {0};
    clock.entry = entry;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!PrepareFixedMessageClock(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    frame = MessageCallerFrame(cpu);
    clock.call.frame = frame;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = entry == 0x81ad96u
        ? Lufia2BattleRepeatFixedMessage(&memory, &state, FixedMessageChild, &clock)
        : Lufia2BattleDisplayFixedMessage(&memory, &state, FixedMessageChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY) {
        unsigned end = clock.span.index;
        while (end < clock.span.count &&
            (0x810000u | clock.span.timing[end].pc) != result.pc)
            ++end;
        assert(end < clock.span.count);
        clock.span.count = end;
    }
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc,
            frame.entry_s, frame.hrv);
    assert(clock.return_pc == result.pc);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}
#endif
#endif
