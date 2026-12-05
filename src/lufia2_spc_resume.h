#ifndef LUFIA2_SPC_RESUME_H
#define LUFIA2_SPC_RESUME_H

#include <stdint.h>

struct Spc;

unsigned Lufia2SpcResumeInstruction(struct Spc *spc);

extern const uint8_t lufia2_spc_bootstrap_opcodes[0x310];
extern const uint8_t lufia2_spc_driver_opcodes[0xe30];
extern const uint8_t lufia2_spc_ipl_opcodes[0x040];

static inline uint8_t Lufia2SpcResumeOpcode(uint16_t pc) {
    if (pc >= 0x0300u && pc - 0x0300u < sizeof lufia2_spc_bootstrap_opcodes)
        return lufia2_spc_bootstrap_opcodes[pc - 0x0300u];
    if (pc >= 0x3500u && pc - 0x3500u < sizeof lufia2_spc_driver_opcodes)
        return lufia2_spc_driver_opcodes[pc - 0x3500u];
    if (pc >= 0xffc0u)
        return lufia2_spc_ipl_opcodes[pc - 0xffc0u];
    return 0u;
}

#endif
