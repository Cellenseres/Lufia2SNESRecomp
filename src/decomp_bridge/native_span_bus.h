#ifndef LUFIA2_NATIVE_SPAN_BUS_H
#define LUFIA2_NATIVE_SPAN_BUS_H

#include "snes/cart.h"
#include "snes/interp816.h"

struct CpuState;

void Lufia2DecompApplyOperand(Interp816 *registers, uint8_t opcode,
    uint16_t value, bool byte_operand);
uint16_t Lufia2DecompReadData(Interp816 *registers, uint32_t low, uint32_t high, bool wide);
void Lufia2DecompWriteData(Interp816 *registers, uint32_t low, uint32_t high,
    uint16_t value, bool wide);
void Lufia2DecompModifyWram(Interp816 *registers, uint8_t opcode,
    uint32_t low, uint32_t high, bool wide);
const Cart *Lufia2DecompPlainRomOpcode(const Interp816 *registers, uint32_t pc,
    uint8_t opcode, unsigned length, unsigned *rom_offset);
bool Lufia2DecompIsWramByte(uint32_t address);
bool Lufia2DecompIsDecompressSourceByte(const Cart *cart, uint32_t address);
int Lufia2DecompRunDirectCallWithWidths(
    Interp816 *registers, uint32_t pc, uint8_t opcode, uint32_t target,
    bool long_call, bool accumulator_8_bit, bool index_8_bit);
static inline int Lufia2DecompRunDirectCall(
    Interp816 *registers, uint32_t pc, uint8_t opcode, uint32_t target, bool long_call) {
    return Lufia2DecompRunDirectCallWithWidths(registers, pc, opcode, target, long_call, true, false);
}

int Lufia2DecompRunReturn(
    Interp816 *registers, uint32_t pc, uint8_t opcode, bool long_return,
    bool accumulator_8_bit, bool allow_index_8_bit);
void Lufia2SpanFetch(Interp816 *registers, uint32_t pc, unsigned length, bool probe);
void Lufia2SpanProbeOpcode(Interp816 *registers, uint32_t pc);
void Lufia2SpanEnableWordWrites(Interp816 *registers);
bool Lufia2SpanUsesBridgeBus(const Interp816 *registers);
void Lufia2SpanFetchDirect(struct CpuState *cpu, uint32_t pc, unsigned length, unsigned speed, bool probe);

static inline void Lufia2SpanExchangeAccumulatorBytes(Interp816 *registers) {
    registers->a = (uint16_t)((registers->a >> 8) | (registers->a << 8));
    registers->n = (registers->a & 0x80u) != 0u;
    registers->z = (uint8_t)registers->a == 0u;
}

static inline bool Lufia2DecompIsLoRomDataByte(const Cart *cart, uint32_t address) {
    const unsigned bank = address >> 16;
    const unsigned offset = address & 0x7fffu;
    return bank >= 0x80u && bank <= 0xbfu && (address & 0x8000u) != 0u &&
        (bank & 0x7fu) * 0x8000u + offset < cart->romSize;
}


#endif
