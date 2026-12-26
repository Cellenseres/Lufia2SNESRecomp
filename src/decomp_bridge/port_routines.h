#ifndef LUFIA2_PORT_ROUTINES_H
#define LUFIA2_PORT_ROUTINES_H

/* The routines are compiled with the native program. An interpreting build
 * would look for them in the ROM. */
#if defined(LUFIA2_EXACT_TIMING) && !defined(LUFIA2_HAVE_CPU_REFERENCE)
void Lufia2PortRoutinesInstall(void);
#else
static inline void Lufia2PortRoutinesInstall(void) {}
#endif

#endif
