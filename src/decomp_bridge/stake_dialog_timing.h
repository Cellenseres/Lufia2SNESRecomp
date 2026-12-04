#ifndef LUFIA2_STAKE_DIALOG_TIMING_H
#define LUFIA2_STAKE_DIALOG_TIMING_H

#include "menu_phase_timing.h"

extern const FixedSpanOpcode lufia2_stake_dialog_opcodes[];
const MenuPhaseTiming *Lufia2FindStakeDialogPhase(uint16_t pc);

#endif
