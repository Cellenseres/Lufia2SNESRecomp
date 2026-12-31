/* Stands in for the RetroAchievements client in builds without it. */
#include "client.h"
#include "menu.h"
#include "unlock.h"

void Lufia2AchievementsRestoreLogin(void) {}
void Lufia2AchievementsClearPassword(void) {}
const char *Lufia2AchievementsUser(void) { return NULL; }
bool Lufia2AchievementsSigningIn(void) { return false; }

void Lufia2AchievementsHashRom(char hash[33], const uint8_t *rom, size_t size) {
    (void)rom; (void)size;
    hash[0] = '\0';
}
void Lufia2AchievementsStoreHash(const char *language, const char hash[33]) {
    (void)language; (void)hash;
}
bool Lufia2AchievementsIdentifyPatch(Lufia2FruePatch variant, const uint8_t *rom, size_t size) {
    (void)variant; (void)rom; (void)size;
    return true;
}

void Lufia2AchievementsStart(const char *language, bool us_base, Lufia2FruePatch variant,
                             const uint8_t *wram, const uint8_t *sram, size_t sram_size,
                             void (*notify)(const char *, int)) {
    (void)language; (void)us_base; (void)variant; (void)wram; (void)sram; (void)sram_size;
    (void)notify;
}
bool Lufia2AchievementsConnecting(void) { return false; }
void Lufia2AchievementsIdle(void) {}
void Lufia2AchievementsFrame(void) {}
void Lufia2AchievementsShutdown(void) {}

unsigned Lufia2AchievementsCount(void) { return 0; }
unsigned Lufia2AchievementsChallenges(void) { return 0; }
bool Lufia2AchievementsEntry(unsigned index, Lufia2Achievement *entry) {
    (void)index; (void)entry;
    return false;
}

void Lufia2AchievementSetKey(const char *name) { (void)name; }
const char *Lufia2AchievementKeyName(void) { return "F10"; }
bool Lufia2AchievementCaptureKey(const SDL_Event *event) { (void)event; return false; }
bool Lufia2AchievementShortcut(const SDL_Event *event, SDL_Gamepad *pad) {
    (void)event; (void)pad;
    return false;
}
bool Lufia2AchievementMenuOpen(void) { return false; }
int Lufia2AchievementMenuSelected(void) { return -1; }
void Lufia2AchievementMenuMove(int delta) { (void)delta; }
void Lufia2AchievementMenuClose(void) {}

bool Lufia2UnlockPending(void) { return false; }
const Lufia2Unlock *Lufia2UnlockCurrent(void) { return NULL; }
bool Lufia2UnlockSoundEnabled(void) { return true; }
void Lufia2UnlockSetSoundEnabled(bool enabled) { (void)enabled; }
bool Lufia2UnlockSoundInit(int rate, const uint8_t *image, size_t size) {
    (void)rate; (void)image; (void)size;
    return false;
}
void Lufia2UnlockMix(int16_t *stereo, int frames) { (void)stereo; (void)frames; }
