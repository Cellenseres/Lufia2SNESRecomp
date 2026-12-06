#include "native_rom_control.h"

#include "native_span_support.h"

/* Match the saved return frames through the display transition's DMA calls. */
static bool Lufia2DecompDisplayTimedCall(uint32_t site, const Interp816 *registers) {
    unsigned depth;
    uint32_t display_return;
    switch (site) {
    case 0x859bf1u: depth = 3; display_return = 0x8195b1u; break;
    case 0x859c1fu: depth = 3; display_return = 0x8195efu; break;
    case 0x859c36u: depth = 3; display_return = 0x8195fbu; break;
    case 0x859c4du: depth = 3; display_return = 0x81962du; break;
    case 0x858a64u: case 0x858a68u: case 0x858a6cu:
    case 0x858a70u: case 0x858a74u: case 0x858a7du:
        depth = 3; display_return = 0x8195abu; break;
    case 0x858a96u: case 0x858a9au: case 0x858a9eu:
    case 0x858aa2u: case 0x858aa6u: case 0x858aaau:
        depth = 3; display_return = 0x819b8du; break;
    case 0x858ba4u: case 0x858d08u: case 0x858db0u:
        depth = 9; display_return = 0x819b8du; break;
    case 0x858c18u: depth = 7; display_return = 0x819b8du; break;
    case 0x81bd47u: case 0x81bdc8u: case 0x81be54u:
        depth = 11; display_return = 0x819b8du; break;
    case 0x85ec8bu: depth = 3; display_return = 0x8195c1u; break;
    case 0x81b5c6u: depth = 5; display_return = 0x8195c1u; break;
    case 0x81b62fu: depth = 6; display_return = 0x8195c1u; break;
    case 0x85ec81u: depth = 3; display_return = 0; break;
    case 0x85919cu: depth = 6; display_return = 0; break;
    default:
        return false;
    }

    const CpuState *cpu = registers->mem;
    if (!cpu || !cpu->ram || registers->e || registers->sp > 0x1fffu - depth - 3u)
        return false;

    const uint8_t *stack = cpu->ram + registers->sp + 1u;
    if (site == 0x81b5c6u || site == 0x81b62fu) {
        if (Lufia2DecompStackLongReturn(stack + depth - 3u) != 0x85ec8eu)
            return false;
    } else if (site == 0x85919cu) {
        if (Lufia2DecompStackLongReturn(stack + 3) != 0x85ec84u)
            return false;
    }

    if (site == 0x858ba4u || site == 0x858d08u || site == 0x858db0u) {
        const uint32_t render_return = site == 0x858ba4u ? 0x858aa1u :
                                      site == 0x858d08u ? 0x858aadu : 0x858a80u;
        const uint32_t render_caller = Lufia2DecompStackLongReturn(stack + 6u);
        if (render_caller != render_return &&
            !(site == 0x858ba4u && render_caller == 0x858a6fu))
            return false;
    } else if (site == 0x858c18u) {
        const uint32_t render_caller = Lufia2DecompStackLongReturn(stack + 4u);
        if (render_caller != 0x858aa5u && render_caller != 0x858a73u)
            return false;
    }

    if (site == 0x81bd47u) {
        const uint32_t render_caller = Lufia2DecompStackLongReturn(stack + 2u);
        if (render_caller == 0x858ba7u) {
            if (Lufia2DecompStackLongReturn(stack + 8u) != 0x858aa1u &&
                Lufia2DecompStackLongReturn(stack + 8u) != 0x858a6fu)
                return false;
        } else if (render_caller == 0x858c1bu) {
            if (Lufia2DecompStackLongReturn(stack + 6u) != 0x858aa5u &&
                Lufia2DecompStackLongReturn(stack + 6u) != 0x858a73u)
                return false;
            depth = 9;
        } else {
            return false;
        }
    } else if (site == 0x81bdc8u &&
               (Lufia2DecompStackLongReturn(stack + 2u) != 0x858d0bu ||
                Lufia2DecompStackLongReturn(stack + 8u) != 0x858aadu)) {
        return false;
    }

    if (site == 0x81be54u &&
        (Lufia2DecompStackLongReturn(stack + 2u) != 0x858db3u ||
         Lufia2DecompStackLongReturn(stack + 8u) != 0x858a80u))
        return false;

    const uint32_t caller = Lufia2DecompStackLongReturn(stack + depth);
    if (display_return)
        return caller == display_return ||
               (display_return == 0x8195abu && caller == 0x819b8du);
    return caller == 0x8195c1u || caller == 0x8195f5u ||
           caller == 0x819601u || caller == 0x819633u;
}

