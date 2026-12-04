#include "split_ripple_timing.h"

#include "lufia2/battle.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_BATTLE_SPLIT_RIPPLE_API)
#include "battle_graphics_hooks.h"
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

static const FixedSpanOpcode split_ripple_table[] = {
    {0xa7b1u, 1u, 3u, 1u},
    {0xa7b2u, 2u, 2u, 0u},
    {0xa7b4u, 1u, 3u, 1u},
    {0xa7b5u, 1u, 4u, 1u},
    {0xa7b6u, 2u, 3u, 0u},
    {0xa7b8u, 3u, 5u, 2u},
    {0xa7bbu, 2u, 4u, 2u},
    {0xa7bdu, 1u, 2u, 0u},
    {0xa7beu, 3u, 5u, 2u},
    {0xa7c1u, 4u, 6u, 2u},
    {0xa7c5u, 2u, 7u, 4u},
    {0xa7c7u, 3u, 5u, 2u},
    {0xa7cau, 1u, 2u, 0u},
    {0xa7cbu, 2u, 4u, 2u},
    {0xa7cdu, 4u, 6u, 2u},
    {0xa7d1u, 2u, 7u, 4u},
    {0xa7d3u, 3u, 5u, 2u},
    {0xa7d6u, 1u, 2u, 0u},
    {0xa7d7u, 2u, 4u, 2u},
    {0xa7d9u, 4u, 6u, 2u},
    {0xa7ddu, 2u, 4u, 2u},
    {0xa7dfu, 1u, 2u, 0u},
    {0xa7e0u, 3u, 5u, 2u},
    {0xa7e3u, 4u, 6u, 2u},
    {0xa7e7u, 2u, 3u, 0u},
    {0xa7e9u, 2u, 2u, 0u},
    {0xa7ebu, 1u, 2u, 0u},
    {0xa7ecu, 3u, 4u, 1u},
    {0xa7efu, 4u, 5u, 1u},
    {0xa7f3u, 2u, 2u, 0u},
    {0xa7f5u, 1u, 2u, 0u},
    {0xa7f6u, 3u, 4u, 1u},
    {0xa7f9u, 4u, 5u, 1u},
    {0xa7fdu, 2u, 2u, 0u},
    {0xa7ffu, 3u, 4u, 1u},
    {0xa802u, 1u, 4u, 1u},
};

