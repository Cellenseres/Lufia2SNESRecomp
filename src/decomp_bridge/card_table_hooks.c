#include "card_table_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "bridge_call_frame.h"
#include "card_table_wram.h"
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/card_table.h"
#include "lufia2/decomp.h"
#include "lufia2/special_menu.h"
#include "native_opcode_window.h"
#include "nmi_owner.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_TABLE_SERVICES)
typedef struct TableServicePhase {
    uint16_t pc, branch, return_pc;
    uint8_t byte_mode;
    unsigned count;
    const FixedSpanOpcode *opcodes;
} TableServicePhase;

static const FixedSpanOpcode table_service_e9b1[] = {
    {0xe9b1u, 1u, 4u, 2u},
    {0xe9b2u, 1u, 4u, 2u},
    {0xe9b3u, 1u, 3u, 1u},
    {0xe9b4u, 2u, 3u, 0u},
    {0xe9b6u, 2u, 3u, 0u},
    {0xe9b8u, 3u, 6u, 2u},
};

static const FixedSpanOpcode table_service_e9bb[] = {
    {0xe9bbu, 3u, 6u, 2u},
};

static const FixedSpanOpcode table_service_e9be[] = {
    {0xe9beu, 2u, 2u, 0u},
    {0xe9c0u, 2u, 3u, 1u},
    {0xe9c2u, 2u, 3u, 1u},
    {0xe9c4u, 2u, 2u, 0u},
    {0xe9c6u, 2u, 3u, 1u},
    {0xe9c8u, 3u, 6u, 2u},
};

static const FixedSpanOpcode table_service_e9cb[] = {
    {0xe9cbu, 2u, 2u, 0u},
    {0xe9cdu, 2u, 3u, 1u},
};

static const FixedSpanOpcode table_service_e9d1[] = {
    {0xe9d1u, 3u, 6u, 2u},
};

static const FixedSpanOpcode table_service_e9d6[] = {
    {0xe9d6u, 2u, 2u, 0u},
    {0xe9d8u, 3u, 4u, 1u},
    {0xe9dbu, 2u, 2u, 0u},
    {0xe9ddu, 2u, 5u, 2u},
    {0xe9dfu, 1u, 4u, 1u},
    {0xe9e0u, 1u, 5u, 2u},
    {0xe9e1u, 1u, 5u, 2u},
};

static const FixedSpanOpcode table_service_e9df[] = {
    {0xe9dfu, 1u, 4u, 1u},
    {0xe9e0u, 1u, 5u, 2u},
    {0xe9e1u, 1u, 5u, 2u},
};

