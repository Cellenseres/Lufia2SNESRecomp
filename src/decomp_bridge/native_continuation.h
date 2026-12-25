#ifndef LUFIA2_NATIVE_CONTINUATION_H
#define LUFIA2_NATIVE_CONTINUATION_H

#include "cpu_state.h"
#include "rom_code_guard.h"
#include "snes/interp816.h"
#include "snes/snes.h"

extern Snes *g_snes;
/* An entry holds an opcode plus one, or the flag and the last operand byte. */
extern const uint16_t lufia2_native_dispatch_opcodes[][0x8000u];
enum { LUFIA2_DISPATCH_OPERAND = 0x200 };

static inline unsigned Lufia2NativeDispatchEntry(uint32_t pc) {
    const unsigned bank = (pc >> 16) & 0x7fu;
    if (!(pc & 0x8000u) || (bank >= 7u && bank != 0xeu))
        return 0u;
    return lufia2_native_dispatch_opcodes[bank == 0xeu ? 7u : bank][pc & 0x7fffu];
}

typedef struct NativeCall {
    uint32_t site;
    uint32_t target;
} NativeCall;

extern const NativeCall lufia2_native_calls[];
extern const size_t lufia2_native_call_count;

/* Reports whether the JSR or JSL at site calls target. */
bool Lufia2NativeCallReaches(uint32_t site, uint32_t target);

int Lufia2RunNativeContinuation(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint64_t dynamic_epoch, uint64_t write_epoch, bool batched, unsigned step_budget, long *step_count);

/* Runs one recompiled instruction and leaves its clock accounting to the caller. */
int Lufia2RunRecompiledStep(Interp816 *registers, uint32_t pc);
int Lufia2RunRecompiledInstruction(Interp816 *registers);

static inline bool Lufia2FindNativeOpcode(const CpuState *cpu, uint32_t pc, uint8_t *opcode) {
    if (!g_snes)
        return false;
    const Cart *cart = g_snes->cart;
    if (!cart || !cart->rom || cart->type != CART_LOROM ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1 ||
        !cpu->ram || cpu->ram != g_snes->ram)
        return false;

    if (!(pc & 0x8000u)) {
        const unsigned bank = pc >> 16;
        if (bank > 0xffu || ((bank & 0x40u) && bank != 0x7eu))
            return false;
        uint8_t ram_opcode;
        switch ((uint16_t)pc) {
        case 0x0067u: case 0x006cu: ram_opcode = 0x22u; break;
        case 0x006bu: case 0x0070u: case 0x0580u: ram_opcode = 0x60u; break;
        case 0x057du: ram_opcode = 0x54u; break;
        default: return false;
        }
        if (cpu->ram[(uint16_t)pc] != ram_opcode)
            return false;
        *opcode = ram_opcode;
        return true;
    }

    const unsigned offset = ((pc >> 16) & 0x7fu) * 0x8000u + (pc & 0x7fffu);
    const unsigned code = Lufia2NativeDispatchEntry(pc);
    if (!code || (code & LUFIA2_DISPATCH_OPERAND) || offset >= cart->romSize || Lufia2CodeByteDiffers(cart, offset, code - 1u))
        return false;
    *opcode = (uint8_t)(code - 1u);
    return true;
}

#endif
