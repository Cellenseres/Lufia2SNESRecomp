#include "frame_counter_wait.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "frame_returns.h"
#include "menu_counter_caller.h"
#include "native_rom_control.h"
#include "palette_counter_continuation.h"

static bool SaveSelectionGridCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || !((stack == 0x1ffau && cpu->DB == 0x83u) ||
                       (stack == 0x1ff3u && cpu->DB == 0x87u)))
        return false;
    const uint16_t caller = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    return caller == (stack == 0x1ffau ? 0xe76cu : 0xe798u);
}

static bool MenuLayerCounterCaller(const CpuState *cpu, bool (*caller)(const CpuState *, uint16_t)) {
    const uint16_t stack = cpu->S;
    return caller(cpu, stack + 4u) && cpu->m_flag && (cpu->ram[stack + 1u] & 0x20u) &&
        cpu->ram[stack + 3u] == 0xb3u && cpu->ram[stack + 4u] == 0x83u &&
        !lufia2_direct_continuation_runtime.owner_crossed(stack + 4u);
}

static bool SaveEraseCounterCaller(const CpuState *cpu) {
    const uint16_t stack = cpu->S;
    return cpu->ram && cpu->m_flag && cpu->DB != 0x87u && Lufia2SaveEraseFadeCaller(cpu, stack + 4u) &&
        cpu->ram[stack + 3u] == 0x0bu && cpu->ram[stack + 4u] == 0xf0u &&
        !lufia2_direct_continuation_runtime.owner_crossed(stack + 4u);
}

