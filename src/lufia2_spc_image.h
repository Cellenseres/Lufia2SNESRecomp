#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    LUFIA2_SPC_CODE_START = 0x0300,
    LUFIA2_SPC_CODE_SIZE = 0x0603 - LUFIA2_SPC_CODE_START,
    LUFIA2_SPC_DATA_START = 0x09D2,
    LUFIA2_SPC_DATA_SIZE = 0x43FA - LUFIA2_SPC_DATA_START,
};

/* FNV-1a over the uploaded driver code and data ($90:C000 image). */
#define LUFIA2_SPC_SIGNATURE 0x86d4aea6972c9d3aull
/* Frue Lufia points five entries of the effect tables to other effects. */
#define LUFIA2_SPC_FRUE_SIGNATURE 0xee2ddc21c284addaull

static inline uint64_t Lufia2SpcHash(const uint8_t *data, size_t size, uint64_t hash) {
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ data[i]) * 0x100000001b3ull;
    return hash;
}

static inline bool Lufia2SpcImageSupported(const uint8_t *ram) {
    uint64_t hash = Lufia2SpcHash(ram + LUFIA2_SPC_CODE_START, LUFIA2_SPC_CODE_SIZE,
                                 0xcbf29ce484222325ull);
    hash = Lufia2SpcHash(ram + LUFIA2_SPC_DATA_START, LUFIA2_SPC_DATA_SIZE, hash);
    return hash == LUFIA2_SPC_SIGNATURE || hash == LUFIA2_SPC_FRUE_SIGNATURE;
}