/* The guest return remains on the stack across menu waits and snapshot loads. */
static bool Lufia2DecompMainMenuNeedsTimedCall(const Interp816 *registers) {
    const CpuState *cpu = registers->mem;
    if (!cpu || !cpu->ram || registers->e || !g_snes ||
        g_snes->inNmi || g_snes->inIrq ||
        registers->sp < 0x1c00u || registers->sp > 0x1ffcu)
        return false;

    for (unsigned slot = registers->sp + 1u; slot <= 0x1ffdu; ++slot) {
        const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + slot);
        switch (caller) {
        case 0x8eb014u: case 0x869b05u:
        case 0x8288e0u: case 0x828909u:
        case 0x82950cu:
        case 0x828516u: case 0x828521u:
        case 0x82856au: case 0x828573u: case 0x828700u:
            return true;
        default:
            break;
        }
        /* Attribute calls keep a saved index between the two near returns. */
        if (slot <= 0x1ffau) {
            const uint8_t *frame = cpu->ram + slot;
            const unsigned attribute_return = frame[0] | (unsigned)frame[1] << 8;
            const unsigned row_return = frame[4] | (unsigned)frame[5] << 8;
            if ((attribute_return == 0x850bu && row_return == 0x84e3u) ||
                (attribute_return == 0x8561u &&
                 (row_return == 0x8532u || row_return == 0x853bu)))
                return true;
        }
    }
    return false;
}

