#include "nmi_resume.h"

#include "guest_cpu_clock.h"
#include "nmi_clock_host.h"

void Lufia2DecompNmiAccountCycles(CpuState *cpu, unsigned cycles, uint64_t master) {
    Lufia2AdvanceGuestCpuClock(cpu, cycles, master);
#ifdef SNES_COSIM
    if (!cosim_apu_shared_clock())
#endif
    {
        if (Lufia2GuestClockQueuesApuTime()) {
            *lufia2_nmi_clock_host.apu_pending_master += master;
            if (*lufia2_nmi_clock_host.apu_pending_master >= lufia2_nmi_clock_host.flush_threshold())
                lufia2_nmi_clock_host.flush_apu(cpu);
        }
    }
}

uint8_t Lufia2DecompNmiReadByte(CpuState *cpu, uint32_t address) {
    return lufia2_nmi_clock_host.read(cpu, address);
}

void Lufia2DecompNmiWriteByte(CpuState *cpu, uint32_t address, uint8_t value) {
    lufia2_nmi_clock_host.write(cpu, address, value);
}
