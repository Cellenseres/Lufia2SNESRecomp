typedef struct NmiDmaClock {
    FixedSpanClock span;
    uint16_t word;
    uint32_t word_address;
    bool fetch_each_byte;
} NmiDmaClock;

static bool NmiDmaCanCrossFrameEdge(void) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
    /* These DMA workers leave HDMA disabled and clock every opcode. */
    return g_snes->hdmaBeamOff && !Lufia2DecompFrameReturnDeadline() &&
        !snesrecomp_beam_hold_active();
#else
    return false;
#endif
}

static ActorBridgeFrame NmiDmaEnter(CpuState *cpu, bool fetch_each_byte) {
    if (!fetch_each_byte)
        return ActorBridgeEnter(cpu);
    /* The guest reads the return address when it executes the RTS. */
    const uint16_t stack = cpu->S;
    const uint16_t returned = cpu->ram[stack + 1u] | (uint16_t)(cpu->ram[stack + 2u] << 8);
    return (ActorBridgeFrame){stack, cpu->host_return_valid,
        (uint32_t)cpu->PB << 16 | (uint16_t)(returned + 1u)};
}

static void NmiDmaBeginOpcode(NmiDmaClock *clock) {
    FixedSpanClock *bus = &clock->span;
    if (!clock->fetch_each_byte) {
        Lufia2NmiClockBeginOpcode(bus);
        return;
    }
    while (!bus->remaining && bus->index < bus->count) {
        const FixedSpanOpcode *timing = bus->timing + bus->index;
        const uint32_t site = bus->bank | timing->pc;
        /* The original dispatch reads the opcode before its timed fetch. */
        (void)Lufia2DecompNmiReadByte(bus->cpu, site);
        for (unsigned byte = 0u; byte < timing->fetched; ++byte) {
            const uint32_t address = site + byte;
            (void)Lufia2DecompNmiReadByte(bus->cpu, address);
            bus->fetch_master += cpu_region_speed(address);
        }
        bus->remaining = timing->data_bytes;
        if (!bus->remaining)
            FinishFixedSpanOpcode(bus);
    }
}

static uint8_t NmiDmaRead(void *context, uint32_t address) {
    NmiDmaClock *clock = context;
    if (clock->fetch_each_byte)
        NmiDmaBeginOpcode(clock);
    return Lufia2NmiClockRead(&clock->span, address);
}

static void NmiDmaWrite(void *context, uint32_t address, uint8_t value) {
    NmiDmaClock *clock = context;
    FixedSpanClock *bus = &clock->span;
    NmiDmaBeginOpcode(clock);
    assert(bus->remaining);
    const FixedSpanOpcode *opcode = bus->timing + bus->index;
    const bool hardware_word = opcode->data_bytes == 2u &&
        (address & 0xffffu) >= 0x2100u && (address & 0xffffu) < 0x4380u;
    bool progress = false;
    /* Keep the interpreter's paired hardware write. */
    if (hardware_word && bus->remaining == 2u) {
        clock->word = value;
        clock->word_address = address;
    } else if (hardware_word) {
        assert(address == clock->word_address + 1u);
        const uint16_t word = (uint16_t)(clock->word | ((uint16_t)value << 8));
        Lufia2DecompFrameReturnWriteWord(bus->cpu, clock->word_address,
            address, word, &progress);
    } else {
        Lufia2DecompFrameReturnWriteByte(bus->cpu, address, value, &progress);
    }
    bus->data_master += cpu_region_speed(address);
    bus->progress |= progress;
    if (!--bus->remaining)
        FinishFixedSpanOpcode(bus);
}
