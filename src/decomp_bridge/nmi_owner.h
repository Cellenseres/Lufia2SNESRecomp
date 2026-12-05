#ifndef LUFIA2_NMI_OWNER_H
#define LUFIA2_NMI_OWNER_H

#include <stdbool.h>
#include <stdint.h>

struct CpuState;

enum {
    LUFIA2_NMI_OWNER_QUIESCENT = 1u,
    LUFIA2_NMI_OWNER_BUS_UNAVAILABLE = 2u,
    LUFIA2_NMI_OWNER_INTERRUPT_BLOCKED = 4u,
    LUFIA2_NMI_RESTORE_OPCODES = 16u,
    LUFIA2_NMI_FADE_REQUEST_OPCODES = 2u,
    LUFIA2_NMI_FADE_ACCUMULATE_OPCODES = 12u,
    LUFIA2_NMI_FADE_OUT_OPCODES = 12u,
    LUFIA2_NMI_FADE_IN_OPCODES = 7u,
    LUFIA2_NMI_DISPLAY_OPCODES = 22u,
    LUFIA2_NMI_PRIMARY_CALLBACK_OPCODES = 6u,
    LUFIA2_NMI_SECONDARY_OPCODES = 4u,
    LUFIA2_NMI_SCROLL_OPCODES = 2u,
    LUFIA2_NMI_SCROLL_FINISH_OPCODES = 5u,
    LUFIA2_NMI_SCROLL_SETUP_OPCODES = 5u,
    LUFIA2_NMI_TILEMAP_HEADER_OPCODES = 3u,
    LUFIA2_NMI_TILEMAP_STEP_OPCODES = 2u,
    LUFIA2_NMI_DMA_SELECT_OPCODES = 2u,
    LUFIA2_NMI_DMA_PREPARE_OPCODES = 2u,
    LUFIA2_NMI_SCROLL_PAIR_OPCODES = 9u,
    LUFIA2_NMI_PRIMARY_WAVE_OPCODES = 555u,
    LUFIA2_NMI_RIPPLE_ROW_OPCODES = 277u,
    LUFIA2_NMI_RIPPLE_BYTE_OPCODES = 8u,
    LUFIA2_NMI_RIPPLE_FINISH_OPCODES = 6u,
    LUFIA2_NMI_RIPPLE_WORD_OPCODES = 10u,
    LUFIA2_NMI_RIPPLE_WORD_PREPARE_OPCODES = 21u,
    LUFIA2_NMI_RIPPLE_WORD_FINISH_OPCODES = 5u,
    LUFIA2_NMI_WAVE_FILL_WORD_OPCODES = 15u,
    LUFIA2_NMI_TIMER_CALL_OPCODES = 96u,
    LUFIA2_NMI_BATTLE_CALLBACK_OPCODES = 9u,
    LUFIA2_NMI_HDMA_BUILDER_OPCODES = 400u,
    LUFIA2_NMI_TIMER_HEADER_OPCODES = 10u,
    LUFIA2_NMI_TIMER_ADVANCE_OPCODES = 6u
};

#ifdef __cplusplus
extern "C" {
#endif

uint32_t Lufia2DecompNmiTimedHookEnd(uint32_t pc,
    void (*hook)(struct CpuState *, uint32_t));

bool Lufia2DecompNmiScrollPairHookOwned(uint32_t pc,
    void (*hook)(struct CpuState *, uint32_t));
bool Lufia2DecompNmiBattleHookOwned(uint32_t pc,
    void (*hook)(struct CpuState *, uint32_t));
bool Lufia2NmiHookAdmitted(uint32_t pc, unsigned admission_flags, long opcodes_left);
bool Lufia2DecompNmiHasInterruptOwner(void);
void Lufia2DecompNmiInstallTickHook(void);

#ifdef __cplusplus
}
#endif

#endif
