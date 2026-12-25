#ifndef LUFIA2_SPC_BOOT_H
#define LUFIA2_SPC_BOOT_H

struct Apu;

enum { LUFIA2_SPC_BOOT_ENTRY = 0xffc0 };

/* Advances the sound chip's boot loader and returns the APU cycles used.
 * Returns 0 once the loader has handed over to uploaded code. */
unsigned Lufia2SpcBootStep(struct Apu *apu);

#endif
