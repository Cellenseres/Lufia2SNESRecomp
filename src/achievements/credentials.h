#pragma once

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char username[64];
    char token[256];
} Lufia2Credentials;

bool Lufia2ReadCredentials(Lufia2Credentials *saved);
bool Lufia2SaveCredentials(const Lufia2Credentials *saved);
bool Lufia2ForgetCredentials(void);
void Lufia2ClearSecret(void *data, size_t size);

#ifdef __cplusplus
}
#endif
