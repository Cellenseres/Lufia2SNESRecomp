#ifndef LUFIA2_MENU_FRAME_CONTINUATION_H
#define LUFIA2_MENU_FRAME_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef struct MenuSpriteFrameHost {
    bool (*panel_caller)(const CpuState *, uint16_t);
    bool (*resume_wait)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    DirectAccountedSpan batch;
} MenuSpriteFrameHost;

typedef struct MenuWindowFrameHost {
    bool (*has_hook)(uint32_t, bool (*)(uint32_t, InterpPreOpcodeHook));
    bool (*number_hook)(uint32_t, InterpPreOpcodeHook);
    Interp816WriteWordHandler write_word;
    DirectAccountedSpan batch;
} MenuWindowFrameHost;

bool Lufia2ResumeMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const MenuSpriteFrameHost *host);
bool Lufia2ResumeMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const MenuWindowFrameHost *host);
bool Lufia2ResumeMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
int Lufia2RunMenuSpriteBatch(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps);
int Lufia2RunMenuWindowStringBatch(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps);

#endif
