#ifndef LUFIA2_GAME_DATA_H
#define LUFIA2_GAME_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LUFIA2_GAME_DATA_DIRECTORY "gamedata"
#define LUFIA2_JAPANESE_DATA "text-ja.dat"
#define LUFIA2_JAPANESE_SAVES "saves/japan"

/* Value of image bytes that no data file provides. */
#define LUFIA2_GAME_DATA_GAP 0x42u

/* Writes one file per data type. The image is the repaired US ROM. */
bool Lufia2GameDataExport(const char *directory, const uint8_t *image, size_t size);

/* Does the same for a German, Spanish, Dutch or Japanese ROM. Files of the US
 * ROM stay, only the text of the language is added then. Names the language,
 * or NULL if the ROM is none of these. */
bool Lufia2GameDataImport(const char *directory, const uint8_t *rom, size_t size,
                          const char **language);

/* Builds the image from the exported files; the caller frees it. Without the
 * US text the image is only complete after a language file is applied. The
 * Japanese file is an image of its own. */
bool Lufia2GameDataLoad(const char *directory, uint8_t **image, uint32_t *size);

/* Identifies the verified shared data before applying a text overlay. */
bool Lufia2GameDataUsesUSBase(void);

/* Puts a language file over the US text. The image may move and grow. */
bool Lufia2GameDataApplyLanguage(const char *path, uint8_t **image, uint32_t *size);

typedef enum Lufia2FruePatch {
    LUFIA2_FRUE_NONE,
    LUFIA2_FRUE_81,
    LUFIA2_FRUE_82,
    LUFIA2_FRUE_FOOMY,
} Lufia2FruePatch;

/* The RetroAchievements 8.1 BPS and the 8.2 IPS files can coexist. */
bool Lufia2FrueImport(const char *directory, const char *path);
bool Lufia2FrueAvailable(const char *directory, Lufia2FruePatch patch);
void Lufia2FrueSelect(Lufia2FruePatch version);
Lufia2FruePatch Lufia2FrueSelected(void);
bool Lufia2Frue81Ready(const char *directory);
bool Lufia2FruePrepare(const char *directory, const uint8_t *usa, size_t size);
bool Lufia2FruePrepareFromFile(const char *path);

/* Puts Frue Lufia over the complete image, which may move and grow. */
Lufia2FruePatch Lufia2GameDataApplyFrue(const char *directory, uint8_t **image, uint32_t *size);

bool Lufia2FrueEnabled(void);
void Lufia2FrueSetEnabled(bool enabled);
/* Has no effect without Frue Lufia. */
bool Lufia2FoomyEnabled(void);
void Lufia2FoomySetEnabled(bool enabled);

/* Reports a read that no data file covers. */
void Lufia2GameDataCheckRead(const uint8_t *rom, const uint8_t *byte, uint32_t address);

/* Languages are gamedata/text-<name>.dat; the empty name is the English of the
 * US ROM. Selects another language if the selected one is not there. */
int Lufia2LanguageRefresh(const char *directory);
bool Lufia2LanguageAvailable(const char *name);
const char *Lufia2LanguageName(int index);
/* The name to show for a language file; the file name if none is known. */
const char *Lufia2LanguageLabel(const char *name);
const char *Lufia2LanguageSelected(void);
bool Lufia2LanguageIsJapanese(void);
void Lufia2LanguageSelect(const char *name);

#ifdef __cplusplus
}
#endif

#endif