bool Lufia2DecompNeedsTimedCall(uint32_t site, uint32_t target,
                                      const Interp816 *registers) {
    /* The batched glyph call pushes both near frames. The inner call returns to $80:88DD. */
    if (site == 0x8088b4u && target == 0x808db3u)
        return true;

    if (!registers->e &&
        ((site == 0x83b394u && target == 0x80c01du) ||
         (site == 0x80c024u && target == 0x80bfaau) ||
         (site == 0x83b398u && target == 0x80c1a7u)))
        return true;

    if (site == 0x829509u || site == 0x82ce8au || (site >= 0x82810eu && site <= 0x8281e5u) ||
        (site >= 0x8284d5u && site <= 0x828578u) ||
        (site >= 0x8286c4u && site <= 0x828703u) ||
        (site >= 0x8288cbu && site <= 0x82891du))
        return true;

    if (target == 0x81e63au || target == 0x81e645u || target == 0x81e835u)
        return true;

    if (target == 0x85972eu || target == 0x859790u)
        return true;

    if (target == 0x80e566u ||
        (site >= 0x80e566u && site <= 0x80e59du) ||
        (site >= 0x80e78du && site <= 0x80e7ddu) ||
        (site >= 0x80e8adu && site <= 0x80e8b8u) ||
        site == 0x80e15au || site == 0x80e458u || site == 0x80e46bu ||
        site == 0x80cd88u || site == 0x83f9a9u)
        return true;

    if (target == 0x818351u || site == 0x818394u ||
        (site >= 0x81839fu && site < 0x8184fcu) || site == 0x818504u || site == 0x818508u)
        return true;

    if (target == 0x838d42u || (site >= 0x838d42u && site <= 0x838dd9u) ||
        site == 0x838e09u || site == 0x838e1au)
        return true;

    if (target == 0x83e0fcu || site == 0x83ed4bu || site == 0x83e13du ||
        site == 0x83e1ccu || site == 0x83f234u)
        return true;

    if (target == 0x839e31u || (site >= 0x839013u && site <= 0x839f3eu) ||
        (site >= 0x83b5d3u && site <= 0x83b66du) ||
        site == 0x8082d7u || site == 0x80eca8u || site == 0x80ecacu || site == 0x80ecc0u)
        return true;

    if (site == 0x8eb019u || site == 0x838637u || site == 0x83863au ||
        (site >= 0x83863eu && site <= 0x83866du) ||
        site == 0x83b154u || site == 0x80efafu || site == 0x80f058u ||
        site == 0x80f24bu || site == 0x80f2e5u || site == 0x83a770u ||
        site == 0x83a78eu || site == 0x83a9c3u || site == 0x83a9c7u ||
        site == 0x83aa5fu || site == 0x83aa6eu || site == 0x83aa77u ||
        site == 0x83a7aeu || site == 0x83a7b1u || site == 0x838e6cu ||
        site == 0x80f4e0u || site == 0x80f72cu || site == 0x80ee30u ||
        site == 0x80ee75u || site == 0x83a461u || site == 0x83a4fau || site == 0x83a4fdu)
        return true;

    if (site == 0x8eb026u || site == 0x80e72du || site == 0x869b08u ||
        site == 0x869b0cu || site == 0x869b13u || site == 0x869b29u ||
        site == 0x869c52u || site == 0x869f14u || site == 0x869c5cu ||
        site == 0x869c65u)
        return true;

    if (site == 0x869aebu || site == 0x869aeeu || site == 0x869af1u)
        return true;

    if (site == 0x86d39cu || site == 0x86d32du || site == 0x86d33du) {
        const CpuState *cpu = registers->mem;
        if (cpu && cpu->ram && !registers->e &&
            registers->sp >= 0x1f00u && registers->sp <= 0x1ff9u) {
            const uint8_t *frames = cpu->ram + registers->sp + 3u;
            const uint8_t return_low = site == 0x86d39cu ? 0xf0u : 0xf3u;
            if (frames[0] == return_low && frames[1] == 0x9au &&
                frames[2] == 0x7eu && frames[3] == 0x92u)
                return true;
        }
    }

    if (site == 0x869b24u || site == 0x869b2cu)
        return true;

    switch (site) {
    case 0x80954bu: case 0x80954eu: case 0x80be1au: case 0x80be20u:
    case 0x8692a1u: case 0x8692a4u: case 0x8692b2u: case 0x8692b5u:
    case 0x8692b8u: case 0x8692c4u: case 0x8692c7u: case 0x8692cau:
    case 0x8692cdu: case 0x8692d0u: case 0x869748u: case 0x86995bu:
    case 0x869b30u: case 0x869b35u: case 0x869b3au: case 0x869b3fu:
    case 0x869b42u: case 0x869b45u: case 0x869b48u: case 0x869b4du:
    case 0x869b50u: case 0x869b53u: case 0x869b56u: case 0x869b62u:
    case 0x869b65u: case 0x869b68u: case 0x869b6bu: case 0x869b6eu:
    case 0x869b73u: case 0x869b78u: case 0x869b84u: case 0x869b87u:
    case 0x869b8au: case 0x869b95u: case 0x869ba0u: case 0x869ba3u:
    case 0x869ba9u: case 0x869bb2u: case 0x869bb5u: case 0x869bb8u:
    case 0x869bc1u: case 0x869bd7u: case 0x869c07u: case 0x869c0fu:
    case 0x869c2du: case 0x86a2b5u: case 0x86a45eu: case 0x86ac73u:
    case 0x86ac76u: case 0x86ace4u: case 0x86ada7u: case 0x86adb0u:
    case 0x86adeau: case 0x86ae5cu: case 0x86cbbfu: case 0x86cc63u:
    case 0x86cc66u: case 0x86cc70u: case 0x86cc79u: case 0x86cc8du:
    case 0x86cce4u: case 0x86cce7u: case 0x86cceau: case 0x86ccedu:
    case 0x86ccf0u: case 0x86ccf8u: case 0x86cd0du: case 0x86cd22u:
    case 0x86cd26u: case 0x86cd3cu: case 0x86cd41u: case 0x86cd4au:
    case 0x86cd52u: case 0x86cd58u: case 0x86cd5bu: case 0x86cd5eu:
    case 0x86d34au: case 0x86d356u: case 0x86d359u: case 0x86d378u:
    case 0x86d39cu: case 0x86d39fu: case 0x86e140u: case 0x86e1b9u:
    case 0x86e1bcu: case 0x86e1f5u: case 0x86e1ffu: case 0x86e202u:
    case 0x86e26bu: case 0x86e287u: case 0x86e3b9u: case 0x86e3ceu:
    case 0x86e3dbu: case 0x86e3feu: case 0x86e413u: case 0x86e418u:
    case 0x86e4dbu: case 0x86e5b4u: case 0x86e5b7u: case 0x86e5ceu: {
        /* The menu return and its caller distinguish these calls from map entry. */
        const CpuState *cpu = registers->mem;
        if (!cpu || !cpu->ram || registers->e || registers->sp < 0x1f00u)
            break;
        const uint8_t menu_frames[] = {0x9bu, 0x7eu, 0x92u};
        for (unsigned address = (unsigned)registers->sp + 1u; address <= 0x1ffcu; ++address) {
            const uint8_t return_low = cpu->ram[address];
            if ((return_low == 0x26u || return_low == 0x2eu) &&
                memcmp(cpu->ram + address + 1u, menu_frames, sizeof(menu_frames)) == 0)
                return true;
        }
        break;
    }
    default:
        break;
    }

    if ((target == 0x83b82fu && registers->mf && !registers->xf) ||
        site == 0x83b847u || site == 0x80b417u || site == 0x80b41cu ||
        site == 0x83fa1bu || site == 0x8eb000u || site == 0x8eb02fu)
        return true;

    /* Skip the child JSR frames and saved registers to find the menu return. */
    if (site == 0x83afddu || site == 0x83aee4u || site == 0x83aee7u) {
        const CpuState *cpu = registers->mem;
        const unsigned offset = site == 0x83afddu ? 4u : 8u;
        if (cpu && cpu->ram && !registers->e && registers->sp <= 0x1ffdu - offset &&
            Lufia2DecompStackLongReturn(cpu->ram + registers->sp + offset) == 0x8eb032u)
            return true;
    }

    if (target == 0x80f734u || target == 0x80f81cu || Lufia2DecompIsRamBlockMove(target))
        return true;

    switch (target) {
    case 0x81915bu: case 0x819169u: case 0x81917fu:
    case 0x81918fu: case 0x819198u: case 0x8191adu: case 0x8191b7u:
    case 0x81929eu: case 0x8192beu: case 0x8192e9u: case 0x8194cau:
    case 0x8194ebu: case 0x819500u: case 0x819515u: case 0x81952au:
    case 0x81953fu: case 0x819553u: case 0x819567u: case 0x81957bu:
    case 0x81958fu: case 0x81963au: case 0x819653u:
    case 0x819664u: case 0x81968au: case 0x8196c6u:
    case 0x8196f6u: case 0x8196fau:
    case 0x8196feu: case 0x819738u: case 0x81976bu: case 0x8197a5u:
    case 0x8191f2u: case 0x81920fu: case 0x819393u: case 0x81940eu:
    case 0x81986eu: case 0x819976u: case 0x819bbeu: case 0x819c76u:
    case 0x819d0bu: case 0x819d1fu: case 0x819dc9u: case 0x819e22u:
    case 0x819853u: case 0x819935u: case 0x819968u: case 0x819b56u:
    case 0x819cccu: case 0x819e13u: case 0x819f8bu:
    case 0x819999u: case 0x8199a5u: case 0x8199b0u:
    case 0x8199d0u: case 0x819a12u: case 0x819ab1u: case 0x819af7u:
    case 0x819b7eu: case 0x819ba3u: case 0x819bacu:
    case 0x819df6u:
    case 0x81a12au: case 0x81a1ccu: case 0x81a1ffu:
    case 0x81a455u: case 0x81a46eu: case 0x81a4f7u: case 0x81a512u:
    case 0x81a54au: case 0x81a5bdu: case 0x81a5d5u: case 0x81a5edu:
    case 0x81a62du: case 0x81a637u: case 0x81a64bu: case 0x81a655u:
    case 0x81a65fu: case 0x81a696u:
    case 0x819662u: case 0x8197d8u: case 0x819934u: case 0x819a54u:
    case 0x81a03au: case 0x81a04eu: case 0x81a062u: case 0x81a094u:
    case 0x81a0c4u: case 0x81a0f4u: case 0x81a162u: case 0x81a19cu:
    case 0x81a1ecu: case 0x81a1f5u: case 0x81a264u: case 0x81a295u:
    case 0x81a2b0u: case 0x81a31du: case 0x81a373u: case 0x81a388u:
    case 0x81a39du: case 0x81a3bfu: case 0x81a3d4u: case 0x81a431u:
    case 0x81a4a6u: case 0x81a4c3u: case 0x81a4dcu: case 0x81a52du:
    case 0x81a641u: case 0x81a676u:
    case 0x81a35eu: case 0x81a3e9u:
    case 0x81a40bu: case 0x81a489u: case 0x81a567u:
    case 0x81a588u: case 0x81a598u:
    case 0x81a605u: case 0x81a60fu: case 0x81a619u: case 0x81a623u:
    case 0x81a69au:
    case 0x81a6c6u: case 0x81a6f2u: case 0x81a71cu:
    case 0x81a746u: case 0x81a770u:
        return true;
    default:
        break;
    }

    if ((site >= 0x81958fu && site <= 0x819639u) ||
        Lufia2DecompDisplayTimedCall(site, registers))
        return true;

    if (site == 0x81a5aau || site == 0x81a6a9u || site == 0x81a6d5u ||
        site == 0x81a701u || site == 0x81a72bu || site == 0x81a755u || site == 0x81a77fu)
        return true;

    if (site == 0x85ddb0u || site == 0x85dde6u) {
        const CpuState *cpu = registers->mem;
        /* Skip the child's JSL frame and saved Y to find the effect call. */
        if (cpu && cpu->ram && !registers->e &&
            registers->sp >= 0x1f00u && registers->sp <= 0x1ff7u) {
            const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + registers->sp + 6u);
            if (caller == 0x81a0acu || caller == 0x81a0dcu ||
                caller == 0x81a111u || caller == 0x81a27du ||
                caller == 0x81a2ddu || caller == 0x81a34eu ||
                caller == 0x81a5adu || caller == 0x81a6acu ||
                caller == 0x81a6d8u || caller == 0x81a704u ||
                caller == 0x81a72eu || caller == 0x81a758u || caller == 0x81a782u)
                return true;
        }
    }

    switch (site) {
    case 0x819a86u: case 0x81a08au: case 0x81a0a9u: case 0x81a0d9u:
    case 0x81a10eu: case 0x81a27au: case 0x81a2b4u: case 0x81a2dau:
    case 0x81a34bu: case 0x81a44au:
    case 0x819241u: case 0x8193a8u: case 0x8193abu: case 0x81943fu:
    case 0x819456u: case 0x819466u: case 0x819869u: case 0x819969u:
    case 0x81996cu:
    case 0x819970u: case 0x819b73u: case 0x819cf0u: case 0x819d00u:
    case 0x819d18u: case 0x819debu: case 0x819e16u: case 0x819e9du:
    case 0x819eeau: case 0x819ef9u: case 0x819f8fu: case 0x819f9fu:
        return true;
    default:
        break;
    }

    if (site == 0x819963u || site == 0x819b8au || site == 0x819b99u ||
        site == 0x819b9du || site == 0x819e02u)
        return true;

    if (site == 0x81b3bbu || site == 0x81b3e1u) {
        const CpuState *cpu = registers->mem;
        if (cpu && cpu->ram && !registers->e &&
            registers->sp >= 0x1f00u && registers->sp <= 0x1ffbu) {
            const uint8_t *caller = cpu->ram + registers->sp + 3u;
            if ((caller[0] == 0x65u && caller[1] == 0x99u) ||
                (caller[0] == 0x6bu && caller[1] == 0x98u))
                return true;
        }
    }

    switch (site) {
    case 0x858a64u: case 0x858a68u: case 0x858a6cu: case 0x858a70u:
    case 0x858a74u: case 0x858a7du: case 0x858a96u: case 0x858a9au:
    case 0x858a9eu: case 0x858aa2u: case 0x858aa6u: case 0x858aaau:
    case 0x858ba4u: case 0x858c18u: case 0x858c1eu: case 0x858d02u:
    case 0x858d08u: case 0x858db0u: case 0x81bd47u: case 0x81bdc8u: {
        const CpuState *cpu = registers->mem;
        if (!cpu || !cpu->ram || registers->e || registers->sp < 0x1f00u)
            break;
        for (unsigned address = (unsigned)registers->sp + 1u; address <= 0x1ff9u; ++address) {
            const uint8_t *caller = cpu->ram + address;
            const uint32_t return_pc = Lufia2DecompStackLongReturn(caller);
            if ((return_pc == 0x819b8du || return_pc == 0x819e05u) &&
                ((caller[5] == 0xa6u && caller[6] == 0x8au) ||
                 (caller[5] == 0x17u && caller[6] == 0x8bu)))
                return true;
        }
        break;
    }
    default:
        break;
    }

    if (site == 0x819fddu && target == 0x818fabu)
        return true;

    switch (site) {
    case 0x818fc9u: case 0x81905fu: case 0x8192fbu: case 0x81932fu:
    case 0x819373u: case 0x819bb7u: case 0x81a215u:
        return true;
    default:
        break;
    }

    if (site == 0x8082aau || site == 0x81b7fdu || site == 0x81b801u ||
        site == 0x81b871u || site == 0x81b875u) {
        const CpuState *cpu = registers->mem;
        const bool multiply = site == 0x8082aau;
        const unsigned dispatch_offset =
            multiply || site == 0x81b871u || site == 0x81b875u ? 12u : 10u;
        if (cpu && cpu->ram && !registers->e && registers->sp >= 0x1f00u &&
            registers->sp <= 0x1ffeu - dispatch_offset) {
            const uint8_t *dispatch = cpu->ram + registers->sp + dispatch_offset;
            const bool effect_dispatch =
                (dispatch[0] == 0xa6u && dispatch[1] == 0x8au) ||
                (dispatch[0] == 0x17u && dispatch[1] == 0x8bu);
            if (effect_dispatch &&
                (multiply ? Lufia2DecompStackLongReturn(dispatch - 3u) == 0x81a218u
                          : dispatch[-3] == 0x4fu && dispatch[-2] == 0x8fu))
                return true;
        }
    }

    if (site == 0x85ec81u || site == 0x85ec8bu || site == 0x85919cu) {
        const CpuState *cpu = registers->mem;
        if (cpu && cpu->ram && !registers->e && registers->sp >= 0x1f00u)
            for (unsigned address = (unsigned)registers->sp + 1u; address <= 0x1ffdu; ++address)
                if (Lufia2DecompStackLongReturn(cpu->ram + address) == 0x819ba0u)
                    return true;
    }

    if (site == 0x81b871u || site == 0x81b875u) {
        const CpuState *cpu = registers->mem;
        if (cpu && cpu->ram && !registers->e &&
            registers->sp >= 0x1f00u && registers->sp <= 0x1ff4u) {
            const uint8_t *frames = cpu->ram + registers->sp;
            if (frames[6] == 0xaau && frames[7] == 0x93u &&
                ((frames[10] == 0xa6u && frames[11] == 0x8au) ||
                 (frames[10] == 0x17u && frames[11] == 0x8bu)))
                return true;
        }
    }

    if (site == 0x80954bu || site == 0x80954eu) {
        const CpuState *cpu = registers->mem;
        if (cpu && cpu->ram && !registers->e &&
            registers->sp >= 0x1f00u && registers->sp <= 0x1ff4u) {
            const uint8_t *frames = cpu->ram + registers->sp;
            const uint32_t caller = Lufia2DecompStackLongReturn(frames + 5u);
            if ((caller == 0x819e19u || caller == 0x819fa2u) &&
                ((frames[10] == 0xa6u && frames[11] == 0x8au) ||
                 (frames[10] == 0x17u && frames[11] == 0x8bu)))
                return true;
        }
    }

    switch (site) {
    case 0x81deecu: case 0x81deefu: case 0x81e5a1u: case 0x81e5aau:
    case 0x81e5bbu: case 0x81e63du: case 0x81e687u:
    case 0x859dd6u: case 0x859decu: {
        const CpuState *cpu = registers->mem;
        if (!cpu || !cpu->ram || registers->e || registers->sp < 0x1f00u)
            break;
        const bool long_return = site >> 16 == 0x85u;
        const unsigned dispatch_offset = long_return ? 5u : 4u;
        for (unsigned address = (unsigned)registers->sp + 1u;
             address <= 0x1ffeu - dispatch_offset; ++address) {
            const uint8_t *caller = cpu->ram + address;
            const uint8_t *dispatch = caller + dispatch_offset;
            if (((dispatch[0] == 0xa6u && dispatch[1] == 0x8au) ||
                 (dispatch[0] == 0x17u && dispatch[1] == 0x8bu)) &&
                (long_return ? Lufia2DecompStackLongReturn(caller) == 0x81996fu
                             : caller[0] == 0x6bu && caller[1] == 0x99u))
                return true;
        }
        break;
    }
    default:
        break;
    }

    if (site == 0x8190dfu || site == 0x819f3au) {
        const CpuState *cpu = registers->mem;
        const unsigned dispatch_offset = site == 0x8190dfu ? 3u : 11u;
        if (cpu && cpu->ram && !registers->e && registers->sp >= 0x1f00u &&
            registers->sp <= 0x1ffeu - dispatch_offset) {
            const uint8_t *dispatch = cpu->ram + registers->sp + dispatch_offset;
            const bool effect_dispatch =
                (dispatch[0] == 0xa6u && dispatch[1] == 0x8au) ||
                (dispatch[0] == 0x17u && dispatch[1] == 0x8bu);
            if (effect_dispatch && (site == 0x8190dfu ||
                (dispatch[-5] == 0x9eu && dispatch[-6] == 0x9fu) ||
                (dispatch[-5] == 0x9eu && dispatch[-6] == 0xecu) ||
                (dispatch[-5] == 0x9eu && dispatch[-6] == 0xfbu)))
                return true;
        }
    }

    if (site == 0x85b1d9u || site == 0x85b220u ||
        site == 0x85db33u || site == 0x85db54u) {
        const CpuState *cpu = registers->mem;
        const unsigned caller_offset = site == 0x85b1d9u ? 4u :
            site == 0x85b220u ? 10u : 5u;
        const unsigned dispatch_offset = caller_offset + (site < 0x85db33u ? 5u : 3u);
        if (cpu && cpu->ram && !registers->e && registers->sp >= 0x1f00u &&
            registers->sp <= 0x1ffeu - dispatch_offset) {
            const uint8_t *frames = cpu->ram + registers->sp;
            const uint8_t *dispatch = frames + dispatch_offset;
            const uint32_t caller = Lufia2DecompStackLongReturn(frames + caller_offset);
            if (((dispatch[0] == 0xa6u && dispatch[1] == 0x8au) ||
                 (dispatch[0] == 0x17u && dispatch[1] == 0x8bu)) &&
                caller == (site < 0x85db33u ? 0x819a89u : 0x81a08du))
                return true;
        }
    }

    /* Video commands need the original bus timing in their callees too. */
    switch (site) {
    case 0x85adb2u: case 0x85ae39u: case 0x85aebcu: case 0x85af2fu:
    case 0x85afb1u: case 0x85b029u: case 0x85b094u: case 0x85b0fcu:
    case 0x85b10cu: case 0x85b16eu: case 0x85b175u:
    case 0x819684u: case 0x8196f6u: case 0x8196fau:
    case 0x8199ecu: case 0x8199f2u: case 0x819a2eu: case 0x819a34u:
        return true;
    default:
        return Lufia2DecompMainMenuNeedsTimedCall(registers);
    }
}
