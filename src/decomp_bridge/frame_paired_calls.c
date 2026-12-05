#include "frame_paired_calls.h"
#include "frame_return_host.h"
#include "frame_returns.h"

#include <assert.h>

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS)
#include "common_rtl.h"
#endif

extern uint64_t g_interp_bridge_write_epoch;

static unsigned FramePairedFieldBudget(uint32_t entry) {
    entry &= 0x7fffffu;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS)
    if (entry == 0x01b5a3u && !rtl_apu_extended_frame_timing())
        return LUFIA2_BATTLE_FIXED_OAM_OPCODE_BUDGET;
    if (entry == 0x01be58u && !rtl_apu_extended_frame_timing())
        return LUFIA2_BATTLE_FIXED_TILE_OPCODE_BUDGET;
    if (entry == 0x01b705u && !rtl_apu_extended_frame_timing())
        return LUFIA2_BATTLE_FIXED_OAM_APPEND_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_ITEM_REGION_CLOCK)
    if (entry == 0x0eb63bu)
        return LUFIA2_FIELD_ITEM_REGION_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_VEHICLE_TERRAIN)
    if (entry == 0x0ebbafu)
        return LUFIA2_FIELD_VEHICLE_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_MAP_CLOCK)
    if (entry == 0x03ab4fu || entry == 0x03c0efu || entry == 0x03fb71u ||
        entry == 0x03f9d4u || entry == 0x03f9f7u)
        return LUFIA2_FIELD_MAP_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_TICK_CLOCK)
    if (entry == 0x009c72u)
        return LUFIA2_FIELD_CALL_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_CHILD_CLOCK)
    if (entry == 0x048000u)
        return LUFIA2_FIELD_EFFECT_OPCODES + 1u;
    if (entry == 0x00c21au)
        return LUFIA2_FIELD_TIMER_MAX_OPCODES + 1u;
#endif
#if defined(LUFIA2_HAVE_NATIVE_EVENT_SLOT_CLOCK)
    if (entry == 0x00cbaeu)
        return LUFIA2_EVENT_SLOT_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_IDLE_CLOCK)
    if (entry == 0x0380cdu)
        return LUFIA2_FIELD_IDLE_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_STAIR_CLOCK)
    if (entry == 0x03b66eu)
        return LUFIA2_FIELD_STAIR_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_RECTANGLE_CLOCK)
    if (entry == 0x03b711u || entry == 0x03b747u || entry == 0x03b882u)
        return LUFIA2_FIELD_RECTANGLE_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_TRIGGER_CLOCK)
    if (entry == 0x0381c6u)
        return LUFIA2_FIELD_TRIGGER_OPCODE_BUDGET;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REQUEST_CLOCK)
    if (entry == 0x0383a0u || entry == 0x038103u)
        return LUFIA2_FIELD_REQUEST_OPCODE_BUDGET;
#endif
    return 0u;
}

bool FramePairedActionCopyBlocked(uint32_t entry, bool automatic,
    bool observed, long opcodes_left) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS)
    entry &= 0x7fffffu;
    if (entry == 0x05cd8cu || entry == 0x05cd9bu) {
        /* The caller JSL and all 546 instructions in the copy must fit. */
        return !automatic || observed || opcodes_left < 547;
    }
#else
    (void)entry;
    (void)automatic;
    (void)observed;
    (void)opcodes_left;
#endif
    return false;
}

