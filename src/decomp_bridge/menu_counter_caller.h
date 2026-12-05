#ifndef LUFIA2_MENU_COUNTER_CALLER_H
#define LUFIA2_MENU_COUNTER_CALLER_H

#include "direct_continuation_runtime.h"

typedef bool (*MenuCounterResume)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct MenuCounterHost {
    const DirectContinuationRuntime *timing;
    MenuCounterResume counter_child;
    MenuCounterResume palette_caller;
    MenuCounterResume shop_quantity;
    bool (*world_wait_hook)(uint32_t, InterpPreOpcodeHook);
    bool (*save_wait_hook)(uint32_t, InterpPreOpcodeHook);
    MenuCounterResume palette_panel;
    MenuCounterResume status_layer;
    MenuCounterResume map_reload;
    MenuCounterResume save_layer;
    MenuCounterResume name_layer;
    MenuCounterResume name_field;
    MenuCounterResume menu_wait;
} MenuCounterHost;

bool Lufia2SaveEraseFadeCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2SaveSelectionUploadCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2EquipmentLayerCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2MenuMapReloadCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2StatusLayerCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2ResumeMenuCounterCaller(const MenuCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