static const FixedSpanOpcode split_ripple_initialize[] = {
    {0xa76eu, 3u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 3u, 0u},
    {0xa771u, 4u, 5u, 1u},
    {0xa775u, 4u, 5u, 1u},
    {0xa779u, 1u, 2u, 0u},
    {0xa77au, 2u, 2u, 0u},
    {0xa77cu, 3u, 3u, 0u},
    {0xa77fu, 1u, 2u, 0u},
    {0xa780u, 3u, 5u, 2u},
    {0xa783u, 3u, 6u, 2u},
    {0xa7b1u, 1u, 3u, 1u},
    {0xa7b2u, 2u, 2u, 0u},
    {0xa7b4u, 1u, 3u, 1u},
    {0xa7b5u, 1u, 4u, 1u},
    {0xa7b6u, 2u, 3u, 0u},
    {0xa7b8u, 3u, 5u, 2u},
    {0xa7bbu, 2u, 4u, 2u},
    {0xa7bdu, 1u, 2u, 0u},
    {0xa7beu, 3u, 5u, 2u},
    {0xa7c1u, 4u, 6u, 2u},
    {0xa7c5u, 2u, 7u, 4u},
    {0xa7c7u, 3u, 5u, 2u},
    {0xa7cau, 1u, 2u, 0u},
    {0xa7cbu, 2u, 4u, 2u},
    {0xa7cdu, 4u, 6u, 2u},
    {0xa7d1u, 2u, 7u, 4u},
    {0xa7d3u, 3u, 5u, 2u},
    {0xa7d6u, 1u, 2u, 0u},
    {0xa7d7u, 2u, 4u, 2u},
    {0xa7d9u, 4u, 6u, 2u},
    {0xa7ddu, 2u, 4u, 2u},
    {0xa7dfu, 1u, 2u, 0u},
    {0xa7e0u, 3u, 5u, 2u},
    {0xa7e3u, 4u, 6u, 2u},
    {0xa7e7u, 2u, 3u, 0u},
    {0xa7e9u, 2u, 2u, 0u},
    {0xa7ebu, 1u, 2u, 0u},
    {0xa7ecu, 3u, 4u, 1u},
    {0xa7efu, 4u, 5u, 1u},
    {0xa7f3u, 2u, 2u, 0u},
    {0xa7f5u, 1u, 2u, 0u},
    {0xa7f6u, 3u, 4u, 1u},
    {0xa7f9u, 4u, 5u, 1u},
    {0xa7fdu, 2u, 2u, 0u},
    {0xa7ffu, 3u, 4u, 1u},
    {0xa802u, 1u, 4u, 1u},
    {0xa803u, 1u, 6u, 2u},
    {0xa786u, 2u, 2u, 0u},
    {0xa788u, 3u, 4u, 1u},
    {0xa78bu, 2u, 2u, 0u},
    {0xa78du, 3u, 4u, 1u},
    {0xa790u, 3u, 3u, 0u},
    {0xa793u, 3u, 5u, 2u},
    {0xa796u, 2u, 2u, 0u},
    {0xa798u, 3u, 4u, 1u},
    {0xa79bu, 2u, 2u, 0u},
    {0xa79du, 3u, 4u, 1u},
    {0xa7a0u, 2u, 2u, 0u},
    {0xa7a2u, 2u, 5u, 2u},
    {0xa7a4u, 3u, 4u, 1u},
    {0xa7a7u, 2u, 2u, 0u},
    {0xa7a9u, 3u, 4u, 1u},
    {0xa7acu, 2u, 2u, 0u},
    {0xa7aeu, 2u, 5u, 2u},
};

static const FixedSpanOpcode split_ripple_select[] = {
    {0xbacbu, 1u, 2u, 0u},
    {0xbaccu, 3u, 4u, 1u},
    {0xbacfu, 1u, 2u, 0u},
    {0xbad0u, 1u, 2u, 0u},
    {0xbad1u, 3u, 6u, 2u},
};

static const FixedSpanOpcode split_ripple_initialize_original[] = {
    {0xa701u, 3u, 3u, 0u},
    {0xa704u, 1u, 2u, 0u},
    {0xa705u, 3u, 5u, 2u},
    {0xa708u, 3u, 6u, 2u},
    {0xa736u, 1u, 3u, 1u},
    {0xa737u, 2u, 2u, 0u},
    {0xa739u, 1u, 3u, 1u},
    {0xa73au, 1u, 4u, 1u},
    {0xa73bu, 1u, 2u, 0u},
    {0xa73cu, 3u, 4u, 1u},
    {0xa73fu, 1u, 2u, 0u},
    {0xa740u, 1u, 2u, 0u},
    {0xa741u, 3u, 4u, 1u},
    {0xa744u, 2u, 2u, 0u},
    {0xa746u, 1u, 2u, 0u},
    {0xa747u, 1u, 4u, 2u},
    {0xa748u, 3u, 3u, 0u},
    {0xa74bu, 2u, 2u, 0u},
    {0xa74du, 2u, 3u, 1u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 3u, 0u},
    {0xa74fu, 3u, 4u, 1u},
    {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u},
    {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u},
    {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u},
    {0xa75eu, 2u, 2u, 0u},
    {0xa760u, 1u, 5u, 2u},
    {0xa761u, 3u, 6u, 2u},
    {0xa764u, 3u, 6u, 2u},
    {0xa767u, 2u, 2u, 0u},
    {0xa769u, 3u, 4u, 1u},
    {0xa76cu, 1u, 4u, 1u},
    {0xa76du, 1u, 6u, 2u},
    {0xa70bu, 2u, 2u, 0u},
    {0xa70du, 3u, 4u, 1u},
    {0xa710u, 2u, 2u, 0u},
    {0xa712u, 3u, 4u, 1u},
    {0xa715u, 3u, 3u, 0u},
    {0xa718u, 3u, 5u, 2u},
    {0xa71bu, 2u, 2u, 0u},
    {0xa71du, 3u, 4u, 1u},
    {0xa720u, 2u, 2u, 0u},
    {0xa722u, 3u, 4u, 1u},
    {0xa725u, 2u, 2u, 0u},
    {0xa727u, 2u, 5u, 2u},
    {0xa729u, 3u, 4u, 1u},
    {0xa72cu, 2u, 2u, 0u},
    {0xa72eu, 3u, 4u, 1u},
    {0xa731u, 2u, 2u, 0u},
    {0xa733u, 2u, 5u, 2u},
};

