#include "frame_return_host.h"
#include "frame_returns.h"
#include "snes/snes.h"

extern Snes *g_snes;

bool Lufia2DecompFrameRangeAllows(uint32_t first, uint32_t end,
    bool (*owned)(uint32_t, void (*)(struct CpuState *, uint32_t))) {
    if (g_interp_bridge_pc_hook || lufia2_frame_return_host.observers_active())
        return false;
    first &= 0x7fffffu;
    end &= 0x7fffffu;
    if (first >= end || end - first > 256u ||
        (first >> 16) != ((end - 1u) >> 16))
        return false;
    for (unsigned page = first >> 8; page <= ((end - 1u) >> 8); ++page) {
        for (unsigned link = lufia2_frame_return_host.page_heads[page]; link;
             link = lufia2_frame_return_host.next_slot[link - 1u]) {
            const uint32_t pc = lufia2_frame_return_host.hooks[link - 1u].pc24;
            if (pc >= first && pc < end &&
                (!owned || !owned(0x800000u | pc, lufia2_frame_return_host.hooks[link - 1u].hook)))
                return false;
        }
    }
    return true;
}

bool Lufia2DecompFrameRangeQuiet(uint32_t first, uint32_t end) {
    return Lufia2DecompFrameRangeAllows(first, end, NULL);
}

static unsigned FrameSpanHookBudget(uint32_t first, uint32_t end,
    void (*owner)(CpuState *, uint32_t), bool allow_internal) {
    if ((allow_internal && g_interp_bridge_pc_hook) ||
        !*lufia2_frame_return_host.batch_allowed || *lufia2_frame_return_host.bus_timing_active ||
        !owner || !*lufia2_frame_return_host.poll_opcode_budget ||
        *lufia2_frame_return_host.poll_opcode_budget > LUFIA2_FRAME_POLL_MAX_OPCODES ||
        lufia2_frame_return_host.observers_active() || *lufia2_frame_return_host.continuous_read_epoch >
            UINT64_MAX - 8u * *lufia2_frame_return_host.poll_opcode_budget)
        return 0u;
    first &= 0x7fffffu;
    end &= 0x7fffffu;
    if (first >= end || end - first > 256u)
        return 0u;
    bool found = false;
    for (unsigned page = first >> 8; page <= ((end - 1u) >> 8); ++page) {
        for (unsigned link = lufia2_frame_return_host.page_heads[page]; link;
             link = lufia2_frame_return_host.next_slot[link - 1u]) {
            const unsigned slot = link - 1u;
            const uint32_t pc = lufia2_frame_return_host.hooks[slot].pc24;
            if (pc < first || pc >= end)
                continue;
            if ((!allow_internal && pc != first) ||
                lufia2_frame_return_host.hooks[slot].hook != owner)
                return 0u;
            found |= pc == first;
        }
    }
    return found ? *lufia2_frame_return_host.poll_opcode_budget : 0u;
}

unsigned Lufia2DecompFrameSpanBudget(uint32_t first, uint32_t end,
    void (*owner)(CpuState *, uint32_t)) {
    return FrameSpanHookBudget(first, end, owner, false);
}

unsigned Lufia2DecompFrameOwnedSpanBudget(uint32_t first, uint32_t end,
    void (*owner)(CpuState *, uint32_t)) {
    return FrameSpanHookBudget(first, end, owner, true);
}

/* No opcode hook/observer may be bypassed by a native pair. Every CMP
 * advances the continuous-read epoch, so omitted intermediate ring entries
 * cannot match later states. Admission excludes the epoch-wrap boundary. */
bool Lufia2DecompFramePollBatchSupported(uint32_t entry) {
    if (!*lufia2_frame_return_host.batch_allowed || *lufia2_frame_return_host.bus_timing_active ||
        *lufia2_frame_return_host.continuous_read_epoch > UINT64_MAX - LUFIA2_FRAME_POLL_MAX_OPCODES ||
        lufia2_frame_return_host.observers_active()) return false;
    /* The setter replaces an existing normalized PC in place. Cached slots
     * remain valid only while BOTH current keys and callbacks still match;
     * clearing/rebuilding the table is therefore safe without live pointers. */
    typedef struct PairSlots { uint32_t key; int slot[2]; bool valid; } PairSlots;
    static PairSlots cache[4];
    const uint32_t normalized = entry & 0x7fffffu;
    PairSlots *const saved = cache + ((normalized ^ (normalized >> 8)) & 3u);
    if (saved->valid && saved->key == normalized) {
        bool current = true;
        for (unsigned part = 0; part < 2u; ++part) {
            const int slot = saved->slot[part];
            if (slot < 0 || slot >= *lufia2_frame_return_host.hook_count ||
                lufia2_frame_return_host.hooks[slot].pc24 != ((normalized + part * 2u) & 0x7fffffu)) {
                current = false; break;
            }
        }
        if (current)
            return Lufia2DecompFramePollHookIsNative(lufia2_frame_return_host.hooks[saved->slot[0]].hook) &&
                Lufia2DecompFramePollHookIsNative(lufia2_frame_return_host.hooks[saved->slot[1]].hook);
    }
    saved->valid = false;
    saved->key = normalized;
    for (unsigned part = 0; part < 2u; ++part) {
        const uint32_t key = (entry + part * 2u) & 0x7fffffu;
        bool native = false;
        for (int slot = (int)lufia2_frame_return_host.page_heads[key >> 8] - 1; slot >= 0;
             slot = (int)lufia2_frame_return_host.next_slot[slot] - 1) {
            if (lufia2_frame_return_host.hooks[slot].pc24 == key) {
                native = Lufia2DecompFramePollHookIsNative(lufia2_frame_return_host.hooks[slot].hook);
                saved->slot[part] = slot;
                break;
            }
        }
        if (!native) return false;
    }
    saved->valid = true;
    return true;
}

/* Only an observer-free native poll may fold its pure LoROM opcode bytes.
 * There is no intervening clock or device work;
 * Fetched bytes are discarded; the last supplies the final bus latches.
 * Data reads and every opcode's clock accounting stay on the original path.
 * No pointer is retained past this call, and mapper/allocation/timing refusal
 * leaves every latch untouched for the ordinary fetch callbacks. */
bool Lufia2DecompPollFetchOpcode(CpuState *cpu, uint32_t pc, uint32_t fetched) {
    if (fetched < 1u || fetched > 4u || (pc & 0xff000000u) ||
        !*lufia2_frame_return_host.batch_allowed || *lufia2_frame_return_host.bus_timing_active ||
        lufia2_frame_return_host.observers_active() || !g_snes ||
        !g_snes->cart || g_snes->cart->type != CART_LOROM ||
        (pc & 0xffffu) < 0x8000u || (pc & 0xffffu) > 0x10000u - fetched ||
        ((pc >> 16) & 0x7fu) >= 0x40u)
        return false;
    Cart *cart = g_snes->cart;
    const uint32_t offset = (((pc >> 16) & 0x7fu) << 15) | (pc & 0x7fffu);
    if (!cart->rom || offset >= cart->romSize || cart->romSize - offset < fetched)
        return false;
    cpu->open_bus = cart->rom[offset + fetched - 1u];
    cart->cpuBusAddress = (pc + fetched - 1u) & 0xffffffu;
    return true;
}
