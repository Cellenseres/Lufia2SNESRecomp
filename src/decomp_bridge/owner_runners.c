#include "battle_upkeep_owner.h"
#include "field_region_owner.h"
#include "world_frame_owner.h"

#include "frame_return_host.h"
#include "native_call_owner_context.h"
#include "owned_entry_dispatch.h"
#include "owner_runner_host.h"

#include <stdio.h>

extern int g_recomp_stack_top;

typedef struct OwnerBounceScope {
    int apu_driving;
    int stack_base;
    int owner;
} OwnerBounceScope;

static OwnerBounceScope EnterOwnerBounce(void) {
    const NativeOwnerRunnerHost *host = &lufia2_owner_runner_host;
    const OwnerBounceScope saved = {*host->apu_driving, *host->bounce_stack_base, *host->bounce_owner};
    *host->apu_driving = 0;
    *host->bounce_stack_base = g_recomp_stack_top;
    *host->bounce_owner = *host->bridge_depth;
    return saved;
}

static void LeaveOwnerBounce(OwnerBounceScope saved) {
    const NativeOwnerRunnerHost *host = &lufia2_owner_runner_host;
    *host->bounce_owner = saved.owner;
    *host->bounce_stack_base = saved.stack_base;
    *host->apu_driving = saved.apu_driving;
}

#if defined(LUFIA2_HAVE_NATIVE_OWNED_ENTRY)
OwnedEntryFlow Lufia2DecompRunOwnedEntry(Interp816 *registers, CpuState *cpu, uint32_t entry) {
    if (!Lufia2IsOwnedEntry(entry) || !cpu_dispatch_has_entry(cpu, entry))
        return OWNED_ENTRY_DECLINED;

    const NativeOwnerRunnerHost *host = &lufia2_owner_runner_host;
    host->write_registers(registers, cpu);
    if (!Lufia2DecompOwnedEntryReady(cpu, entry))
        return OWNED_ENTRY_DECLINED;

    host->flush_apu(cpu);
    const OwnerBounceScope saved = EnterOwnerBounce();
    ++*host->bounce_count;
    if (*host->bounce_hook)
        (*host->bounce_hook)(entry, cpu->m_flag, cpu->x_flag);
    *host->next_deadline = 0;
    const RecompReturn result = cpu_dispatch_pc_from(cpu, entry, cpu->S, entry);
    LeaveOwnerBounce(saved);

    host->read_registers(cpu, registers);
    if (result != RECOMP_RETURN_NORMAL && *host->unwind_active &&
        *host->unwind_owner == *host->bridge_depth) {
        const uint32_t target = *host->unwind_pc;
        const int reached_deadline = *host->unwind_deadline;
        *host->unwind_active = 0;
        *host->unwind_owner = 0;
        *host->unwind_deadline = 0;
        registers->k = (uint8_t)(target >> 16);
        registers->pc = (uint16_t)target;
        host->write_registers(registers, cpu);
        if (!reached_deadline)
            return OWNED_ENTRY_CONTINUE;

        *host->resume_pc = target;
        host->flush_apu(cpu);
        return OWNED_ENTRY_DEADLINE;
    }

    fprintf(stderr, "[owned-entry] unexpected return %d\n", (int)result);
    host->flush_apu(cpu);
    return OWNED_ENTRY_FAILED;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) || \
    defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) || defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
typedef struct FrameOwnerBounce {
    int auto_quiescent;
    OwnerBounceScope scope;
} FrameOwnerBounce;

static bool CheckOwnerEntry(CpuState *cpu, uint32_t pc, bool blocked,
    bool (*ready)(CpuState *, uint32_t)) {
    int *interrupt = lufia2_frame_return_host.interrupt_blocked;
    const int previous = *interrupt;
    *interrupt = blocked;
    const bool admitted = ready(cpu, pc);
    *interrupt = previous;
    return admitted;
}

static FrameOwnerBounce BeginOwnerBounce(CpuState *cpu) {
    if (*lufia2_frame_return_host.apu_pending_master >= lufia2_frame_return_host.apu_flush_threshold())
        lufia2_frame_return_host.flush_apu(cpu);

    const int auto_quiescent = *lufia2_frame_return_host.auto_quiescent;
    *lufia2_frame_return_host.auto_quiescent = 1;
    const OwnerBounceScope scope = EnterOwnerBounce();
    *lufia2_owner_runner_host.next_deadline = 0;
    return (FrameOwnerBounce){auto_quiescent, scope};
}

