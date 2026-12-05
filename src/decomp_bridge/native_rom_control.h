#ifndef LUFIA2_NATIVE_ROM_CONTROL_H
#define LUFIA2_NATIVE_ROM_CONTROL_H

#include "snes/interp816.h"

bool Lufia2DecompIsImmediateDataOpcode(uint8_t opcode);
bool Lufia2DecompIsMemoryOpcode(uint8_t opcode);
bool Lufia2DecompIsRegisterOrStackOpcode(uint8_t opcode);
bool Lufia2DecompIsNmiRomOpcode(uint8_t opcode);
int Lufia2DecompRunNativeRomControl(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunRomBreakBoundary(Interp816 *registers, uint32_t pc);
int Lufia2DecompRunAdditionalRomOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunStackOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
bool Lufia2DecompIsRamBlockMove(uint32_t pc);
bool Lufia2DecompIsDirectPageOpcode(uint8_t opcode);
uint8_t Lufia2DecompMemoryReadOperation(uint8_t opcode);
uint32_t Lufia2DecompMemoryOperandAddress(const Interp816 *registers, unsigned operand, bool direct_page, bool long_address, unsigned index);
int Lufia2DecompRunBlockMove(Interp816 *registers, uint32_t pc, uint8_t opcode);
bool Lufia2DecompRunTransferOrFlags(Interp816 *registers, uint8_t opcode);
int Lufia2DecompRunRomCall(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunIndirectControlOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
bool Lufia2DecompNeedsTimedCall(uint32_t site, uint32_t target, const Interp816 *registers);
int Lufia2DecompRunAotCallSite(Interp816 *registers, uint32_t pc, uint8_t opcode);

static inline uint32_t Lufia2DecompStackLongReturn(const uint8_t *bytes) {
    return bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16;
}

#endif
