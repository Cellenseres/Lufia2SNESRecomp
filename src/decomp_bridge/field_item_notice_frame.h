#ifndef LUFIA2_FIELD_ITEM_NOTICE_FRAME_H
#define LUFIA2_FIELD_ITEM_NOTICE_FRAME_H

#include "native_rom_control.h"

static inline bool Lufia2ItemNoticeRecoveryFrame(const CpuState *cpu, uint16_t stack) {
    return cpu->S == stack && cpu->ram && cpu->DB == 0x7eu &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x8eb7a8u;
}

#endif
