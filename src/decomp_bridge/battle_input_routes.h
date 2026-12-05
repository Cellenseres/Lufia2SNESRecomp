#ifndef LUFIA2_BATTLE_INPUT_ROUTES_H
#define LUFIA2_BATTLE_INPUT_ROUTES_H

#include "battle_display_continuation.h"
#include "snes/interp_bridge.h"

typedef bool (*BattleInputRouteChild)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
typedef bool (*BattleInputRouteOwned)(uint32_t, InterpPreOpcodeHook);

typedef enum BattleInputRouteFlow {
    BATTLE_INPUT_ROUTE_CONTINUE,
    BATTLE_INPUT_ROUTE_INCOMPLETE,
    BATTLE_INPUT_ROUTE_FINISHED,
} BattleInputRouteFlow;

typedef struct BattleInputRouteHost {
    BattleInputRouteChild command_selection;
    BattleInputRouteChild target_input;
    BattleInputRouteChild target_name;
    BattleInputRouteChild result_input;
    BattleDisplayChild tile_loop;
    BattleDisplayChild result_upkeep;
    BattleInputRouteOwned party_input_owned;
    BattleInputRouteOwned tile_owned;
    BattleInputRouteOwned counter_wait_owned;
    bool result_call;
} BattleInputRouteHost;

BattleInputRouteFlow Lufia2RouteBattleInput(const BattleInputRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