bool FramePairedCallBlocked(uint32_t entry, bool interrupt_owner,
    bool auto_quiescent, bool observed, long opcodes_left) {
    const unsigned field_budget = FramePairedFieldBudget(entry);
    if (field_budget)
        return interrupt_owner || observed || opcodes_left < (long)field_budget;
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
    if ((entry & 0x7fffffu) == 0x0087a7u)
        return !interrupt_owner || auto_quiescent || observed || opcodes_left < 128;
    if ((entry & 0x7fffffu) == 0x0087fcu || (entry & 0x7fffffu) == 0x00882eu ||
        (entry & 0x7fffffu) == 0x00884fu)
        return !interrupt_owner || auto_quiescent || observed || opcodes_left < 16;
    if ((entry & 0x7fffffu) == 0x0086c1u)
        return !interrupt_owner || auto_quiescent || observed || opcodes_left < 32;
#endif
    return (entry & 0x7fffffu) == 0x008703u &&
        (!interrupt_owner || auto_quiescent || observed || opcodes_left < 512);
#else
    (void)entry;
    (void)interrupt_owner;
    (void)auto_quiescent;
    (void)observed;
    (void)opcodes_left;
    return false;
#endif
}

bool FramePairedBattleCall(uint32_t entry) {
    entry &= 0x7fffffu;
#if defined(LUFIA2_HAVE_NATIVE_SECOND_BATTLER_STAT)
    if (entry == 0x05c07cu)
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FILLED_WINDOWS)
    if (entry == 0x01e38fu || entry == 0x01e3aeu || entry == 0x01e3cdu ||
        entry == 0x01e7d2u)
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS)
    return entry == 0x05ccceu || entry == 0x05cce3u || entry == 0x05ccf8u ||
        entry == 0x05cd8cu || entry == 0x05cd9bu ||
        entry == 0x05cdfau || entry == 0x05cdaau || entry == 0x05cdd0u ||
        entry == 0x01b5a3u || entry == 0x01b5c4u ||
        entry == 0x01b705u || entry == 0x01be58u ||
        entry == 0x00834cu || entry == 0x008378u || entry == 0x01e808u ||
        entry == 0x01e542u || entry == 0x01e570u || entry == 0x01e503u ||
        entry == 0x01e2afu || entry == 0x01e2c8u || entry == 0x01e308u ||
        entry == 0x01e1b5u || entry == 0x01d081u;
#else
    (void)entry;
    return false;
#endif
}

bool FramePairedCallTracks(uint32_t entry) {
    entry &= 0x7fffffu;
    if (FramePairedFieldBudget(entry))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
    if (entry == 0x0086c1u || entry == 0x0087a7u || entry == 0x0087fcu ||
        entry == 0x00882eu || entry == 0x00884fu)
        return true;
#endif
    if (entry == 0x008703u)
        return true;
#endif
    return lufia2_paired_call_host.context->cpu || FramePairedBattleCall(entry) || entry == 0x0594e7u ||
        entry == 0x01ad96u || entry == 0x01aeeau || entry == 0x05c5b5u || entry == 0x008866u ||
        entry == 0x008af7u || entry == 0x02f4d7u || entry == 0x02a00fu ||
        entry == 0x02f46cu || entry == 0x02f6bcu || entry == 0x05eb5fu ||
        entry == 0x039d57u || entry == 0x01f3e4u || entry == 0x03fec4u || entry == 0x01e7a6u;
}

bool Lufia2DecompFramePairedCallReady(const struct CpuState *cpu, uint32_t entry) {
    const FramePairedCallContext *call = lufia2_paired_call_host.context;
    if (!cpu || call->cpu != cpu ||
        call->entry != (entry & 0x7fffffu) || call->blocked)
        return false;
    if (FramePairedFieldBudget(entry))
        return call->steps && call->write_epoch &&
            call->dynamic_epoch;
    return true;
}

uint32_t Lufia2DecompFramePairedReturnPc(const struct CpuState *cpu, uint32_t entry) {
    return Lufia2DecompFramePairedCallReady(cpu, entry)
        ? *lufia2_paired_call_host.return_pc : UINT32_MAX;
}

