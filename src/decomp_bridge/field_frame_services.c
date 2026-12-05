#include "field_frame_services.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_field_call.h"
#include "native_rom_control.h"

bool Lufia2RunFieldFrameServices(const FieldFrameServicesHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    enum { MENU_SERVICE = 2, FIRST_SERVICE_AFTER_ACTORS = 5 };
    static const struct {
        uint32_t target;
        uint8_t frame_size;
    } calls[] = {
        {0x83aeb5u, 2u}, {0x809c72u, 3u}, {0x8383a0u, 2u}, {0x838682u, 2u},
        {0x83bb93u, 3u},
        {0x83e03eu, 2u}, {0x8ebd77u, 3u}, {0x83a21au, 3u}, {0x8381c6u, 2u},
        {0x838103u, 2u},
    };
    const unsigned call_count = host->resume_status ? sizeof calls / sizeof calls[0] : FIRST_SERVICE_AFTER_ACTORS;
    unsigned first_call = 0u;
    if (host->resume_status) {
        if (*pc == 0x838081u)
            first_call = FIRST_SERVICE_AFTER_ACTORS;
        else if (*pc == 0x838077u)
            first_call = MENU_SERVICE;
    }
    for (unsigned call = first_call; call < call_count; ++call) {
        const uint32_t site = *pc;
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc,
            calls[call].target, calls[call].frame_size, steps, step_cap,
            write_epoch, dynamic_epoch, result, host->frame_boundary);
        if (flow == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (flow != DIRECT_FIELD_CALL_HANDOFF)
            return flow == DIRECT_FIELD_CALL_FINISHED;
        if (host->resume_status && site == 0x83808fu && *pc == 0x838103u) {
            if (host->resume_status(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x838092u)
                continue;
        }
        if (host->resume_menu && site == 0x838077u && *pc == 0x8383a0u) {
            const DirectFieldCallFlow request = host->resume_menu(
                cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
            if (request == DIRECT_FIELD_CALL_NEXT)
                continue;
            return request == DIRECT_FIELD_CALL_FINISHED;
        }
        if (host->resume_window_timer && site == 0x838073u && *pc == 0x80c21au &&
            host->resume_window_timer(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result) == DIRECT_FIELD_CALL_FINISHED)
            return true;
        if (host->resume_idle_effects && site == 0x838073u && *pc == 0x848000u) {
            const DirectFieldCallFlow effects = host->resume_idle_effects(cpu, pc, steps,
                step_cap, write_epoch, dynamic_epoch, result);
            if (effects == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (effects == DIRECT_FIELD_CALL_NEXT)
                return host->screen_tick(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        }
        if (host->resume_text && site == 0x838073u && *pc == 0x809c79u) {
            const DirectFieldCallFlow text = host->resume_text(
                cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
            if (text == DIRECT_FIELD_CALL_NEXT)
                continue;
            return text == DIRECT_FIELD_CALL_FINISHED;
        }
        if (host->enter_actor_slots && site == 0x83807du && *pc == 0x83bb93u) {
            host->enter_actor_slots(cpu, pc, steps, write_epoch, dynamic_epoch);
            if (host->run_instructions && *pc == 0x83bb93u && cpu->ram && cpu->S == 0x1ffcu &&
                cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && cpu->x_flag &&
                !cpu->D && !cpu->_flag_D &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x838080u &&
                host->run_instructions(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch,
                    result, 0x83bb93u, 0x83bba1u))
                return true;
            if (host->resume_actor_slots) {
                const DirectFieldCallFlow actor = host->resume_actor_slots(
                    cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
                if (actor == DIRECT_FIELD_CALL_NEXT)
                    continue;
                return actor == DIRECT_FIELD_CALL_FINISHED;
            }
        }
        if (host->run_trigger && site == 0x83808cu && *pc == 0x8381c6u) {
            const DirectFieldCallFlow trigger = host->run_trigger(
                cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, 0x808eu, result);
            if (trigger == DIRECT_FIELD_CALL_NEXT)
                continue;
            return trigger == DIRECT_FIELD_CALL_FINISHED;
        }
        return false;
    }
    const bool finished = host->finish_frame(cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
    if (host->wait && !finished && *pc == 0x838004u)
        return host->wait(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    return finished;
}

#endif
