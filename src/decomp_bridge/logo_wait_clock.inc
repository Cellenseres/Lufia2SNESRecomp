#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool Lufia2RunLogoWaitBatch(CpuState *cpu, Interp816 *registers, long *steps, long step_cap) {
    if (!lufia2_frame_wait_fastforward_enabled || registers->k != 0x80u ||
        registers->pc != 0x8084u || s_interp_bridge_depth != 1 ||
        s_interp_bus_timing_active || !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || !cpu->ram || registers->e ||
        !registers->mf || registers->dp || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted || g_snes->inNmi || g_snes->inIrq ||
        !g_snes->nmiEnabled || g_snes->hIrqEnabled || g_snes->vIrqEnabled || !cpu->ram[0x6au])
        return false;

    static int observers = -1;
    if (observers < 0)
        observers = getenv("SNESRECOMP_CYC_WATCH") != NULL ||
            getenv("SNESRECOMP_IBRWATCH") != NULL ||
            getenv("SNESRECOMP_INTERP_DTRACE") != NULL ||
            getenv("SNESRECOMP_INTERP_MS_PROF") != NULL ||
            getenv("SNESRECOMP_INTERP_RATE_LOG") != NULL ||
            getenv("SNESRECOMP_WLOG_STATE") != NULL;
    if (observers)
        return false;

#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT)
    if (s_lufia2_logo_wait_hooked[0] || s_lufia2_logo_wait_hooked[1])
        return false;
#else
    for (unsigned link = s_pre_opcode_hook_heads[0x80u]; link;
         link = s_pre_opcode_hook_next[link - 1u]) {
        const uint32_t pc = s_pre_opcode_hooks[link - 1u].pc24;
        if (pc == 0x008084u || pc == 0x008086u)
            return false;
    }
#endif
    const Cart *cart = g_snes->cart;
    if (!cart->rom || cart->romSize < 0x88u ||
        cart->rom[0x84] != 0xa5u || cart->rom[0x85] != 0x6au ||
        cart->rom[0x86] != 0xd0u || cart->rom[0x87] != 0xfcu)
        return false;
    const uint64_t pair_master = 2ull * bridge_region_speed(0x808084u) +
        bridge_region_speed(0x6au) + 2ull * bridge_region_speed(0x808086u) + 6u;
    const uint64_t pairs = Lufia2LogoWaitPairs(cpu->master_cycles, s_lle_master_deadline,
        pair_master, step_cap > *steps ? (uint64_t)(step_cap - *steps) : 0u);
    if (!pairs)
        return false;

    (void)bridge_bus_read(cpu, 0x808084u);
    (void)bridge_bus_read(cpu, 0x808085u);
    const uint8_t value = bridge_bus_read(cpu, 0x6au);
    (void)bridge_bus_read(cpu, 0x808086u);
    (void)bridge_bus_read(cpu, 0x808087u);
    s_interp_continuous_read_epoch += pairs - 1u;
    Lufia2LogoWaitState(registers, value);
    g_interp816_cur_pc = 0x808086u;
    const uint64_t master = pairs * pair_master;
    cpu->cycles += pairs * 6u;
    cpu->master_cycles += master;
    snes_refresh_charge();
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    snes_sync_master_clock(g_snes, cpu->master_cycles);
    cart_sync_coprocessors(g_snes->cart, cpu->master_cycles);
    if (rtl_apu_extended_frame_timing() ||
        !interp_bridge_use_absolute_apu_timeline(
            rtl_apu_frame_timeline_active(), cart_has_sa1(g_snes->cart), false))
        s_apu_pending_master += master;
    bridge_apu_flush(cpu);
    s_lufia2_logo_wait_pairs += pairs;
    *steps += (long)(pairs * 2u);
    return true;
}
#endif
