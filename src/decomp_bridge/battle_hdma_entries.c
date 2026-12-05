#include "battle_hdma_entries.h"

#include "battle_bridge_state.h"
#include "lufia2/battle.h"

RecompReturn Lufia2DecompBridge_8192BE(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x8192beu, Lufia2BattleEffectDispatchHdmaCommand, 2u, 0x81);
}

RecompReturn Lufia2DecompBridge_85ADA8(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85ada8u, Lufia2BattleEffectBeginBackwardWave, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AE27(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85ae27u, Lufia2BattleEffectEndBackwardWave, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AE2F(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85ae2fu, Lufia2BattleEffectBeginForwardWave, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AEB1(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85aeb1u, Lufia2BattleEffectEndForwardWave, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AEB9(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85aeb9u, Lufia2BattleEffectBeginWaveFill, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AF1D(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85af1du, Lufia2BattleEffectEndWaveFill, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AF25(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85af25u, Lufia2BattleEffectBeginHdmaMode5, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AF9F(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85af9fu, Lufia2BattleEffectEndHdmaMode5, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AFA7(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85afa7u, Lufia2BattleEffectBeginHdmaMode6, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B01E(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b01eu, Lufia2BattleEffectEndHdmaMode6, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B026(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b026u, Lufia2BattleEffectBeginHdmaMode7, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B082(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b082u, Lufia2BattleEffectEndHdmaMode7, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B08A(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b08au, Lufia2BattleEffectBeginHdmaMode8, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B0FC(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b0fcu, Lufia2BattleEffectEndHdmaMode8, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B100(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b100u, Lufia2BattleEffectBeginHdmaMode9, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B16E(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b16eu, Lufia2BattleEffectEndHdmaMode9, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B172(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b172u, Lufia2BattleEffectBeginHdmaMode10, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85B1CE(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85b1ceu, Lufia2BattleEffectEndHdmaMode10, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AF5E(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85af5eu, Lufia2BattleHdmaBuildMode5);
}

RecompReturn Lufia2DecompBridge_85AFE0(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85afe0u, Lufia2BattleHdmaBuildMode6);
}

RecompReturn Lufia2DecompBridge_85B058(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85b058u, Lufia2BattleHdmaBuildMode7);
}

RecompReturn Lufia2DecompBridge_85B0C3(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85b0c3u, Lufia2BattleHdmaBuildMode8);
}

RecompReturn Lufia2DecompBridge_85B13B(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85b13bu, Lufia2BattleHdmaBuildMode9);
}

RecompReturn Lufia2DecompBridge_85B1A4(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85b1a4u, Lufia2BattleHdmaBuildMode10);
}

RecompReturn Lufia2DecompBridge_85B0F4(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85b0f4u, Lufia2BattleHdmaStopMode8);
}

RecompReturn Lufia2DecompBridge_85B166(CpuState *cpu) {
    return Lufia2RunBattleHdmaBuilder(cpu, 0x85b166u, Lufia2BattleHdmaStopMode9);
}

RecompReturn Lufia2DecompBridge_85AC16(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85ac16u, Lufia2BattleHdmaBeginTransitionMode13, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85ACDF(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85acdfu, Lufia2BattleHdmaBeginTransitionMode14, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AC79(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85ac79u, Lufia2BattleHdmaBuildTransitionMode13, 2u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85AD42(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85ad42u, Lufia2BattleHdmaBuildTransitionMode14, 2u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85A804(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85a804u, Lufia2BattleBeginPrimaryWave, 3u, BATTLE_BRIDGE_ANY_BANK);
}

RecompReturn Lufia2DecompBridge_85A8E7(CpuState *cpu) {
    return Lufia2RunBattleHdmaCommand(cpu, 0x85a8e7u, Lufia2BattleBuildPrimaryWaveTable, 2u, BATTLE_BRIDGE_ANY_BANK);
}
