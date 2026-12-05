#include "name_entry_return.h"

#include "boundary_opcode.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

bool Lufia2ResumeNameEntryChoice(const NameEntryReturnHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x82ec0du && *pc != 0x82ec53u) || !cpu->ram || cpu->S != 0x1ff6u ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff7u] != 0x5bu ||
        cpu->ram[0x1ff8u] != 0xe9u || cpu->ram[0x1ff9u] != 0xbfu ||
        cpu->ram[0x1ffau] != 0xe8u)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        unsigned frame_size = 2u;
        switch (site) {
        case 0x82ec0au: target = 0x828b08u; break;
        case 0x82ec2bu: target = 0x80953bu; frame_size = 3u; break;
        case 0x82ec37u: target = 0x82f5afu; break;
        case 0x82ec3au: target = 0x82f523u; break;
        case 0x82ec3fu: target = 0x82ecafu; break;
        case 0x82ec4bu: target = 0x80953bu; frame_size = 3u; break;
        case 0x82ec4fu: target = 0x868b32u; frame_size = 3u; break;
        default: target = 0u; break;
        }
        if (target) {
            const DirectFieldCallFlow child = host->timing->run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = 0x82u;
            if (child == DIRECT_FIELD_CALL_FINISHED || host->timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (host->menu_wait && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b48u &&
                (site == 0x82ec0au ||
                 (site == 0x82ec4fu && cpu->S == 0x1fe8u &&
                  cpu->ram[0x1fe9u] == 0x6eu && cpu->ram[0x1feau] == 0x8bu)))
                return host->menu_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        if (site < 0x82ec08u || site > 0x82ec53u || cpu->S != 0x1ff6u ||
            (site == 0x82ec0du && (uint8_t)cpu->A != 2u && (uint8_t)cpu->A != 8u) ||
            (site == 0x82ec53u && host->timing->owner_crossed(cpu->S + 2u)) ||
            !host->timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!host->timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x40u || (opcode == 0x60u && site != 0x82ec53u) ||
            opcode == 0x6bu || opcode == 0xfcu || opcode == 0x6cu || opcode == 0x7cu || opcode == 0xdcu)
            return false;
        host->timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (host->timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool ResumeNameFieldActorReset(const NameEntryReturnHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83ab4fu || !cpu->ram || cpu->S != 0x1ff7u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff8u) != 0x83a691u ||
        cpu->ram[0x1ffeu] != 0x7fu || cpu->ram[0x1fffu] != 0xadu)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        if (host->timing->finish_wait(cpu, site, *steps, cap, result))
            return true;
        if (cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->D || cpu->_flag_D)
            return false;
        if (site == 0x83ab4fu || site == 0x83ab60u) {
            if (!host->resume_actor_record(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    0x1ffau, 0x83a692u))
                return false;
            continue;
        }
        if ((site == 0x83a692u || site == 0x83a6a6u) &&
            host->timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->slot_reset_owned))
            continue;
        if ((site == 0x83a6c7u || site == 0x83a6d5u) &&
            host->timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->scene_claim_owned))
            continue;
        if (site == 0x83a68eu || site == 0x83a6c1u) {
            const bool record = site == 0x83a68eu;
            const uint32_t target = record ? 0x83ab4fu : 0x83a6dfu;
            const DirectFieldCallFlow child = host->timing->run_call(cpu, pc, target, record ? 3u : 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT ||
                (child == DIRECT_FIELD_CALL_HANDOFF && record && (*pc == target || *pc == 0x83ab60u)))
                continue;
            return false;
        }
        if (site < 0x83a68cu || site > 0x83a6deu ||
            (site < 0x83a6dcu && (cpu->S != 0x1ffau || !cpu->m_flag || !cpu->x_flag)) ||
            (site == 0x83a6deu && (cpu->S != 0x1ffdu || host->timing->owner_crossed(cpu->S + 2u))) ||
            !host->timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!host->timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x6bu || opcode == 0x40u ||
            opcode == 0xfcu || (opcode == 0x60u && site != 0x83a6deu))
            return false;
        host->timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
    }
}

bool Lufia2ResumeNameEntryFieldReturn(const NameEntryReturnHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82e8c6u || !cpu->ram || cpu->S != 0x1ffau ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ffbu] != 0x75u ||
        cpu->ram[0x1ffcu] != 0xe7u || cpu->ram[0x1ffdu] != 0x1bu ||
        cpu->ram[0x1ffeu] != 0xadu || cpu->ram[0x1fffu] != 0x83u)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        if (host->field_wait && site == 0x83b1a4u && cpu->PB == 0x83u && cpu->S == 0x1fffu)
            return host->field_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        uint32_t target = 0u;
        uint8_t frame_size = 2u;
        switch (site) {
        case 0x82e8c6u: target = 0x868dbbu; frame_size = 3u; break;
        case 0x83ad7au: target = 0x83addfu; break;
        case 0x83ad7du: target = 0x83a686u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = host->timing->run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || host->timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (host->resume_actor_record && child == DIRECT_FIELD_CALL_HANDOFF && site == 0x83ad7du) {
                if (ResumeNameFieldActorReset(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x83ad80u && cpu->S == 0x1fffu)
                    continue;
            }
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = (uint8_t)(site >> 16);
            continue;
        }
        const unsigned pulls = site == 0x82e8cau ? 2u : site == 0x82e77bu ? 3u : 0u;
        const bool menu_return = site >= 0x82e776u && site < 0x82e77bu;
        const bool field_entry = site >= 0x83ad1cu && site < 0x83ad23u;
        const bool field_tail = (site >= 0x83ad80u && site <= 0x83ad85u) ||
            (site >= 0x83adabu && site <= 0x83adc7u) ||
            (site >= 0x83b18eu && site < 0x83b1a4u);
        if ((!pulls && !menu_return && !field_entry && !field_tail) ||
            (pulls && (cpu->S > 0x1fffu - pulls || host->timing->owner_crossed(cpu->S + pulls))) ||
            !host->timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!host->timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (pulls && opcode != (pulls == 2u ? 0x60u : 0x6bu)) ||
            (!pulls && (opcode == 0x20u || opcode == 0x22u || opcode == 0x40u ||
                       opcode == 0x60u || opcode == 0x6bu || opcode == 0xfcu)))
            return false;
        host->timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (host->timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

bool Lufia2ResumeNameEntryParent(const NameEntryReturnHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82e95cu || !cpu->ram || cpu->S != 0x1ff8u ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff9u] != 0xbfu ||
        cpu->ram[0x1ffau] != 0xe8u || cpu->ram[0x1ffbu] != 0x75u ||
        cpu->ram[0x1ffcu] != 0xe7u || host->timing->owner_crossed(cpu->S + 2u) ||
        !host->timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = host->timing->make_registers(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    host->timing->run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (host->timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x82e8c0u || cpu->S != 0x1ffau)
        return false;
    const DirectFieldCallFlow layers = host->timing->run_call(cpu, pc, 0x82838fu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (layers == DIRECT_FIELD_CALL_FINISHED || host->timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (layers == DIRECT_FIELD_CALL_HANDOFF)
        return host->counter_wait(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
    if (layers != DIRECT_FIELD_CALL_NEXT || *pc != 0x82e8c3u)
        return false;
    const DirectFieldCallFlow frame = host->timing->run_call(cpu, pc, 0x8293c2u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (frame == DIRECT_FIELD_CALL_FINISHED || host->timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return frame == DIRECT_FIELD_CALL_HANDOFF &&
        host->counter_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
