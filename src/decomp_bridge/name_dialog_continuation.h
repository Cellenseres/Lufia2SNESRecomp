#ifndef LUFIA2_NAME_DIALOG_CONTINUATION_H
#define LUFIA2_NAME_DIALOG_CONTINUATION_H

#include "save_and_name_menu.h"

typedef struct NameDialogHost {
    SaveMenuContinuation resume_wait;
    SaveMenuContinuation resume_sprite_frame;
    DirectAccountedSpan run_save_buffer;
    DirectAccountedSpan run_menu_buffer;
    bool (*menu_buffer_observed)(void);
} NameDialogHost;

bool Lufia2ResumeNameConfirmation(const NameDialogHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeNameCounterCaller(const NameDialogHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeNameMenuBuffer(const NameDialogHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
