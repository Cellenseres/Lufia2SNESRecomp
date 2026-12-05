#ifndef LUFIA2_SHOP_MENU_RESUME_H
#define LUFIA2_SHOP_MENU_RESUME_H

#include "cpu_state.h"

typedef bool (*ShopMenuWait)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

bool Lufia2ResumeShopQuantity(ShopMenuWait resume_wait, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeShopChoice(ShopMenuWait resume_wait, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
