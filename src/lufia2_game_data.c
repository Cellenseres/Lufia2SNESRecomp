#include "lufia2_game_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "achievements/client.h"
#include "common/crc32.h"
#include "common/ips_patch.h"

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

enum {
    LUFIA2_GAME_DATA_FILE_COUNT = 6,
    TYPE_TEXT = 1,
    TYPE_COUNT = LUFIA2_GAME_DATA_FILE_COUNT + 1,
    TYPE_JAPANESE = TYPE_COUNT,
    TYPE_OVERLAY,
    FORMAT_VERSION = 1,
    HEADER_SIZE = 20,
    RANGE_SIZE = 8,
    IMAGE_LIMIT = 0x400000,
    LANGUAGE_LIMIT = 16,
    LANGUAGE_NAME_CAPACITY = 24,
    REPORT_LIMIT = 32,
    COPIER_HEADER = 512,
    ZIP_ENTRY_SIZE = 46,
    ZIP_LOCAL_SIZE = 30,
    INFLATE_MARGIN = 8,
    ZIP_DEFLATED = 8,
};

/* The overlay range is a place in the image under it. */
#define RANGE_COPY 0x80000000u

#include "lufia2_import_patches.h"
#include "lufia2_game_data_layout.h"

static const char *const kFileNames[TYPE_COUNT] = {
    NULL, "text.dat", "font.dat", "graphics.dat", "music.dat", "maps.dat", "tables.dat",
};
static const char kJapanese[] = "ja";
typedef struct FruePatch {
    const char *file;
    uint32_t size, crc, headered_crc, image_crc;
} FruePatch;

/* Valid BPS files all have the same CRC including the final checksum. */
static const FruePatch kFruePatches[] = {
    [LUFIA2_FRUE_81] = {"frue-lufia-81.bps", 166901u, 0x2144df1cu, 0, 0xef2fe777u},
    [LUFIA2_FRUE_82] = {"frue-lufia.ips", 695093u, 0x7dd0fe18u, 0xa8f36847u, 0x1ea82f02u},
    [LUFIA2_FRUE_FOOMY] = {"wrath-of-foomy.ips", 698771u, 0xf1a49c80u, 0xcd1f27bbu, 0x12689217u},
};

typedef struct FrueRecipe {
    const uint8_t *bytes;
    size_t size;
} FrueRecipe;

#define RECIPE(name) {kLufia2##name, sizeof kLufia2##name}
static const FrueRecipe kRecipes[][3] = {
    [LUFIA2_FRUE_81] = {RECIPE(Frue81English), RECIPE(Frue81Europe), RECIPE(Frue81Japan)},
    [LUFIA2_FRUE_82] = {RECIPE(FrueEnglish), RECIPE(FrueEurope), RECIPE(FrueJapan)},
    [LUFIA2_FRUE_FOOMY] = {RECIPE(FoomyEnglish), RECIPE(FoomyEurope), RECIPE(FoomyJapan)},
};
#undef RECIPE

static const char *const kFrue81Files[] = {
    "frue-81-english.dat", "frue-81-europe.dat", "frue-81-japan.dat",
};
static const char kMagic[4] = {'L', '2', 'G', 'D'};

typedef struct DataFile {
    uint8_t *bytes;
    const uint8_t *ranges;
    const uint8_t *payload;
    size_t payload_size;
    uint32_t range_count;
    uint32_t image_size;
    uint32_t crc;
    unsigned type;
} DataFile;

/* One bit per image byte that a file provided. */
static uint8_t s_present[IMAGE_LIMIT / 8];
static bool s_checks_reads;
static bool s_us_base;
static uint32_t s_image_size;

static char s_languages[LANGUAGE_LIMIT][LANGUAGE_NAME_CAPACITY];
static int s_language_count;
static char s_selected[LANGUAGE_NAME_CAPACITY];
static Lufia2FruePatch s_frue_version = LUFIA2_FRUE_82;
static bool s_frue_enabled;
static bool s_foomy_enabled;

/* From the stb_image of the platform. */
extern int stbi_zlib_decode_noheader_buffer(char *output, int capacity,
                                            const char *input, int size);

