#ifndef LUFIA2_FIELD_SCENE_HOOKS_H
#define LUFIA2_FIELD_SCENE_HOOKS_H

#include "snes/interp_bridge.h"

struct FixedSpanOpcode;
void Lufia2FieldFramePrepareHook(CpuState *cpu, uint32_t entry);
unsigned Lufia2PlanFieldRegionClocks(const CpuState *cpu, uint32_t entry,
    struct FixedSpanOpcode *plan);
void Lufia2FieldRegionPhaseHook(CpuState *cpu, uint32_t entry);
void Lufia2FieldTriggerFrontHook(CpuState *cpu, uint32_t entry);
bool Lufia2DecompFieldRebuildHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2FieldActorStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2FieldActorStepHook(CpuState *cpu, uint32_t entry);
void Lufia2SceneClaimStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2SceneObjectHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2SceneObjectStepHook(CpuState *cpu, uint32_t entry);
void Lufia2SceneSlotResetHook(CpuState *cpu, uint32_t entry);
bool Lufia2DecompSceneClaimStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompSceneSlotResetHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

void Lufia2PlayerStepHook(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedFieldMap(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedItemRegion(CpuState *cpu);
void Lufia2VehicleTerrainHook(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedVehicleTerrain(CpuState *cpu);
bool Lufia2VehicleTerrainHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2EventTimerStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2EventTimerStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif
