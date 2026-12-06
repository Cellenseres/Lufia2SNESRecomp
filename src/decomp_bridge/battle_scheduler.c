#include "battle_scheduler.h"
#include "battle_command_selection.h"
#include "battle_target_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2RunBattleScheduler(const BattleSchedulerHost *host, uint32_t entry, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (entry == 0x85ec9au) {
        if (*pc == 0x81cc16u &&
            Lufia2ResumeBattleCommandConfirmation(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if ((*pc == 0x81cc93u || *pc == 0x81ccacu) && host->resume_party_tiles &&
            host->resume_party_tiles(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (host->target_record_owned && *pc == 0x81d4e5u) {
            if (Lufia2ResumeBattleTargetRecords(cpu, pc, steps, write_epoch, dynamic_epoch, result,
                    host->target_record_owned))
                return true;
            if (*pc == 0x81d589u && host->resume_target_cursor &&
                host->resume_target_cursor(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
        }
        if (Lufia2BattleTargetCursorResumeSite(*pc) && host->resume_target_cursor) {
            const bool confirmation = *pc == 0x81d7bbu;
            if (host->resume_target_cursor(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (confirmation && *pc == 0x81d589u && Lufia2BattleTargetNameFrameCaller(cpu, cpu->S)) {
                if (host->resume_target_cursor(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x81d5e3u &&
                    host->resume_target_cursor(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                    return true;
            }
        }
        if (host->resume_actor && host->resume_actor(&host->effects, cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
        if (Lufia2RunBattleDisplayWaitRoutes(&host->display, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819b7eu && host->resume_target_toggle &&
            host->resume_target_toggle(&host->effects, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (host->resume_script && host->resume_script(&host->effects, cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
    }
    if (host->result.result && Lufia2RunBattleResultScheduler(&host->result, entry, cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc == 0x81b001u && host->display.resume_frame_loop &&
        host->display.resume_frame_loop(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x848d53u && *pc == 0x848c95u)
        return Lufia2ResumeBattleSwirlRows(host->render, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    return entry == 0x85ec9au && *pc == 0x81b5c4u &&
        Lufia2ResumeBattleFrameSprites(host->render, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
