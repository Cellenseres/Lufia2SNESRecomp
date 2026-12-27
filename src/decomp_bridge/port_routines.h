#ifndef LUFIA2_PORT_ROUTINES_H
#define LUFIA2_PORT_ROUTINES_H

#include <stddef.h>
#include <stdint.h>

/* The routines are compiled with the native program. An interpreting build
 * would look for them in the ROM. */
#if defined(LUFIA2_EXACT_TIMING) && !defined(LUFIA2_HAVE_CPU_REFERENCE)
void Lufia2PortRoutinesInstall(uint8_t *rom, size_t size);
/* The code changes of Frue Lufia; its data has to be in the image. */
void Lufia2FrueRoutinesInstall(void);
#else
static inline void Lufia2PortRoutinesInstall(uint8_t *rom, size_t size) {
    (void)rom;
    (void)size;
}
static inline void Lufia2FrueRoutinesInstall(void) {
}
#endif

#endif