bool Lufia2RunFrameCounterWait(const FrameCounterWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    uint32_t poll;
    FrameCounterHookOwned owns = host->world_owned;
    const bool menu_poll = *pc == 0x8293c8u || *pc == 0x8293cau;
    const bool save_upload_wait = menu_poll && Lufia2SaveSelectionUploadCaller(cpu, cpu->S + 4u) &&
        cpu->m_flag && (cpu->ram[cpu->S + 1u] & 0x20u) && !timing->owner_crossed(cpu->S + 4u);
    const bool save_layer_wait = menu_poll && host->save_layer_caller && MenuLayerCounterCaller(cpu, host->save_layer_caller);
    const bool equipment_layer_wait = menu_poll && MenuLayerCounterCaller(cpu, Lufia2EquipmentLayerCaller);
    const bool menu_map_reload_wait = menu_poll && MenuLayerCounterCaller(cpu, Lufia2MenuMapReloadCaller);
    const bool status_layer_wait = menu_poll && host->status_layer_caller && MenuLayerCounterCaller(cpu, host->status_layer_caller);
    const bool select_graphics_wait = (*pc == 0x8293c8u || *pc == 0x8293cau) &&
        cpu->ram && cpu->S == 0x1fe5u && cpu->DB == 0x87u && cpu->m_flag &&
        (cpu->ram[0x1fe6u] & 0x20u) && cpu->ram[0x1fe8u] == 0x67u &&
        cpu->ram[0x1fe9u] == 0x80u;
    const bool nested_menu_counter = cpu->ram && cpu->S == 0x1fe9u &&
        cpu->DB == 0x87u && cpu->m_flag && (cpu->ram[0x1feau] & 0x20u) &&
        ((cpu->ram[0x1fecu] == 0x67u && cpu->ram[0x1fedu] == 0x80u &&
          (Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868ec6u ||
           Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868eefu ||
           Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868f43u)) ||
         (cpu->ram[0x1fecu] == 0x0bu && cpu->ram[0x1fedu] == 0xf0u &&
          cpu->ram[0x1feeu] == 0x42u && cpu->ram[0x1fefu] == 0xebu));
    const bool save_erase_wait = menu_poll && SaveEraseCounterCaller(cpu);
    switch (*pc) {
    case 0x808084u: case 0x808086u:
        if (!host->logo_owned)
            return false;
        poll = 0x808084u;
        owns = host->logo_owned;
        break;
    case 0x868b6fu: case 0x868b72u:
        if (!host->sprite_return)
            return false;
        /* The sprite return uses the same counter pair as the menu. */
        /* fall through */

    case 0x8293c8u: case 0x8293cau: case 0x8293ccu: case 0x8293cdu: case 0x8293ceu:
        if (!cpu->ram || cpu->D || cpu->x_flag)
            return false;
        if (!save_erase_wait && !nested_menu_counter && !select_graphics_wait && !status_layer_wait &&
            !menu_map_reload_wait && !equipment_layer_wait && !save_layer_wait && !save_upload_wait &&
            !(cpu->DB == 0x87u && cpu->S >= 0x1fedu && cpu->S <= 0x1fefu &&
              (cpu->ram[0x1ff0u] == 0x67u || cpu->ram[0x1ff0u] == 0xa3u) &&
              cpu->ram[0x1ff1u] == 0x80u) &&
            !(cpu->DB == 0x83u && cpu->S == 0x1feeu && cpu->ram[0x1ff1u] == 0x67u &&
              cpu->ram[0x1ff2u] == 0x80u && Lufia2PaletteCounterCaller(cpu)) &&
            !(cpu->DB == 0x83u && (Lufia2PaletteGridCaller(cpu) || Lufia2PaletteRedrawWaitCaller(cpu)))
            && !(host->window_caller && *pc <= 0x8293cau && (cpu->S == 0x1fecu || cpu->S == 0x1feeu) &&
                cpu->ram[cpu->S + 3u] == 0x0au && cpu->ram[cpu->S + 4u] == 0x81u &&
                host->window_caller(cpu, cpu->S + 4u))
            )
            return false;
        poll = 0x8293c8u;
        break;
    case 0x868b4eu: case 0x868b50u: case 0x868b52u: case 0x868b54u:
        poll = 0x868b4eu;
        break;
    case 0x869752u: case 0x869754u: case 0x869756u: case 0x869757u:
        poll = 0x869752u;
        break;
    case 0x848d53u:
        if (!host->field_owned)
            return false;
        poll = 0x848d4fu;
        owns = host->field_owned;
        break;
    default: return false;
    }
    if (!host->wait_ready(cpu, poll) ||
        !host->has_hook(poll, owns) || !host->has_hook(poll + 2u, owns) ||
        !Lufia2DecompFrameRangeAllows(poll, poll + 4u, owns))
        return false;

    const long step_cap = timing->step_cap();
    while (!timing->finish_wait(cpu, *pc, *steps, step_cap, result)) {
        if (host->sprite_return && (*pc == 0x868b6fu || *pc == 0x868b72u))
            return host->sprite_return(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (*pc != poll && *pc != poll + 2u) {
            if (host->frame_return(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (poll != 0x8293c8u || (*pc != poll && *pc != poll + 2u) ||
                cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || !host->interrupts_idle())
                return false;
            const uint16_t stack = nested_menu_counter ? 0x1fe9u : select_graphics_wait ? 0x1fe5u : 0x1fedu;
            const bool standard_call = cpu->DB == 0x87u && cpu->S == stack;
            const bool upload_call = save_upload_wait &&
                (Lufia2SaveSelectionUploadCaller(cpu, cpu->S + 4u) || SaveSelectionGridCaller(cpu, cpu->S + 4u));
            const bool erase_call = save_erase_wait && (SaveEraseCounterCaller(cpu) ||
                (host->save_layer_caller && MenuLayerCounterCaller(cpu, host->save_layer_caller)));
            if (!standard_call && !upload_call && !erase_call)
                return false;
            continue;
        }
        if (host->logo_batch && *pc == 0x808084u && host->logo_batch(cpu, *pc, steps, step_cap))
            continue;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns))
            return false;
    }
    return true;
}

#endif
