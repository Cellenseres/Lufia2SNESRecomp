#pragma once

#include "lufia2_game_data.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct SaveLoadInfo;

void Lufia2AchievementsRestoreLogin(void);
void Lufia2AchievementsLogin(const char *username, const char *password, bool remember);
void Lufia2AchievementsLogout(void);
const char *Lufia2AchievementsUser(void);
const char *Lufia2AchievementsStatus(void);
bool Lufia2AchievementsSigningIn(void);
bool Lufia2AchievementsHasToken(void);
void Lufia2AchievementsDrawSettings(void);
void Lufia2AchievementsClearPassword(void);

void Lufia2AchievementsHashRom(char hash[33], const uint8_t *rom, size_t size);
void Lufia2AchievementsStoreHash(const char *language, const char hash[33]);
bool Lufia2AchievementsHasPatchHash(Lufia2FruePatch variant);
bool Lufia2AchievementsIdentifyPatch(Lufia2FruePatch variant, const uint8_t *rom, size_t size);
void Lufia2AchievementsStart(const char *language, bool us_base, Lufia2FruePatch variant,
                            const uint8_t *wram,
                            const uint8_t *sram, size_t sram_size, void (*notify)(const char *, int));
bool Lufia2AchievementsConnecting(void);
void Lufia2AchievementsIdle(void);
void Lufia2AchievementsFrame(void);
void Lufia2AchievementsReset(void);
void Lufia2AchievementsSave(struct SaveLoadInfo *stream);
void Lufia2AchievementsLoad(struct SaveLoadInfo *stream);
void Lufia2AchievementsApply(bool valid);
void Lufia2AchievementsShutdown(void);

typedef struct {
    const char *title;
    const char *description;
    const char *progress;
    unsigned points;
    bool unlocked;
} Lufia2Achievement;

unsigned Lufia2AchievementsCount(void);
unsigned Lufia2AchievementsChallenges(void);
bool Lufia2AchievementsOpenList(void);
void Lufia2AchievementsCloseList(void);
void Lufia2AchievementsPreview(unsigned index);
bool Lufia2AchievementsEntry(unsigned index, Lufia2Achievement *entry);

#ifdef __cplusplus
}
#endif