typedef struct SplitRippleRoutine {
    uint32_t entry;
    Lufia2ExecutionResult (*run)(const Lufia2Memory *, Lufia2CpuState *);
    const FixedSpanOpcode *timing;
    unsigned count;
    unsigned budget;
    uint8_t frame_size;
} SplitRippleRoutine;

static const SplitRippleRoutine split_ripple_routines[] = {
    [LUFIA2_BUILD_SPLIT_RIPPLE_TABLE] = {
        0x85a7b1u, Lufia2BattleBuildSplitRippleTable, split_ripple_table,
        sizeof split_ripple_table / sizeof split_ripple_table[0], 2048u, 2u,
    },
    [LUFIA2_INITIALIZE_SPLIT_RIPPLE] = {
        0x85a76eu, Lufia2BattleInitializeSplitRipple, split_ripple_initialize,
        sizeof split_ripple_initialize / sizeof split_ripple_initialize[0], 8192u, 3u,
    },
    [LUFIA2_SELECT_RIPPLE_MODE] = {
        0x81bacbu, NULL, split_ripple_select,
        sizeof split_ripple_select / sizeof split_ripple_select[0], 2048u, 2u,
    },
    [LUFIA2_INITIALIZE_RIPPLE] = {
        0x85a701u, NULL, split_ripple_initialize_original,
        sizeof split_ripple_initialize_original / sizeof split_ripple_initialize_original[0], 16000u, 3u,
    },
};

typedef struct SplitRippleClock {
    FixedSpanClock span;
    ActorPushedCall call;
    FixedSpanOpcode child_timing;
    uint16_t target;
    bool selector;
} SplitRippleClock;

static bool InitialRippleOwnedHook(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
    if (pc == 0x85a736u && hook == Lufia2RippleRowClockHook)
        return true;
#elif defined(LUFIA2_HAVE_NATIVE_RIPPLE_STEPS)
    if (pc == 0x85a736u && hook == Lufia2RippleStepClockHook)
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_STEPS)
    if ((pc == 0x85a74fu || pc == 0x85a760u) && hook == Lufia2RippleStepClockHook)
        return true;
#endif
    (void)pc; (void)hook;
    return false;
}