static void EndOwnerBounce(FrameOwnerBounce saved) {
    LeaveOwnerBounce(saved.scope);
    *lufia2_frame_return_host.auto_quiescent = saved.auto_quiescent;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
WorldFrameOwnerFlow RunNativeWorldFrameOwner(CpuState *cpu, Interp816 *registers,
    uint32_t *pc, long *steps, bool reset_cap_on_bounce, bool yielding, int *exit_result) {
    lufia2_owner_runner_host.write_registers(registers, cpu);
    const int saved_blocked = *lufia2_frame_return_host.interrupt_blocked;
    const bool blocked = registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted;
    const bool admitted = CheckOwnerEntry(cpu, *pc, blocked, Lufia2DecompWorldFrameCanResumeFrom);
    if (!admitted)
        return WORLD_FRAME_OWNER_DECLINED;

    const FrameOwnerBounce bounce = BeginOwnerBounce(cpu);
    const uint8_t saved_host_return = cpu->host_return_valid;
    cpu->host_return_valid = 0;
    uint32_t next_pc = *pc;
    *lufia2_frame_return_host.interrupt_blocked = blocked;
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL)
    const RecompReturn result = Lufia2DecompWorldFrameResumeFrom(cpu, *pc, &next_pc);
#else
    const RecompReturn result = Lufia2DecompWorldFrameResume(cpu, &next_pc);
#endif
    *lufia2_frame_return_host.interrupt_blocked = saved_blocked;
    cpu->host_return_valid = saved_host_return;
    EndOwnerBounce(bounce);
    lufia2_owner_runner_host.read_registers(cpu, registers);

    if (result != RECOMP_RETURN_NORMAL && *lufia2_owner_runner_host.unwind_active) {
        *exit_result = 1;
        if (*lufia2_owner_runner_host.unwind_owner != *lufia2_owner_runner_host.bridge_depth) {
            lufia2_owner_runner_host.write_registers(registers, cpu);
            return WORLD_FRAME_OWNER_FINISHED;
        }
        *pc = *lufia2_owner_runner_host.unwind_pc;
        const bool deadline = *lufia2_owner_runner_host.unwind_deadline;
        *lufia2_owner_runner_host.unwind_active = 0;
        *lufia2_owner_runner_host.unwind_owner = 0;
        *lufia2_owner_runner_host.unwind_deadline = 0;
        registers->k = (uint8_t)(*pc >> 16);
        registers->pc = (uint16_t)*pc;
        if (deadline) {
            *lufia2_owner_runner_host.resume_pc = *pc;
            lufia2_owner_runner_host.write_registers(registers, cpu);
            lufia2_frame_return_host.flush_apu(cpu);
            return WORLD_FRAME_OWNER_FINISHED;
        }
        ++*steps;
        return WORLD_FRAME_OWNER_CONTINUE;
    }
    if (result != RECOMP_RETURN_NORMAL &&
        (result != RECOMP_RETURN_SKIP_1 || lufia2_owner_runner_host.owner_crossed(registers->sp))) {
        lufia2_owner_runner_host.write_registers(registers, cpu);
        if (yielding)
            lufia2_frame_return_host.flush_apu(cpu);
        *exit_result = !yielding;
        return WORLD_FRAME_OWNER_FINISHED;
    }
    *pc = next_pc;
    registers->k = (uint8_t)(next_pc >> 16);
    registers->pc = (uint16_t)next_pc;
    if (reset_cap_on_bounce)
        *steps = 0;
    ++*steps;
    return WORLD_FRAME_OWNER_CONTINUE;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
FieldRegionOwnerFlow RunNativeFieldRegionOwner(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    bool blocked, bool reset_cap_on_bounce, int *exit_result) {
    if (!Lufia2DecompFieldRegionEntry(*pc) || *lufia2_owner_runner_host.bridge_depth != 1 ||
        g_interp_bridge_pc_hook || *lufia2_frame_return_host.bus_timing_active || lufia2_frame_return_host.observers_active() ||
        *steps < 0 || step_cap <= *steps || step_cap - *steps < 32)
        return FIELD_REGION_OWNER_DECLINED;

    const int saved_blocked = *lufia2_frame_return_host.interrupt_blocked;
    const bool admitted = CheckOwnerEntry(cpu, *pc, blocked, Lufia2DecompFieldRegionCanResume);
    if (!admitted)
        return FIELD_REGION_OWNER_DECLINED;

    const bool selector_only = *pc == 0x838285u &&
        ((cpu->A & 0xffu) < 0x0bu || (cpu->A & 0xffu) > 0x0du);
    const FrameOwnerBounce bounce = BeginOwnerBounce(cpu);
    const NativeCallOwnerContext saved_call_owner = *lufia2_native_call_owner;
    *lufia2_native_call_owner = (NativeCallOwnerContext){cpu, steps, write_epoch, dynamic_epoch, step_cap};
    *lufia2_frame_return_host.interrupt_blocked = blocked;
    uint32_t next_pc = *pc;
    const RecompReturn result = Lufia2DecompFieldRegionResume(cpu, *pc, &next_pc);
    *lufia2_native_call_owner = saved_call_owner;
    *lufia2_frame_return_host.interrupt_blocked = saved_blocked;
    EndOwnerBounce(bounce);

    if (result != RECOMP_RETURN_NORMAL && *lufia2_owner_runner_host.unwind_active) {
        *exit_result = 1;
        if (*lufia2_owner_runner_host.unwind_owner != *lufia2_owner_runner_host.bridge_depth) {
            cpu_mirrors_to_p(cpu);
            return FIELD_REGION_OWNER_FINISHED;
        }
        *pc = *lufia2_owner_runner_host.unwind_pc;
        const bool deadline = *lufia2_owner_runner_host.unwind_deadline;
        *lufia2_owner_runner_host.unwind_active = 0;
        *lufia2_owner_runner_host.unwind_owner = 0;
        *lufia2_owner_runner_host.unwind_deadline = 0;
        if (deadline) {
            *lufia2_owner_runner_host.resume_pc = *pc;
            cpu->PB = (uint8_t)(*pc >> 16);
            cpu_mirrors_to_p(cpu);
            lufia2_frame_return_host.flush_apu(cpu);
            return FIELD_REGION_OWNER_FINISHED;
        }
        ++*steps;
        return FIELD_REGION_OWNER_CONTINUE;
    }
    if (result != RECOMP_RETURN_NORMAL &&
        (result != RECOMP_RETURN_SKIP_1 || lufia2_owner_runner_host.owner_crossed(cpu->S))) {
        *exit_result = 0;
        cpu_mirrors_to_p(cpu);
        lufia2_frame_return_host.flush_apu(cpu);
        return FIELD_REGION_OWNER_FINISHED;
    }
    *pc = next_pc;
    if (result != RECOMP_RETURN_NORMAL || !selector_only) {
        if (reset_cap_on_bounce)
            *steps = 0;
        ++*steps;
    }
    return FIELD_REGION_OWNER_CONTINUE;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
BattleUpkeepOwnerFlow RunNativeBattleUpkeepOwner(CpuState *cpu, Interp816 *registers,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    long cap, bool reset_cap_on_bounce, bool yielding, int *exit_result) {
    lufia2_owner_runner_host.write_registers(registers, cpu);
    const int saved_blocked = *lufia2_frame_return_host.interrupt_blocked;
    const bool blocked = registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted;
    const bool admitted = CheckOwnerEntry(cpu, *pc, blocked, Lufia2DecompBattleUpkeepCanResume);
    if (!admitted)
        return BATTLE_UPKEEP_OWNER_DECLINED;

    const FrameOwnerBounce bounce = BeginOwnerBounce(cpu);
    const NativeCallOwnerContext saved_call_owner = *lufia2_native_call_owner;
    *lufia2_native_call_owner = (NativeCallOwnerContext){cpu, steps, write_epoch, dynamic_epoch, cap};
    *lufia2_frame_return_host.interrupt_blocked = blocked;
    uint32_t next_pc = *pc;
    const RecompReturn returned = Lufia2DecompBattleUpkeepResume(cpu, *pc, &next_pc);
    *lufia2_native_call_owner = saved_call_owner;
    *lufia2_frame_return_host.interrupt_blocked = saved_blocked;
    EndOwnerBounce(bounce);
    lufia2_owner_runner_host.read_registers(cpu, registers);

    if (returned != RECOMP_RETURN_NORMAL && *lufia2_owner_runner_host.unwind_active) {
        *exit_result = 1;
        if (*lufia2_owner_runner_host.unwind_owner != *lufia2_owner_runner_host.bridge_depth) {
            lufia2_owner_runner_host.write_registers(registers, cpu);
            return BATTLE_UPKEEP_OWNER_FINISHED;
        }
        *pc = *lufia2_owner_runner_host.unwind_pc;
        const bool deadline = *lufia2_owner_runner_host.unwind_deadline;
        *lufia2_owner_runner_host.unwind_active = 0;
        *lufia2_owner_runner_host.unwind_owner = 0;
        *lufia2_owner_runner_host.unwind_deadline = 0;
        registers->k = (uint8_t)(*pc >> 16);
        registers->pc = (uint16_t)*pc;
        if (deadline) {
            *lufia2_owner_runner_host.resume_pc = *pc;
            lufia2_owner_runner_host.write_registers(registers, cpu);
            lufia2_frame_return_host.flush_apu(cpu);
            return BATTLE_UPKEEP_OWNER_FINISHED;
        }
        return BATTLE_UPKEEP_OWNER_CONTINUE;
    }
    if (returned != RECOMP_RETURN_NORMAL &&
        (returned != RECOMP_RETURN_SKIP_1 || lufia2_owner_runner_host.owner_crossed(registers->sp))) {
        lufia2_owner_runner_host.write_registers(registers, cpu);
        if (yielding)
            lufia2_frame_return_host.flush_apu(cpu);
        *exit_result = !yielding;
        return BATTLE_UPKEEP_OWNER_FINISHED;
    }
    *pc = next_pc;
    registers->k = (uint8_t)(next_pc >> 16);
    registers->pc = (uint16_t)next_pc;
    if (reset_cap_on_bounce)
        *steps = 0;
    return BATTLE_UPKEEP_OWNER_CONTINUE;
}
#endif
