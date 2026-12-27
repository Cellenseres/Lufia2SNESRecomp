#ifndef LUFIA2_NATIVE_PROGRAM_H
#define LUFIA2_NATIVE_PROGRAM_H

#include <stddef.h>
#include <stdint.h>

typedef struct NativeCall {
    uint32_t site;
    uint32_t target;
} NativeCall;

typedef struct NativeAddress {
    uint32_t usa;
    uint32_t here;
} NativeAddress;

typedef struct NativeRamRange {
    uint32_t first;
    uint32_t last;
    int shift;
} NativeRamRange;

struct ContinuationRange;

/* The compiled code of one release of the game. */
typedef struct NativeProgram {
    const struct ContinuationRange *ranges;
    size_t range_count;
    /* An entry holds an opcode plus one, or the flag and the last operand byte. */
    const uint16_t (*dispatch)[0x8000u];
    /* Position in dispatch plus one. */
    uint8_t bank_index[0x80];
    const NativeCall *calls;
    size_t call_count;
    const NativeAddress *code_addresses;
    size_t code_address_count;
    const NativeRamRange *ram_ranges;
    size_t ram_range_count;
    /* The place in the game and the routine that replaces it. */
    const NativeCall *port_routines;
    size_t port_routine_count;
    /* The same for the changes of Frue Lufia. */
    const NativeCall *frue_routines;
    size_t frue_routine_count;
    size_t frue81_routine_count;
} NativeProgram;

extern const NativeProgram lufia2_usa_program;
#if defined(LUFIA2_HAVE_JAPANESE_PROGRAM)
extern const NativeProgram lufia2_japan_program;
#endif
extern const NativeProgram *lufia2_native_program;

#endif