static bool SplitRippleWindow(const CpuState *cpu, uint32_t entry,
    unsigned budget, bool wide) {
    if (cpu->S < 0x1f20u || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, wide, LUFIA2_SCANLINE_CLOCKS - 1u, budget) ||
        !Lufia2DecompFrameRangeQuiet(0x81bacbu, 0x81bae8u) ||
        !Lufia2DecompFrameRangeQuiet(0x85a76eu, 0x85a804u) ||
        !Lufia2DecompFrameRangeAllows(0x85a701u, 0x85a76eu, InitialRippleOwnedHook))
        return false;
    const unsigned line = g_snes->vPos;
    if (line < 225u) {
        if (!g_snes->hdmaBeamOff || (225u - line) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget)
            return false;
    } else if (line >= 262u || (262u - line) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget) {
        return false;
    }
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareSplitRipple(SplitRippleClock *clock, CpuState *cpu,
    const SplitRippleRoutine *routine, SplitRippleOperation operation) {
    if (cpu->D || cpu->_flag_D || !cpu->m_flag || cpu->x_flag ||
        cpu->host_return_valid != routine->frame_size ||
        !SplitRippleWindow(cpu, routine->entry, routine->budget, false) ||
        (operation != LUFIA2_BUILD_SPLIT_RIPPLE_TABLE &&
         !(cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u)))
        return false;
    *clock = (SplitRippleClock){
        .span = {.cpu = cpu, .bank = routine->entry & 0xff0000u,
                 .timing = routine->timing, .count = routine->count},
        .selector = operation == LUFIA2_SELECT_RIPPLE_MODE,
    };
    return true;
}

static uint8_t SplitRippleRead(void *context, uint32_t address) {
    SplitRippleClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    const bool table = clock->selector && clock->span.timing == split_ripple_select &&
        clock->span.index == clock->span.count - 1u;
    const bool low = clock->span.remaining == 2u;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    if (table) {
        if (low) clock->target = value;
        else clock->target |= (uint16_t)value << 8;
    }
    return value;
}

static void SplitRippleWrite(void *context, uint32_t address, uint8_t value) {
    SplitRippleClock *clock = context;
    if (clock->selector && clock->span.timing == split_ripple_select &&
        clock->span.index == clock->span.count && !clock->span.remaining) {
        assert(clock->target == 0xbaddu || clock->target == 0xbae2u);
        clock->child_timing = (FixedSpanOpcode){clock->target, 4u, 8u, 3u};
        clock->span.timing = &clock->child_timing;
        clock->span.index = 0u;
        clock->span.count = 1u;
    }
    FixedSpanWrite(&clock->span, address, value);
}

static uint8_t SplitRippleChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    SplitRippleClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (state->accumulator_is_8_bit && !state->index_is_8_bit &&
        !state->direct_page && !state->decimal &&
        SplitRippleWindow(clock->call.cpu, landing, 128u, false))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}

static uint8_t InitialRippleRowChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    SplitRippleClock *clock = context;
    assert(target == 0x85a736u && site == 0x85a708u && frame_size == 2u);
    (void)target; (void)site; (void)frame_size;
    const Lufia2Memory memory = {SplitRippleRead, SplitRippleWrite, clock, NULL, NULL};
    const Lufia2ExecutionResult result = Lufia2BattleRippleRow(&memory, state);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x85a76du);
    (void)result;
    const uint16_t low = SplitRippleRead(clock, ++state->stack);
    const uint16_t high = SplitRippleRead(clock, ++state->stack);
    assert((high << 8 | low) == 0xa70au);
    (void)low; (void)high;
    return 1u;
}

RecompReturn Lufia2TimedSplitRipple(CpuState *cpu, SplitRippleOperation operation) {
    const SplitRippleRoutine *routine = &split_ripple_routines[operation];
    const uint32_t entry = routine->entry;
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    SplitRippleClock clock;
    if (!PrepareSplitRipple(&clock, cpu, routine, operation))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    const Lufia2Memory memory = {SplitRippleRead, SplitRippleWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = operation == LUFIA2_SELECT_RIPPLE_MODE ?
        Lufia2BattleSelectRippleMode(&memory, &state, SplitRippleChild, &clock) :
        operation == LUFIA2_INITIALIZE_RIPPLE ? Lufia2BattleInitializeRipple(
            &memory, &state, InitialRippleRowChild, &clock) :
        routine->run(&memory, &state);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    if (routine->frame_size == 3u)
        return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