static unsigned Read16(const uint8_t *p) {
    return p[0] | (unsigned)p[1] << 8;
}

static uint32_t Read32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void Write16(uint8_t *p, unsigned value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void Write32(uint8_t *p, uint32_t value) {
    Write16(p, value & 0xffffu);
    Write16(p + 2, value >> 16);
}

static bool FilePath(char *out, size_t capacity, const char *directory, const char *name) {
    const int length = snprintf(out, capacity, "%s/%s", directory, name);
    return length > 0 && (size_t)length < capacity;
}

static bool MakeDirectory(const char *path) {
#ifdef _WIN32
    return _mkdir(path) == 0 || _access(path, 0) == 0;
#else
    struct stat info;
    return mkdir(path, 0755) == 0 || (stat(path, &info) == 0 && S_ISDIR(info.st_mode));
#endif
}

static bool WriteWholeFile(const char *path, const uint8_t *data, size_t size) {
    char temporary[1024 + sizeof(".tmp")];
    FILE *file;
    bool ok;

    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    file = fopen(temporary, "wb");
    if (!file)
        return false;
    ok = fwrite(data, 1, size, file) == size;
    ok = fclose(file) == 0 && ok;
    if (ok) {
        /* Windows does not rename over an existing file. */
        remove(path);
        ok = rename(temporary, path) == 0;
    }
    if (!ok)
        remove(temporary);
    return ok;
}

static uint8_t *ReadWholeFile(const char *path, size_t *size_out) {
    FILE *file = fopen(path, "rb");
    uint8_t *bytes = NULL;
    long size;

    if (!file)
        return NULL;
    if (fseek(file, 0, SEEK_END) == 0 && (size = ftell(file)) >= HEADER_SIZE &&
        size <= 2 * IMAGE_LIMIT) {
        rewind(file);
        bytes = (uint8_t *)malloc((size_t)size);
        if (bytes && fread(bytes, 1, (size_t)size, file) != (size_t)size) {
            free(bytes);
            bytes = NULL;
        }
        *size_out = (size_t)size;
    }
    fclose(file);
    return bytes;
}

static bool ExportType(const char *directory, const uint8_t *image, unsigned type) {
    char path[1024];
    size_t offset = 0, payload = 0, count = 0;
    uint8_t *file, *range, *body;
    bool ok;

    for (size_t i = 0; i < sizeof kGameDataRuns / sizeof kGameDataRuns[0]; ++i) {
        if ((kGameDataRuns[i] & 7u) == type) {
            payload += kGameDataRuns[i] >> 3;
            ++count;
        }
    }
    file = (uint8_t *)malloc(HEADER_SIZE + count * RANGE_SIZE + payload);
    if (!file)
        return false;
    range = file + HEADER_SIZE;
    body = range + count * RANGE_SIZE;
    for (size_t i = 0; i < sizeof kGameDataRuns / sizeof kGameDataRuns[0]; ++i) {
        const uint32_t length = kGameDataRuns[i] >> 3;
        if ((kGameDataRuns[i] & 7u) == type) {
            Write32(range, (uint32_t)offset);
            Write32(range + 4, length);
            memcpy(body, image + offset, length);
            range += RANGE_SIZE;
            body += length;
        }
        offset += length;
    }
    payload += count * RANGE_SIZE;
    memcpy(file, kMagic, sizeof kMagic);
    Write16(file + 4, FORMAT_VERSION);
    Write16(file + 6, type);
    Write32(file + 8, LUFIA2_GAME_DATA_IMAGE_SIZE);
    Write32(file + 12, (uint32_t)count);
    Write32(file + 16, recompui_crc32_compute(file + HEADER_SIZE, payload));
    ok = Read32(file + 16) == kGameDataCrc[type - 1u] &&
         FilePath(path, sizeof path, directory, kFileNames[type]) &&
         WriteWholeFile(path, file, HEADER_SIZE + payload);
    free(file);
    return ok;
}

bool Lufia2GameDataExport(const char *directory, const uint8_t *image, size_t size) {
    if (!image || size != LUFIA2_GAME_DATA_IMAGE_SIZE || !MakeDirectory(directory))
        return false;
    for (unsigned type = 1; type < TYPE_COUNT; ++type)
        if (!ExportType(directory, image, type))
            return false;
    return true;
}

static bool ParseDataFile(DataFile *file, size_t size) {
    size_t total = 0;

    file->type = file->bytes[6] | file->bytes[7] << 8;
    file->image_size = Read32(file->bytes + 8);
    file->range_count = Read32(file->bytes + 12);
    file->crc = Read32(file->bytes + 16);
    file->ranges = file->bytes + HEADER_SIZE;
    if (memcmp(file->bytes, kMagic, sizeof kMagic) != 0 ||
        (file->bytes[4] | file->bytes[5] << 8) != FORMAT_VERSION ||
        file->image_size > IMAGE_LIMIT ||
        file->range_count > (size - HEADER_SIZE) / RANGE_SIZE ||
        recompui_crc32_compute(file->ranges, size - HEADER_SIZE) != file->crc)
        return false;
    file->payload = file->ranges + (size_t)file->range_count * RANGE_SIZE;
    file->payload_size = size - HEADER_SIZE - (size_t)file->range_count * RANGE_SIZE;
    for (uint32_t i = 0; i < file->range_count; ++i) {
        const uint32_t offset = Read32(file->ranges + i * RANGE_SIZE);
        const uint32_t code = Read32(file->ranges + i * RANGE_SIZE + 4);
        const bool copy = file->type == TYPE_OVERLAY && (code & RANGE_COPY);
        const uint32_t length = copy ? code & ~RANGE_COPY : code;
        const uint32_t stored = copy ? 4u : length;
        if (offset > file->image_size || length > file->image_size - offset ||
            stored > file->payload_size - total)
            return false;
        total += stored;
    }
    return total == file->payload_size;
}

static bool OpenDataFile(const char *path, DataFile *file) {
    size_t size = 0;

    memset(file, 0, sizeof *file);
    file->bytes = ReadWholeFile(path, &size);
    if (file->bytes && ParseDataFile(file, size))
        return true;
    free(file->bytes);
    file->bytes = NULL;
    return false;
}

static void MarkPresent(uint32_t offset, uint32_t length) {
    for (uint32_t at = offset; at < offset + length; ++at)
        s_present[at >> 3] |= (uint8_t)(1u << (at & 7u));
}

static void PutDataFile(const DataFile *file, uint8_t *image) {
    const uint8_t *body = file->payload;

    for (uint32_t i = 0; i < file->range_count; ++i) {
        const uint32_t offset = Read32(file->ranges + i * RANGE_SIZE);
        const uint32_t length = Read32(file->ranges + i * RANGE_SIZE + 4);
        memcpy(image + offset, body, length);
        MarkPresent(offset, length);
        body += length;
    }
}

static bool LoadFiles(const char *directory, bool european, uint8_t *image) {
    const uint32_t *crcs = european ? kEuropeanDataCrc : kGameDataCrc + 1;
    const uint32_t image_size = european
        ? LUFIA2_GAME_DATA_EUROPEAN_IMAGE_SIZE : LUFIA2_GAME_DATA_IMAGE_SIZE;

    memset(image, LUFIA2_GAME_DATA_GAP, image_size);
    memset(s_present, 0, sizeof s_present);
    for (unsigned type = european ? TYPE_TEXT + 1 : TYPE_TEXT; type < TYPE_COUNT; ++type) {
        char path[1024];
        DataFile file;
        bool ok;
        if (!FilePath(path, sizeof path, directory, kFileNames[type]) ||
            !OpenDataFile(path, &file))
            return false;
        ok = file.type == type && file.image_size == image_size &&
             file.crc == (type == TYPE_TEXT ? kGameDataCrc[0] : crcs[type - 2u]);
        if (ok)
            PutDataFile(&file, image);
        free(file.bytes);
        if (!ok)
            return false;
    }
    s_checks_reads = true;
    s_us_base = !european;
    s_image_size = image_size;
    return true;
}

static bool LoadJapanese(const char *directory, uint8_t **image_out, uint32_t *size_out) {
    char path[1024];
    DataFile file;
    uint8_t *image = NULL;

    if (!FilePath(path, sizeof path, directory, LUFIA2_JAPANESE_DATA) || !OpenDataFile(path, &file))
        return false;
    if (file.type == TYPE_JAPANESE)
        image = (uint8_t *)malloc(file.image_size);
    if (image) {
        memset(image, LUFIA2_GAME_DATA_GAP, file.image_size);
        memset(s_present, 0, sizeof s_present);
        PutDataFile(&file, image);
        s_checks_reads = true;
        s_image_size = file.image_size;
        *image_out = image;
        *size_out = file.image_size;
    }
    free(file.bytes);
    return image != NULL;
}

static bool LoadShared(const char *directory, uint8_t **image_out, uint32_t *size_out) {
    uint8_t *image = (uint8_t *)malloc(LUFIA2_GAME_DATA_EUROPEAN_IMAGE_SIZE);

    if (!image)
        return false;
    if (!LoadFiles(directory, false, image) && !LoadFiles(directory, true, image)) {
        free(image);
        return false;
    }
    *image_out = image;
    *size_out = s_image_size;
    return true;
}

bool Lufia2GameDataLoad(const char *directory, uint8_t **image, uint32_t *size) {
    s_us_base = false;
    return Lufia2LanguageIsJapanese() ? LoadJapanese(directory, image, size)
                                      : LoadShared(directory, image, size);
}

bool Lufia2GameDataUsesUSBase(void) {
    return s_us_base;
}

static size_t DataFileSize(const uint8_t *bytes, size_t limit) {
    const size_t ranges = limit < HEADER_SIZE ? 0 : Read32(bytes + 12);
    size_t size = HEADER_SIZE + ranges * RANGE_SIZE;

    if (limit < HEADER_SIZE || ranges > (limit - HEADER_SIZE) / RANGE_SIZE)
        return 0;
    for (size_t i = 0; i < ranges; ++i) {
        const uint32_t length = Read32(bytes + HEADER_SIZE + i * RANGE_SIZE + 4);
        if (length > limit - size)
            return 0;
        size += length;
    }
    return size;
}

/* The patch turns the ROM into the shared files followed by the text file. */
static bool WriteBundle(const char *directory, const uint8_t *bundle, size_t size,
                        const char *language, bool shared) {
    char path[1024], text[LANGUAGE_NAME_CAPACITY + 16];

    for (unsigned type = TYPE_TEXT + 1; type <= TYPE_COUNT; ++type) {
        const bool is_text = type == TYPE_COUNT;
        const size_t length = DataFileSize(bundle, size);
        if (!length)
            return false;
        snprintf(text, sizeof text, "text-%s.dat", language);
        if ((is_text || shared) &&
            (!FilePath(path, sizeof path, directory, is_text ? text : kFileNames[type]) ||
             !WriteWholeFile(path, bundle, length)))
            return false;
        bundle += length;
        size -= length;
    }
    /* Text of an older US export does not fit the shared files. */
    if (shared && FilePath(path, sizeof path, directory, kFileNames[TYPE_TEXT]))
        remove(path);
    return size == 0;
}

bool Lufia2GameDataImport(const char *directory, const uint8_t *rom, size_t size,
                          const char **language) {
    static const struct {
        const char *language;
        const uint8_t *patch;
        size_t size;
    } kPatches[] = {
        {"de", kLufia2EuropeDe, sizeof kLufia2EuropeDe},
        {"es", kLufia2EuropeEs, sizeof kLufia2EuropeEs},
        {"nl", kLufia2EuropeNl, sizeof kLufia2EuropeNl},
#if defined(LUFIA2_HAVE_JAPANESE_PROGRAM)
        {kJapanese, kLufia2Japan, sizeof kLufia2Japan},
#endif
    };

    *language = NULL;
    for (size_t i = 0; i < sizeof kPatches / sizeof kPatches[0]; ++i) {
        uint8_t *bundle = NULL, *image = NULL;
        size_t bundle_size = 0;
        uint32_t image_size = 0;
        bool ok;
        if (!bps_apply(rom, size, kPatches[i].patch, kPatches[i].size, &bundle, &bundle_size))
            continue;
        ok = MakeDirectory(directory);
        if (ok && strcmp(kPatches[i].language, kJapanese) == 0) {
            char path[1024];
            ok = FilePath(path, sizeof path, directory, LUFIA2_JAPANESE_DATA) &&
                 WriteWholeFile(path, bundle, bundle_size);
        } else if (ok) {
            ok = WriteBundle(directory, bundle, bundle_size, kPatches[i].language,
                             !LoadShared(directory, &image, &image_size));
        }
        free(image);
        free(bundle);
        *language = kPatches[i].language;
        return ok;
    }
    return false;
}

bool Lufia2GameDataApplyLanguage(const char *path, uint8_t **image, uint32_t *size) {
    DataFile file;

    if (!OpenDataFile(path, &file)) {
        fprintf(stderr, "[game-data] cannot read %s\n", path);
        return false;
    }
    if (file.type != TYPE_TEXT) {
        fprintf(stderr, "[game-data] %s is not a language file\n", path);
        free(file.bytes);
        return false;
    }
    if (file.image_size > *size) {
        uint8_t *grown = (uint8_t *)realloc(*image, file.image_size);
        if (!grown) {
            free(file.bytes);
            return false;
        }
        memset(grown + *size, LUFIA2_GAME_DATA_GAP, file.image_size - *size);
        *image = grown;
        *size = file.image_size;
        s_image_size = file.image_size;
    }
    PutDataFile(&file, *image);
    free(file.bytes);
    return true;
}

/* A patch for a ROM with a copier header counts from that header. */
static bool RemoveCopierHeader(uint8_t *patch, size_t size) {
    size_t at = 5;

    while (at + 5 <= size && memcmp(patch + at, "EOF", 3) != 0) {
        const uint32_t offset =
            (uint32_t)patch[at] << 16 | (uint32_t)patch[at + 1] << 8 | patch[at + 2];
        const unsigned length = (unsigned)patch[at + 3] << 8 | patch[at + 4];
        if (offset < COPIER_HEADER)
            return false;
        patch[at] = (uint8_t)((offset - COPIER_HEADER) >> 16);
        patch[at + 1] = (uint8_t)((offset - COPIER_HEADER) >> 8);
        at += 5u + (length ? length : 3u);
    }
    return true;
}

static bool ValidFruePatch(const FruePatch *wanted, const uint8_t *patch, size_t size) {
    if (size != wanted->size || recompui_crc32_compute(patch, size) != wanted->crc)
        return false;
    return wanted != &kFruePatches[LUFIA2_FRUE_81] ||
           (memcmp(patch, "BPS1", 4) == 0 && Read32(patch + size - 4) == 0x70125e1eu);
}

static bool KeepFrue(const char *directory, const FruePatch *wanted, uint8_t *patch) {
    char path[1024];
    if (wanted->headered_crc && recompui_crc32_compute(patch, wanted->size) == wanted->headered_crc &&
        !RemoveCopierHeader(patch, wanted->size))
        return false;
    return ValidFruePatch(wanted, patch, wanted->size) && MakeDirectory(directory) &&
           FilePath(path, sizeof path, directory, wanted->file) &&
           WriteWholeFile(path, patch, wanted->size);
}

/* Finds the patch in a ZIP file by its checksum. */
static uint8_t *UnpackFrue(const uint8_t *zip, size_t size, const FruePatch *wanted) {
    for (size_t at = 0; at + ZIP_ENTRY_SIZE <= size; ++at) {
        const uint8_t *entry = zip + at;
        if (memcmp(entry, "PK\1\2", 4) != 0 || Read32(entry + 24) != wanted->size ||
            (Read32(entry + 16) != wanted->crc && Read32(entry + 16) != wanted->headered_crc))
            continue;
        const unsigned method = Read16(entry + 10);
        const size_t packed = Read32(entry + 20), local = Read32(entry + 42);
        if (local > size || size - local < ZIP_LOCAL_SIZE)
            return NULL;
        const size_t start =
            local + ZIP_LOCAL_SIZE + Read16(zip + local + 26) + Read16(zip + local + 28);
        if (start > size || packed > size - start)
            return NULL;
        uint8_t *patch = (uint8_t *)malloc(wanted->size);
        if (!patch)
            return NULL;
        if (method == 0 && packed == wanted->size) {
            memcpy(patch, zip + start, packed);
            return patch;
        }
        /* The decoder gives up on a last code that ends with its input. The ZIP
         * directory always follows, so let it read a few bytes further. */
        if (method == ZIP_DEFLATED && size - start - packed >= INFLATE_MARGIN &&
            stbi_zlib_decode_noheader_buffer((char *)patch, (int)wanted->size,
                                             (const char *)zip + start,
                                             (int)(packed + INFLATE_MARGIN)) == (int)wanted->size)
            return patch;
        free(patch);
        return NULL;
    }
    return NULL;
}

bool Lufia2FrueImport(const char *directory, const char *path) {
    size_t size = 0;
    uint8_t *file = (uint8_t *)SDL_LoadFile(path, &size);
    bool found = false;

    for (unsigned i = LUFIA2_FRUE_81; file && i <= LUFIA2_FRUE_FOOMY; ++i) {
        const FruePatch *wanted = &kFruePatches[i];
        if (size == wanted->size) {
            found |= KeepFrue(directory, wanted, file);
        } else {
            uint8_t *patch = UnpackFrue(file, size, wanted);
            found |= patch && KeepFrue(directory, wanted, patch);
            free(patch);
        }
    }
    SDL_free(file);
    if (found && !Lufia2FrueAvailable(directory, s_frue_version))
        Lufia2FrueSelect(Lufia2FrueAvailable(directory, LUFIA2_FRUE_81)
                         ? LUFIA2_FRUE_81 : LUFIA2_FRUE_82);
    return found;
}

bool Lufia2FrueAvailable(const char *directory, Lufia2FruePatch patch) {
    char path[1024];
    SDL_PathInfo info;

    return patch >= LUFIA2_FRUE_81 && patch <= LUFIA2_FRUE_FOOMY &&
           FilePath(path, sizeof path, directory, kFruePatches[patch].file) &&
           SDL_GetPathInfo(path, &info) && info.size == kFruePatches[patch].size;
}

void Lufia2FrueSelect(Lufia2FruePatch version) {
    s_frue_version = version == LUFIA2_FRUE_81 ? LUFIA2_FRUE_81 : LUFIA2_FRUE_82;
}

Lufia2FruePatch Lufia2FrueSelected(void) {
    return s_frue_version;
}

/* The 8.1 BPS needs the original US ROM. Keep only the three native overlays
 * so later runs can switch languages without retaining the patched image. */
static bool ExportFrue81(const char *directory, const uint8_t *rom, size_t size) {
    for (unsigned i = 0; i < 3; ++i) {
        const FrueRecipe *recipe = &kRecipes[LUFIA2_FRUE_81][i];
        char path[1024];
        uint8_t *bytes = NULL;
        size_t length = 0;
        const bool ok = FilePath(path, sizeof path, directory, kFrue81Files[i]) &&
            bps_apply(rom, size, recipe->bytes, recipe->size, &bytes, &length) &&
            WriteWholeFile(path, bytes, length);
        free(bytes);
        if (!ok)
            return false;
    }
    return true;
}

bool Lufia2Frue81Ready(const char *directory) {
    char path[1024];
    for (unsigned i = 0; i < 3; ++i)
        if (!FilePath(path, sizeof path, directory, kFrue81Files[i]) || !SDL_GetPathInfo(path, NULL))
            return false;
    return true;
}

bool Lufia2FruePrepare(const char *directory, const uint8_t *usa, size_t size) {
    if (!usa || size != 0x280000 || recompui_crc32_compute(usa, size) != 0x20f2ac29u)
        return false;
    bool ok = true;
    for (unsigned i = LUFIA2_FRUE_81; i <= LUFIA2_FRUE_FOOMY; ++i) {
        if (!Lufia2FrueAvailable(directory, i))
            continue;
        const FruePatch *wanted = &kFruePatches[i];
        char path[1024];
        size_t length = 0, patched_size = 0;
        uint8_t *patched = NULL;
        uint8_t *patch = FilePath(path, sizeof path, directory, wanted->file)
            ? ReadWholeFile(path, &length) : NULL;
        if (!patch || !ValidFruePatch(wanted, patch, length) ||
            !rom_patch_apply(usa, size, patch, length, &patched, &patched_size) ||
            patched_size != IMAGE_LIMIT ||
            recompui_crc32_compute(patched, patched_size) != wanted->image_crc ||
            (i == LUFIA2_FRUE_81 && !ExportFrue81(directory, patched, patched_size)) ||
            !Lufia2AchievementsIdentifyPatch(i, patched, patched_size))
            ok = false;
        free(patched);
        free(patch);
    }
    return ok;
}

bool Lufia2FrueEnabled(void) {
    return s_frue_enabled;
}

void Lufia2FrueSetEnabled(bool enabled) {
    s_frue_enabled = enabled;
}

bool Lufia2FoomyEnabled(void) {
    return s_foomy_enabled;
}

void Lufia2FoomySetEnabled(bool enabled) {
    s_foomy_enabled = enabled;
}

static bool PutOverlay(const DataFile *file, uint8_t **image, uint32_t *size) {
    const uint8_t *body = file->payload;
    uint8_t *result = (uint8_t *)malloc(file->image_size);

    if (!result || file->image_size < *size) {
        free(result);
        return false;
    }
    memcpy(result, *image, *size);
    memset(result + *size, LUFIA2_GAME_DATA_GAP, file->image_size - *size);
    for (uint32_t i = 0; i < file->range_count; ++i) {
        const uint32_t offset = Read32(file->ranges + i * RANGE_SIZE);
        const uint32_t code = Read32(file->ranges + i * RANGE_SIZE + 4);
        const uint32_t length = code & ~RANGE_COPY;
        if (code & RANGE_COPY) {
            const uint32_t source = Read32(body);
            if (source > *size || length > *size - source) {
                free(result);
                return false;
            }
            memcpy(result + offset, *image + source, length);
            body += 4;
        } else {
            memcpy(result + offset, body, length);
            body += length;
        }
    }
    for (uint32_t i = 0; i < file->range_count; ++i)
        MarkPresent(Read32(file->ranges + i * RANGE_SIZE),
                    Read32(file->ranges + i * RANGE_SIZE + 4) & ~RANGE_COPY);
    free(*image);
    *image = result;
    *size = file->image_size;
    s_image_size = file->image_size;
    return true;
}

Lufia2FruePatch Lufia2GameDataApplyFrue(const char *directory, uint8_t **image, uint32_t *size) {
    const unsigned release = Lufia2LanguageIsJapanese() ? 2u : s_selected[0] ? 1u : 0u;
    Lufia2FruePatch variant = s_frue_version;
    if (variant == LUFIA2_FRUE_82 && s_foomy_enabled &&
        Lufia2FrueAvailable(directory, LUFIA2_FRUE_FOOMY))
        variant = LUFIA2_FRUE_FOOMY;

    const FruePatch *wanted = &kFruePatches[variant];
    const FrueRecipe *recipe = &kRecipes[variant][release];
    size_t patch_size = 0, overlay_size = 0;
    char path[1024];
    DataFile overlay = {0};
    uint8_t *patch = FilePath(path, sizeof path, directory, wanted->file)
        ? ReadWholeFile(path, &patch_size) : NULL;
    bool ok = patch && ValidFruePatch(wanted, patch, patch_size);
    if (ok && variant == LUFIA2_FRUE_81) {
        if (FilePath(path, sizeof path, directory, kFrue81Files[release]))
            overlay.bytes = ReadWholeFile(path, &overlay_size);
        ok = overlay.bytes && recompui_crc32_compute(overlay.bytes, overlay_size) ==
             Read32(recipe->bytes + recipe->size - 8);
    } else if (ok) {
        ok = bps_apply(patch, patch_size, recipe->bytes, recipe->size, &overlay.bytes, &overlay_size);
    }
    ok = ok && ParseDataFile(&overlay, overlay_size) && overlay.type == TYPE_OVERLAY &&
         PutOverlay(&overlay, image, size);
    free(overlay.bytes);
    free(patch);
    return ok ? variant : LUFIA2_FRUE_NONE;
}

void Lufia2GameDataCheckRead(const uint8_t *rom, const uint8_t *byte, uint32_t address) {
    static unsigned reports;
    const size_t offset = (size_t)(byte - rom);

    if (!s_checks_reads || offset >= s_image_size || reports >= REPORT_LIMIT ||
        (s_present[offset >> 3] >> (offset & 7u) & 1u))
        return;
    ++reports;
    s_present[offset >> 3] |= (uint8_t)(1u << (offset & 7u));
    fprintf(stderr, "[game-data] $%06X is read but not part of the exported data\n",
            (unsigned)(address & 0xffffffu));
}

static void AddLanguage(const char *file_name) {
    static const char prefix[] = "text-", suffix[] = ".dat";
    const size_t length = strlen(file_name);
    size_t name_length;

    if (length <= sizeof prefix + sizeof suffix - 2u || s_language_count >= LANGUAGE_LIMIT ||
        strncmp(file_name, prefix, sizeof prefix - 1u) != 0 ||
        strcmp(file_name + length - (sizeof suffix - 1u), suffix) != 0)
        return;
    name_length = length - (sizeof prefix - 1u) - (sizeof suffix - 1u);
    if (name_length >= LANGUAGE_NAME_CAPACITY)
        return;
#if !defined(LUFIA2_HAVE_JAPANESE_PROGRAM)
    if (strcmp(file_name, LUFIA2_JAPANESE_DATA) == 0)
        return;
#endif
    memcpy(s_languages[s_language_count], file_name + sizeof prefix - 1u, name_length);
    s_languages[s_language_count][name_length] = '\0';
    ++s_language_count;
}

int Lufia2LanguageRefresh(const char *directory) {
    char path[1024];
    FILE *english;

    s_language_count = 0;
    if (FilePath(path, sizeof path, directory, kFileNames[TYPE_TEXT]) &&
        (english = fopen(path, "rb")) != NULL) {
        fclose(english);
        s_languages[s_language_count++][0] = '\0';
    }
#ifdef _WIN32
    {
        char pattern[1024];
        struct _finddata_t entry;
        intptr_t search;
        if (FilePath(pattern, sizeof pattern, directory, "text-*.dat") &&
            (search = _findfirst(pattern, &entry)) != -1) {
            do
                AddLanguage(entry.name);
            while (_findnext(search, &entry) == 0);
            _findclose(search);
        }
    }
#else
    {
        DIR *listing = opendir(directory);
        const struct dirent *entry;
        if (listing) {
            while ((entry = readdir(listing)) != NULL)
                AddLanguage(entry->d_name);
            closedir(listing);
        }
    }
#endif
    if (s_language_count && !Lufia2LanguageAvailable(s_selected))
        Lufia2LanguageSelect(s_languages[0]);
    return s_language_count;
}

bool Lufia2LanguageAvailable(const char *name) {
    for (int i = 0; i < s_language_count; ++i)
        if (strcmp(s_languages[i], name) == 0)
            return true;
    return false;
}

const char *Lufia2LanguageName(int index) {
    return index >= 0 && index < s_language_count ? s_languages[index] : "";
}

const char *Lufia2LanguageLabel(const char *name) {
    static const struct {
        const char *name, *label;
    } kLabels[] = {
        {"", "English"}, {"de", "Deutsch"}, {"es", "Espa\xc3\xb1ol"}, {"nl", "Nederlands"},
        {kJapanese, "Japanese (Nihongo)"}};
    for (size_t i = 0; i < sizeof(kLabels) / sizeof(kLabels[0]); ++i)
        if (strcmp(name, kLabels[i].name) == 0)
            return kLabels[i].label;
    return name;
}

const char *Lufia2LanguageSelected(void) {
    return s_selected;
}

bool Lufia2LanguageIsJapanese(void) {
    return strcmp(s_selected, kJapanese) == 0;
}

void Lufia2LanguageSelect(const char *name) {
    snprintf(s_selected, sizeof s_selected, "%s", name ? name : "");
    /* The name becomes part of a path. */
    if (strpbrk(s_selected, "/\\:"))
        s_selected[0] = '\0';
}
