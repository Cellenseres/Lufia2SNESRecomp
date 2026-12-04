#include "minigame_selection_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_ROUND_SELECTION)
static const FixedSpanOpcode round_selection_b027[] = {
    {0xb027u, 2u, 3u, 0u},
    {0xb029u, 3u, 3u, 0u},
    {0xb02cu, 3u, 5u, 2u},
    {0xb02fu, 3u, 5u, 2u},
    {0xb032u, 2u, 2u, 0u},
    {0xb034u, 2u, 3u, 1u},
    {0xb036u, 3u, 3u, 0u},
    {0xb039u, 2u, 4u, 2u},
    {0xb03bu, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b03e[] = {
    {0xb03eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b041[] = {
    {0xb041u, 2u, 2u, 0u},
    {0xb043u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b046[] = {
    {0xb046u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b049[] = {
    {0xb049u, 2u, 2u, 0u},
    {0xb04bu, 2u, 3u, 1u},
    {0xb04du, 3u, 3u, 0u},
    {0xb050u, 2u, 4u, 2u},
    {0xb052u, 2u, 3u, 0u},
    {0xb054u, 3u, 3u, 0u},
    {0xb057u, 3u, 5u, 2u},
    {0xb05au, 3u, 5u, 2u},
    {0xb05du, 3u, 5u, 2u},
    {0xb060u, 3u, 5u, 2u},
    {0xb063u, 1u, 2u, 0u},
    {0xb064u, 2u, 4u, 2u},
    {0xb066u, 2u, 4u, 2u},
    {0xb068u, 1u, 2u, 0u},
    {0xb069u, 1u, 2u, 0u},
    {0xb06au, 1u, 2u, 0u},
    {0xb06bu, 1u, 2u, 0u},
    {0xb06cu, 3u, 8u, 4u},
    {0xb06fu, 3u, 5u, 2u},
    {0xb072u, 3u, 5u, 2u},
    {0xb075u, 3u, 7u, 2u},
    {0xb078u, 1u, 2u, 0u},
    {0xb079u, 1u, 2u, 0u},
    {0xb07au, 1u, 2u, 0u},
    {0xb07bu, 2u, 7u, 5u},
    {0xb07du, 2u, 4u, 2u},
    {0xb07fu, 1u, 2u, 0u},
    {0xb080u, 1u, 2u, 0u},
    {0xb081u, 2u, 7u, 5u},
    {0xb083u, 2u, 4u, 2u},
    {0xb085u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b088[] = {
    {0xb088u, 2u, 4u, 2u},
    {0xb08au, 2u, 4u, 2u},
    {0xb08cu, 3u, 5u, 2u},
    {0xb08fu, 2u, 4u, 2u},
    {0xb091u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b094[] = {
    {0xb094u, 3u, 3u, 0u},
    {0xb097u, 4u, 8u, 3u},
};

static const FixedSpanOpcode round_selection_b09b[] = {
    {0xb09bu, 3u, 3u, 0u},
    {0xb09eu, 2u, 4u, 2u},
    {0xb0a0u, 3u, 3u, 0u},
    {0xb0a3u, 1u, 2u, 0u},
    {0xb0a4u, 1u, 2u, 0u},
    {0xb0a5u, 1u, 2u, 0u},
    {0xb0a6u, 3u, 5u, 2u},
    {0xb0a9u, 1u, 2u, 0u},
};

static const FixedSpanOpcode round_selection_b0a4[] = {
    {0xb0a4u, 1u, 2u, 0u},
    {0xb0a5u, 1u, 2u, 0u},
    {0xb0a6u, 3u, 5u, 2u},
    {0xb0a9u, 1u, 2u, 0u},
};

static const FixedSpanOpcode round_selection_b0ac[] = {
    {0xb0acu, 1u, 2u, 0u},
};

static const FixedSpanOpcode round_selection_b0af[] = {
    {0xb0afu, 3u, 8u, 4u},
    {0xb0b2u, 3u, 7u, 2u},
    {0xb0b5u, 3u, 5u, 2u},
    {0xb0b8u, 3u, 5u, 2u},
    {0xb0bbu, 1u, 2u, 0u},
    {0xb0bcu, 1u, 2u, 0u},
    {0xb0bdu, 1u, 2u, 0u},
    {0xb0beu, 1u, 2u, 0u},
    {0xb0bfu, 2u, 4u, 2u},
    {0xb0c1u, 2u, 4u, 2u},
    {0xb0c3u, 1u, 2u, 0u},
    {0xb0c4u, 1u, 2u, 0u},
    {0xb0c5u, 1u, 2u, 0u},
    {0xb0c6u, 1u, 2u, 0u},
    {0xb0c7u, 2u, 7u, 5u},
    {0xb0c9u, 2u, 4u, 2u},
    {0xb0cbu, 1u, 2u, 0u},
    {0xb0ccu, 1u, 2u, 0u},
    {0xb0cdu, 2u, 7u, 5u},
    {0xb0cfu, 2u, 4u, 2u},
    {0xb0d1u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b0d4[] = {
    {0xb0d4u, 2u, 4u, 2u},
    {0xb0d6u, 2u, 4u, 2u},
    {0xb0d8u, 3u, 5u, 2u},
    {0xb0dbu, 2u, 4u, 2u},
    {0xb0ddu, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b0e0[] = {
    {0xb0e0u, 3u, 3u, 0u},
    {0xb0e3u, 2u, 4u, 2u},
    {0xb0e5u, 3u, 3u, 0u},
    {0xb0e8u, 1u, 2u, 0u},
    {0xb0e9u, 1u, 2u, 0u},
    {0xb0eau, 3u, 10u, 4u},
};

static const FixedSpanOpcode round_selection_b0e8[] = {
    {0xb0e8u, 1u, 2u, 0u},
    {0xb0e9u, 1u, 2u, 0u},
    {0xb0eau, 3u, 10u, 4u},
};

static const FixedSpanOpcode round_selection_b0ef[] = {
    {0xb0efu, 3u, 8u, 4u},
    {0xb0f2u, 3u, 5u, 2u},
    {0xb0f5u, 3u, 5u, 2u},
    {0xb0f8u, 1u, 2u, 0u},
    {0xb0f9u, 1u, 2u, 0u},
    {0xb0fau, 1u, 2u, 0u},
    {0xb0fbu, 1u, 2u, 0u},
    {0xb0fcu, 2u, 4u, 2u},
    {0xb0feu, 2u, 4u, 2u},
    {0xb100u, 1u, 2u, 0u},
    {0xb101u, 1u, 2u, 0u},
    {0xb102u, 1u, 2u, 0u},
    {0xb103u, 1u, 2u, 0u},
    {0xb104u, 2u, 7u, 5u},
    {0xb106u, 2u, 4u, 2u},
    {0xb108u, 1u, 2u, 0u},
    {0xb109u, 1u, 2u, 0u},
    {0xb10au, 2u, 7u, 5u},
    {0xb10cu, 2u, 4u, 2u},
    {0xb10eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_b111[] = {
    {0xb111u, 2u, 4u, 2u},
    {0xb113u, 2u, 4u, 2u},
    {0xb115u, 3u, 5u, 2u},
    {0xb118u, 2u, 4u, 2u},
    {0xb11au, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb64[] = {
    {0xcb64u, 1u, 3u, 1u},
    {0xcb65u, 2u, 3u, 0u},
    {0xcb67u, 3u, 3u, 0u},
    {0xcb6au, 3u, 5u, 2u},
    {0xcb6du, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb70[] = {
    {0xcb70u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb73[] = {
    {0xcb73u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb76[] = {
    {0xcb76u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb79[] = {
    {0xcb79u, 2u, 4u, 2u},
};

static const FixedSpanOpcode round_selection_cb7d[] = {
    {0xcb7du, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb80[] = {
    {0xcb80u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb83[] = {
    {0xcb83u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb86[] = {
    {0xcb86u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb89[] = {
    {0xcb89u, 3u, 5u, 2u},
    {0xcb8cu, 2u, 4u, 2u},
    {0xcb8eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cb91[] = {
    {0xcb91u, 2u, 4u, 2u},
    {0xcb93u, 3u, 5u, 2u},
};

static const FixedSpanOpcode round_selection_cb98[] = {
    {0xcb98u, 3u, 5u, 2u},
    {0xcb9bu, 2u, 3u, 0u},
    {0xcbcbu, 1u, 4u, 1u},
};

static const FixedSpanOpcode round_selection_cb9d[] = {
    {0xcb9du, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cba0[] = {
    {0xcba0u, 3u, 3u, 0u},
    {0xcba3u, 3u, 5u, 2u},
    {0xcba6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cba9[] = {
    {0xcba9u, 3u, 3u, 0u},
    {0xcbacu, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cbaf[] = {
    {0xcbafu, 3u, 5u, 2u},
    {0xcbb2u, 2u, 4u, 2u},
    {0xcbb4u, 3u, 3u, 0u},
    {0xcbb7u, 4u, 8u, 3u},
};

static const FixedSpanOpcode round_selection_cbbb[] = {
    {0xcbbbu, 3u, 3u, 0u},
    {0xcbbeu, 2u, 4u, 2u},
    {0xcbc0u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cbc0[] = {
    {0xcbc0u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cbc3[] = {
    {0xcbc3u, 3u, 6u, 2u},
};

static const FixedSpanOpcode round_selection_cbc6[] = {
    {0xcbc6u, 3u, 3u, 0u},
};

static const FixedSpanOpcode round_selection_cbcb[] = {
    {0xcbcbu, 1u, 4u, 1u},
};

static const MinigameTimingPhase round_selection_phases[] = {
    {0xb027u, 0x0000u, 0x0000u, 0u, sizeof round_selection_b027 / sizeof round_selection_b027[0], round_selection_b027},
    {0xb03eu, 0x0000u, 0x0000u, 1u, sizeof round_selection_b03e / sizeof round_selection_b03e[0], round_selection_b03e},
    {0xb041u, 0x0000u, 0x0000u, 1u, sizeof round_selection_b041 / sizeof round_selection_b041[0], round_selection_b041},
    {0xb046u, 0x0000u, 0x0000u, 1u, sizeof round_selection_b046 / sizeof round_selection_b046[0], round_selection_b046},
    {0xb049u, 0x0000u, 0x0000u, 1u, sizeof round_selection_b049 / sizeof round_selection_b049[0], round_selection_b049},
    {0xb088u, 0x0000u, 0x0000u, 0u, sizeof round_selection_b088 / sizeof round_selection_b088[0], round_selection_b088},
    {0xb094u, 0x0000u, 0x0000u, 0u, sizeof round_selection_b094 / sizeof round_selection_b094[0], round_selection_b094},
    {0xb09bu, 0xb0aau, 0x0000u, 0u, sizeof round_selection_b09b / sizeof round_selection_b09b[0], round_selection_b09b},
    {0xb0a4u, 0xb0aau, 0x0000u, 0u, sizeof round_selection_b0a4 / sizeof round_selection_b0a4[0], round_selection_b0a4},
    {0xb0acu, 0xb0adu, 0x0000u, 0u, sizeof round_selection_b0ac / sizeof round_selection_b0ac[0], round_selection_b0ac},
    {0xb0afu, 0x0000u, 0x0000u, 0u, sizeof round_selection_b0af / sizeof round_selection_b0af[0], round_selection_b0af},
    {0xb0d4u, 0x0000u, 0x0000u, 0u, sizeof round_selection_b0d4 / sizeof round_selection_b0d4[0], round_selection_b0d4},
    {0xb0e0u, 0xb0edu, 0x0000u, 0u, sizeof round_selection_b0e0 / sizeof round_selection_b0e0[0], round_selection_b0e0},
    {0xb0e8u, 0xb0edu, 0x0000u, 0u, sizeof round_selection_b0e8 / sizeof round_selection_b0e8[0], round_selection_b0e8},
    {0xb0efu, 0x0000u, 0x0000u, 0u, sizeof round_selection_b0ef / sizeof round_selection_b0ef[0], round_selection_b0ef},
    {0xb111u, 0x0000u, 0x0000u, 0u, sizeof round_selection_b111 / sizeof round_selection_b111[0], round_selection_b111},
    {0xb11du, 0x0000u, 0xb11du, 0u, 0u, NULL},
    {0xcb64u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb64 / sizeof round_selection_cb64[0], round_selection_cb64},
    {0xcb70u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb70 / sizeof round_selection_cb70[0], round_selection_cb70},
    {0xcb73u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb73 / sizeof round_selection_cb73[0], round_selection_cb73},
    {0xcb76u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb76 / sizeof round_selection_cb76[0], round_selection_cb76},
    {0xcb79u, 0xcb7bu, 0x0000u, 0u, sizeof round_selection_cb79 / sizeof round_selection_cb79[0], round_selection_cb79},
    {0xcb7du, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb7d / sizeof round_selection_cb7d[0], round_selection_cb7d},
    {0xcb80u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb80 / sizeof round_selection_cb80[0], round_selection_cb80},
    {0xcb83u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb83 / sizeof round_selection_cb83[0], round_selection_cb83},
    {0xcb86u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb86 / sizeof round_selection_cb86[0], round_selection_cb86},
    {0xcb89u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb89 / sizeof round_selection_cb89[0], round_selection_cb89},
    {0xcb91u, 0xcb96u, 0x0000u, 0u, sizeof round_selection_cb91 / sizeof round_selection_cb91[0], round_selection_cb91},
    {0xcb98u, 0x0000u, 0xcbccu, 0u, sizeof round_selection_cb98 / sizeof round_selection_cb98[0], round_selection_cb98},
    {0xcb9du, 0x0000u, 0x0000u, 0u, sizeof round_selection_cb9d / sizeof round_selection_cb9d[0], round_selection_cb9d},
    {0xcba0u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cba0 / sizeof round_selection_cba0[0], round_selection_cba0},
    {0xcba9u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cba9 / sizeof round_selection_cba9[0], round_selection_cba9},
    {0xcbafu, 0x0000u, 0x0000u, 0u, sizeof round_selection_cbaf / sizeof round_selection_cbaf[0], round_selection_cbaf},
    {0xcbbbu, 0x0000u, 0x0000u, 0u, sizeof round_selection_cbbb / sizeof round_selection_cbbb[0], round_selection_cbbb},
    {0xcbc0u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cbc0 / sizeof round_selection_cbc0[0], round_selection_cbc0},
    {0xcbc3u, 0x0000u, 0x0000u, 0u, sizeof round_selection_cbc3 / sizeof round_selection_cbc3[0], round_selection_cbc3},
    {0xcbc6u, 0xcbc9u, 0x0000u, 0u, sizeof round_selection_cbc6 / sizeof round_selection_cbc6[0], round_selection_cbc6},
    {0xcbcbu, 0x0000u, 0xcbccu, 0u, sizeof round_selection_cbcb / sizeof round_selection_cbcb[0], round_selection_cbcb},
};

const MinigameTimingPhase *Lufia2FindRoundSelectionPhase(uint16_t pc) {
    return Lufia2FindMinigamePhase(round_selection_phases,
        sizeof round_selection_phases / sizeof *round_selection_phases, pc);
}
#endif
