#ifndef LUFIA2_BATTLE_BRIDGE_STATE_H
#define LUFIA2_BATTLE_BRIDGE_STATE_H

#include "cpu_state.h"

typedef enum BattleBridgeWidth {
    BATTLE_BRIDGE_M0X0 = 0,
    BATTLE_BRIDGE_M1X0 = 1,
    BATTLE_BRIDGE_ANY_WIDTH = 2
} BattleBridgeWidth;

typedef enum BattleBridgeBank {
    BATTLE_BRIDGE_ANY_BANK = -1,
    BATTLE_BRIDGE_WRAM_BANK = -2,
    BATTLE_BRIDGE_REGISTER_BANK = -3
} BattleBridgeBank;

static inline int ActorBridgeBattleSupported(const CpuState *cpu, uint32_t entry,
                                      BattleBridgeWidth width, int any_dp, int db,
                                      int nonzero_mask) {
    if (cpu->emulation || cpu->_flag_D || cpu->PB != (uint8_t)(entry >> 16) ||
        (width != BATTLE_BRIDGE_ANY_WIDTH && (cpu->m_flag != width || cpu->x_flag)) ||
        (!any_dp && cpu->D != 0) || (nonzero_mask && !(cpu->A & 0xffu)))
        return 0;
    if (db >= 0)
        return cpu->DB == db;
    if (db == BATTLE_BRIDGE_ANY_BANK)
        return 1;
    /* $7E also maps low WRAM, but has no SNES register mirror. */
    return (cpu->DB & 0x7fu) < 0x40u ||
           (db == BATTLE_BRIDGE_WRAM_BANK && cpu->DB == 0x7eu);
}

#endif