static const FixedSpanOpcode table_service_ec4f[] = {
    {0xec4fu, 1u, 3u, 1u},
    {0xec50u, 2u, 3u, 0u},
    {0xec52u, 3u, 3u, 0u},
    {0xec55u, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_ec59[] = {
    {0xec59u, 1u, 2u, 0u},
    {0xec5au, 3u, 3u, 0u},
    {0xec5du, 3u, 5u, 2u},
    {0xec60u, 3u, 3u, 0u},
    {0xec63u, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_ec67[] = {
    {0xec67u, 1u, 2u, 0u},
    {0xec68u, 3u, 3u, 0u},
    {0xec6bu, 3u, 5u, 2u},
    {0xec6eu, 3u, 3u, 0u},
    {0xec71u, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_ec75[] = {
    {0xec75u, 1u, 2u, 0u},
    {0xec76u, 3u, 3u, 0u},
    {0xec79u, 3u, 5u, 2u},
    {0xec7cu, 3u, 3u, 0u},
    {0xec7fu, 3u, 3u, 0u},
    {0xec82u, 3u, 3u, 0u},
    {0xec85u, 3u, 7u, 2u},
    {0xec88u, 1u, 2u, 0u},
    {0xec89u, 1u, 2u, 0u},
    {0xec8au, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ec85[] = {
    {0xec85u, 3u, 7u, 2u},
    {0xec88u, 1u, 2u, 0u},
    {0xec89u, 1u, 2u, 0u},
    {0xec8au, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ec8d[] = {
    {0xec8du, 3u, 3u, 0u},
    {0xec90u, 3u, 3u, 0u},
    {0xec93u, 3u, 7u, 2u},
    {0xec96u, 3u, 7u, 2u},
    {0xec99u, 1u, 2u, 0u},
    {0xec9au, 1u, 2u, 0u},
    {0xec9bu, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ec93[] = {
    {0xec93u, 3u, 7u, 2u},
    {0xec96u, 3u, 7u, 2u},
    {0xec99u, 1u, 2u, 0u},
    {0xec9au, 1u, 2u, 0u},
    {0xec9bu, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ec9e[] = {
    {0xec9eu, 3u, 3u, 0u},
    {0xeca1u, 1u, 2u, 0u},
    {0xeca2u, 3u, 3u, 0u},
    {0xeca5u, 2u, 4u, 2u},
    {0xeca7u, 2u, 3u, 0u},
    {0xeca9u, 4u, 5u, 1u},
    {0xecadu, 2u, 3u, 0u},
    {0xecafu, 3u, 3u, 0u},
    {0xecb2u, 3u, 7u, 2u},
    {0xecb5u, 1u, 2u, 0u},
    {0xecb6u, 1u, 2u, 0u},
    {0xecb7u, 1u, 2u, 0u},
    {0xecb8u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_eca7[] = {
    {0xeca7u, 2u, 3u, 0u},
    {0xeca9u, 4u, 5u, 1u},
    {0xecadu, 2u, 3u, 0u},
    {0xecafu, 3u, 3u, 0u},
    {0xecb2u, 3u, 7u, 2u},
    {0xecb5u, 1u, 2u, 0u},
    {0xecb6u, 1u, 2u, 0u},
    {0xecb7u, 1u, 2u, 0u},
    {0xecb8u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_ecbc[] = {
    {0xecbcu, 3u, 3u, 0u},
    {0xecbfu, 2u, 4u, 2u},
    {0xecc1u, 4u, 6u, 2u},
    {0xecc5u, 3u, 7u, 2u},
    {0xecc8u, 1u, 2u, 0u},
    {0xecc9u, 1u, 2u, 0u},
    {0xeccau, 1u, 2u, 0u},
    {0xeccbu, 1u, 2u, 0u},
    {0xecccu, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_ecc1[] = {
    {0xecc1u, 4u, 6u, 2u},
    {0xecc5u, 3u, 7u, 2u},
    {0xecc8u, 1u, 2u, 0u},
    {0xecc9u, 1u, 2u, 0u},
    {0xeccau, 1u, 2u, 0u},
    {0xeccbu, 1u, 2u, 0u},
    {0xecccu, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_ecd0[] = {
    {0xecd0u, 3u, 3u, 0u},
    {0xecd3u, 3u, 3u, 0u},
    {0xecd6u, 3u, 3u, 0u},
    {0xecd9u, 2u, 4u, 2u},
    {0xecdbu, 3u, 3u, 0u},
    {0xecdeu, 2u, 4u, 2u},
    {0xece0u, 1u, 2u, 0u},
    {0xece1u, 3u, 7u, 2u},
    {0xece4u, 1u, 2u, 0u},
    {0xece5u, 1u, 2u, 0u},
    {0xece6u, 3u, 3u, 0u},
    {0xece9u, 3u, 7u, 2u},
    {0xececu, 1u, 2u, 0u},
    {0xecedu, 1u, 2u, 0u},
    {0xeceeu, 1u, 2u, 0u},
    {0xecefu, 1u, 2u, 0u},
    {0xecf0u, 3u, 3u, 0u},
    {0xecf3u, 3u, 7u, 2u},
    {0xecf6u, 1u, 2u, 0u},
    {0xecf7u, 1u, 2u, 0u},
    {0xecf8u, 3u, 3u, 0u},
    {0xecfbu, 3u, 7u, 2u},
    {0xecfeu, 1u, 2u, 0u},
    {0xecffu, 1u, 2u, 0u},
    {0xed00u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_ecdb[] = {
    {0xecdbu, 3u, 3u, 0u},
    {0xecdeu, 2u, 4u, 2u},
    {0xece0u, 1u, 2u, 0u},
    {0xece1u, 3u, 7u, 2u},
    {0xece4u, 1u, 2u, 0u},
    {0xece5u, 1u, 2u, 0u},
    {0xece6u, 3u, 3u, 0u},
    {0xece9u, 3u, 7u, 2u},
    {0xececu, 1u, 2u, 0u},
    {0xecedu, 1u, 2u, 0u},
    {0xeceeu, 1u, 2u, 0u},
    {0xecefu, 1u, 2u, 0u},
    {0xecf0u, 3u, 3u, 0u},
    {0xecf3u, 3u, 7u, 2u},
    {0xecf6u, 1u, 2u, 0u},
    {0xecf7u, 1u, 2u, 0u},
    {0xecf8u, 3u, 3u, 0u},
    {0xecfbu, 3u, 7u, 2u},
    {0xecfeu, 1u, 2u, 0u},
    {0xecffu, 1u, 2u, 0u},
    {0xed00u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_ece0[] = {
    {0xece0u, 1u, 2u, 0u},
    {0xece1u, 3u, 7u, 2u},
    {0xece4u, 1u, 2u, 0u},
    {0xece5u, 1u, 2u, 0u},
    {0xece6u, 3u, 3u, 0u},
    {0xece9u, 3u, 7u, 2u},
    {0xececu, 1u, 2u, 0u},
    {0xecedu, 1u, 2u, 0u},
    {0xeceeu, 1u, 2u, 0u},
    {0xecefu, 1u, 2u, 0u},
    {0xecf0u, 3u, 3u, 0u},
    {0xecf3u, 3u, 7u, 2u},
    {0xecf6u, 1u, 2u, 0u},
    {0xecf7u, 1u, 2u, 0u},
    {0xecf8u, 3u, 3u, 0u},
    {0xecfbu, 3u, 7u, 2u},
    {0xecfeu, 1u, 2u, 0u},
    {0xecffu, 1u, 2u, 0u},
    {0xed00u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_ed04[] = {
    {0xed04u, 1u, 2u, 0u},
    {0xed05u, 1u, 2u, 0u},
    {0xed06u, 3u, 3u, 0u},
    {0xed09u, 1u, 2u, 0u},
    {0xed0au, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_ed0e[] = {
    {0xed0eu, 3u, 3u, 0u},
    {0xed11u, 3u, 3u, 0u},
    {0xed14u, 3u, 3u, 0u},
    {0xed17u, 3u, 7u, 2u},
    {0xed1au, 1u, 2u, 0u},
    {0xed1bu, 1u, 2u, 0u},
    {0xed1cu, 3u, 7u, 2u},
    {0xed1fu, 1u, 2u, 0u},
    {0xed20u, 1u, 2u, 0u},
    {0xed21u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ed14[] = {
    {0xed14u, 3u, 3u, 0u},
    {0xed17u, 3u, 7u, 2u},
    {0xed1au, 1u, 2u, 0u},
    {0xed1bu, 1u, 2u, 0u},
    {0xed1cu, 3u, 7u, 2u},
    {0xed1fu, 1u, 2u, 0u},
    {0xed20u, 1u, 2u, 0u},
    {0xed21u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ed24[] = {
    {0xed24u, 3u, 6u, 2u},
};

static const FixedSpanOpcode table_service_ed27[] = {
    {0xed27u, 3u, 5u, 2u},
    {0xed2au, 3u, 3u, 0u},
    {0xed2du, 3u, 3u, 0u},
    {0xed30u, 3u, 7u, 2u},
    {0xed33u, 1u, 2u, 0u},
    {0xed34u, 1u, 2u, 0u},
    {0xed35u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ed30[] = {
    {0xed30u, 3u, 7u, 2u},
    {0xed33u, 1u, 2u, 0u},
    {0xed34u, 1u, 2u, 0u},
    {0xed35u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ed38[] = {
    {0xed38u, 2u, 4u, 2u},
    {0xed3au, 3u, 3u, 0u},
};

static const FixedSpanOpcode table_service_ed3f[] = {
    {0xed3fu, 3u, 3u, 0u},
    {0xed42u, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_ed46[] = {
    {0xed46u, 3u, 3u, 0u},
};

static const FixedSpanOpcode table_service_ed4b[] = {
    {0xed4bu, 3u, 3u, 0u},
};

static const FixedSpanOpcode table_service_ed50[] = {
    {0xed50u, 3u, 3u, 0u},
    {0xed53u, 3u, 5u, 2u},
    {0xed56u, 3u, 3u, 0u},
    {0xed59u, 3u, 5u, 2u},
    {0xed5cu, 2u, 3u, 0u},
    {0xed72u, 3u, 5u, 2u},
    {0xed75u, 3u, 5u, 2u},
    {0xed78u, 3u, 5u, 2u},
    {0xed7bu, 3u, 5u, 2u},
    {0xed7eu, 3u, 3u, 0u},
    {0xed81u, 3u, 5u, 2u},
    {0xed84u, 3u, 5u, 2u},
    {0xed87u, 3u, 5u, 2u},
    {0xed8au, 3u, 5u, 2u},
    {0xed8du, 3u, 5u, 2u},
    {0xed90u, 3u, 5u, 2u},
    {0xed93u, 3u, 5u, 2u},
    {0xed96u, 3u, 3u, 0u},
    {0xed99u, 3u, 5u, 2u},
    {0xed9cu, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_ed5e[] = {
    {0xed5eu, 3u, 3u, 0u},
    {0xed61u, 3u, 5u, 2u},
    {0xed64u, 3u, 3u, 0u},
    {0xed67u, 3u, 5u, 2u},
    {0xed6au, 2u, 3u, 0u},
    {0xed72u, 3u, 5u, 2u},
    {0xed75u, 3u, 5u, 2u},
    {0xed78u, 3u, 5u, 2u},
    {0xed7bu, 3u, 5u, 2u},
    {0xed7eu, 3u, 3u, 0u},
    {0xed81u, 3u, 5u, 2u},
    {0xed84u, 3u, 5u, 2u},
    {0xed87u, 3u, 5u, 2u},
    {0xed8au, 3u, 5u, 2u},
    {0xed8du, 3u, 5u, 2u},
    {0xed90u, 3u, 5u, 2u},
    {0xed93u, 3u, 5u, 2u},
    {0xed96u, 3u, 3u, 0u},
    {0xed99u, 3u, 5u, 2u},
    {0xed9cu, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_ed6c[] = {
    {0xed6cu, 3u, 5u, 2u},
    {0xed6fu, 3u, 5u, 2u},
    {0xed72u, 3u, 5u, 2u},
    {0xed75u, 3u, 5u, 2u},
    {0xed78u, 3u, 5u, 2u},
    {0xed7bu, 3u, 5u, 2u},
    {0xed7eu, 3u, 3u, 0u},
    {0xed81u, 3u, 5u, 2u},
    {0xed84u, 3u, 5u, 2u},
    {0xed87u, 3u, 5u, 2u},
    {0xed8au, 3u, 5u, 2u},
    {0xed8du, 3u, 5u, 2u},
    {0xed90u, 3u, 5u, 2u},
    {0xed93u, 3u, 5u, 2u},
    {0xed96u, 3u, 3u, 0u},
    {0xed99u, 3u, 5u, 2u},
    {0xed9cu, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_edfa[] = {
    {0xedfau, 1u, 3u, 1u},
    {0xedfbu, 2u, 3u, 0u},
    {0xedfdu, 3u, 3u, 0u},
    {0xee00u, 2u, 4u, 2u},
    {0xee02u, 3u, 3u, 0u},
    {0xee05u, 2u, 4u, 2u},
    {0xee07u, 2u, 2u, 0u},
    {0xee09u, 2u, 3u, 1u},
    {0xee0bu, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_ee0f[] = {
    {0xee0fu, 2u, 3u, 0u},
    {0xee11u, 3u, 3u, 0u},
    {0xee14u, 3u, 3u, 0u},
    {0xee17u, 3u, 5u, 2u},
    {0xee1au, 3u, 7u, 2u},
    {0xee1du, 1u, 2u, 0u},
    {0xee1eu, 1u, 2u, 0u},
    {0xee1fu, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ee17[] = {
    {0xee17u, 3u, 5u, 2u},
    {0xee1au, 3u, 7u, 2u},
    {0xee1du, 1u, 2u, 0u},
    {0xee1eu, 1u, 2u, 0u},
    {0xee1fu, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ee22[] = {
    {0xee22u, 2u, 3u, 0u},
    {0xee24u, 3u, 3u, 0u},
    {0xee27u, 2u, 4u, 2u},
    {0xee29u, 3u, 3u, 0u},
    {0xee2cu, 2u, 4u, 2u},
    {0xee2eu, 2u, 2u, 0u},
    {0xee30u, 2u, 3u, 1u},
    {0xee32u, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_ee36[] = {
    {0xee36u, 2u, 3u, 0u},
    {0xee38u, 3u, 3u, 0u},
    {0xee3bu, 3u, 3u, 0u},
    {0xee3eu, 3u, 5u, 2u},
    {0xee41u, 3u, 7u, 2u},
    {0xee44u, 1u, 2u, 0u},
    {0xee45u, 1u, 2u, 0u},
    {0xee46u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ee3e[] = {
    {0xee3eu, 3u, 5u, 2u},
    {0xee41u, 3u, 7u, 2u},
    {0xee44u, 1u, 2u, 0u},
    {0xee45u, 1u, 2u, 0u},
    {0xee46u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_ee49[] = {
    {0xee49u, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_f12f[] = {
    {0xf12fu, 1u, 3u, 1u},
    {0xf130u, 1u, 4u, 2u},
    {0xf131u, 1u, 4u, 2u},
    {0xf132u, 1u, 3u, 1u},
    {0xf133u, 2u, 3u, 0u},
    {0xf135u, 2u, 3u, 0u},
    {0xf137u, 4u, 5u, 1u},
    {0xf13bu, 2u, 2u, 0u},
};

static const FixedSpanOpcode table_service_f13f[] = {
    {0xf13fu, 2u, 2u, 0u},
    {0xf141u, 4u, 5u, 1u},
    {0xf145u, 2u, 2u, 0u},
    {0xf147u, 3u, 4u, 1u},
    {0xf14au, 3u, 3u, 0u},
    {0xf14du, 3u, 5u, 2u},
    {0xf150u, 2u, 2u, 0u},
    {0xf152u, 3u, 4u, 1u},
    {0xf155u, 2u, 2u, 0u},
    {0xf157u, 3u, 4u, 1u},
    {0xf15au, 2u, 2u, 0u},
    {0xf15cu, 3u, 4u, 1u},
    {0xf15fu, 2u, 3u, 0u},
    {0xf16eu, 1u, 4u, 1u},
    {0xf16fu, 1u, 5u, 2u},
    {0xf170u, 1u, 5u, 2u},
    {0xf171u, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_f161[] = {
    {0xf161u, 2u, 2u, 0u},
};

static const FixedSpanOpcode table_service_f165[] = {
    {0xf165u, 2u, 2u, 0u},
    {0xf167u, 4u, 5u, 1u},
    {0xf16bu, 3u, 4u, 1u},
    {0xf16eu, 1u, 4u, 1u},
    {0xf16fu, 1u, 5u, 2u},
    {0xf170u, 1u, 5u, 2u},
    {0xf171u, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_f16e[] = {
    {0xf16eu, 1u, 4u, 1u},
    {0xf16fu, 1u, 5u, 2u},
    {0xf170u, 1u, 5u, 2u},
    {0xf171u, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_f173[] = {
    {0xf173u, 1u, 3u, 1u},
    {0xf174u, 2u, 3u, 0u},
    {0xf176u, 2u, 3u, 0u},
    {0xf178u, 2u, 2u, 0u},
    {0xf17au, 2u, 3u, 1u},
    {0xf17cu, 3u, 3u, 0u},
    {0xf17fu, 2u, 4u, 2u},
    {0xf181u, 2u, 3u, 0u},
    {0xf183u, 3u, 3u, 0u},
    {0xf186u, 3u, 3u, 0u},
    {0xf189u, 2u, 7u, 5u},
};

static const FixedSpanOpcode table_service_f18d[] = {
    {0xf18du, 4u, 6u, 2u},
    {0xf191u, 1u, 2u, 0u},
    {0xf192u, 1u, 2u, 0u},
    {0xf193u, 1u, 2u, 0u},
    {0xf194u, 1u, 2u, 0u},
    {0xf195u, 2u, 3u, 0u},
    {0xf189u, 2u, 7u, 5u},
};

static const FixedSpanOpcode table_service_f197[] = {
    {0xf197u, 4u, 6u, 2u},
    {0xf19bu, 1u, 4u, 1u},
};

static const FixedSpanOpcode table_service_f78f[] = {
    {0xf78fu, 2u, 3u, 0u},
    {0xf791u, 3u, 3u, 0u},
    {0xf794u, 1u, 2u, 0u},
    {0xf795u, 2u, 4u, 2u},
    {0xf797u, 3u, 3u, 0u},
};

static const FixedSpanOpcode table_service_f79c[] = {
    {0xf79cu, 3u, 3u, 0u},
    {0xf79fu, 3u, 3u, 0u},
    {0xf7a2u, 2u, 4u, 2u},
    {0xf7a4u, 2u, 3u, 0u},
    {0xf7a6u, 4u, 5u, 1u},
    {0xf7aau, 2u, 3u, 0u},
    {0xf7acu, 3u, 3u, 0u},
    {0xf7afu, 3u, 7u, 2u},
    {0xf7b2u, 1u, 2u, 0u},
    {0xf7b3u, 1u, 2u, 0u},
    {0xf7b4u, 1u, 2u, 0u},
    {0xf7b5u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_f79f[] = {
    {0xf79fu, 3u, 3u, 0u},
    {0xf7a2u, 2u, 4u, 2u},
    {0xf7a4u, 2u, 3u, 0u},
    {0xf7a6u, 4u, 5u, 1u},
    {0xf7aau, 2u, 3u, 0u},
    {0xf7acu, 3u, 3u, 0u},
    {0xf7afu, 3u, 7u, 2u},
    {0xf7b2u, 1u, 2u, 0u},
    {0xf7b3u, 1u, 2u, 0u},
    {0xf7b4u, 1u, 2u, 0u},
    {0xf7b5u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_f7a4[] = {
    {0xf7a4u, 2u, 3u, 0u},
    {0xf7a6u, 4u, 5u, 1u},
    {0xf7aau, 2u, 3u, 0u},
    {0xf7acu, 3u, 3u, 0u},
    {0xf7afu, 3u, 7u, 2u},
    {0xf7b2u, 1u, 2u, 0u},
    {0xf7b3u, 1u, 2u, 0u},
    {0xf7b4u, 1u, 2u, 0u},
    {0xf7b5u, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_f7b9[] = {
    {0xf7b9u, 3u, 3u, 0u},
    {0xf7bcu, 3u, 3u, 0u},
    {0xf7bfu, 2u, 4u, 2u},
    {0xf7c1u, 4u, 6u, 2u},
    {0xf7c5u, 3u, 7u, 2u},
    {0xf7c8u, 1u, 2u, 0u},
    {0xf7c9u, 1u, 2u, 0u},
    {0xf7cau, 1u, 2u, 0u},
    {0xf7cbu, 1u, 2u, 0u},
    {0xf7ccu, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_f7c1[] = {
    {0xf7c1u, 4u, 6u, 2u},
    {0xf7c5u, 3u, 7u, 2u},
    {0xf7c8u, 1u, 2u, 0u},
    {0xf7c9u, 1u, 2u, 0u},
    {0xf7cau, 1u, 2u, 0u},
    {0xf7cbu, 1u, 2u, 0u},
    {0xf7ccu, 2u, 7u, 4u},
};

static const FixedSpanOpcode table_service_f7d0[] = {
    {0xf7d0u, 2u, 3u, 0u},
};

static const FixedSpanOpcode table_service_f7d3[] = {
    {0xf7d3u, 1u, 3u, 1u},
    {0xf7d4u, 2u, 3u, 0u},
    {0xf7d6u, 3u, 3u, 0u},
    {0xf7d9u, 2u, 4u, 2u},
    {0xf7dbu, 3u, 3u, 0u},
    {0xf7deu, 2u, 4u, 2u},
    {0xf7e0u, 2u, 2u, 0u},
    {0xf7e2u, 2u, 3u, 1u},
    {0xf7e4u, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_f7e8[] = {
    {0xf7e8u, 2u, 3u, 0u},
    {0xf7eau, 3u, 3u, 0u},
    {0xf7edu, 3u, 3u, 0u},
    {0xf7f0u, 3u, 5u, 2u},
    {0xf7f3u, 3u, 7u, 2u},
    {0xf7f6u, 1u, 2u, 0u},
    {0xf7f7u, 1u, 2u, 0u},
    {0xf7f8u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_f7f0[] = {
    {0xf7f0u, 3u, 5u, 2u},
    {0xf7f3u, 3u, 7u, 2u},
    {0xf7f6u, 1u, 2u, 0u},
    {0xf7f7u, 1u, 2u, 0u},
    {0xf7f8u, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_f7fb[] = {
    {0xf7fbu, 2u, 3u, 0u},
    {0xf7fdu, 3u, 3u, 0u},
    {0xf800u, 2u, 4u, 2u},
    {0xf802u, 3u, 3u, 0u},
    {0xf805u, 2u, 4u, 2u},
    {0xf807u, 2u, 2u, 0u},
    {0xf809u, 2u, 3u, 1u},
    {0xf80bu, 4u, 8u, 3u},
};

static const FixedSpanOpcode table_service_f80f[] = {
    {0xf80fu, 2u, 3u, 0u},
    {0xf811u, 3u, 3u, 0u},
    {0xf814u, 3u, 3u, 0u},
    {0xf817u, 3u, 5u, 2u},
    {0xf81au, 3u, 7u, 2u},
    {0xf81du, 1u, 2u, 0u},
    {0xf81eu, 1u, 2u, 0u},
    {0xf81fu, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_f817[] = {
    {0xf817u, 3u, 5u, 2u},
    {0xf81au, 3u, 7u, 2u},
    {0xf81du, 1u, 2u, 0u},
    {0xf81eu, 1u, 2u, 0u},
    {0xf81fu, 1u, 2u, 0u},
};

static const FixedSpanOpcode table_service_f822[] = {
    {0xf822u, 1u, 4u, 1u},
};

static const TableServicePhase table_service_phases[] = {
    {0xe9b1u, 0x0000u, 0x0000u, 1u, sizeof table_service_e9b1 / sizeof table_service_e9b1[0], table_service_e9b1},
    {0xe9bbu, 0x0000u, 0x0000u, 1u, sizeof table_service_e9bb / sizeof table_service_e9bb[0], table_service_e9bb},
    {0xe9beu, 0x0000u, 0x0000u, 1u, sizeof table_service_e9be / sizeof table_service_e9be[0], table_service_e9be},
    {0xe9cbu, 0xe9cfu, 0x0000u, 1u, sizeof table_service_e9cb / sizeof table_service_e9cb[0], table_service_e9cb},
    {0xe9d1u, 0xe9d4u, 0x0000u, 1u, sizeof table_service_e9d1 / sizeof table_service_e9d1[0], table_service_e9d1},
    {0xe9d6u, 0x0000u, 0xe9e2u, 1u, sizeof table_service_e9d6 / sizeof table_service_e9d6[0], table_service_e9d6},
    {0xe9dfu, 0x0000u, 0xe9e2u, 1u, sizeof table_service_e9df / sizeof table_service_e9df[0], table_service_e9df},
    {0xec4fu, 0x0000u, 0x0000u, 1u, sizeof table_service_ec4f / sizeof table_service_ec4f[0], table_service_ec4f},
    {0xec59u, 0x0000u, 0x0000u, 0u, sizeof table_service_ec59 / sizeof table_service_ec59[0], table_service_ec59},
    {0xec67u, 0x0000u, 0x0000u, 0u, sizeof table_service_ec67 / sizeof table_service_ec67[0], table_service_ec67},
    {0xec75u, 0xec8bu, 0x0000u, 0u, sizeof table_service_ec75 / sizeof table_service_ec75[0], table_service_ec75},
    {0xec85u, 0xec8bu, 0x0000u, 0u, sizeof table_service_ec85 / sizeof table_service_ec85[0], table_service_ec85},
    {0xec8du, 0xec9cu, 0x0000u, 0u, sizeof table_service_ec8d / sizeof table_service_ec8d[0], table_service_ec8d},
    {0xec93u, 0xec9cu, 0x0000u, 0u, sizeof table_service_ec93 / sizeof table_service_ec93[0], table_service_ec93},
    {0xec9eu, 0xecbau, 0x0000u, 0u, sizeof table_service_ec9e / sizeof table_service_ec9e[0], table_service_ec9e},
    {0xeca7u, 0xecbau, 0x0000u, 0u, sizeof table_service_eca7 / sizeof table_service_eca7[0], table_service_eca7},
    {0xecbcu, 0xecceu, 0x0000u, 0u, sizeof table_service_ecbc / sizeof table_service_ecbc[0], table_service_ecbc},
    {0xecc1u, 0xecceu, 0x0000u, 0u, sizeof table_service_ecc1 / sizeof table_service_ecc1[0], table_service_ecc1},
    {0xecd0u, 0xed02u, 0x0000u, 0u, sizeof table_service_ecd0 / sizeof table_service_ecd0[0], table_service_ecd0},
    {0xecdbu, 0xed02u, 0x0000u, 0u, sizeof table_service_ecdb / sizeof table_service_ecdb[0], table_service_ecdb},
    {0xece0u, 0xed02u, 0x0000u, 0u, sizeof table_service_ece0 / sizeof table_service_ece0[0], table_service_ece0},
    {0xed04u, 0xed0cu, 0x0000u, 0u, sizeof table_service_ed04 / sizeof table_service_ed04[0], table_service_ed04},
    {0xed0eu, 0xed22u, 0x0000u, 0u, sizeof table_service_ed0e / sizeof table_service_ed0e[0], table_service_ed0e},
    {0xed14u, 0xed22u, 0x0000u, 0u, sizeof table_service_ed14 / sizeof table_service_ed14[0], table_service_ed14},
    {0xed24u, 0x0000u, 0x0000u, 0u, sizeof table_service_ed24 / sizeof table_service_ed24[0], table_service_ed24},
    {0xed27u, 0xed36u, 0x0000u, 0u, sizeof table_service_ed27 / sizeof table_service_ed27[0], table_service_ed27},
    {0xed30u, 0xed36u, 0x0000u, 0u, sizeof table_service_ed30 / sizeof table_service_ed30[0], table_service_ed30},
    {0xed38u, 0xed3du, 0x0000u, 0u, sizeof table_service_ed38 / sizeof table_service_ed38[0], table_service_ed38},
    {0xed3fu, 0x0000u, 0x0000u, 0u, sizeof table_service_ed3f / sizeof table_service_ed3f[0], table_service_ed3f},
    {0xed46u, 0xed49u, 0x0000u, 0u, sizeof table_service_ed46 / sizeof table_service_ed46[0], table_service_ed46},
    {0xed4bu, 0xed4eu, 0x0000u, 0u, sizeof table_service_ed4b / sizeof table_service_ed4b[0], table_service_ed4b},
    {0xed50u, 0x0000u, 0xed9du, 0u, sizeof table_service_ed50 / sizeof table_service_ed50[0], table_service_ed50},
    {0xed5eu, 0x0000u, 0xed9du, 0u, sizeof table_service_ed5e / sizeof table_service_ed5e[0], table_service_ed5e},
    {0xed6cu, 0x0000u, 0xed9du, 0u, sizeof table_service_ed6c / sizeof table_service_ed6c[0], table_service_ed6c},
    {0xedfau, 0x0000u, 0x0000u, 1u, sizeof table_service_edfa / sizeof table_service_edfa[0], table_service_edfa},
    {0xee0fu, 0xee20u, 0x0000u, 1u, sizeof table_service_ee0f / sizeof table_service_ee0f[0], table_service_ee0f},
    {0xee17u, 0xee20u, 0x0000u, 0u, sizeof table_service_ee17 / sizeof table_service_ee17[0], table_service_ee17},
    {0xee22u, 0x0000u, 0x0000u, 0u, sizeof table_service_ee22 / sizeof table_service_ee22[0], table_service_ee22},
    {0xee36u, 0xee47u, 0x0000u, 1u, sizeof table_service_ee36 / sizeof table_service_ee36[0], table_service_ee36},
    {0xee3eu, 0xee47u, 0x0000u, 0u, sizeof table_service_ee3e / sizeof table_service_ee3e[0], table_service_ee3e},
    {0xee49u, 0x0000u, 0xee4au, 0u, sizeof table_service_ee49 / sizeof table_service_ee49[0], table_service_ee49},
    {0xf12fu, 0xf13du, 0x0000u, 1u, sizeof table_service_f12f / sizeof table_service_f12f[0], table_service_f12f},
    {0xf13fu, 0x0000u, 0xf172u, 1u, sizeof table_service_f13f / sizeof table_service_f13f[0], table_service_f13f},
    {0xf161u, 0xf163u, 0x0000u, 1u, sizeof table_service_f161 / sizeof table_service_f161[0], table_service_f161},
    {0xf165u, 0x0000u, 0xf172u, 1u, sizeof table_service_f165 / sizeof table_service_f165[0], table_service_f165},
    {0xf16eu, 0x0000u, 0xf172u, 1u, sizeof table_service_f16e / sizeof table_service_f16e[0], table_service_f16e},
    {0xf173u, 0xf18bu, 0x0000u, 1u, sizeof table_service_f173 / sizeof table_service_f173[0], table_service_f173},
    {0xf18du, 0xf18bu, 0x0000u, 0u, sizeof table_service_f18d / sizeof table_service_f18d[0], table_service_f18d},
    {0xf197u, 0x0000u, 0xf19cu, 0u, sizeof table_service_f197 / sizeof table_service_f197[0], table_service_f197},
    {0xf78fu, 0xf79au, 0x0000u, 1u, sizeof table_service_f78f / sizeof table_service_f78f[0], table_service_f78f},
    {0xf79cu, 0xf7b7u, 0x0000u, 0u, sizeof table_service_f79c / sizeof table_service_f79c[0], table_service_f79c},
    {0xf79fu, 0xf7b7u, 0x0000u, 0u, sizeof table_service_f79f / sizeof table_service_f79f[0], table_service_f79f},
    {0xf7a4u, 0xf7b7u, 0x0000u, 0u, sizeof table_service_f7a4 / sizeof table_service_f7a4[0], table_service_f7a4},
    {0xf7b9u, 0xf7ceu, 0x0000u, 0u, sizeof table_service_f7b9 / sizeof table_service_f7b9[0], table_service_f7b9},
    {0xf7c1u, 0xf7ceu, 0x0000u, 0u, sizeof table_service_f7c1 / sizeof table_service_f7c1[0], table_service_f7c1},
    {0xf7d0u, 0x0000u, 0xf7d2u, 0u, sizeof table_service_f7d0 / sizeof table_service_f7d0[0], table_service_f7d0},
    {0xf7d3u, 0x0000u, 0x0000u, 1u, sizeof table_service_f7d3 / sizeof table_service_f7d3[0], table_service_f7d3},
    {0xf7e8u, 0xf7f9u, 0x0000u, 1u, sizeof table_service_f7e8 / sizeof table_service_f7e8[0], table_service_f7e8},
    {0xf7f0u, 0xf7f9u, 0x0000u, 0u, sizeof table_service_f7f0 / sizeof table_service_f7f0[0], table_service_f7f0},
    {0xf7fbu, 0x0000u, 0x0000u, 0u, sizeof table_service_f7fb / sizeof table_service_f7fb[0], table_service_f7fb},
    {0xf80fu, 0xf820u, 0x0000u, 1u, sizeof table_service_f80f / sizeof table_service_f80f[0], table_service_f80f},
    {0xf817u, 0xf820u, 0x0000u, 0u, sizeof table_service_f817 / sizeof table_service_f817[0], table_service_f817},
    {0xf822u, 0x0000u, 0xf823u, 0u, sizeof table_service_f822 / sizeof table_service_f822[0], table_service_f822},
};

static unsigned TableServiceReadPenalty(uint16_t pc, unsigned x, unsigned y) {
    (void)y;
    switch (pc) {
    case 0xee17u: return (0xa000u >> 8) != (((0xa000u + x) & 0xffffu) >> 8);
    case 0xee3eu: return (0x4000u >> 8) != (((0x4000u + x) & 0xffffu) >> 8);
    case 0xf7f0u: return (0xa000u >> 8) != (((0xa000u + x) & 0xffffu) >> 8);
    case 0xf817u: return (0x4000u >> 8) != (((0x4000u + x) & 0xffffu) >> 8);
    default: return 0u;
    }
}

typedef struct TableServiceProjection { uint16_t x, y, words, pairs; } TableServiceProjection;

static void ProjectTableServiceIndex(TableServiceProjection *state, uint16_t pc) {
    switch (pc) {
    case 0xec7cu: state->x = 0x000bu; break;
    case 0xec7fu: state->y = 0x0000u; break;
    case 0xec88u: ++state->y; break;
    case 0xec89u: ++state->y; break;
    case 0xec8au: --state->x; break;
    case 0xec8du: state->x = 0x0000u; break;
    case 0xec90u: state->y = 0x0003u; break;
    case 0xec99u: ++state->x; break;
    case 0xec9au: ++state->x; break;
    case 0xec9bu: --state->y; break;
    case 0xec9eu: state->x = 0x0000u; break;
    case 0xeca1u: state->y = state->x; break;
    case 0xecb5u: ++state->x; break;
    case 0xecb6u: ++state->y; break;
    case 0xecb7u: ++state->y; break;
    case 0xecc8u: ++state->x; break;
    case 0xecc9u: ++state->x; break;
    case 0xeccau: ++state->y; break;
    case 0xeccbu: ++state->y; break;
    case 0xecd0u: state->x = 0x0120u; break;
    case 0xecd3u: state->y = 0x4fd8u; break;
    case 0xece4u: ++state->x; break;
    case 0xece5u: ++state->x; break;
    case 0xececu: ++state->x; break;
    case 0xecedu: ++state->x; break;
    case 0xecf6u: ++state->x; break;
    case 0xecf7u: ++state->x; break;
    case 0xecfeu: ++state->x; break;
    case 0xecffu: ++state->x; break;
    case 0xed0eu: state->y = 0x0003u; break;
    case 0xed11u: state->x = 0x0000u; break;
    case 0xed1fu: ++state->x; break;
    case 0xed20u: ++state->x; break;
    case 0xed21u: --state->y; break;
    case 0xed2au: state->x = 0x0000u; break;
    case 0xed2du: state->y = 0x0005u; break;
    case 0xed33u: ++state->x; break;
    case 0xed34u: ++state->x; break;
    case 0xed35u: --state->y; break;
    case 0xedfdu: state->x = 0x02a1u; break;
    case 0xee02u: state->x = 0xa000u; break;
    case 0xee11u: state->x = 0x0000u; break;
    case 0xee14u: state->y = 0x0400u; break;
    case 0xee1du: ++state->x; break;
    case 0xee1eu: ++state->x; break;
    case 0xee1fu: --state->y; break;
    case 0xee24u: state->x = 0x02a2u; break;
    case 0xee29u: state->x = 0x4000u; break;
    case 0xee38u: state->x = 0x0000u; break;
    case 0xee3bu: state->y = 0x0400u; break;
    case 0xee44u: ++state->x; break;
    case 0xee45u: ++state->x; break;
    case 0xee46u: --state->y; break;
    case 0xf14au: state->x = 0x4000u; break;
    case 0xf17cu: state->x = 0xf19du; break;
    case 0xf183u: state->x = 0x0000u; break;
    case 0xf186u: state->y = 0x0000u; break;
    case 0xf191u: ++state->x; break;
    case 0xf192u: ++state->x; break;
    case 0xf193u: ++state->y; break;
    case 0xf194u: ++state->y; break;
    case 0xf791u: state->x = 0x0000u; break;
    case 0xf794u: state->y = state->x; break;
    case 0xf79cu: state->x = 0x0057u; break;
    case 0xf7b2u: ++state->x; break;
    case 0xf7b3u: ++state->y; break;
    case 0xf7b4u: ++state->y; break;
    case 0xf7b9u: state->x = 0x0000u; break;
    case 0xf7c8u: ++state->x; break;
    case 0xf7c9u: ++state->x; break;
    case 0xf7cau: ++state->y; break;
    case 0xf7cbu: ++state->y; break;
    case 0xf7d6u: state->x = 0x02a7u; break;
    case 0xf7dbu: state->x = 0xa000u; break;
    case 0xf7eau: state->x = 0x0000u; break;
    case 0xf7edu: state->y = 0x0400u; break;
    case 0xf7f6u: ++state->x; break;
    case 0xf7f7u: ++state->x; break;
    case 0xf7f8u: --state->y; break;
    case 0xf7fdu: state->x = 0x02a6u; break;
    case 0xf802u: state->x = 0x4000u; break;
    case 0xf811u: state->x = 0x0000u; break;
    case 0xf814u: state->y = 0x0400u; break;
    case 0xf81du: ++state->x; break;
    case 0xf81eu: ++state->x; break;
    case 0xf81fu: --state->y; break;
    case 0xed09u: state->y = (uint16_t)(state->y + 0x2000u); break;
    case 0xeca5u: state->words = 87u; break;
    case 0xecbfu: state->words = 56u; break;
    case 0xecd9u: state->words = 3u; break;
    case 0xf7a2u: state->words = 87u; break;
    case 0xf7bfu: state->words = 40u; break;
    case 0xecdeu: state->pairs = 2u; break;
    case 0xecb8u: --state->words; break;
    case 0xecccu: --state->words; break;
    case 0xed00u: --state->pairs; break;
    case 0xed0au: --state->words; break;
    case 0xf7b5u: --state->words; break;
    case 0xf7ccu: --state->words; break;
    default: break;
    }
}

enum { TABLE_SERVICE_CLOCK_CAPACITY = 9000u };

typedef struct TableServiceClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[TABLE_SERVICE_CLOCK_CAPACITY];
    ActorPushedCall call;
    uint32_t next;
    unsigned root;
    uint8_t input_m, input_x, restore_x;
    bool returning;
} TableServiceClock;

static const uint32_t table_service_entries[] = {
    0x84f12fu, 0x84f173u, 0x84f78fu, 0x84ec4fu,
    0x84edfau, 0x84f7d3u, 0x84e9b1u
};

static uint16_t TableServiceWord(const CpuState *cpu, unsigned offset) {
    return cpu->ram[offset] | (uint16_t)cpu->ram[offset + 1u] << 8;
}

static const TableServicePhase *FindTableServicePhase(uint16_t pc) {
    unsigned first = 0u;
    unsigned last = sizeof table_service_phases / sizeof table_service_phases[0];
    while (first < last) {
        const unsigned middle = first + (last - first) / 2u;
        const TableServicePhase *phase = table_service_phases + middle;
        if (phase->pc == pc) return phase;
        if (phase->pc < pc) first = middle + 1u;
        else last = middle;
    }
    return NULL;
}

static bool TableServiceOpcode(TableServiceClock *clock, FixedSpanOpcode op,
                               const TableServiceProjection *projection) {
    if (clock->span.count == TABLE_SERVICE_CLOCK_CAPACITY) return false;
    switch (op.pc) {
    case 0xf12fu:
        op.cycles = (uint8_t)(4u - clock->input_m);
        op.data_bytes = (uint8_t)(2u - clock->input_m); break;
    case 0xf130u:
    case 0xf131u:
    case 0xe9b1u:
    case 0xe9b2u:
        op.cycles = (uint8_t)(4u - clock->input_x);
        op.data_bytes = (uint8_t)(2u - clock->input_x); break;
    case 0xf16fu:
    case 0xf170u:
    case 0xe9e0u:
    case 0xe9e1u:
        op.cycles = (uint8_t)(5u - clock->restore_x);
        op.data_bytes = (uint8_t)(2u - clock->restore_x); break;
    case 0xf171u:
        op.cycles = (uint8_t)(5u - clock->input_m);
        op.data_bytes = (uint8_t)(2u - clock->input_m); break;
    default: break;
    }
    op.cycles = (uint8_t)(op.cycles + TableServiceReadPenalty(op.pc, projection->x, projection->y));
    clock->timing[clock->span.count++] = op;
    return true;
}

static bool AppendTableServicePhase(TableServiceClock *clock, uint16_t pc,
                                    TableServiceProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (unsigned pass = 0u; pass < TABLE_SERVICE_CLOCK_CAPACITY; ++pass) {
        const TableServicePhase *phase = FindTableServicePhase(pc);
        if (!phase) return false;
        for (unsigned i = 0u; i < phase->count; ++i) {
            const FixedSpanOpcode op = phase->opcodes[i];
            if (!TableServiceOpcode(clock, op, &projection)) return false;
            ProjectTableServiceIndex(&projection, op.pc);
        }
        if (phase->return_pc) {
            clock->next = 0x840000u | phase->return_pc;
            clock->returning = true;
        }
        if (!phase->branch) return true;
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xf13du: taken = cpu->ram[0x6000u] != 1u; target = 0xf161u; break;
        case 0xf163u: taken = cpu->ram[0x6000u] != 2u; target = 0xf16eu; break;
        case 0xf18bu: {
            const uint32_t address = 0x84f19du + projection.y;
            const unsigned offset = ((address >> 16) & 127u) * 32768u + (address & 32767u);
            if (offset + 1u >= g_snes->cart->romSize) return false;
            const uint8_t *word = g_snes->cart->rom + offset;
            taken = !(word[0] | word[1]); target = 0xf197u; break;
        }
        case 0xf79au: taken = (cpu->ram[0x30u] & 1u) != 0u; target = 0xf79fu; break;
        case 0xf7b7u: taken = projection.words != 0u; target = 0xf7a4u; break;
        case 0xf7ceu: taken = projection.words != 0u; target = 0xf7c1u; break;
        case 0xec8bu: taken = projection.x != 0u; target = 0xec85u; break;
        case 0xec9cu: taken = projection.y != 0u; target = 0xec93u; break;
        case 0xecbau: taken = projection.words != 0u; target = 0xeca7u; break;
        case 0xecceu: taken = projection.words != 0u; target = 0xecc1u; break;
        case 0xed02u: taken = projection.pairs != 0u; target = 0xece0u; break;
        case 0xed0cu: taken = projection.words != 0u; target = 0xecdbu; break;
        case 0xed22u: taken = projection.y != 0u; target = 0xed14u; break;
        case 0xed36u: taken = projection.y != 0u; target = 0xed30u; break;
        case 0xed3du: taken = !cpu->ram[0x30u]; target = 0xed6cu; break;
        case 0xed49u: taken = !((uint16_t)(cpu->A - 2u) & 0x8000u); target = 0xed6cu; break;
        case 0xed4eu: taken = cpu->A == 1u; target = 0xed5eu; break;
        case 0xee20u: taken = projection.y != 0u; target = 0xee17u; break;
        case 0xee47u: taken = projection.y != 0u; target = 0xee3eu; break;
        case 0xf7f9u: taken = projection.y != 0u; target = 0xf7f0u; break;
        case 0xf820u: taken = projection.y != 0u; target = 0xf817u; break;
        case 0xe9cfu: taken = (cpu->ram[0x4au] & 0x10u) != 0u; target = 0xe9dfu; break;
        case 0xe9d4u: {
            const unsigned offset = (cpu->DB == 0x7fu ? 0x10000u : 0u) + 0x71beu;
            taken = !((uint8_t)(cpu->ram[offset] - 1u) & 0x80u); target = 0xe9dfu; break;
        }
        default: return false;
        }
        const FixedSpanOpcode branch = {phase->branch, 2u, (uint8_t)(taken ? 3u : 2u), 0u};
        if (!TableServiceOpcode(clock, branch, &projection)) return false;
        pc = taken ? target : (uint16_t)(phase->branch + 2u);
    }
    return false;
}

static uint64_t TableServiceBudget(const TableServiceClock *clock) {
    uint64_t budget = 64u;
    for (unsigned i = 0u; i < clock->span.count; ++i) {
        const FixedSpanOpcode *op = clock->timing + i;
        budget += op->fetched * cpu_region_speed(clock->span.bank | op->pc) +
            op->data_bytes * 12u + (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    return budget + 40u * (budget / 1324u + 1u);
}

static bool TableServiceWindowSupported(const TableServiceClock *clock, bool nmi) {
    CpuState *cpu = clock->call.cpu;
    const uint64_t budget = TableServiceBudget(clock);
    if (cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget || !g_snes->dma ||
        g_snes->ram != cpu->ram || g_snes->beamMasterLast != cpu->master_cycles ||
        g_snes->hPos >= 1364u || g_snes->vPos >= 262u) return false;
    if (nmi) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
        if (!Lufia2DecompNmiHasInterruptOwner() || !Lufia2DecompFrameReturnCpuReady() ||
            clock->root != 0u || !g_snes->inNmi || g_snes->inIrq ||
            g_snes->hIrqEnabled || g_snes->vIrqEnabled || g_snes->vPos < 225u ||
            cpu->DB != 0x80u || cpu->D || cpu->m_flag != 1u || cpu->x_flag ||
            cpu->_flag_D || cpu->ram[(uint16_t)(cpu->S + 1u)] != 0x6au ||
            cpu->ram[(uint16_t)(cpu->S + 2u)] != 0u ||
            cpu->ram[(uint16_t)(cpu->S + 3u)] != 0x80u ||
            cpu->ram[(uint16_t)(cpu->S + 4u)] != 0x52u ||
            cpu->ram[(uint16_t)(cpu->S + 5u)] != 0x86u ||
            cpu->ram[0x67u] != 0x22u || cpu->ram[0x68u] != 0x2fu ||
            cpu->ram[0x69u] != 0xf1u || cpu->ram[0x6au] != 0x84u || cpu->ram[0x6bu] != 0x60u ||
            g_snes->dma->dmaBusy || g_snes->dma->dmaTimer) return false;
        for (unsigned channel = 0u; channel < 8u; ++channel)
            if (g_snes->dma->channel[channel].dmaActive) return false;
#else
        return false;
#endif
    } else if (!Lufia2BridgeTimedStepWindowSupported(cpu, table_service_entries[clock->root],
                    0x1ffcu, true, 1363u, budget) || !g_snes->hdmaBeamOff) return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if ((uint64_t)lines * 1364u - g_snes->hPos <= budget) return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

static bool PrepareTableServiceClock(TableServiceClock *clock, uint32_t pc, bool nmi) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->next = pc;
    clock->returning = false;
    if (!cpu->ram || !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x28000u ||
        pc >> 16 != 0x84u || cpu->PB != 0x84u || cpu->emulation ||
        cpu->m_flag > 1u || cpu->x_flag > 1u || cpu->host_return_valid > 3u ||
        cpu->host_return_valid == 1u || cpu->S < 0x1f20u || cpu->S > 0x1ff7u ||
        (clock->root && cpu->D) || (clock->root == 3u && cpu->_flag_D)) return false;
    const TableServicePhase *phase = FindTableServicePhase((uint16_t)pc);
    if (!phase) return false;
    const bool entry = pc == table_service_entries[clock->root];
    if (entry) {
        if (clock->root >= 2u && clock->root != 6u && cpu->x_flag) return false;
        clock->input_m = cpu->m_flag;
        clock->input_x = cpu->x_flag;
        clock->restore_x = cpu->x_flag;
    } else {
        if (cpu->x_flag) return false;
        const bool normalizes = pc == 0x84ee0fu || pc == 0x84ee36u ||
            pc == 0x84f7e8u || pc == 0x84f80fu;
        if (!normalizes && cpu->m_flag != phase->byte_mode) return false;
        if (clock->root == 6u)
            clock->restore_x = (cpu->ram[(uint16_t)(cpu->S + 1u)] >> 4u) & 1u;
    }
    if (clock->root ? (cpu->DB != 0x7eu && cpu->DB != 0x7fu) :
        (cpu->DB != 0u && cpu->DB != 0x80u && cpu->DB != 0x7eu && cpu->DB != 0x7fu)) return false;
    const TableServiceProjection projection = {cpu->X, cpu->Y,
        TableServiceWord(cpu, 0u), TableServiceWord(cpu, 2u)};
    return AppendTableServicePhase(clock, (uint16_t)pc, projection) && TableServiceWindowSupported(clock, nmi);
}

static uint8_t TableServiceChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    TableServiceClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size)) return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareTableServiceClock(clock, landing, false)) return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}

static Lufia2ExecutionResult RunTableServiceBody(TableServiceClock *clock) {
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock->span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(clock->call.cpu, &state);
    Lufia2ExecutionResult result;
    switch (clock->root) {
    case 0u: result = Lufia2CardTableUpdateHdma(&memory, &state); break;
    case 1u: result = Lufia2CardTableBuildHdma(&memory, &state); break;
    case 2u: result = Lufia2CardTableLoadAlternateTiles(&memory, &state); break;
    case 3u: result = Lufia2CardTableInitialize(&memory, &state, TableServiceChild, clock); break;
    case 4u: result = Lufia2CardTableLoadGraphics(&memory, &state, TableServiceChild, clock); break;
    case 5u: result = Lufia2CardTableLoadAlternateGraphics(&memory, &state, TableServiceChild, clock); break;
    default: result = Lufia2CardTableWaitFrame(&memory, &state, TableServiceChild, clock); break;
    }
    if (result.flow != LUFIA2_EXECUTION_CHILD_UNWOUND) Lufia2BridgeStoreCpuState(clock->call.cpu, &state);
    return result;
}

static RecompReturn ReturnTableServiceLong(CpuState *cpu, const ActorBridgeFrame *frame, uint32_t source) {
    const uint16_t stack = cpu->S;
    bool progress = false;
    (void)Lufia2DecompFrameReturnReadByte(cpu, source, &progress);
    cpu->S = (uint16_t)(cpu->S + 1u);
    const unsigned low = Lufia2DecompFrameReturnReadByte(cpu, cpu->S, &progress);
    cpu->S = (uint16_t)(cpu->S + 1u);
    const unsigned high = Lufia2DecompFrameReturnReadByte(cpu, cpu->S, &progress);
    cpu->S = (uint16_t)(cpu->S + 1u);
    const uint8_t bank = Lufia2DecompFrameReturnReadByte(cpu, cpu->S, &progress);
    Lufia2DecompFrameReturnAccountOpcode(cpu, 6u, cpu_region_speed(source) + 24u + 12u, progress);
    const uint32_t target = (uint32_t)bank << 16 | (uint16_t)((high << 8 | low) + 1u);
    cpu->PB = bank;
    return Lufia2BridgeResolveReturn(cpu, frame, 3u, source, stack, target);
}

RecompReturn Lufia2TimedCardTableService(CpuState *cpu, unsigned root) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    TableServiceClock clock;
    clock.root = root;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    const uint32_t entry = table_service_entries[root];
    if (frame.hrv != (root ? 2u : 3u) || !PrepareTableServiceClock(&clock, entry, false))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2ExecutionResult result = RunTableServiceBody(&clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && clock.next == result.pc && clock.span.index == clock.span.count && !clock.span.remaining);
    return root ? Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc) : ReturnTableServiceLong(cpu, &frame, result.pc);
}

void Lufia2CardTableHdmaHook(CpuState *cpu, uint32_t pc) {
    TableServiceClock clock;
    clock.root = 0u;
    clock.call = (ActorPushedCall){cpu, {0}, RECOMP_RETURN_NORMAL};
    if (pc != 0x84f12fu || !PrepareTableServiceClock(&clock, pc, true)) return;
    const Lufia2ExecutionResult result = RunTableServiceBody(&clock);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x84f172u &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2DecompFrameReturnComplete(clock.span.count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_TABLE_MOTION)
typedef struct TableMotionOpcode {
    FixedSpanOpcode timing;
    uint16_t read_base;
    uint8_t read_index;
    int8_t advance_x, advance_y;
} TableMotionOpcode;

enum {
    MOTION_PC_E9E3 = 0u,
    MOTION_PC_E9E4 = 1u,
    MOTION_PC_E9E6 = 2u,
    MOTION_PC_E9E9 = 3u,
    MOTION_PC_E9EB = 4u,
    MOTION_PC_E9EC = 5u,
    MOTION_PC_E9ED = 6u,
    MOTION_PC_E9EE = 7u,
    MOTION_PC_E9F1 = 8u,
    MOTION_PC_E9F3 = 9u,
    MOTION_PC_E9F5 = 10u,
    MOTION_PC_E9F6 = 11u,
    MOTION_PC_E9F9 = 12u,
    MOTION_PC_E9FB = 13u,
    MOTION_PC_E9FE = 14u,
    MOTION_PC_EA00 = 15u,
    MOTION_PC_EA03 = 16u,
    MOTION_PC_EA04 = 17u,
    MOTION_PC_EA07 = 18u,
    MOTION_PC_EA09 = 19u,
    MOTION_PC_EA0C = 20u,
    MOTION_PC_EA0F = 21u,
    MOTION_PC_EA12 = 22u,
    MOTION_PC_EA15 = 23u,
    MOTION_PC_EA17 = 24u,
    MOTION_PC_EA18 = 25u,
    MOTION_PC_EA1B = 26u,
    MOTION_PC_EA1D = 27u,
    MOTION_PC_EA20 = 28u,
    MOTION_PC_EA23 = 29u,
    MOTION_PC_EA24 = 30u,
    MOTION_PC_EA25 = 31u,
    MOTION_PC_EA26 = 32u,
    MOTION_PC_EA27 = 33u,
    MOTION_PC_EA28 = 34u,
    MOTION_PC_EA29 = 35u,
    MOTION_PC_EA2B = 36u,
    MOTION_PC_EA2C = 37u,
    MOTION_PC_EA2D = 38u,
    MOTION_PC_EA2F = 39u,
    MOTION_PC_EA30 = 40u,
    MOTION_PC_EA33 = 41u,
    MOTION_PC_EA34 = 42u,
    MOTION_PC_EA36 = 43u,
    MOTION_PC_EA39 = 44u,
    MOTION_PC_EA3A = 45u,
    MOTION_PC_EA3B = 46u,
    MOTION_PC_EA3C = 47u,
    MOTION_PC_EA3D = 48u,
    MOTION_PC_EA3E = 49u,
    MOTION_PC_EA40 = 50u,
    MOTION_PC_EA42 = 51u,
    MOTION_PC_EA44 = 52u,
    MOTION_PC_EA47 = 53u,
    MOTION_PC_EA49 = 54u,
    MOTION_PC_EA4A = 55u,
    MOTION_PC_EA4B = 56u,
    MOTION_PC_EA4C = 57u,
    MOTION_PC_EA4D = 58u,
    MOTION_PC_EA4E = 59u,
    MOTION_PC_EA50 = 60u,
    MOTION_PC_EA52 = 61u,
    MOTION_PC_EA54 = 62u,
    MOTION_PC_EA56 = 63u,
    MOTION_PC_EA59 = 64u,
    MOTION_PC_EA5B = 65u,
    MOTION_PC_EA5E = 66u,
    MOTION_PC_EA60 = 67u,
    MOTION_PC_EA63 = 68u,
    MOTION_PC_EA64 = 69u,
    MOTION_PC_EA65 = 70u,
    MOTION_PC_EA66 = 71u,
    MOTION_PC_EA69 = 72u,
    MOTION_PC_EA6C = 73u,
    MOTION_PC_EA6F = 74u,
    MOTION_PC_EA72 = 75u,
    MOTION_PC_EA74 = 76u,
    MOTION_PC_EA77 = 77u,
    MOTION_PC_EA79 = 78u,
    MOTION_PC_EA7C = 79u,
    MOTION_PC_EA7D = 80u,
    MOTION_PC_EA7E = 81u,
    MOTION_PC_EA7F = 82u,
    MOTION_PC_EA82 = 83u,
    MOTION_PC_EA85 = 84u,
    MOTION_PC_EA88 = 85u,
    MOTION_PC_EA8B = 86u,
    MOTION_PC_EA8D = 87u,
    MOTION_PC_EA90 = 88u,
    MOTION_PC_EA92 = 89u,
    MOTION_PC_EA95 = 90u,
    MOTION_PC_EA96 = 91u,
    MOTION_PC_EA97 = 92u,
    MOTION_PC_EA98 = 93u,
    MOTION_PC_EA9B = 94u,
    MOTION_PC_EA9E = 95u,
    MOTION_PC_EAA1 = 96u,
    MOTION_PC_EAA2 = 97u,
    MOTION_PC_EAA3 = 98u,
    MOTION_PC_EAA4 = 99u,
    MOTION_PC_EAA5 = 100u,
    MOTION_PC_EAA7 = 101u,
    MOTION_PC_EAA8 = 102u,
    MOTION_PC_EAA9 = 103u,
    MOTION_PC_EAAA = 104u,
    MOTION_PC_EAAB = 105u,
    MOTION_PC_EAAD = 106u,
    MOTION_PC_EAAF = 107u,
    MOTION_PC_EAB2 = 108u,
    MOTION_PC_EAB4 = 109u,
    MOTION_PC_EAB6 = 110u,
    MOTION_PC_EAB8 = 111u,
    MOTION_PC_EABB = 112u,
    MOTION_PC_EABD = 113u,
    MOTION_PC_EAC0 = 114u,
    MOTION_PC_EAC2 = 115u,
    MOTION_PC_EAC5 = 116u,
    MOTION_PC_EAC7 = 117u,
    MOTION_PC_EAC8 = 118u,
    MOTION_PC_EACB = 119u,
    MOTION_PC_EACC = 120u,
    MOTION_PC_EACD = 121u,
    MOTION_PC_EACE = 122u,
    MOTION_PC_EACF = 123u,
    MOTION_PC_EAD0 = 124u,
    MOTION_PC_EAD1 = 125u,
    MOTION_PC_EAD2 = 126u,
    MOTION_PC_EAD4 = 127u,
    MOTION_PC_EAD6 = 128u,
    MOTION_PC_EAD8 = 129u,
    MOTION_PC_EADB = 130u,
    MOTION_PC_EADC = 131u,
    MOTION_PC_EADD = 132u,
    MOTION_PC_EAE0 = 133u,
    MOTION_PC_EAE3 = 134u,
    MOTION_PC_EAE4 = 135u,
    MOTION_PC_EAE5 = 136u,
    MOTION_PC_EAE7 = 137u,
    MOTION_PC_EAE8 = 138u,
    MOTION_PC_EAEB = 139u,
    MOTION_PC_EAEE = 140u,
    MOTION_PC_EAEF = 141u,
    MOTION_PC_EAF0 = 142u,
    MOTION_PC_EAF1 = 143u,
    MOTION_PC_EAF2 = 144u,
    MOTION_PC_EAF5 = 145u,
    MOTION_PC_EAF8 = 146u,
    MOTION_PC_EAF9 = 147u,
    MOTION_PC_EAFA = 148u,
    MOTION_PC_EAFC = 149u,
    MOTION_PC_EAFD = 150u,
    MOTION_PC_EB00 = 151u,
    MOTION_PC_EB03 = 152u,
    MOTION_PC_EB04 = 153u,
    MOTION_PC_EB05 = 154u,
    MOTION_PC_EB06 = 155u,
    MOTION_PC_EB07 = 156u,
    MOTION_PC_EB0A = 157u,
    MOTION_PC_EB0D = 158u,
    MOTION_PC_EB0E = 159u,
    MOTION_PC_EB0F = 160u,
    MOTION_PC_EB11 = 161u,
    MOTION_PC_EB12 = 162u,
    MOTION_PC_EB15 = 163u,
    MOTION_PC_EB18 = 164u,
    MOTION_PC_EB19 = 165u,
    MOTION_PC_EB1A = 166u,
    MOTION_PC_EB1B = 167u,
    MOTION_PC_EB1C = 168u,
    MOTION_PC_EB1F = 169u,
    MOTION_PC_EB22 = 170u,
    MOTION_PC_EB23 = 171u,
    MOTION_PC_EB24 = 172u,
    MOTION_PC_EB26 = 173u,
    MOTION_PC_EB28 = 174u,
    MOTION_PC_EB29 = 175u,
    MOTION_PC_EB2C = 176u,
    MOTION_PC_EB2E = 177u,
    MOTION_PC_EB30 = 178u,
    MOTION_PC_EB32 = 179u,
    MOTION_PC_EB35 = 180u,
    MOTION_PC_ED9E = 181u,
    MOTION_PC_EDA1 = 182u,
    MOTION_PC_EDA4 = 183u,
    MOTION_PC_EDA7 = 184u,
    MOTION_PC_EDAA = 185u,
    MOTION_PC_EDAB = 186u,
    MOTION_PC_EDAC = 187u,
    MOTION_PC_EDAD = 188u,
    MOTION_PC_EDAF = 189u,
    MOTION_PC_EDB2 = 190u,
    MOTION_PC_EDB5 = 191u,
    MOTION_PC_EDB8 = 192u,
    MOTION_PC_EDB9 = 193u,
    MOTION_PC_EDBA = 194u,
    MOTION_PC_EDBB = 195u,
    MOTION_PC_EDBD = 196u,
    MOTION_PC_EDBF = 197u,
    MOTION_PC_EDC1 = 198u,
    MOTION_PC_EDC3 = 199u,
    MOTION_PC_EDC5 = 200u,
    MOTION_PC_EDC8 = 201u,
    MOTION_PC_EDCA = 202u,
    MOTION_PC_EDCB = 203u,
    MOTION_PC_EDCE = 204u,
    MOTION_PC_EDD0 = 205u,
    MOTION_PC_EDD3 = 206u,
    MOTION_PC_EDD5 = 207u,
    MOTION_PC_EDD8 = 208u,
    MOTION_PC_EDDB = 209u,
    MOTION_PC_EDDE = 210u,
    MOTION_PC_EDE0 = 211u,
    MOTION_PC_EDE3 = 212u,
    MOTION_PC_EDE5 = 213u,
    MOTION_PC_EDE6 = 214u,
    MOTION_PC_EDE7 = 215u,
    MOTION_PC_EDEA = 216u,
    MOTION_PC_EDEC = 217u,
    MOTION_PC_EDED = 218u,
    MOTION_PC_EDEE = 219u,
    MOTION_PC_EDF1 = 220u,
    MOTION_PC_EDF3 = 221u,
    MOTION_PC_EDF6 = 222u,
    MOTION_PC_EDF7 = 223u,
    MOTION_PC_EDF9 = 224u,
    MOTION_PC_F034 = 225u,
    MOTION_PC_F035 = 226u,
    MOTION_PC_F037 = 227u,
    MOTION_PC_F03A = 228u,
    MOTION_PC_F03C = 229u,
    MOTION_PC_F03F = 230u,
    MOTION_PC_F041 = 231u,
    MOTION_PC_F044 = 232u,
    MOTION_PC_F047 = 233u,
    MOTION_PC_F04A = 234u,
    MOTION_PC_F04D = 235u,
    MOTION_PC_F04F = 236u,
    MOTION_PC_F052 = 237u,
    MOTION_PC_F055 = 238u,
    MOTION_PC_F057 = 239u,
    MOTION_PC_F05A = 240u,
    MOTION_PC_F05D = 241u,
    MOTION_PC_F05F = 242u,
    MOTION_PC_F062 = 243u,
    MOTION_PC_F064 = 244u,
    MOTION_PC_F067 = 245u,
    MOTION_PC_F06A = 246u,
    MOTION_PC_F06C = 247u,
    MOTION_PC_F06F = 248u,
    MOTION_PC_F071 = 249u,
    MOTION_PC_F072 = 250u,
    MOTION_PC_F073 = 251u,
    MOTION_PC_F074 = 252u,
    MOTION_PC_F075 = 253u,
    MOTION_PC_F078 = 254u,
    MOTION_PC_F07A = 255u,
    MOTION_PC_F07D = 256u,
    MOTION_PC_F080 = 257u,
    MOTION_PC_F083 = 258u,
    MOTION_PC_F085 = 259u,
    MOTION_PC_F088 = 260u,
    MOTION_PC_F089 = 261u,
    MOTION_PC_F08A = 262u,
    MOTION_PC_F08B = 263u,
    MOTION_PC_F08D = 264u,
    MOTION_PC_F08F = 265u,
    MOTION_PC_F090 = 266u,
    MOTION_PC_F093 = 267u,
    MOTION_PC_F095 = 268u,
    MOTION_PC_F096 = 269u,
    MOTION_PC_F098 = 270u,
    MOTION_PC_F09A = 271u,
    MOTION_PC_F09B = 272u,
    MOTION_PC_F09C = 273u,
    MOTION_PC_F09F = 274u,
    MOTION_PC_F0A1 = 275u,
    MOTION_PC_F0A4 = 276u,
    MOTION_PC_F0A7 = 277u,
    MOTION_PC_F0A8 = 278u,
    MOTION_PC_F0AB = 279u,
    MOTION_PC_F0AD = 280u,
    MOTION_PC_F0AE = 281u,
    MOTION_PC_F0AF = 282u,
    MOTION_PC_F0B2 = 283u,
    MOTION_PC_F0B4 = 284u,
    MOTION_PC_F0B5 = 285u,
    MOTION_PC_F0B6 = 286u,
    MOTION_PC_F0B7 = 287u,
    MOTION_PC_F0B8 = 288u,
    MOTION_PC_F0B9 = 289u,
    MOTION_PC_F0BA = 290u,
    MOTION_PC_F0BB = 291u,
    MOTION_PC_F0BC = 292u,
    MOTION_PC_F0BF = 293u,
    MOTION_PC_F0C1 = 294u,
    MOTION_PC_F0C4 = 295u,
    MOTION_PC_F0C6 = 296u,
    MOTION_PC_F0C9 = 297u,
    MOTION_PC_F0CA = 298u,
    MOTION_PC_F0CB = 299u,
    MOTION_PC_F0CD = 300u,
    MOTION_PC_F0D0 = 301u,
    MOTION_PC_F0D3 = 302u,
    MOTION_PC_F0D4 = 303u,
    MOTION_PC_F0D7 = 304u,
    MOTION_PC_F0D9 = 305u,
    MOTION_PC_F0DC = 306u,
    MOTION_PC_F0DF = 307u,
    MOTION_PC_F0E2 = 308u,
    MOTION_PC_F0E4 = 309u,
    MOTION_PC_F0E7 = 310u,
    MOTION_PC_F0E9 = 311u,
    MOTION_PC_F0EC = 312u,
    MOTION_PC_F0EF = 313u,
    MOTION_PC_F0F1 = 314u,
    MOTION_PC_F0F4 = 315u,
    MOTION_PC_F0F6 = 316u,
    MOTION_PC_F0F9 = 317u,
    MOTION_PC_F0FB = 318u,
    MOTION_PC_F0FE = 319u,
    MOTION_PC_F101 = 320u,
    MOTION_PC_F104 = 321u,
    MOTION_PC_F105 = 322u,
    MOTION_PC_F106 = 323u,
    MOTION_PC_F107 = 324u,
    MOTION_PC_F108 = 325u,
    MOTION_PC_F10A = 326u,
    MOTION_PC_F10C = 327u,
    MOTION_PC_F10E = 328u,
    MOTION_PC_F111 = 329u,
    MOTION_PC_F114 = 330u,
    MOTION_PC_F116 = 331u,
    MOTION_PC_F119 = 332u,
    MOTION_PC_F11A = 333u,
    MOTION_PC_F11B = 334u,
    MOTION_PC_F11C = 335u,
    MOTION_PC_F11E = 336u,
    MOTION_PC_F120 = 337u,
    MOTION_PC_F121 = 338u,
    MOTION_PC_F124 = 339u,
    MOTION_PC_F126 = 340u,
    MOTION_PC_F127 = 341u,
    MOTION_PC_F129 = 342u,
    MOTION_PC_F12B = 343u,
    MOTION_PC_F12C = 344u,
    MOTION_PC_F12D = 345u,
    MOTION_PC_F12E = 346u,
};

static const TableMotionOpcode table_motion_opcodes[] = {
    {{0xe9e3u, 1u, 3u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xe9e4u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9e6u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9e9u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xe9ebu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9ecu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9edu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9eeu, 3u, 5u, 2u}, 0x7124u, 1u, 0, 0},
    {{0xe9f1u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9f3u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xe9f5u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9f6u, 3u, 5u, 2u}, 0x712au, 1u, 0, 0},
    {{0xe9f9u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xe9fbu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xe9feu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea00u, 3u, 5u, 2u}, 0x7000u, 1u, 0, 0},
    {{0xea03u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea04u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea07u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea09u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea0cu, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea0fu, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea12u, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea15u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea17u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea18u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea1bu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea1du, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea20u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea23u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea24u, 1u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea25u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea26u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea27u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea28u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea29u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea2bu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea2cu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea2du, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea2fu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea30u, 3u, 5u, 2u}, 0x0100u, 1u, 0, 0},
    {{0xea33u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea34u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea36u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea39u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xea3au, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xea3bu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xea3cu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xea3du, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xea3eu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea40u, 2u, 7u, 4u}, 0x0000u, 0u, 0, 0},
    {{0xea42u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea44u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea47u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea49u, 1u, 4u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xea4au, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea4bu, 1u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea4cu, 1u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea4du, 1u, 3u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xea4eu, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea50u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea52u, 2u, 3u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xea54u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea56u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea59u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea5bu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea5eu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea60u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea63u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea64u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea65u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea66u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea69u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea6cu, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea6fu, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea72u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea74u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea77u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea79u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea7cu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea7du, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea7eu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea7fu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea82u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea85u, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea88u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea8bu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea8du, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea90u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea92u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xea95u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea96u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea97u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea98u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea9bu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xea9eu, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaa1u, 1u, 4u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xeaa2u, 1u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaa3u, 1u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaa4u, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeaa5u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaa7u, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xeaa8u, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xeaa9u, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xeaaau, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xeaabu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaadu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaafu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeab2u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeab4u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeab6u, 2u, 7u, 5u}, 0x0000u, 0u, 0, 0},
    {{0xeab8u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeabbu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeabdu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeac0u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeac2u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeac5u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeac7u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeac8u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeacbu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeaccu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeacdu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeaceu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeacfu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xead0u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xead1u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xead2u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xead4u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xead6u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xead8u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeadbu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeadcu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeaddu, 3u, 5u, 2u}, 0x70b4u, 1u, 0, 0},
    {{0xeae0u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeae3u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeae4u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeae5u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeae7u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeae8u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeaebu, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaeeu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeaefu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeaf0u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xeaf1u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xeaf2u, 3u, 5u, 2u}, 0x70b4u, 1u, 0, 0},
    {{0xeaf5u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeaf8u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeaf9u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeafau, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeafcu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeafdu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeb00u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb03u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb04u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb05u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xeb06u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xeb07u, 3u, 5u, 2u}, 0x70b4u, 1u, 0, 0},
    {{0xeb0au, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb0du, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb0eu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb0fu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb11u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeb12u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeb15u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb18u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb19u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb1au, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xeb1bu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xeb1cu, 3u, 5u, 2u}, 0x70b4u, 1u, 0, 0},
    {{0xeb1fu, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb22u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb23u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 1},
    {{0xeb24u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb26u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb28u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeb29u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeb2cu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeb2eu, 2u, 7u, 4u}, 0x0000u, 0u, 0, 0},
    {{0xeb30u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeb32u, 3u, 4u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeb35u, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xed9eu, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xeda1u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeda4u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeda7u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedaau, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xedabu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xedacu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedadu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedafu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedb2u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedb5u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedb8u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xedb9u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xedbau, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedbbu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedbdu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedbfu, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedc1u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedc3u, 2u, 3u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xedc5u, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedc8u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedcau, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedcbu, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedceu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedd0u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedd3u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedd5u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedd8u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeddbu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xeddeu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xede0u, 3u, 5u, 2u}, 0x7104u, 1u, 0, 0},
    {{0xede3u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xede5u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xede6u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xede7u, 3u, 5u, 2u}, 0x7104u, 1u, 0, 0},
    {{0xedeau, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedecu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xededu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xedeeu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedf1u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedf3u, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xedf6u, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xedf7u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xedf9u, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf034u, 1u, 3u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xf035u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf037u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf03au, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf03cu, 3u, 8u, 4u}, 0x0000u, 0u, 0, 0},
    {{0xf03fu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf041u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf044u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf047u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf04au, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf04du, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf04fu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf052u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf055u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf057u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf05au, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf05du, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf05fu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf062u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf064u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf067u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf06au, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf06cu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf06fu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf071u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf072u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf073u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf074u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf075u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf078u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf07au, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf07du, 3u, 5u, 2u}, 0x2000u, 1u, 0, 0},
    {{0xf080u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf083u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf085u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf088u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf089u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf08au, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xf08bu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf08du, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf08fu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf090u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf093u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf095u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf096u, 2u, 7u, 4u}, 0x0000u, 0u, 0, 0},
    {{0xf098u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf09au, 1u, 4u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xf09bu, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf09cu, 3u, 8u, 4u}, 0x0000u, 0u, 0, 0},
    {{0xf09fu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0a1u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0a4u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0a7u, 1u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0a8u, 3u, 5u, 2u}, 0x7104u, 1u, 0, 0},
    {{0xf0abu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0adu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf0aeu, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf0afu, 3u, 5u, 2u}, 0x7104u, 1u, 0, 0},
    {{0xf0b2u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0b4u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf0b5u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf0b6u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0b7u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0b8u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0b9u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0bau, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0bbu, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0bcu, 3u, 5u, 2u}, 0x7188u, 2u, 0, 0},
    {{0xf0bfu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0c1u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0c4u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0c6u, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0c9u, 1u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0cau, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xf0cbu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0cdu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0d0u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0d3u, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0d4u, 3u, 8u, 4u}, 0x0000u, 0u, 0, 0},
    {{0xf0d7u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0d9u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0dcu, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0dfu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0e2u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0e4u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0e7u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0e9u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0ecu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0efu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0f1u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0f4u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0f6u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf0f9u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0fbu, 3u, 6u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf0feu, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf101u, 3u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf104u, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf105u, 1u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf106u, 1u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf107u, 1u, 3u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xf108u, 2u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf10au, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf10cu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf10eu, 3u, 5u, 2u}, 0x2000u, 1u, 0, 0},
    {{0xf111u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf114u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf116u, 3u, 7u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf119u, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf11au, 1u, 2u, 0u}, 0x0000u, 0u, 1, 0},
    {{0xf11bu, 1u, 2u, 0u}, 0x0000u, 0u, 0, -1},
    {{0xf11cu, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf11eu, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf120u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf121u, 3u, 3u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf124u, 2u, 4u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf126u, 1u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf127u, 2u, 7u, 4u}, 0x0000u, 0u, 0, 0},
    {{0xf129u, 2u, 2u, 0u}, 0x0000u, 0u, 0, 0},
    {{0xf12bu, 1u, 4u, 1u}, 0x0000u, 0u, 0, 0},
    {{0xf12cu, 1u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf12du, 1u, 5u, 2u}, 0x0000u, 0u, 0, 0},
    {{0xf12eu, 1u, 6u, 0u}, 0x0000u, 0u, 0, 0},
};

enum { TABLE_MOTION_CAPACITY = 4096u };
typedef struct TableMotionClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[TABLE_MOTION_CAPACITY];
    ActorPushedCall call;
    unsigned root;
    uint32_t next;
    bool returning;
} TableMotionClock;
static const uint32_t table_motion_entries[] = {
    0x84e9e3u,0x84ea4bu,0x84eaa5u,0x84ed9eu,0x84edcbu,
    0x84f034u,0x84f09cu,0x84f0d4u,0x84f105u
};
static const uint32_t table_motion_ends[] = {
    0x84ea4au,0x84eaa4u,0x84eb35u,0x84edcau,0x84edf9u,
    0x84f09bu,0x84f0d3u,0x84f104u,0x84f12eu
};
static bool MotionOpcode(TableMotionClock *clock, FixedSpanOpcode op) {
    if (clock->span.count == TABLE_MOTION_CAPACITY) return false;
    clock->timing[clock->span.count++] = op;
    return true;
}
static bool MotionRange(TableMotionClock *clock, unsigned first, unsigned last,
                         uint16_t x, uint16_t y) {
    for (unsigned index = first; index <= last; ++index) {
        const TableMotionOpcode *record = table_motion_opcodes + index;
        FixedSpanOpcode op = record->timing;
        if (record->read_index) {
            const uint16_t offset = record->read_index == 1u ? x : y;
            op.cycles = (uint8_t)(op.cycles +
                ((record->read_base >> 8) != ((record->read_base + offset) >> 8)));
        }
        if (!MotionOpcode(clock, op)) return false;
        x = (uint16_t)(x + record->advance_x);
        y = (uint16_t)(y + record->advance_y);
    }
    return true;
}
static bool MotionBranch(TableMotionClock *clock, unsigned index, bool taken) {
    FixedSpanOpcode op = table_motion_opcodes[index].timing;
    op.cycles = taken ? 3u : 2u;
    return MotionOpcode(clock, op);
}
#define MR(first,last,x,y) do { if (!MotionRange(clock, MOTION_PC_##first, MOTION_PC_##last, (uint16_t)(x), (uint16_t)(y))) return false; } while (0)
#define MB(pc,taken) do { if (!MotionBranch(clock, MOTION_PC_##pc, taken)) return false; } while (0)
#define MC(site) do { MR(site,site,0u,0u); clock->next = 0x840000u | (table_motion_opcodes[MOTION_PC_##site].timing.pc + 3u); clock->returning = false; return true; } while (0)

static bool PlanMovingColumns(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    unsigned column = pc == 0xe9e3u ? 0u : Lufia2CardTableReadLowWramWord(cpu, 0x11u);
    if (column >= 3u || (pc != 0xe9e3u && (pc != 0xea15u || cpu->X != column * 2u))) return false;
    if (pc == 0xe9e3u) { MR(E9E3,E9E9,0u,0u); }
    for (; column < 3u; ++column) {
        const uint16_t x = (uint16_t)(column * 2u);
        bool moving = true;
        if (pc == 0xea15u) { MR(EA15,EA1B,x,0u); }
        else {
            MR(E9EB,E9EE,x,0u);
            const uint16_t step = Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7124u + x));
            moving = step != 0u;
            MB(E9F1,!moving);
            if (moving) {
                MR(E9F3,E9FB,x,0u);
                const uint16_t position = (uint16_t)(step + Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x712au + x)));
                const bool below = ((uint16_t)(position - 0x1c00u) & 0x8000u) != 0u;
                MB(E9FE,below);
                if (!below) {
                    MR(EA00,EA04,x,0u);
                    const uint16_t speed = (uint16_t)(Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7000u + x)) - 1u);
                    const bool keep = ((uint16_t)(speed - 5u) & 0x8000u) == 0u;
                    MB(EA07,keep);
                    if (!keep) { MR(EA09,EA09,x,0u); }
                    MR(EA0C,EA0F,x,0u);
                    MC(EA12);
                }
            }
        }
        if (moving) {
            MR(EA1D,EA2F,x,0u);
            for (unsigned sprite = 0u; sprite < 24u; ++sprite) {
                MR(EA30,EA3D,column * 96u + sprite * 4u,24u - sprite);
                MB(EA3E,sprite != 23u);
            }
        }
        MR(EA40,EA44,0u,0u);
        MB(EA47,column != 2u);
        pc = 0xe9ebu;
    }
    MR(EA49,EA49,0u,0u);
    return true;
}
static bool PlanRefreshColumns(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    unsigned column;
    switch (pc) {
    case 0xea4bu: column = 0u; MR(EA4B,EA54,0u,0u); break;
    case 0xea6fu: column = 1u; break;
    case 0xea88u: column = 2u; break;
    case 0xeaa1u: column = 3u; break;
    default: return false;
    }
    for (; column < 3u; ++column) {
        const bool moving = Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x712au + column * 2u)) != 0u;
        switch (column) {
        case 0u:
            MR(EA56,EA56,0u,0u); MB(EA59,moving);
            if (!moving) { MR(EA5B,EA69,0u,0u); MC(EA6C); }
            break;
        case 1u:
            MR(EA6F,EA6F,0u,0u); MB(EA72,moving);
            if (!moving) { MR(EA74,EA82,0u,0u); MC(EA85); }
            break;
        default:
            MR(EA88,EA88,0u,0u); MB(EA8B,moving);
            if (!moving) { MR(EA8D,EA9B,0u,0u); MC(EA9E); }
            break;
        }
    }
    MR(EAA1,EAA3,0u,0u);
    return true;
}
static bool PlanDrawColumn(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const uint16_t pointer = Lufia2CardTableReadLowWramWord(cpu, 8u);
    if (pc != 0xeaa5u || cpu->X > 0x120u || cpu->Y < 4u || cpu->Y > 60u ||
        cpu->ram[0xau] != 0x7eu || (pointer != 0x7006u && pointer != 0x7040u && pointer != 0x707au)) return false;
    MR(EAA5,EAB2,0u,0u);
    for (unsigned row = 0u; row < 6u; ++row) {
        const uint16_t source = (uint16_t)(cpu->Y - 4u + row * 2u);
        uint16_t symbol = Lufia2CardTableReadLowWramWord(cpu, pointer + source);
        MR(EAB4,EAB8,0u,source);
        MB(EABB,source != 48u);
        if (source == 48u) { MR(EABD,EAC0,0u,source); symbol = 9u; }
        else {
            MR(EAC2,EAC2,0u,source);
            const bool below = ((uint16_t)(symbol - 8u) & 0x8000u) != 0u;
            MB(EAC5,below);
            if (!below) { MR(EAC7,EAC8,0u,source); symbol = (uint16_t)(symbol - 3u); }
        }
        const uint16_t tile = (uint16_t)((symbol << 3) | (symbol >> 14));
        MR(EACB,EB2E,tile,cpu->X + row * 16u);
        MB(EB30,row == 5u);
        if (row != 5u) { MR(EB32,EB32,0u,0u); }
    }
    return true;
}
static bool PlanRoundReset(TableMotionClock *clock, uint16_t pc) {
    if (pc == 0xedc8u) { MR(EDC8,EDC8,0u,0u); return true; }
    if (pc != 0xed9eu) return false;
    MR(ED9E,EDA4,0u,0u);
    for (unsigned word = 0u; word < 6u; ++word) {
        MR(EDA7,EDAC,word * 2u,0u); MB(EDAD,word != 5u);
    }
    MR(EDAF,EDB2,0u,0u);
    for (unsigned word = 0u; word < 4u; ++word) {
        MR(EDB5,EDBA,word * 2u,0u); MB(EDBB,word != 3u);
    }
    MR(EDBD,EDC3,0u,0u);
    MC(EDC5);
}
static bool PlanRestoreLines(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    unsigned x = 0u;
    if (pc == 0xedcbu) {
        MR(EDCB,EDCB,0u,0u);
        const bool ordinary = Lufia2CardTableReadBankedWramWord(cpu, 0x71b0u) == 0u;
        MB(EDCE,ordinary);
        if (ordinary) { MR(EDD5,EDD5,0u,0u); }
        else { MR(EDD0,EDD3,0u,0u); }
        MR(EDD8,EDDE,0u,0u);
    } else if (pc == 0xedf6u) {
        if (!cpu->Y || cpu->Y > 8u || cpu->X > 32u || (cpu->X & 3u)) return false;
        MR(EDF6,EDF6,0u,0u); MB(EDF7,cpu->Y != 1u);
        if (cpu->Y == 1u) return true;
        x = cpu->X;
    } else return false;
    MR(EDE0,EDF1,x,0u);
    MC(EDF3);
}
static bool PlanPanelAttributes(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc != 0xf034u) return false;
    MR(F034,F037,0u,0u);
    const bool disabled = Lufia2CardTableReadBankedWramWord(cpu, 0x71b0u) == 0u;
    MB(F03A,disabled);
    if (!disabled) {
        MR(F03C,F03C,0u,0u);
        const bool waiting = Lufia2CardTableReadBankedWramWord(cpu, 0x71b8u) != 1u;
        MB(F03F,waiting);
        if (!waiting) {
            MR(F041,F04A,0u,0u);
            const uint16_t flags = Lufia2CardTableReadBankedWramWord(cpu, 0x71bcu);
            MB(F04D,flags == 0u);
            if (flags) {
                MR(F04F,F052,0u,0u); MB(F055,(flags & 8u) != 0u);
                if (!(flags & 8u)) {
                    MR(F057,F05A,0u,0u);
                    const bool different = Lufia2CardTableReadBankedWramWord(cpu, 0x71bau) != 0x400u;
                    MB(F05D,different);
                    if (!different) { MR(F05F,F05F,0u,0u); }
                }
            }
            MR(F062,F078,0u,0u);
            for (unsigned row = 0u; row < 6u; ++row) {
                if (row) { MR(F07A,F07A,0u,0u); }
                const unsigned cells = row ? 6u : 4u;
                for (unsigned cell = 0u; cell < cells; ++cell) {
                    MR(F07D,F08A,(row ? 0xf4u + row * 0x40u : 0xf8u) + cell * 2u,0u);
                    MB(F08B,cell + 1u != cells);
                }
                MR(F08D,F096,0u,0u); MB(F098,row != 5u);
            }
        }
    }
    MR(F09A,F09A,0u,0u);
    return true;
}
static bool PlanActiveLines(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    unsigned remaining = 5u, x = 0u;
    if (pc == 0xf09cu) {
        MR(F09C,F09C,0u,0u);
        const bool waiting = Lufia2CardTableReadBankedWramWord(cpu, 0x7192u) != 1u;
        MB(F09F,waiting);
        if (waiting) return true;
        MR(F0A1,F0A4,0u,0u);
    } else if (pc == 0xf0c9u) {
        remaining = Lufia2CardTableReadLowWramWord(cpu, cpu->S + 1u);
        if (!remaining || remaining > 5u || cpu->X > 20u || (cpu->X & 3u)) return false;
        MR(F0C9,F0CA,0u,0u); MB(F0CB,remaining != 1u);
        --remaining;
        x = cpu->X;
    } else return false;
    while (remaining) {
        MR(F0A7,F0BC,x,x / 2u);
        const bool inactive = Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7188u + x / 2u)) == 0u;
        MB(F0BF,inactive);
        if (!inactive) { MR(F0C1,F0C4,0u,0u); MC(F0C6); }
        MR(F0C9,F0CA,0u,0u); MB(F0CB,remaining != 1u);
        --remaining; x += 4u;
    }
    MR(F0CD,F0D0,0u,0u);
    return true;
}
static bool PlanAccentAttributes(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xf0feu) { MR(F0FE,F101,0u,0u); return true; }
    if (pc != 0xf0d4u) return false;
    MR(F0D4,F0D4,0u,0u);
    const bool waiting = Lufia2CardTableReadBankedWramWord(cpu, 0x71b4u) != 1u;
    MB(F0D7,waiting);
    if (waiting) return true;
    MR(F0D9,F0DF,0u,0u);
    const bool same = Lufia2CardTableReadBankedWramWord(cpu, 0x71b2u) == 0x1800u;
    MB(F0E2,same);
    if (!same) { MR(F0E4,F0E4,0u,0u); }
    MR(F0E7,F0F9,0u,0u);
    MC(F0FB);
}
static bool PlanTileAttributes(TableMotionClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const unsigned width = Lufia2CardTableReadLowWramWord(cpu,0u), rows = Lufia2CardTableReadLowWramWord(cpu,6u);
    const unsigned origin = Lufia2CardTableReadLowWramWord(cpu,2u);
    if (pc != 0xf105u || !width || width > 16u || !rows || rows > 8u ||
        origin + (rows - 1u) * 0x40u + width * 2u > 0x2000u) return false;
    MR(F105,F10A,0u,0u);
    for (unsigned row = 0u; row < rows; ++row) {
        MR(F10C,F10C,0u,0u);
        for (unsigned cell = 0u; cell < width; ++cell) {
            MR(F10E,F11B,origin + row * 0x40u + cell * 2u,0u);
            MB(F11C,cell + 1u != width);
        }
        MR(F11E,F127,0u,0u); MB(F129,row + 1u != rows);
    }
    MR(F12B,F12D,0u,0u);
    return true;
}
#undef MR
#undef MB
#undef MC
static uint64_t MotionBudget(const TableMotionClock *clock) {
    uint64_t budget = 64u;
    for (unsigned i = 0u; i < clock->span.count; ++i) {
        const FixedSpanOpcode *op = clock->timing + i;
        budget += op->fetched * cpu_region_speed(0x840000u | op->pc) +
            op->data_bytes * 12u + (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    return budget + 40u * (budget / 1324u + 1u);
}
static bool PrepareTableMotionClock(TableMotionClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->next = table_motion_ends[clock->root];
    clock->returning = true;
    if (!cpu->ram || !g_snes || !g_snes->dma || !g_snes->cart ||
        !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize < 0x28000u || cpu->PB != 0x84u || pc >> 16 != 0x84u ||
        cpu->emulation || cpu->D || cpu->_flag_D || cpu->m_flag > 1u || cpu->x_flag > 1u ||
        cpu->host_return_valid != 2u || cpu->S < 0x1f20u || cpu->S > 0x1ff7u ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu)) return false;
    const bool entry = pc == table_motion_entries[clock->root];
    if (entry) {
        if (clock->root && cpu->x_flag) return false;
        if (clock->root != 0u && clock->root != 1u && clock->root != 5u &&
            clock->root != 8u && cpu->m_flag) return false;
    } else if (cpu->x_flag || (pc != 0x84edc8u && cpu->m_flag)) return false;
    bool planned;
    switch (clock->root) {
    case 0u: planned = PlanMovingColumns(clock, (uint16_t)pc); break;
    case 1u: planned = PlanRefreshColumns(clock, (uint16_t)pc); break;
    case 2u: planned = PlanDrawColumn(clock, (uint16_t)pc); break;
    case 3u: planned = PlanRoundReset(clock, (uint16_t)pc); break;
    case 4u: planned = PlanRestoreLines(clock, (uint16_t)pc); break;
    case 5u: planned = PlanPanelAttributes(clock, (uint16_t)pc); break;
    case 6u: planned = PlanActiveLines(clock, (uint16_t)pc); break;
    case 7u: planned = PlanAccentAttributes(clock, (uint16_t)pc); break;
    default: planned = PlanTileAttributes(clock, (uint16_t)pc); break;
    }
    if (!planned) return false;
    const uint64_t budget = MotionBudget(clock);
    if (cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget || !g_snes->hdmaBeamOff ||
        g_snes->vPos >= 262u || g_snes->hPos >= 1364u ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, table_motion_entries[clock->root],
            0x1ff7u, true, 1363u, budget)) return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if ((uint64_t)lines * 1364u - g_snes->hPos <= budget) return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}
static uint8_t TableMotionChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    TableMotionClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    assert(!clock->returning && clock->next == site + 3u);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size)) return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareTableMotionClock(clock, landing)) return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}
RecompReturn Lufia2TimedCardTableMotion(CpuState *cpu, unsigned root) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    TableMotionClock clock;
    clock.root = root;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!PrepareTableMotionClock(&clock, table_motion_entries[root]))
        return Lufia2BridgeFallback(cpu, &frame, table_motion_entries[root]);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (root) {
    case 0u: result = Lufia2CardTableAdvanceColumns(&memory, &state, TableMotionChild, &clock); break;
    case 1u: result = Lufia2CardTableRefreshColumns(&memory, &state, TableMotionChild, &clock); break;
    case 2u: result = Lufia2CardTableDrawColumn(&memory, &state); break;
    case 3u: result = Lufia2CardTableResetRoundBuffers(&memory, &state, TableMotionChild, &clock); break;
    case 4u: result = Lufia2CardTableRestoreLineAttributes(&memory, &state, TableMotionChild, &clock); break;
    case 5u: result = Lufia2CardTableAnimatePanelAttributes(&memory, &state); break;
    case 6u: result = Lufia2CardTableAnimateLineAttributes(&memory, &state, TableMotionChild, &clock); break;
    case 7u: result = Lufia2CardTableAnimateAccentAttributes(&memory, &state, TableMotionChild, &clock); break;
    default: result = Lufia2CardTablePaintTileAttributes(&memory, &state); break;
    }
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && result.pc == clock.next && clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#if defined(LUFIA2_CARD_TABLE_COLUMN_SPANS)

enum { COLUMN_SPAN_CAPACITY = 512u };

typedef struct ColumnSpanClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[COLUMN_SPAN_CAPACITY];
    uint64_t master_bound;
    unsigned units;
    unsigned last_write;
    uint32_t next;
} ColumnSpanClock;

static bool ColumnSpanOpcode(ColumnSpanClock *clock, FixedSpanOpcode op) {
    if (clock->span.count == COLUMN_SPAN_CAPACITY)
        return false;
    clock->timing[clock->span.count++] = op;
    clock->master_bound += op.fetched * cpu_region_speed(0x840000u | op.pc) +
        op.data_bytes * 12u + (op.cycles - op.fetched - op.data_bytes) * 6u;
    return true;
}

static bool ColumnSpanRange(ColumnSpanClock *clock, unsigned first,
    unsigned last, uint16_t x, uint16_t y) {
    for (unsigned index = first; index <= last; ++index) {
        const TableMotionOpcode *record = table_motion_opcodes + index;
        FixedSpanOpcode op = record->timing;
        if (record->read_index) {
            const uint16_t offset = record->read_index == 1u ? x : y;
            op.cycles = (uint8_t)(op.cycles +
                ((record->read_base >> 8) != ((record->read_base + offset) >> 8)));
        }
        if (!ColumnSpanOpcode(clock, op))
            return false;
        x = (uint16_t)(x + record->advance_x);
        y = (uint16_t)(y + record->advance_y);
    }
    return true;
}

static bool ColumnSpanBranch(ColumnSpanClock *clock, unsigned index, bool taken) {
    FixedSpanOpcode op = table_motion_opcodes[index].timing;
    op.cycles = taken ? 3u : 2u;
    return ColumnSpanOpcode(clock, op);
}

static bool ColumnSpanDrawRow(ColumnSpanClock *clock, unsigned row,
    unsigned remaining) {
    const CpuState *cpu = clock->span.cpu;
    const uint16_t pointer = Lufia2CardTableReadLowWramWord(cpu, 8u);
    const uint16_t source = (uint16_t)(Lufia2CardTableReadLowWramWord(cpu, 0x24u) + row * 2u);
    uint16_t symbol = Lufia2CardTableReadLowWramWord(cpu, pointer + source);
    if (!ColumnSpanRange(clock, MOTION_PC_EAB4, MOTION_PC_EAB8, 0u, source) ||
        !ColumnSpanBranch(clock, MOTION_PC_EABB, source != 48u))
        return false;
    if (source == 48u) {
        if (!ColumnSpanRange(clock, MOTION_PC_EABD, MOTION_PC_EAC0, 0u, source))
            return false;
        symbol = 9u;
    } else {
        const bool below = ((uint16_t)(symbol - 8u) & 0x8000u) != 0u;
        if (!ColumnSpanRange(clock, MOTION_PC_EAC2, MOTION_PC_EAC2, 0u, source) ||
            !ColumnSpanBranch(clock, MOTION_PC_EAC5, below))
            return false;
        if (!below) {
            if (!ColumnSpanRange(clock, MOTION_PC_EAC7, MOTION_PC_EAC8, 0u, source))
                return false;
            symbol = (uint16_t)(symbol - 3u);
        }
    }
    if (symbol > 255u)
        return false;
    const uint16_t tile = (uint16_t)(symbol << 3);
    const uint16_t output = (uint16_t)(Lufia2CardTableReadLowWramWord(cpu, 0x26u) + row * 16u);
    if (!ColumnSpanRange(clock, MOTION_PC_EACB, MOTION_PC_EB2E, tile, output) ||
        !ColumnSpanBranch(clock, MOTION_PC_EB30, row + 1u == remaining))
        return false;
    return row + 1u == remaining ||
        ColumnSpanRange(clock, MOTION_PC_EB32, MOTION_PC_EB32, 0u, 0u);
}

static bool PrepareColumnSpan(ColumnSpanClock *clock, CpuState *cpu, uint32_t pc) {
    const bool drawing = pc == 0x84eab4u;
    const uint32_t end = drawing ? 0x84eb35u : 0x84ea40u;
    if ((pc != 0x84ea30u && !drawing) || cpu->PB != 0x84u ||
        cpu->D || cpu->_flag_D || cpu->m_flag || cpu->x_flag ||
        cpu->host_return_valid != 2u || (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, pc, 0x1ff7u, true, 1363u, 64u) ||
        !g_snes->cart || g_snes->cart->type != CART_LOROM ||
        !g_snes->cart->rom || g_snes->cart->romSize < 0x28000u ||
        !g_snes->hdmaBeamOff || g_snes->vPos >= 262u)
        return false;
    const unsigned opcode_budget =
        Lufia2DecompFrameSpanBudget(pc, end, Lufia2CardTableColumnHook);
    if (!opcode_budget)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return false;
    unsigned remaining;
    if (drawing) {
        const uint16_t pointer = Lufia2CardTableReadLowWramWord(cpu, 8u);
        remaining = Lufia2CardTableReadLowWramWord(cpu, 0x28u);
        const uint16_t source = Lufia2CardTableReadLowWramWord(cpu, 0x24u);
        if (!remaining || remaining > 6u || source > 66u || (source & 1u) ||
            cpu->ram[10u] != 0x7eu || Lufia2CardTableReadLowWramWord(cpu, 0x26u) > 0x180u ||
            (pointer != 0x7006u && pointer != 0x7040u && pointer != 0x707au))
            return false;
    } else {
        remaining = cpu->Y;
        if (!remaining || remaining > 24u || cpu->X > 0x120u)
            return false;
    }
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    uint64_t room = (uint64_t)lines * 1364u - g_snes->hPos - 1u;
    const uint64_t deadline_room = Lufia2DecompFrameReturnDeadline() - cpu->master_cycles;
    if (room > deadline_room)
        room = deadline_room;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->master_bound = 64u;
    clock->units = 0u;
    clock->last_write = 0u;
    clock->next = pc;
    for (unsigned unit = 0u; unit < remaining; ++unit) {
        const unsigned old_count = clock->span.count;
        const uint64_t old_bound = clock->master_bound;
        const bool planned = drawing ? ColumnSpanDrawRow(clock, unit, remaining) :
            (ColumnSpanRange(clock, MOTION_PC_EA30, MOTION_PC_EA3D,
                (uint16_t)(cpu->X + unit * 4u), (uint16_t)(remaining - unit)) &&
             ColumnSpanBranch(clock, MOTION_PC_EA3E, unit + 1u != remaining));
        const uint64_t bound = clock->master_bound +
            40u * (clock->master_bound / 1324u + 1u);
        if (!planned || bound > room || clock->span.count > opcode_budget) {
            clock->span.count = old_count;
            clock->master_bound = old_bound;
            break;
        }
        ++clock->units;
    }
    if (clock->units == remaining)
        clock->next = end;
    return clock->units != 0u;
}

static uint8_t ColumnSpanRead(void *context, uint32_t address) {
    ColumnSpanClock *clock = context;
    return FixedSpanRead(&clock->span, address);
}

static void ColumnSpanWrite(void *context, uint32_t address, uint8_t value) {
    ColumnSpanClock *clock = context;
    FixedSpanWrite(&clock->span, address, value);
    clock->last_write = clock->span.index + (clock->span.remaining != 0u);
}

void Lufia2CardTableColumnHook(CpuState *cpu, uint32_t pc) {
    ColumnSpanClock clock;
    if (!PrepareColumnSpan(&clock, cpu, pc))
        return;
    const Lufia2Memory memory = {ColumnSpanRead, ColumnSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = pc == 0x84ea30u ?
        Lufia2CardTableContinueSpriteStrip(&memory, &state, clock.units) :
        Lufia2CardTableContinueColumnDrawing(&memory, &state, clock.units);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == clock.next);
    Lufia2BridgeStoreCpuState(cpu, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2DecompFrameReturnCompleteSpan(clock.span.count, clock.last_write);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_PANEL_INPUT)
extern uint64_t g_interp_bridge_write_epoch;

enum { PANEL_COPY_MAX_WORDS = 128u };

void Lufia2CardTablePanelCopyHook(CpuState *cpu, uint32_t entry);

typedef struct PanelCopyClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[9];
    unsigned words;
    unsigned remaining_words;
    unsigned completed_opcodes;
    unsigned last_write;
    uint16_t source_x;
    uint16_t remaining_y;
    uint16_t loop;
    uint32_t next;
} PanelCopyClock;

static void PlanPanelCopyWord(PanelCopyClock *clock, unsigned first) {
    const uint16_t loop = clock->loop;
    const unsigned read_cycles = 5u + (clock->source_x >= 0x100u);
    const unsigned branch_cycles = clock->remaining_y == 1u ? 2u : 3u;
    clock->timing[first] = (FixedSpanOpcode){loop, 3u, (uint8_t)read_cycles, 2u};
    clock->timing[first + 1u] = (FixedSpanOpcode){(uint16_t)(loop + 3u), 3u, 7u, 2u};
    clock->timing[first + 2u] = (FixedSpanOpcode){(uint16_t)(loop + 6u), 1u, 2u, 0u};
    clock->timing[first + 3u] = (FixedSpanOpcode){(uint16_t)(loop + 7u), 1u, 2u, 0u};
    clock->timing[first + 4u] = (FixedSpanOpcode){(uint16_t)(loop + 8u), 1u, 2u, 0u};
    clock->timing[first + 5u] = (FixedSpanOpcode){
        (uint16_t)(loop + 9u), 2u, (uint8_t)branch_cycles, 0u};
    clock->span.count = first + 6u;
}

static void BeginPanelCopyOpcode(PanelCopyClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count || clock->span.remaining)
        return;
    clock->completed_opcodes += clock->span.count;
    if (!--clock->remaining_words)
        return;
    clock->source_x = (uint16_t)(clock->source_x + 2u);
    --clock->remaining_y;
    clock->span.index = 0u;
    clock->span.progress_mask = 0u;
    PlanPanelCopyWord(clock, 0u);
    BeginFixedSpanOpcode(&clock->span);
}

static uint8_t PanelCopyRead(void *context, uint32_t address) {
    PanelCopyClock *clock = context;
    BeginPanelCopyOpcode(clock);
    return FixedSpanRead(&clock->span, address);
}

static void PanelCopyWrite(void *context, uint32_t address, uint8_t value) {
    PanelCopyClock *clock = context;
    BeginPanelCopyOpcode(clock);
    const uint64_t before = g_interp_bridge_write_epoch;
    FixedSpanWrite(&clock->span, address, value);
    if (before != g_interp_bridge_write_epoch)
        clock->last_write = clock->completed_opcodes + clock->span.index +
            (clock->span.remaining != 0u);
}

static bool PreparePanelCopyClock(PanelCopyClock *clock, CpuState *cpu,
    uint32_t entry) {
    const bool initialize = entry == 0x84ef60u || entry == 0x84ef74u;
    const bool first = entry == 0x84ef60u || entry == 0x84ef68u;
    if ((!first && entry != 0x84ef74u && entry != 0x84ef7cu) ||
        cpu->PB != 0x84u || cpu->D || cpu->_flag_D || cpu->x_flag ||
        cpu->m_flag > 1u || (!initialize && cpu->m_flag) ||
        cpu->host_return_valid != 2u ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ff7u, true, 1363u, 64u) ||
        !g_snes->cart || g_snes->cart->type != CART_LOROM ||
        !g_snes->cart->rom || g_snes->cart->romSize < 0x280000u ||
        !g_snes->hdmaBeamOff || g_snes->vPos >= 262u)
        return false;
    const uint32_t loop = first ? 0x84ef68u : 0x84ef7cu;
    const uint32_t end = loop + 11u;
    if (initialize && !Lufia2DecompFrameRangeQuiet(entry, loop))
        return false;
    const unsigned opcode_budget =
        Lufia2DecompFrameSpanBudget(loop, end, Lufia2CardTablePanelCopyHook);
    const unsigned setup_opcodes = initialize ? 3u : 0u;
    if (opcode_budget < setup_opcodes + 6u)
        return false;
    const unsigned x = initialize ? 0u : cpu->X;
    const unsigned y = initialize ? 1024u : cpu->Y;
    if (!y || y > 1024u || (x & 1u) || x > 0x7feu)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    uint64_t room = (uint64_t)lines * 1364u - g_snes->hPos - 1u;
    const uint64_t deadline_room = Lufia2DecompFrameReturnDeadline() - cpu->master_cycles;
    if (room > deadline_room)
        room = deadline_room;
    unsigned limit = (opcode_budget - setup_opcodes) / 6u;
    if (limit > PANEL_COPY_MAX_WORDS)
        limit = PANEL_COPY_MAX_WORDS;
    if (limit > y)
        limit = y;
    if (limit > (0x800u - x) / 2u)
        limit = (0x800u - x) / 2u;
    while (limit) {
        const uint64_t bound = 64u + (initialize ? 102u : 0u) + limit * 222u;
        const uint64_t reserved = bound + 40u * (bound / 1324u + 1u);
        if (reserved <= room && cpu->master_cycles <= UINT64_MAX - reserved)
            break;
        --limit;
    }
    if (!limit)
        return false;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->words = clock->remaining_words = limit;
    clock->completed_opcodes = clock->last_write = 0u;
    clock->source_x = (uint16_t)x;
    clock->remaining_y = (uint16_t)y;
    clock->loop = (uint16_t)loop;
    clock->next = limit == y ? end : loop;
    if (initialize) {
        clock->timing[0] = (FixedSpanOpcode){(uint16_t)entry, 2u, 3u, 0u};
        clock->timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 2u), 3u, 3u, 0u};
        clock->timing[2] = (FixedSpanOpcode){(uint16_t)(entry + 5u), 3u, 3u, 0u};
    }
    PlanPanelCopyWord(clock, setup_opcodes);
    return true;
}

static uint32_t RunPanelCopySpan(PanelCopyClock *clock, uint32_t entry) {
    const Lufia2Memory memory = {PanelCopyRead, PanelCopyWrite, clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(clock->span.cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2CardTableCopyPanelSpan(&memory, &state, entry, clock->words);
    assert(result.pc == clock->next);
    Lufia2BridgeStoreCpuState(clock->span.cpu, &state);
    BeginPanelCopyOpcode(clock);
    assert(!clock->remaining_words && !clock->span.remaining);
    return result.pc;
}

void Lufia2CardTablePanelCopyHook(CpuState *cpu, uint32_t entry) {
    PanelCopyClock clock;
    if (!PreparePanelCopyClock(&clock, cpu, entry))
        return;
    const uint32_t next = RunPanelCopySpan(&clock, entry);
    Lufia2DecompFrameReturnCompleteSpan(clock.completed_opcodes, clock.last_write);
    interp_bridge_pre_opcode_redirect(next);
}

enum { PANEL_INPUT_TIMING_CAPACITY = 512u };

typedef struct PanelInputClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[PANEL_INPUT_TIMING_CAPACITY];
    uint64_t master_bound;
    uint32_t next;
    bool stop_before_input;
} PanelInputClock;

static bool PanelInputOpcode(PanelInputClock *clock, FixedSpanOpcode timing) {
    if (clock->span.count == PANEL_INPUT_TIMING_CAPACITY)
        return false;
    clock->timing[clock->span.count++] = timing;
    clock->master_bound += timing.fetched *
        cpu_region_speed(0x840000u | timing.pc) + timing.data_bytes * 12u +
        (timing.cycles - timing.fetched - timing.data_bytes) * 6u;
    return true;
}

static bool PanelInputSequence(PanelInputClock *clock,
    const FixedSpanOpcode *timing, unsigned count) {
    for (unsigned index = 0u; index < count; ++index)
        if (!PanelInputOpcode(clock, timing[index]))
            return false;
    return true;
}

static bool PanelInputBranch(PanelInputClock *clock, uint16_t pc, bool taken) {
    return PanelInputOpcode(clock, (FixedSpanOpcode){pc, 2u, taken ? 3u : 2u, 0u});
}

static bool PlanPanelCommandAppend(PanelInputClock *clock) {
    static const FixedSpanOpcode begin[] = {
        {0xef88u, 2u, 3u, 0u}, {0xef8au, 3u, 3u, 0u}
    };
    static const FixedSpanOpcode reset[] = {
        {0xef94u, 3u, 5u, 2u}, {0xef97u, 2u, 3u, 0u}
    };
    static const FixedSpanOpcode count[] = {
        {0xef99u, 3u, 5u, 2u}, {0xef9cu, 3u, 3u, 0u}
    };
    static const FixedSpanOpcode grow[] = {
        {0xefa1u, 1u, 2u, 0u}, {0xefa2u, 1u, 2u, 0u},
        {0xefa3u, 3u, 5u, 2u}, {0xefa6u, 2u, 3u, 0u}
    };
    static const FixedSpanOpcode initialize[] = {
        {0xefa8u, 3u, 3u, 0u}, {0xefabu, 3u, 3u, 0u}
    };
    static const FixedSpanOpcode shift[] = {
        {0xefaeu, 3u, 5u, 2u}, {0xefb1u, 3u, 7u, 2u},
        {0xefb4u, 1u, 2u, 0u}, {0xefb5u, 1u, 2u, 0u},
        {0xefb6u, 1u, 2u, 0u}, {0xefb7u, 1u, 2u, 0u},
        {0xefb8u, 3u, 3u, 0u}
    };
    static const FixedSpanOpcode append[] = {
        {0xefbdu, 3u, 5u, 2u}, {0xefc0u, 3u, 7u, 2u}
    };
    const CpuState *cpu = clock->span.cpu;
    const unsigned command = cpu->A;
    clock->next = 0x84efc3u;
    if (!PanelInputSequence(clock, begin, 2u) ||
        !PanelInputBranch(clock, 0xef8du, command == 0u))
        return false;
    if (!command)
        return true;
    if (!PanelInputOpcode(clock, (FixedSpanOpcode){0xef8fu, 3u, 3u, 0u}) ||
        !PanelInputBranch(clock, 0xef92u, command != 8u))
        return false;
    if (command == 8u)
        return PanelInputSequence(clock, reset, 2u);
    const unsigned base = ((unsigned)cpu->DB & 1u) << 16;
    const unsigned used = cpu->ram[base + 0x71c0u] |
        (unsigned)cpu->ram[base + 0x71c1u] << 8;
    if (used > 28u || (used & 1u) ||
        !PanelInputSequence(clock, count, 2u) ||
        !PanelInputBranch(clock, 0xef9fu, used == 28u))
        return false;
    if (used != 28u) {
        if (!PanelInputSequence(clock, grow, 4u))
            return false;
    } else {
        if (!PanelInputSequence(clock, initialize, 2u))
            return false;
        for (unsigned word = 0u; word < 14u; ++word)
            if (!PanelInputSequence(clock, shift, 7u) ||
                !PanelInputBranch(clock, 0xefbbu, word != 13u))
                return false;
    }
    return PanelInputSequence(clock, append, 2u);
}

static bool PlanPanelResource(PanelInputClock *clock) {
    static const FixedSpanOpcode setup[] = {
        {0xef4eu, 2u, 3u, 0u}, {0xef50u, 2u, 4u, 2u},
        {0xef52u, 3u, 3u, 0u}, {0xef55u, 2u, 4u, 2u},
        {0xef57u, 2u, 2u, 0u}, {0xef59u, 2u, 3u, 1u},
        {0xef5bu, 4u, 8u, 3u}
    };
    clock->next = 0x84ef5fu;
    return PanelInputSequence(clock, setup, 7u);
}

static bool PanelSequenceWord(unsigned offset, unsigned *word) {
    if (offset > 0x72u || (offset & 1u))
        return false;
    const unsigned source = 0x27308u + offset;
    if (source + 1u >= g_snes->cart->romSize)
        return false;
    *word = g_snes->cart->rom[source] |
        (unsigned)g_snes->cart->rom[source + 1u] << 8;
    return true;
}

static bool PlanPanelSequenceResult(PanelInputClock *clock, unsigned sequence) {
    static const FixedSpanOpcode inspect[] = {
        {0xeff2u, 2u, 4u, 2u}, {0xeff4u, 3u, 3u, 0u}
    };
    static const FixedSpanOpcode flag[] = {
        {0xeff9u, 3u, 8u, 4u}, {0xeffcu, 2u, 3u, 0u}
    };
    static const FixedSpanOpcode result[] = {
        {0xeffeu, 1u, 2u, 0u}, {0xefffu, 1u, 2u, 0u},
        {0xf000u, 1u, 2u, 0u}, {0xf001u, 1u, 2u, 0u},
        {0xf002u, 4u, 6u, 2u}, {0xf006u, 3u, 5u, 2u},
        {0xf009u, 4u, 6u, 2u}, {0xf00du, 3u, 5u, 2u}
    };
    static const FixedSpanOpcode sound[] = {
        {0xf010u, 3u, 3u, 0u}, {0xf013u, 3u, 6u, 2u}
    };
    if (!PanelInputSequence(clock, inspect, 2u) ||
        !PanelInputBranch(clock, 0xeff7u, sequence != 4u) ||
        !PanelInputSequence(clock, sequence == 4u ? flag : result,
            sequence == 4u ? 2u : 8u))
        return false;
    clock->next = 0x84f016u;
    return PanelInputSequence(clock, sound, 2u);
}

static bool PlanPanelSequence(PanelInputClock *clock) {
    static const FixedSpanOpcode begin[] = {
        {0xefc4u, 2u, 3u, 0u}, {0xefc6u, 2u, 4u, 2u},
        {0xefc8u, 3u, 3u, 0u}, {0xefcbu, 3u, 3u, 0u}
    };
    static const FixedSpanOpcode next[] = {
        {0xefceu, 1u, 2u, 0u}, {0xefcfu, 1u, 2u, 0u},
        {0xefd0u, 1u, 2u, 0u}, {0xefd1u, 1u, 2u, 0u},
        {0xefd2u, 4u, 6u, 2u}
    };
    static const FixedSpanOpcode skip[] = {
        {0xefe0u, 1u, 2u, 0u}, {0xefe1u, 1u, 2u, 0u},
        {0xefe2u, 4u, 6u, 2u}
    };
    static const FixedSpanOpcode retry[] = {
        {0xefeeu, 2u, 7u, 4u}, {0xeff0u, 2u, 3u, 0u}
    };
    if (!PanelInputSequence(clock, begin, 4u))
        return false;
    const CpuState *cpu = clock->span.cpu;
    const unsigned base = ((unsigned)cpu->DB & 1u) << 16;
    unsigned offset = 0xfffeu, command = 0u, sequence = 0u;
    for (;;) {
        unsigned symbol;
        offset = (offset + 2u) & 0xffffu;
        command += 2u;
        if (command > 32u || !PanelSequenceWord(offset, &symbol) ||
            !PanelInputSequence(clock, next, 5u) ||
            !PanelInputBranch(clock, 0xefd6u, symbol == 0u))
            return false;
        if (!symbol)
            return PlanPanelSequenceResult(clock, sequence);
        const unsigned address = base + 0x71c0u + command;
        const unsigned value = cpu->ram[address] | (unsigned)cpu->ram[address + 1u] << 8;
        if (!PanelInputOpcode(clock, (FixedSpanOpcode){0xefd8u, 3u, 5u, 2u}) ||
            !PanelInputBranch(clock, 0xefdbu, symbol == value))
            return false;
        if (symbol == value)
            continue;
        command = 0u;
        if (!PanelInputOpcode(clock, (FixedSpanOpcode){0xefddu, 3u, 3u, 0u}))
            return false;
        do {
            offset += 2u;
            if (!PanelSequenceWord(offset, &symbol) ||
                !PanelInputSequence(clock, skip, 3u) ||
                !PanelInputBranch(clock, 0xefe6u, symbol != 0u))
                return false;
        } while (symbol);
        if (!PanelSequenceWord(offset + 2u, &symbol) ||
            !PanelInputOpcode(clock, (FixedSpanOpcode){0xefe8u, 4u, 6u, 2u}) ||
            !PanelInputBranch(clock, 0xefecu, (symbol & 0x8000u) != 0u))
            return false;
        if (symbol & 0x8000u) {
            clock->next = 0x84f019u;
            return true;
        }
        if (!PanelInputSequence(clock, retry, 2u))
            return false;
        ++sequence;
    }
}

typedef struct PanelTimingSegment {
    uint16_t pc;
    unsigned count;
    const FixedSpanOpcode *timing;
} PanelTimingSegment;

static const FixedSpanOpcode panel_timing_ee4b[] = {
    {0xee4bu, 1u, 3u, 1u},
    {0xee4cu, 2u, 3u, 0u},
    {0xee4eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee51[] = {
    {0xee51u, 3u, 3u, 0u},
    {0xee54u, 3u, 5u, 2u},
    {0xee57u, 1u, 3u, 1u},
    {0xee58u, 3u, 3u, 0u},
    {0xee5bu, 3u, 3u, 0u},
    {0xee5eu, 3u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_ee64[] = {
    {0xee64u, 1u, 4u, 1u},
    {0xee65u, 2u, 3u, 0u},
    {0xee67u, 2u, 2u, 0u},
    {0xee69u, 2u, 3u, 1u},
    {0xee6bu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee6e[] = {
    {0xee6eu, 2u, 3u, 0u},
    {0xee70u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee73[] = {
    {0xee73u, 3u, 3u, 0u},
    {0xee76u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee79[] = {
    {0xee79u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee7c[] = {
    {0xee7cu, 3u, 3u, 0u},
    {0xee7fu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee82[] = {
    {0xee82u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee85[] = {
    {0xee85u, 2u, 3u, 0u},
    {0xee87u, 2u, 2u, 0u},
    {0xee89u, 2u, 3u, 1u},
    {0xee8bu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee8e[] = {
    {0xee8eu, 2u, 2u, 0u},
    {0xee90u, 2u, 3u, 1u},
    {0xee92u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee95[] = {
    {0xee95u, 2u, 3u, 0u},
    {0xee97u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee9a[] = {
    {0xee9au, 3u, 3u, 0u},
    {0xee9du, 1u, 4u, 2u},
    {0xee9eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ee9d[] = {
    {0xee9du, 1u, 4u, 2u},
    {0xee9eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eea1[] = {
    {0xeea1u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eea4[] = {
    {0xeea4u, 3u, 5u, 2u},
    {0xeea7u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eeaa[] = {
    {0xeeaau, 3u, 5u, 2u},
    {0xeeadu, 1u, 5u, 2u},
    {0xeeaeu, 3u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_eeb3[] = {
    {0xeeb3u, 3u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_eeb8[] = {
    {0xeeb8u, 2u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_eeba[] = {
    {0xeebau, 3u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_eebf[] = {
    {0xeebfu, 3u, 3u, 0u},
    {0xeec2u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eec5[] = {
    {0xeec5u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eec8[] = {
    {0xeec8u, 2u, 3u, 0u},
    {0xeecau, 2u, 2u, 0u},
    {0xeeccu, 2u, 3u, 1u},
    {0xeeceu, 2u, 3u, 0u},
    {0xeed0u, 3u, 3u, 0u},
    {0xeed3u, 2u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_eed5[] = {
    {0xeed5u, 3u, 3u, 0u},
    {0xeed8u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eedb[] = {
    {0xeedbu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eede[] = {
    {0xeedeu, 2u, 3u, 0u},
    {0xeee0u, 2u, 2u, 0u},
    {0xeee2u, 2u, 3u, 1u},
    {0xeee4u, 2u, 3u, 0u},
    {0xeee6u, 3u, 3u, 0u},
    {0xeee9u, 2u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_eeeb[] = {
    {0xeeebu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eeee[] = {
    {0xeeeeu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_eef1[] = {
    {0xeef1u, 3u, 3u, 0u},
    {0xeef4u, 3u, 5u, 2u},
    {0xeef7u, 1u, 3u, 1u},
    {0xeef8u, 3u, 3u, 0u},
    {0xeefbu, 3u, 3u, 0u},
    {0xeefeu, 3u, 3u, 0u},
};

static const FixedSpanOpcode panel_timing_ef04[] = {
    {0xef04u, 1u, 4u, 1u},
    {0xef05u, 2u, 3u, 0u},
    {0xef07u, 2u, 2u, 0u},
    {0xef09u, 2u, 3u, 1u},
    {0xef0bu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef0e[] = {
    {0xef0eu, 2u, 3u, 0u},
    {0xef10u, 3u, 3u, 0u},
    {0xef13u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef16[] = {
    {0xef16u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef19[] = {
    {0xef19u, 3u, 3u, 0u},
    {0xef1cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef1f[] = {
    {0xef1fu, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef22[] = {
    {0xef22u, 3u, 3u, 0u},
    {0xef25u, 3u, 5u, 2u},
    {0xef28u, 3u, 3u, 0u},
    {0xef2bu, 2u, 4u, 2u},
    {0xef2du, 3u, 3u, 0u},
    {0xef30u, 3u, 3u, 0u},
    {0xef33u, 4u, 8u, 3u},
};

static const FixedSpanOpcode panel_timing_ef37[] = {
    {0xef37u, 2u, 3u, 0u},
    {0xef39u, 2u, 2u, 0u},
    {0xef3bu, 2u, 3u, 1u},
    {0xef3du, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef40[] = {
    {0xef40u, 2u, 2u, 0u},
    {0xef42u, 2u, 3u, 1u},
    {0xef44u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef47[] = {
    {0xef47u, 2u, 3u, 0u},
    {0xef49u, 3u, 6u, 2u},
};

static const FixedSpanOpcode panel_timing_ef4c[] = {
    {0xef4cu, 1u, 4u, 1u},
};

static const PanelTimingSegment panel_timing_segments[] = {
    {0xee4bu, 3u, panel_timing_ee4b},
    {0xee51u, 6u, panel_timing_ee51},
    {0xee64u, 5u, panel_timing_ee64},
    {0xee6eu, 2u, panel_timing_ee6e},
    {0xee73u, 2u, panel_timing_ee73},
    {0xee79u, 1u, panel_timing_ee79},
    {0xee7cu, 2u, panel_timing_ee7c},
    {0xee82u, 1u, panel_timing_ee82},
    {0xee85u, 4u, panel_timing_ee85},
    {0xee8eu, 3u, panel_timing_ee8e},
    {0xee95u, 2u, panel_timing_ee95},
    {0xee9au, 3u, panel_timing_ee9a},
    {0xee9du, 2u, panel_timing_ee9d},
    {0xeea1u, 1u, panel_timing_eea1},
    {0xeea4u, 2u, panel_timing_eea4},
    {0xeeaau, 3u, panel_timing_eeaa},
    {0xeeb3u, 1u, panel_timing_eeb3},
    {0xeeb8u, 1u, panel_timing_eeb8},
    {0xeebau, 1u, panel_timing_eeba},
    {0xeebfu, 2u, panel_timing_eebf},
    {0xeec5u, 1u, panel_timing_eec5},
    {0xeec8u, 6u, panel_timing_eec8},
    {0xeed5u, 2u, panel_timing_eed5},
    {0xeedbu, 1u, panel_timing_eedb},
    {0xeedeu, 6u, panel_timing_eede},
    {0xeeebu, 1u, panel_timing_eeeb},
    {0xeeeeu, 1u, panel_timing_eeee},
    {0xeef1u, 6u, panel_timing_eef1},
    {0xef04u, 5u, panel_timing_ef04},
    {0xef0eu, 3u, panel_timing_ef0e},
    {0xef16u, 1u, panel_timing_ef16},
    {0xef19u, 2u, panel_timing_ef19},
    {0xef1fu, 1u, panel_timing_ef1f},
    {0xef22u, 7u, panel_timing_ef22},
    {0xef37u, 4u, panel_timing_ef37},
    {0xef40u, 3u, panel_timing_ef40},
    {0xef47u, 2u, panel_timing_ef47},
    {0xef4cu, 1u, panel_timing_ef4c},
};


static bool PanelInputSegment(PanelInputClock *clock, uint16_t pc) {
    unsigned first = 0u;
    unsigned end = sizeof panel_timing_segments / sizeof panel_timing_segments[0];
    while (first < end) {
        const unsigned middle = first + (end - first) / 2u;
        const PanelTimingSegment *segment = panel_timing_segments + middle;
        if (segment->pc < pc) first = middle + 1u;
        else if (segment->pc > pc) end = middle;
        else return PanelInputSequence(clock, segment->timing, segment->count);
    }
    return false;
}

static bool PlanPanelPalette(PanelInputClock *clock, bool restoring) {
    if (!PanelInputSegment(clock, restoring ? 0xeef1u : 0xee51u))
        return false;
    const uint16_t move = restoring ? 0xef01u : 0xee61u;
    for (unsigned byte = 0u; byte < 256u; ++byte)
        if (!PanelInputOpcode(clock, (FixedSpanOpcode){move, 3u, 7u, 2u}))
            return false;
    clock->next = restoring ? 0x84ef0eu : 0x84ee6eu;
    return PanelInputSegment(clock, restoring ? 0xef04u : 0xee64u);
}

static bool PlanPanelInputDecision(PanelInputClock *clock) {
    const CpuState *cpu = clock->span.cpu;
    const unsigned base = ((unsigned)cpu->DB & 1u) << 16;
    const unsigned command = cpu->ram[base + 0x71e0u] |
        (unsigned)cpu->ram[base + 0x71e1u] << 8;
    if (!PanelInputSegment(clock, 0xeeaau) ||
        !PanelInputBranch(clock, 0xeeb1u, command == 1u))
        return false;
    if (command == 1u) {
        const unsigned saved_x = cpu->ram[cpu->S + 1u] |
            (unsigned)cpu->ram[cpu->S + 2u] << 8;
        if (!PanelInputSegment(clock, 0xeebau) ||
            !PanelInputBranch(clock, 0xeebdu, saved_x != 0u))
            return false;
        clock->next = saved_x ? 0x84eedbu : 0x84eec5u;
        return PanelInputSegment(clock, saved_x ? 0xeed5u : 0xeebfu);
    }
    if (!PanelInputSegment(clock, 0xeeb3u) ||
        !PanelInputBranch(clock, 0xeeb6u, command == 2u))
        return false;
    if (command == 2u) {
        clock->next = 0x84eeeeu;
        return PanelInputSegment(clock, 0xeeebu);
    }
    clock->next = clock->stop_before_input ? 0x84ee9du : 0x84eea1u;
    return PanelInputSegment(clock, 0xeeb8u) &&
        (clock->stop_before_input || PanelInputSegment(clock, 0xee9du));
}

static bool PlanPanelParent(PanelInputClock *clock, uint16_t pc) {
    typedef struct PanelPhase {
        uint16_t pc, next;
        uint8_t byte_mode;
    } PanelPhase;
    static const PanelPhase phases[] = {
        {0xee4bu, 0xee51u, 2u}, {0xee51u, 0xee6eu, 0u},
        {0xee6eu, 0xee73u, 1u}, {0xee73u, 0xee79u, 0u},
        {0xee79u, 0xee7cu, 2u}, {0xee7cu, 0xee82u, 0u},
        {0xee82u, 0xee85u, 2u}, {0xee85u, 0xee8eu, 0u},
        {0xee8eu, 0xee95u, 1u}, {0xee95u, 0xee9au, 1u},
        {0xee9au, 0xeea1u, 0u}, {0xeea1u, 0xeea4u, 0u},
        {0xeea4u, 0xeeaau, 0u}, {0xeeaau, 0u, 0u},
        {0xeec5u, 0xeec8u, 2u}, {0xeec8u, 0xeea1u, 0u},
        {0xeedbu, 0xeedeu, 2u}, {0xeedeu, 0xeea1u, 0u},
        {0xeeeeu, 0xeef1u, 0u}, {0xeef1u, 0xef0eu, 0u},
        {0xef0eu, 0xef16u, 1u}, {0xef16u, 0xef19u, 2u},
        {0xef19u, 0xef1fu, 0u}, {0xef1fu, 0xef22u, 2u},
        {0xef22u, 0xef37u, 0u}, {0xef37u, 0xef40u, 2u},
        {0xef40u, 0xef47u, 1u}, {0xef47u, 0xef4cu, 1u},
        {0xef4cu, 0xef4du, 0u}
    };
    unsigned first = 0u, end = sizeof phases / sizeof phases[0];
    while (first < end) {
        const unsigned middle = first + (end - first) / 2u;
        const PanelPhase *phase = phases + middle;
        if (phase->pc < pc) first = middle + 1u;
        else if (phase->pc > pc) end = middle;
        else {
            if (phase->byte_mode < 2u &&
                phase->byte_mode != clock->span.cpu->m_flag)
                return false;
            if (pc == 0xee51u || pc == 0xeef1u)
                return PlanPanelPalette(clock, pc == 0xeef1u);
            if (pc == 0xeeaau)
                return PlanPanelInputDecision(clock);
            clock->next = 0x840000u | phase->next;
            if ((pc == 0xeec8u || pc == 0xeedeu) && clock->stop_before_input)
                clock->next = 0x84ee9du;
            return PanelInputSegment(clock, pc) &&
                ((pc != 0xeec8u && pc != 0xeedeu) ||
                    clock->stop_before_input || PanelInputSegment(clock, 0xee9du));
        }
    }
    return false;
}

static bool PreparePanelInputClock(PanelInputClock *clock, CpuState *cpu,
    uint32_t entry) {
    uint32_t end;
    switch (entry) {
    case 0x84ef4eu: end = 0x84ef60u; break;
    case 0x84ef5fu: end = 0x84ef60u; break;
    case 0x84ef88u: end = 0x84efc3u; break;
    case 0x84efc4u: end = 0x84f019u; break;
    case 0x84f016u: end = 0x84f019u; break;
    default:
        if (entry < 0x84ee4bu || entry >= 0x84ef4eu ||
            !Lufia2DecompFrameRangeQuiet(0x84ee4bu, 0x84ef00u))
            return false;
        end = 0x84ef4eu;
        break;
    }
    if (cpu->PB != 0x84u || cpu->D || cpu->_flag_D || cpu->x_flag ||
        cpu->m_flag > 1u || cpu->host_return_valid != 2u ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ff7u, true, 1363u, 64u) ||
        !g_snes->cart || g_snes->cart->type != CART_LOROM ||
        !g_snes->cart->rom || g_snes->cart->romSize < 0x280000u ||
        !g_snes->hdmaBeamOff || g_snes->vPos >= 262u ||
        !Lufia2DecompFrameRangeQuiet(
            entry < 0x84ef4eu ? 0x84ef00u : entry, end))
        return false;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->master_bound = 64u;
    bool planned;
    if (entry < 0x84ef4eu) planned = PlanPanelParent(clock, (uint16_t)entry);
    else if (entry == 0x84ef4eu) planned = PlanPanelResource(clock);
    else if (entry == 0x84ef88u) planned = PlanPanelCommandAppend(clock);
    else if (entry == 0x84efc4u) planned = PlanPanelSequence(clock);
    else {
        clock->next = entry == 0x84ef5fu ? entry : 0x84f019u;
        planned = entry == 0x84ef5fu || (!cpu->m_flag &&
            PanelInputOpcode(clock, (FixedSpanOpcode){0xf016u, 3u, 5u, 2u}));
    }
    if (!planned)
        return false;
    const uint64_t bound = clock->master_bound +
        40u * (clock->master_bound / 1324u + 1u);
    if (cpu->master_cycles > UINT64_MAX - bound ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ff7u, true, 1363u, bound))
        return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if ((uint64_t)lines * 1364u - g_snes->hPos <= bound)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

typedef struct PanelInputCall {
    ActorPushedCall call;
    PanelInputClock clock;
    unsigned input_frames;
} PanelInputCall;

static uint8_t PanelInputChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    PanelInputCall *panel = context;
    PanelInputClock *clock = &panel->clock;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    assert(landing == clock->next);
    if (site == 0x84ee9eu)
        clock->stop_before_input = ++panel->input_frames == 4096u;
    if (!Lufia2BridgePushedChild(&panel->call, state, target, site, frame_size))
        return 0u;
    if (PreparePanelInputClock(clock, panel->call.cpu, landing))
        return 1u;
    panel->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        panel->call.cpu, landing, landing, panel->call.frame.entry_s,
        panel->call.frame.hrv) + 1);
    return 0u;
}

RecompReturn Lufia2TimedCardTablePanelInput(CpuState *cpu, uint32_t entry) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    PanelInputCall panel;
    panel.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    panel.clock.stop_before_input = false;
    panel.input_frames = 0u;
    if (!PreparePanelInputClock(&panel.clock, cpu, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite,
        &panel.clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (entry) {
    case 0x84ee4bu:
        result = Lufia2CardTableRunInputPanel(&memory, &state, PanelInputChild, &panel);
        break;
    case 0x84ef4eu:
        result = Lufia2CardTableLoadPanelResource(&memory, &state, PanelInputChild, &panel);
        break;
    case 0x84ef88u:
        result = Lufia2CardTableAppendPanelCommand(&memory, &state);
        break;
    default:
        result = Lufia2CardTableMatchPanelSequence(&memory, &state, PanelInputChild, &panel);
        break;
    }
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)panel.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    BeginFixedSpanOpcode(&panel.clock.span);
    assert(panel.clock.span.index == panel.clock.span.count &&
        !panel.clock.span.remaining && result.pc == panel.clock.next);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

RecompReturn Lufia2TimedCardTablePanelCopy(CpuState *cpu, uint32_t entry) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    PanelCopyClock clock;
    if (!PreparePanelCopyClock(&clock, cpu, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const uint32_t next = RunPanelCopySpan(&clock, entry);
    return interp_tier_dispatch_tail(cpu, next, next, frame.entry_s, frame.hrv);
}
#endif
#endif
