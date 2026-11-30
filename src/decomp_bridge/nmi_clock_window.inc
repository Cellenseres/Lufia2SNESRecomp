static inline bool NmiClockReachesPhaseEdge(const Snes *snes, unsigned budget) {
    if (snes->vPos >= 262u || snes->hPos >= 1364u)
        return false;
    const unsigned next_line = snes->vPos < 225u ? 225u : 262u;
    return budget >= (uint64_t)(next_line - snes->vPos) * 1364u - snes->hPos;
}

static bool NmiClockWindowWithDeferredHdma(const CpuState *cpu, bool byte_index, uint32_t first, uint32_t end,
    unsigned budget, unsigned reserve, bool allow_line_crossing,
    bool (*owned)(uint32_t, InterpPreOpcodeHook), bool defer_hdma_init) {
    if (!g_snes || !g_snes->inNmi || g_snes->inIrq || !g_snes->dma ||
        !cpu->ram || cpu->ram != g_snes->ram || cpu->emulation ||
        cpu->PB != 0x80u || cpu->DB != 0x80u || cpu->D || cpu->_flag_D ||
        cpu->m_flag > 1u || cpu->x_flag != byte_index || cpu->S < 0x1f00u || cpu->S > 0x1ff3u ||
        !Lufia2DecompNmiHasInterruptOwner() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        !g_snes->cart ||
        !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize < (end & 0xffffu) + 1u - 0x8000u)
        return false;
    if (g_snes->dma->hdmaPendingInit) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
        // Only spans that cannot enable HDMA may defer pending descriptors.
        if (!defer_hdma_init || !g_snes->hdmaBeamOff || snesrecomp_beam_hold_active())
            return false;
#else
        (void)defer_hdma_init;
        return false;
#endif
    }
    const unsigned upload_channel = 6u;
    const bool prepares_inactive_dma = (first == 0x80870cu || first == 0x80873cu) &&
        !g_snes->dma->channel[upload_channel].hdmaActive;
    const bool selects_scroll_dma = first == 0x8087c4u || first == 0x8087cfu ||
        first == 0x8087dau || first == 0x8087e5u;
    const bool resumes_callback_or_display =
        first == 0x80864cu || first == 0x808653u || first == 0x80865au ||
        first == 0x808664u;
    const bool checks_upload_or_joypad = first == 0x808706u || first == 0x808736u || first == 0x808765u;
    const bool handles_tilemap_request =
        first == 0x8087fcu || first == 0x808802u || first == 0x80880du ||
        first == 0x808811u || first == 0x80881cu || first == 0x808820u || first == 0x808829u;
    const bool leaves_hdma_unchanged = prepares_inactive_dma || selects_scroll_dma ||
        resumes_callback_or_display || checks_upload_or_joypad || handles_tilemap_request ||
        first == 0x8086c1u || first == 0x808770u || first == 0x8087b2u ||
        (first == 0x8087f3u && !cpu->ram[0x81u]);
    const bool beam_hdma = !g_snes->hdmaBeamOff &&
        (!leaves_hdma_unchanged || ActorBridgeHdmaMayTransfer());
    const bool before_hdma = beam_hdma && g_snes->vPos < 225u &&
        (!leaves_hdma_unchanged || g_snes->hPos < 1024u);
    const bool clocks_hdma = first == 0x808770u || first == 0x8087b2u;
    const unsigned fence = before_hdma && !clocks_hdma ? 1024u : 1364u;
    if ((unsigned)g_snes->hPos + budget >= fence) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
        if (!allow_line_crossing || g_snes->hPos >= 1364u ||
            g_snes->vPos >= 262u || snesrecomp_beam_hold_active())
            return false;
        /* The pad step accounts for one HBlank while leaving HDMA unchanged. */
        if (beam_hdma && (!leaves_hdma_unchanged ||
            (g_snes->vPos < 225u &&
                ((before_hdma && first != 0x808770u) ||
                 budget >= 1364u - g_snes->hPos + 1024u))))
            return false;
        const bool runs_screen_fade = first == 0x8086c1u || first == 0x8086c6u ||
            first == 0x8086dbu || first == 0x8086f2u;
        const bool prepares_listed_dma = first == 0x8087c8u || first == 0x8087d3u ||
            first == 0x8087deu || first == 0x8087e9u;
        const bool supports_phase_crossing = prepares_inactive_dma || prepares_listed_dma ||
            selects_scroll_dma || runs_screen_fade || resumes_callback_or_display ||
            checks_upload_or_joypad || handles_tilemap_request || first == 0x80869bu ||
            first == 0x808770u || first == 0x8087a7u || first == 0x8087b2u || first == 0x8087f3u;
        const bool defers_initialization = defer_hdma_init &&
            (resumes_callback_or_display || first == 0x80869bu);
        if (NmiClockReachesPhaseEdge(g_snes, budget) &&
            (!supports_phase_crossing || !g_snes->hdmaBeamOff ||
             (g_snes->dma->hdmaPendingInit && !defers_initialization) || Lufia2DecompFrameReturnDeadline()))
            return false;
#else
        (void)allow_line_crossing;
        return false;
#endif
    }
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline && (deadline <= cpu->master_cycles ||
        deadline - cpu->master_cycles < budget))
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles) &&
        Lufia2DecompFrameRangeAllows(first, end, owned);
}

static bool NmiClockWindow(const CpuState *cpu, bool byte_index, uint32_t first, uint32_t end,
    unsigned budget, unsigned reserve, bool allow_line_crossing,
    bool (*owned)(uint32_t, InterpPreOpcodeHook)) {
    return NmiClockWindowWithDeferredHdma(cpu, byte_index, first, end, budget, reserve,
        allow_line_crossing, owned, false);
}
