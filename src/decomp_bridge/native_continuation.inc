static bool Lufia2FindNativeOpcode(const CpuState *cpu, uint32_t pc, uint8_t *opcode) {
    if (!g_snes)
        return false;
    const Cart *cart = g_snes->cart;
    if (!cart || !cart->rom || cart->type != CART_LOROM ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1 ||
        !cpu->ram || cpu->ram != g_snes->ram)
        return false;

    if (!(pc & 0x8000u)) {
        const unsigned bank = pc >> 16;
        if (bank > 0xffu || ((bank & 0x40u) && bank != 0x7eu))
            return false;
        uint8_t ram_opcode;
        switch ((uint16_t)pc) {
        case 0x0067u: case 0x006cu: ram_opcode = 0x22u; break;
        case 0x006bu: case 0x0070u: case 0x0580u: ram_opcode = 0x60u; break;
        case 0x057du: ram_opcode = 0x54u; break;
        default: return false;
        }
        if (cpu->ram[(uint16_t)pc] != ram_opcode)
            return false;
        *opcode = ram_opcode;
        return true;
    }

    const unsigned bank = (pc >> 16) & 0x7fu;
    if (bank >= 7u && bank != 0xeu)
        return false;
    const unsigned address = pc & 0x7fffu;
    const unsigned offset = bank * 0x8000u + address;
    const unsigned code = native_dispatch_opcodes[bank == 0xeu ? 7u : bank][address];
    if (!code || offset >= cart->romSize || cart->rom[offset] != code - 1u)
        return false;
    *opcode = (uint8_t)(code - 1u);
    return true;
}

static int Lufia2RunNativeContinuation(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint64_t dynamic_epoch, uint64_t write_epoch, bool batched, unsigned step_budget, long *step_count) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    if (!cpu || !cpu->ram || !g_snes || cpu->ram != g_snes->ram || !g_snes->cart ||
        !step_budget || registers->e || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)))
        return 0;
    size_t first = 0u;
    size_t end = sizeof native_continuation_ranges / sizeof native_continuation_ranges[0];
    while (first < end) {
        const size_t middle = first + (end - first) / 2u;
        if (native_continuation_ranges[middle].last < pc)
            first = middle + 1u;
        else
            end = middle;
    }
    if (first == sizeof native_continuation_ranges / sizeof native_continuation_ranges[0] ||
        native_continuation_ranges[first].first > pc)
        return 0;

    const Cart *cart = g_snes->cart;
    const uint32_t rom_bank = ((pc >> 16) & 0x7fu) * 0x8000u;
    if (cart->type != CART_LOROM || !cart->rom || cart->romSize < rom_bank + 0x8000u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return 0;
    Continuation run = {
        {BufferSpanCycleBudget(cpu, s_lle_master_deadline), batched ? step_budget : 1u, 0u, 0u, 0u, 0u},
        registers, cpu, cart, cart->rom + rom_bank, pc & 0xff0000u, dynamic_epoch, write_epoch,
        batched};
    native_continuation_ranges[first].run(&run, (uint16_t)pc);
    if (!run.span.instructions)
        return 0;
    if (batched)
        *step_count = run.span.progress ? run.span.instructions - run.span.progress
                                        : *step_count + run.span.instructions - 1;
    return (int)run.span.cycles;
}

#undef CONTINUATION_STEP
#undef CONTINUATION_IMMEDIATE
#undef CONTINUATION_CORE
#undef CONTINUATION_NOINLINE
