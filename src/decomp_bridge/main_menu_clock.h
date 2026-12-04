#ifndef LUFIA2_MAIN_MENU_CLOCK_H
#define LUFIA2_MAIN_MENU_CLOCK_H

#include "fixed_span_clock.h"
#include "main_menu_timing.h"

enum { MAIN_MENU_CLOCK_CAPACITY = 64u };

typedef struct MainMenuClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[MAIN_MENU_CLOCK_CAPACITY];
    uint64_t master_bound;
    uint32_t next;
    uint16_t dispatch_site, scenario_flags, scenario_remaining;
    uint8_t scenario_word, scenario_bits, capsule_type;
    bool returning;
} MainMenuClock;
bool Lufia2PrepareMainMenuClock(MainMenuClock *clock, CpuState *cpu, uint32_t entry);

#endif
