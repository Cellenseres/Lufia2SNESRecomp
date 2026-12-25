#ifndef LUFIA2_GAME_DATA_H
#define LUFIA2_GAME_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LUFIA2_GAME_DATA_DIRECTORY "gamedata"

/* Value of image bytes that no data file provides. */
#define LUFIA2_GAME_DATA_GAP 0x42u

/* Writes one file per data type. The image is the repaired US ROM. */
bool Lufia2GameDataExport(const char *directory, const uint8_t *image, size_t size);

/* Builds the image from the exported files; the caller frees it. */
bool Lufia2GameDataLoad(const char *directory, uint8_t **image, uint32_t *size);

/* Puts a language file over the US text. The image may move and grow. */
bool Lufia2GameDataApplyLanguage(const char *path, uint8_t **image, uint32_t *size);

/* Reports a read that no data file covers. */
void Lufia2GameDataCheckRead(const uint8_t *rom, const uint8_t *byte, uint32_t address);

/* Languages are gamedata/text-<name>.dat; index 0 is the built-in English. */
int Lufia2LanguageRefresh(const char *directory);
const char *Lufia2LanguageName(int index);
/* The name to show for a language file; the file name if none is known. */
const char *Lufia2LanguageLabel(const char *name);
const char *Lufia2LanguageSelected(void);
void Lufia2LanguageSelect(const char *name);

#ifdef __cplusplus
}
#endif

#endif
