#include "battle_command_continuation.h"
#include "field_scheduler_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"

bool Lufia2RunFieldSchedulerContinuation(const FieldSchedulerContinuationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const bool menu_wait = entry == 0x868b4eu || entry == 0x868b50u;
    const MenuPresentationHost *menu = host->menu_fade.palette;

    if ((entry == 0x8293c8u || entry == 0x8293cau) && host->name_counter &&
        host->name_counter(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x8eb2c2u && host->scene_display &&
        Lufia2ResumeFieldSceneBrightness(host->scene_display, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x8eb2ebu && host->scene_display &&
        Lufia2ResumeFieldSceneFade(host->scene_display, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x808f66u && cpu->ram && cpu->S >= 0x1f03u && cpu->S <= 0x1ff8u &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 5u) == 0x81ba0bu &&
        host->resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x82f685u || entry == 0x82f690u) && host->name_dialog && host->name_dialog->run_menu_buffer &&
        Lufia2ResumeNameMenuBuffer(host->name_dialog, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (host->run_wait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x85ec9au || (entry >= 0x808eefu && entry <= 0x808f92u)) &&
        host->battle_opening && Lufia2RunBattleOpeningScheduler(host->battle_opening, host->battle_command, entry,
            cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;

    if (menu_wait) {
        if (host->name_dialog && host->name_dialog->resume_wait &&
            Lufia2ResumeNameWait(host->name_dialog, entry == 0x868b50u, cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
        if (menu && Lufia2ResumeMenuSpriteWait(menu, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
    }
    const BattleSchedulerHost *battle = host->battle;
    if (entry == 0x85ec9au && *pc == 0x85920eu && battle->resume_target_toggle &&
        battle->resume_target_toggle(&battle->effects, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (menu_wait && menu && menu->resume_palette_panel &&
        Lufia2ResumeMenuPanelWait(menu, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x868b27u && menu && Lufia2ResumeMenuPaletteFade(menu, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x869752u || entry == 0x869754u) && host->resume_world &&
        host->resume_world(host->world, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (Lufia2MenuFadeReturnSite(*pc))
        return Lufia2ResumeMenuFadeReturn(&host->menu_fade, entry, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    const uint32_t battle_site = *pc;
    if (Lufia2BattleSchedulerEntry(entry) &&
        Lufia2RunBattleScheduler(battle, entry, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc != battle_site && host->battle_command &&
        (*pc == 0x81c826u || *pc == 0x81ca88u || *pc == 0x81c88cu || Lufia2BattlePartyCommandCommitSite(*pc))) {
        if (Lufia2ResumeBattleCommandPhase(host->battle_command, cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
        return (*pc == 0x81cc93u || *pc == 0x81ccacu) &&
            Lufia2RunBattleScheduler(battle, entry, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    }
    return entry == 0x85ec9au && *pc != battle_site &&
        (*pc == 0x8181d1u || *pc == 0x818796u) && host->battle_opening &&
        Lufia2RunBattleOpeningScheduler(host->battle_opening, host->battle_command, entry,
            cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
