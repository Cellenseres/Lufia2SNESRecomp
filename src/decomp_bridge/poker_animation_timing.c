#include "poker_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_POKER_ANIMATION)
static const FixedSpanOpcode poker_animation_c5af[] = {
    {0xc5afu, 1u, 3u, 1u},
    {0xc5b0u, 2u, 3u, 0u},
    {0xc5b2u, 2u, 2u, 0u},
    {0xc5b4u, 2u, 3u, 1u},
    {0xc5b6u, 3u, 3u, 0u},
    {0xc5b9u, 2u, 4u, 2u},
    {0xc5bbu, 2u, 3u, 0u},
    {0xc5bdu, 2u, 4u, 2u},
    {0xc5bfu, 1u, 2u, 0u},
    {0xc5c0u, 1u, 2u, 0u},
    {0xc5c1u, 1u, 2u, 0u},
    {0xc5c2u, 2u, 4u, 2u},
    {0xc5c4u, 1u, 2u, 0u},
    {0xc5c5u, 2u, 4u, 2u},
    {0xc5c7u, 2u, 4u, 2u},
    {0xc5c9u, 3u, 5u, 2u},
    {0xc5ccu, 1u, 2u, 0u},
    {0xc5cdu, 1u, 2u, 0u},
    {0xc5ceu, 1u, 2u, 0u},
    {0xc5cfu, 1u, 2u, 0u},
    {0xc5d0u, 2u, 4u, 2u},
    {0xc5d2u, 1u, 2u, 0u},
    {0xc5d3u, 2u, 4u, 2u},
    {0xc5d5u, 1u, 2u, 0u},
    {0xc5d6u, 2u, 4u, 2u},
    {0xc5d8u, 1u, 2u, 0u},
    {0xc5d9u, 2u, 4u, 2u},
    {0xc5dbu, 2u, 7u, 5u},
    {0xc5ddu, 2u, 4u, 2u},
    {0xc5dfu, 1u, 2u, 0u},
    {0xc5e0u, 1u, 2u, 0u},
    {0xc5e1u, 2u, 7u, 5u},
    {0xc5e3u, 2u, 4u, 2u},
    {0xc5e5u, 1u, 2u, 0u},
    {0xc5e6u, 1u, 2u, 0u},
    {0xc5e7u, 2u, 7u, 5u},
    {0xc5e9u, 2u, 4u, 2u},
    {0xc5ebu, 2u, 4u, 2u},
    {0xc5edu, 2u, 3u, 0u},
    {0xc5efu, 2u, 2u, 0u},
    {0xc5f1u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c5f4[] = {
    {0xc5f4u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c5f7[] = {
    {0xc5f7u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c5fa[] = {
    {0xc5fau, 2u, 2u, 0u},
    {0xc5fcu, 2u, 3u, 1u},
    {0xc5feu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c601[] = {
    {0xc601u, 2u, 4u, 2u},
    {0xc603u, 2u, 4u, 2u},
    {0xc605u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c605[] = {
    {0xc605u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c608[] = {
    {0xc608u, 2u, 2u, 0u},
    {0xc60au, 2u, 3u, 1u},
    {0xc60cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c60f[] = {
    {0xc60fu, 2u, 5u, 2u},
};

static const FixedSpanOpcode poker_animation_c613[] = {
    {0xc613u, 2u, 3u, 0u},
    {0xc615u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c618[] = {
    {0xc618u, 2u, 4u, 2u},
    {0xc61au, 2u, 4u, 2u},
    {0xc61cu, 2u, 4u, 2u},
    {0xc61eu, 2u, 4u, 2u},
};

static const FixedSpanOpcode poker_animation_c622[] = {
    {0xc622u, 2u, 4u, 2u},
};

static const FixedSpanOpcode poker_animation_c626[] = {
    {0xc626u, 3u, 4u, 0u},
    {0xc62eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c629[] = {
    {0xc629u, 2u, 7u, 4u},
    {0xc62bu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c62e[] = {
    {0xc62eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c631[] = {
    {0xc631u, 2u, 4u, 2u},
    {0xc633u, 2u, 4u, 2u},
    {0xc635u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c638[] = {
    {0xc638u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c63b[] = {
    {0xc63bu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c63e[] = {
    {0xc63eu, 2u, 3u, 0u},
    {0xc640u, 2u, 2u, 0u},
    {0xc642u, 2u, 3u, 1u},
    {0xc644u, 2u, 3u, 1u},
    {0xc646u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c649[] = {
    {0xc649u, 1u, 4u, 1u},
};

static const FixedSpanOpcode poker_animation_c64b[] = {
    {0xc64bu, 3u, 5u, 2u},
    {0xc64eu, 3u, 3u, 0u},
    {0xc651u, 3u, 5u, 2u},
    {0xc654u, 3u, 3u, 0u},
    {0xc657u, 3u, 5u, 2u},
    {0xc65au, 3u, 8u, 4u},
};

static const FixedSpanOpcode poker_animation_c65a[] = {
    {0xc65au, 3u, 8u, 4u},
};

static const FixedSpanOpcode poker_animation_c65f[] = {
    {0xc65fu, 3u, 3u, 0u},
    {0xc662u, 3u, 5u, 2u},
    {0xc665u, 3u, 5u, 2u},
    {0xc668u, 1u, 2u, 0u},
    {0xc669u, 3u, 3u, 0u},
};

static const FixedSpanOpcode poker_animation_c66e[] = {
    {0xc66eu, 3u, 3u, 0u},
    {0xc671u, 3u, 5u, 2u},
    {0xc674u, 2u, 3u, 0u},
    {0xc676u, 2u, 2u, 0u},
    {0xc678u, 2u, 3u, 1u},
    {0xc67au, 2u, 3u, 0u},
    {0xc67cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c671[] = {
    {0xc671u, 3u, 5u, 2u},
    {0xc674u, 2u, 3u, 0u},
    {0xc676u, 2u, 2u, 0u},
    {0xc678u, 2u, 3u, 1u},
    {0xc67au, 2u, 3u, 0u},
    {0xc67cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c67c[] = {
    {0xc67cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c67f[] = {
    {0xc67fu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c682[] = {
    {0xc682u, 3u, 3u, 0u},
};

static const FixedSpanOpcode poker_animation_c687[] = {
    {0xc687u, 3u, 3u, 0u},
    {0xc68au, 3u, 5u, 2u},
    {0xc68du, 2u, 3u, 0u},
    {0xc68fu, 2u, 2u, 0u},
    {0xc691u, 2u, 3u, 1u},
    {0xc693u, 2u, 3u, 0u},
    {0xc695u, 3u, 3u, 0u},
    {0xc698u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c73a[] = {
    {0xc73au, 3u, 3u, 0u},
    {0xc73du, 2u, 4u, 2u},
    {0xc73fu, 2u, 4u, 2u},
    {0xc741u, 1u, 2u, 0u},
    {0xc742u, 1u, 2u, 0u},
    {0xc743u, 2u, 4u, 2u},
    {0xc745u, 1u, 2u, 0u},
    {0xc746u, 4u, 6u, 2u},
    {0xc74au, 2u, 4u, 2u},
    {0xc74cu, 3u, 5u, 2u},
    {0xc74fu, 1u, 2u, 0u},
    {0xc750u, 2u, 4u, 2u},
    {0xc752u, 1u, 2u, 0u},
    {0xc753u, 1u, 2u, 0u},
    {0xc754u, 1u, 2u, 0u},
    {0xc755u, 1u, 2u, 0u},
    {0xc756u, 1u, 2u, 0u},
    {0xc757u, 2u, 4u, 2u},
    {0xc759u, 1u, 2u, 0u},
    {0xc75au, 2u, 4u, 2u},
    {0xc75cu, 3u, 3u, 0u},
    {0xc75fu, 2u, 4u, 2u},
    {0xc761u, 3u, 5u, 2u},
    {0xc764u, 2u, 4u, 2u},
    {0xc766u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c73f[] = {
    {0xc73fu, 2u, 4u, 2u},
    {0xc741u, 1u, 2u, 0u},
    {0xc742u, 1u, 2u, 0u},
    {0xc743u, 2u, 4u, 2u},
    {0xc745u, 1u, 2u, 0u},
    {0xc746u, 4u, 6u, 2u},
    {0xc74au, 2u, 4u, 2u},
    {0xc74cu, 3u, 5u, 2u},
    {0xc74fu, 1u, 2u, 0u},
    {0xc750u, 2u, 4u, 2u},
    {0xc752u, 1u, 2u, 0u},
    {0xc753u, 1u, 2u, 0u},
    {0xc754u, 1u, 2u, 0u},
    {0xc755u, 1u, 2u, 0u},
    {0xc756u, 1u, 2u, 0u},
    {0xc757u, 2u, 4u, 2u},
    {0xc759u, 1u, 2u, 0u},
    {0xc75au, 2u, 4u, 2u},
    {0xc75cu, 3u, 3u, 0u},
    {0xc75fu, 2u, 4u, 2u},
    {0xc761u, 3u, 5u, 2u},
    {0xc764u, 2u, 4u, 2u},
    {0xc766u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c75c[] = {
    {0xc75cu, 3u, 3u, 0u},
    {0xc75fu, 2u, 4u, 2u},
    {0xc761u, 3u, 5u, 2u},
    {0xc764u, 2u, 4u, 2u},
    {0xc766u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c769[] = {
    {0xc769u, 3u, 3u, 0u},
    {0xc76cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c76f[] = {
    {0xc76fu, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c772[] = {
    {0xc772u, 2u, 4u, 2u},
    {0xc774u, 1u, 2u, 0u},
    {0xc775u, 3u, 3u, 0u},
    {0xc778u, 2u, 4u, 2u},
    {0xc77au, 2u, 4u, 2u},
    {0xc77cu, 1u, 2u, 0u},
    {0xc77du, 1u, 2u, 0u},
    {0xc77eu, 2u, 4u, 2u},
    {0xc780u, 2u, 7u, 4u},
};

static const FixedSpanOpcode poker_animation_c784[] = {
    {0xc784u, 2u, 3u, 0u},
    {0xc786u, 2u, 2u, 0u},
    {0xc788u, 2u, 3u, 1u},
    {0xc78au, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c78d[] = {
    {0xc78du, 2u, 3u, 0u},
    {0xc78fu, 2u, 7u, 4u},
};

static const FixedSpanOpcode poker_animation_c794[] = {
    {0xc794u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c797[] = {
    {0xc797u, 3u, 6u, 2u},
};

static const FixedSpanOpcode poker_animation_c79a[] = {
    {0xc79au, 3u, 3u, 0u},
};

static const FixedSpanOpcode poker_animation_c79f[] = {
    {0xc79fu, 3u, 3u, 0u},
    {0xc7a2u, 3u, 6u, 2u},
};

static const MinigameTimingPhase poker_animation_phases[] = {
    {0xc5afu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c5af / sizeof poker_animation_c5af[0], poker_animation_c5af},
    {0xc5f4u, 0x0000u, 0x0000u, 1u, sizeof poker_animation_c5f4 / sizeof poker_animation_c5f4[0], poker_animation_c5f4},
    {0xc5f7u, 0x0000u, 0x0000u, 1u, sizeof poker_animation_c5f7 / sizeof poker_animation_c5f7[0], poker_animation_c5f7},
    {0xc5fau, 0x0000u, 0x0000u, 1u, sizeof poker_animation_c5fa / sizeof poker_animation_c5fa[0], poker_animation_c5fa},
    {0xc601u, 0x0000u, 0x0000u, 1u, sizeof poker_animation_c601 / sizeof poker_animation_c601[0], poker_animation_c601},
    {0xc605u, 0x0000u, 0x0000u, 1u, sizeof poker_animation_c605 / sizeof poker_animation_c605[0], poker_animation_c605},
    {0xc608u, 0x0000u, 0x0000u, 1u, sizeof poker_animation_c608 / sizeof poker_animation_c608[0], poker_animation_c608},
    {0xc60fu, 0xc611u, 0x0000u, 1u, sizeof poker_animation_c60f / sizeof poker_animation_c60f[0], poker_animation_c60f},
    {0xc613u, 0x0000u, 0x0000u, 1u, sizeof poker_animation_c613 / sizeof poker_animation_c613[0], poker_animation_c613},
    {0xc618u, 0xc620u, 0x0000u, 0u, sizeof poker_animation_c618 / sizeof poker_animation_c618[0], poker_animation_c618},
    {0xc622u, 0xc624u, 0x0000u, 0u, sizeof poker_animation_c622 / sizeof poker_animation_c622[0], poker_animation_c622},
    {0xc626u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c626 / sizeof poker_animation_c626[0], poker_animation_c626},
    {0xc629u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c629 / sizeof poker_animation_c629[0], poker_animation_c629},
    {0xc62eu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c62e / sizeof poker_animation_c62e[0], poker_animation_c62e},
    {0xc631u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c631 / sizeof poker_animation_c631[0], poker_animation_c631},
    {0xc638u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c638 / sizeof poker_animation_c638[0], poker_animation_c638},
    {0xc63bu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c63b / sizeof poker_animation_c63b[0], poker_animation_c63b},
    {0xc63eu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c63e / sizeof poker_animation_c63e[0], poker_animation_c63e},
    {0xc649u, 0x0000u, 0xc64au, 1u, sizeof poker_animation_c649 / sizeof poker_animation_c649[0], poker_animation_c649},
    {0xc64bu, 0xc65du, 0x0000u, 0u, sizeof poker_animation_c64b / sizeof poker_animation_c64b[0], poker_animation_c64b},
    {0xc65au, 0xc65du, 0x0000u, 0u, sizeof poker_animation_c65a / sizeof poker_animation_c65a[0], poker_animation_c65a},
    {0xc65fu, 0xc66cu, 0x0000u, 0u, sizeof poker_animation_c65f / sizeof poker_animation_c65f[0], poker_animation_c65f},
    {0xc66eu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c66e / sizeof poker_animation_c66e[0], poker_animation_c66e},
    {0xc671u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c671 / sizeof poker_animation_c671[0], poker_animation_c671},
    {0xc67cu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c67c / sizeof poker_animation_c67c[0], poker_animation_c67c},
    {0xc67fu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c67f / sizeof poker_animation_c67f[0], poker_animation_c67f},
    {0xc682u, 0xc685u, 0x0000u, 0u, sizeof poker_animation_c682 / sizeof poker_animation_c682[0], poker_animation_c682},
    {0xc687u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c687 / sizeof poker_animation_c687[0], poker_animation_c687},
    {0xc69bu, 0x0000u, 0xc69bu, 0u, 0u, NULL},
    {0xc73au, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c73a / sizeof poker_animation_c73a[0], poker_animation_c73a},
    {0xc73fu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c73f / sizeof poker_animation_c73f[0], poker_animation_c73f},
    {0xc75cu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c75c / sizeof poker_animation_c75c[0], poker_animation_c75c},
    {0xc769u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c769 / sizeof poker_animation_c769[0], poker_animation_c769},
    {0xc76fu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c76f / sizeof poker_animation_c76f[0], poker_animation_c76f},
    {0xc772u, 0xc782u, 0x0000u, 0u, sizeof poker_animation_c772 / sizeof poker_animation_c772[0], poker_animation_c772},
    {0xc784u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c784 / sizeof poker_animation_c784[0], poker_animation_c784},
    {0xc78du, 0xc791u, 0x0000u, 1u, sizeof poker_animation_c78d / sizeof poker_animation_c78d[0], poker_animation_c78d},
    {0xc793u, 0x0000u, 0xc793u, 0u, 0u, NULL},
    {0xc794u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c794 / sizeof poker_animation_c794[0], poker_animation_c794},
    {0xc797u, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c797 / sizeof poker_animation_c797[0], poker_animation_c797},
    {0xc79au, 0xc79du, 0x0000u, 0u, sizeof poker_animation_c79a / sizeof poker_animation_c79a[0], poker_animation_c79a},
    {0xc79fu, 0x0000u, 0x0000u, 0u, sizeof poker_animation_c79f / sizeof poker_animation_c79f[0], poker_animation_c79f},
    {0xc7a5u, 0x0000u, 0xc7a5u, 0u, 0u, NULL},
};

const MinigameTimingPhase *Lufia2FindPokerAnimationPhase(uint16_t pc) {
    return Lufia2FindMinigamePhase(poker_animation_phases,
        sizeof poker_animation_phases / sizeof *poker_animation_phases, pc);
}
#endif
