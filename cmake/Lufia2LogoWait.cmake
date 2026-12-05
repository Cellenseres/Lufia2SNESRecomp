include_guard(GLOBAL)

# The logo's $80:8084 LDA $6A / BNE wait is separate from the five
# previously reviewed CMP $40 frame waits. It never touches an APU port.
function(lufia2_prepare_logo_wait sources_var)
    set(_sources "${${sources_var}}")
    set(_matches 0)
    foreach(_file IN LISTS _sources)
        if(NOT _file MATCHES "/interp_bridge[.]c$")
            continue()
        endif()
        file(READ "${_file}" _text)
        set(_anchor "        /* Star Ocean battle $00D9 work-wait specialization. This does not skip")
        set(_batch [=[
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
        if (auto_quiescent && !stop_on_rti && !trace && !dtrace && !wlog_state_sync &&
            pc_before == 0x808084u && Lufia2RunLogoWaitBatch(cpu, &in, &steps, step_cap)) {
            --steps;
            continue;
        }
#endif

]=])
        string(REPLACE "${_anchor}" "" _removed "${_text}")
        string(LENGTH "${_text}" _before)
        string(LENGTH "${_removed}" _after)
        string(LENGTH "${_anchor}" _length)
        math(EXPR _delta "${_before} - ${_after}")
        if(NOT _delta EQUAL _length)
            message(FATAL_ERROR "Logo wait anchor must match exactly once")
        endif()
        set(_ownership "")
        if(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD AND LUFIA2_ENABLE_LOGO_WAIT_FASTFORWARD)
            set(_ownership "#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT)\n#include \"src/decomp_bridge/boot_nmi_wait.h\"\nstatic unsigned s_lufia2_logo_wait_hooked[2];\n#endif\n")
            string(APPEND _ownership [=[
#define LUFIA2_HAVE_LOGO_WAIT_BATCH 1
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "cpu_state.h"
#include "interp816.h"
static bool Lufia2RunLogoWaitBatch(CpuState *, Interp816 *, long *, long);
#endif
]=])
            string(REPLACE "${_anchor}" "${_batch}${_anchor}" _text "${_text}")
            string(APPEND _text [=[

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "decomp_bridge/logo_wait_clock.h"

static bool LogoWaitBlockedByHook(void) {
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT)
    return s_lufia2_logo_wait_hooked[0] || s_lufia2_logo_wait_hooked[1];
#else
    for (unsigned link = s_pre_opcode_hook_heads[0x80u]; link;
         link = s_pre_opcode_hook_next[link - 1u]) {
        const uint32_t pc = s_pre_opcode_hooks[link - 1u].pc24;
        if (pc == 0x008084u || pc == 0x008086u)
            return true;
    }
    return false;
#endif
}

static bool Lufia2RunLogoWaitBatch(CpuState *cpu, Interp816 *registers, long *steps, long step_cap) {
    static const LogoWaitHost host = {
        .bridge_depth = &s_interp_bridge_depth,
        .bus_timing_active = &s_interp_bus_timing_active,
        .deadline = &s_lle_master_deadline,
        .read_epoch = &s_interp_continuous_read_epoch,
        .apu_pending_master = &s_apu_pending_master,
        .blocked_by_hook = LogoWaitBlockedByHook,
        .region_speed = bridge_region_speed,
        .read = bridge_bus_read,
        .flush_apu = bridge_apu_flush,
    };
    return Lufia2ApplyLogoWaitBatch(cpu, registers, steps, step_cap, &host);
}
#endif
]=])
            set(_hook_update [=[
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT)
            if (key == 0x008084u || key == 0x008086u)
                s_lufia2_logo_wait_hooked[(key - 0x008084u) >> 1] =
                    !Lufia2DecompBootNmiWaitHookOwned(0x800000u | key, hook);
#endif
]=])
            foreach(_hook_anchor IN ITEMS
                    "            s_pre_opcode_hooks[i].hook = hook;"
                    "        s_pre_opcode_hooks[s_pre_opcode_hook_count].hook = hook;")
                string(REPLACE "${_hook_anchor}" "" _without_hook "${_text}")
                string(LENGTH "${_text}" _hook_before)
                string(LENGTH "${_without_hook}" _hook_after)
                string(LENGTH "${_hook_anchor}" _hook_length)
                math(EXPR _hook_delta "${_hook_before} - ${_hook_after}")
                if(NOT _hook_delta EQUAL _hook_length)
                    message(FATAL_ERROR "Logo wait hook update must match once")
                endif()
                string(REPLACE "${_hook_anchor}" "${_hook_anchor}\n${_hook_update}"
                    _text "${_text}")
            endforeach()
            set(_hook_reset "        s_pre_opcode_hook_count = 0;")
            string(REPLACE "${_hook_reset}" "" _without_reset "${_text}")
            string(LENGTH "${_text}" _reset_before)
            string(LENGTH "${_without_reset}" _reset_after)
            string(LENGTH "${_hook_reset}" _reset_length)
            math(EXPR _reset_delta "${_reset_before} - ${_reset_after}")
            if(NOT _reset_delta EQUAL _reset_length)
                message(FATAL_ERROR "Logo wait hook reset must match once")
            endif()
            string(REPLACE "${_hook_reset}"
                "${_hook_reset}\n#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT)\n        s_lufia2_logo_wait_hooked[0] = s_lufia2_logo_wait_hooked[1] = 0u;\n#endif"
                _text "${_text}")
        endif()
        file(WRITE "${_file}" "${_ownership}${_text}")
        math(EXPR _matches "${_matches} + 1")
    endforeach()
    if(NOT _matches EQUAL 1)
        message(FATAL_ERROR "Logo wait requires one generated interpreter bridge")
    endif()
    list(APPEND _sources "${CMAKE_SOURCE_DIR}/src/decomp_bridge/logo_wait_clock.c")
    set(${sources_var} "${_sources}" PARENT_SCOPE)
endfunction()