void Lufia2DecompFramePairedAccountSpan(const CpuState *cpu, uint32_t entry,
    unsigned count, unsigned progress_mask) {
    const FramePairedCallContext *call = lufia2_paired_call_host.context;
    assert(Lufia2DecompFramePairedCallReady(cpu, entry) && count && count <= 32u);
    assert(call->steps && call->write_epoch &&
        call->dynamic_epoch);
    /* Preserve the owning interpreter's checkpoint before a child can yield. */
    *call->steps += (long)count;
    if (*lufia2_frame_return_host.auto_quiescent) {
        for (unsigned opcode = 0u; opcode < count && progress_mask;
             ++opcode, progress_mask >>= 1u)
            if (progress_mask & 1u)
                *call->steps = (long)(count - opcode - 1u);
        *call->write_epoch = g_interp_bridge_write_epoch;
        *call->dynamic_epoch = *lufia2_frame_return_host.dynamic_progress_epoch;
    }
}

int Lufia2DecompFramePairedFieldChild(CpuState *cpu, uint32_t target,
    uint32_t site, uint8_t frame_size, uint32_t *return_pc) {
    _Static_assert(LUFIA2_FIELD_TICK_OPCODES + LUFIA2_FIELD_EFFECT_OPCODES +
        LUFIA2_FIELD_TIMER_MAX_OPCODES + 1u <= LUFIA2_FIELD_CALL_OPCODE_BUDGET,
        "review composed field opcode budget");
    _Static_assert(LUFIA2_FIELD_TRIGGER_OWN_OPCODES + LUFIA2_EVENT_SLOT_OPCODE_BUDGET +
        LUFIA2_FIELD_IDLE_OPCODE_BUDGET + 1u <= LUFIA2_FIELD_TRIGGER_OPCODE_BUDGET,
        "review composed field trigger budget");
    const bool effects = site == 0x809c72u && target == 0x848000u && frame_size == 3u;
    const bool timer = site == 0x809c76u && target == 0x80c21au && frame_size == 2u;
    const bool event_timer = site == 0x8381cbu && target == 0x80cbaeu && frame_size == 3u;
    const bool idle = site == 0x8381d8u && target == 0x8380cdu && frame_size == 2u;
    const bool trigger = event_timer || idle;
    const uint32_t parent = trigger ? 0x8381c6u : 0x809c72u;
    const uint32_t caller_return = trigger ? 0x83808fu : 0x838077u;
    if ((!effects && !timer && !trigger) ||
        !Lufia2DecompFramePairedCallReady(cpu, parent) ||
        *lufia2_paired_call_host.return_pc != caller_return)
        return (int)cpu_dispatch_call_pc_pushed(cpu, target, site, frame_size, return_pc);
    FramePairedCallContext *call = lufia2_paired_call_host.context;
    const FramePairedCallContext previous = *call;
    const uint32_t previous_return = *lufia2_paired_call_host.return_pc;
    const int previous_auto = *lufia2_paired_call_host.auto_quiescent;
    /* Each certified parent reserves its complete bounded call tree. */
    const unsigned preceding_opcodes = event_timer ? 4u : idle
        ? 9u + LUFIA2_EVENT_SLOT_OPCODE_BUDGET
        : effects ? 1u : LUFIA2_FIELD_EFFECT_OPCODES + 2u;
    const unsigned parent_budget = trigger
        ? LUFIA2_FIELD_TRIGGER_OPCODE_BUDGET : LUFIA2_FIELD_CALL_OPCODE_BUDGET;
    call->entry = target & 0x7fffffu;
    call->blocked = FramePairedCallBlocked(target, false,
        previous_auto, g_interp_bridge_pc_hook || lufia2_frame_return_host.observers_active(),
        (long)(parent_budget - preceding_opcodes));
    *lufia2_paired_call_host.return_pc = site + (uint32_t)frame_size + 1u;
    const RecompReturn result = cpu_dispatch_call_pc_pushed(
        cpu, target, site, frame_size, return_pc);
    *call = previous;
    *lufia2_paired_call_host.return_pc = previous_return;
    *lufia2_paired_call_host.auto_quiescent = previous_auto;
    return (int)result;
}
