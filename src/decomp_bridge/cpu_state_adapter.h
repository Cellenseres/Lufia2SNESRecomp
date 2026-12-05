#ifndef LUFIA2_CPU_STATE_ADAPTER_H
#define LUFIA2_CPU_STATE_ADAPTER_H

#include "cpu_state.h"
#include "lufia2/execution.h"

/* Banks that map the CPU registers and low WRAM. */
static inline bool Lufia2BridgeSystemBank(uint8_t bank) {
    return (bank & 0x7fu) < 0x40u;
}

static inline void Lufia2BridgeLoadCpuState(
    const CpuState *cpu, Lufia2CpuState *out) {
    out->accumulator = cpu->A;
    out->x = cpu->X;
    out->y = cpu->Y;
    out->stack = cpu->S;
    out->direct_page = cpu->D;
    out->data_bank = cpu->DB;
    out->program_bank = cpu->PB;
    out->carry = cpu->_flag_C;
    out->negative = cpu->_flag_N;
    out->zero = cpu->_flag_Z;
    out->accumulator_is_8_bit = cpu->m_flag;
    out->index_is_8_bit = cpu->x_flag;
    out->overflow = cpu->_flag_V;
    out->decimal = cpu->_flag_D;
    out->irq_disable = cpu->_flag_I;
}

static inline void Lufia2BridgeStoreCpuState(
    CpuState *cpu, const Lufia2CpuState *in) {
    cpu->A = in->accumulator;
    cpu->X = in->x;
    cpu->Y = in->y;
    cpu->S = in->stack;
    cpu->D = in->direct_page;
    cpu->DB = in->data_bank;
    cpu->_flag_C = in->carry;
    cpu->_flag_N = in->negative;
    cpu->_flag_Z = in->zero;
    cpu->m_flag = in->accumulator_is_8_bit;
    cpu->x_flag = in->index_is_8_bit;
    cpu->_flag_V = in->overflow;
    cpu->_flag_D = in->decimal;
    cpu->_flag_I = in->irq_disable;
    cpu_mirrors_to_p(cpu);
}

static inline uint8_t Lufia2BridgeReadByte(void *context, uint32_t address) {
    return cpu_read8(context, (uint8_t)(address >> 16), (uint16_t)address);
}

static inline void Lufia2BridgeWriteByte(void *context, uint32_t address, uint8_t value) {
    cpu_write8(context, (uint8_t)(address >> 16), (uint16_t)address, value);
}

#endif
