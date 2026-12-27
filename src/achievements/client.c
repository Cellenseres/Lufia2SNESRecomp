#include "client.h"
#include "unlock.h"
#include "credentials.h"
#include "http.h"

#include "lufia2_game_data.h"
#include "snes/saveload.h"
#include <rc_consoles.h>
#include <rc_hash.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static rc_client_t *s_client;
static rc_client_achievement_list_t *s_list;
static bool s_signing_in, s_remember, s_saved_login, s_loaded, s_disconnected;
static void DiscardProgress(void);
static void RestoreProgress(void);
static const char *s_status;
static char s_hash[33], s_us_hash[33];
static bool s_load_us_base;
static const uint8_t *s_wram, *s_sram;
static size_t s_sram_size;
static void (*s_notify)(const char *, int);

enum { WRAM_SIZE = 0x20000, QUEUE_SIZE = 16 };
static char s_messages[QUEUE_SIZE][96];
static unsigned s_first, s_count, s_challenges;
static Uint64 s_next_message;

static void Notify(const char *text) {
    if (!s_notify || s_count == QUEUE_SIZE)
        return;
    char *message = s_messages[(s_first + s_count++) % QUEUE_SIZE];
    snprintf(message, sizeof(s_messages[0]), "%s", text);
}

static uint32_t RC_CCONV ReadMemory(uint32_t address, uint8_t *out, uint32_t bytes,
                                    rc_client_t *client) {
    (void)client;
    if (!s_wram)
        return 0;
    uint32_t copied = 0;
    if (address < WRAM_SIZE) {
        copied = WRAM_SIZE - address;
        if (copied > bytes)
            copied = bytes;
        memcpy(out, s_wram + address, copied);
        address += copied;
    }
    if (copied < bytes && s_sram) {
        const size_t offset = address - WRAM_SIZE;
        if (offset < s_sram_size) {
            size_t remaining = s_sram_size - offset;
            if (remaining > bytes - copied)
                remaining = bytes - copied;
            memcpy(out + copied, s_sram + offset, remaining);
            copied += (uint32_t)remaining;
        }
    }
    return copied;
}

static void RC_CCONV OnEvent(const rc_client_event_t *event, rc_client_t *client) {
    (void)client;
    const rc_client_achievement_t *achievement = event->achievement;
    char message[96];
    switch (event->type) {
    case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
        Lufia2UnlockEnqueue(achievement, false);
        break;
    case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_SHOW:
        ++s_challenges;
        break;
    case RC_CLIENT_EVENT_ACHIEVEMENT_CHALLENGE_INDICATOR_HIDE:
        if (s_challenges) --s_challenges;
        break;
    case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_SHOW:
    case RC_CLIENT_EVENT_ACHIEVEMENT_PROGRESS_INDICATOR_UPDATE:
        if (!s_count && SDL_GetTicks() >= s_next_message && s_notify) {
            snprintf(message, sizeof(message), "%s  %s", achievement->measured_progress,
                     achievement->title);
            s_notify(message, 1800);
        }
        break;
    case RC_CLIENT_EVENT_GAME_COMPLETED: Notify("RA  All achievements earned!"); break;
    case RC_CLIENT_EVENT_DISCONNECTED:
        s_disconnected = true;
        Notify("RA offline  Unlocks pending");
        break;
    case RC_CLIENT_EVENT_RECONNECTED:
        s_disconnected = false;
        Notify("RA  Unlocks synced");
        break;
    case RC_CLIENT_EVENT_SERVER_ERROR: Notify("RA  Sync failed"); break;
    }
}

static void RC_CCONV GameLoaded(int result, const char *error, rc_client_t *client, void *data) {
    (void)error;
    (void)data;
    rc_client_user_game_summary_t summary = {0};
    if (result == RC_OK)
        rc_client_get_user_game_summary(client, &summary);
    const bool unknown = result == RC_NO_GAME_LOADED || result == RC_NOT_FOUND ||
                         (result == RC_OK && !summary.num_core_achievements);
    if (unknown && s_us_hash[0]) {
        s_load_us_base = true;
        return;
    }
    if (result != RC_OK || unknown) {
        s_hash[0] = 0;
        DiscardProgress();
        Notify(unknown ? "RA  ROM not supported" : "RA  Could not load achievements");
        return;
    }
    s_loaded = true;
    RestoreProgress();
    char message[64];
    snprintf(message, sizeof(message), "RA Casual  %u/%u unlocked",
             summary.num_unlocked_achievements, summary.num_core_achievements);
    Notify(message);
}

static void LoadGame(void) {
    if (s_hash[0] && Lufia2AchievementsUser())
        rc_client_begin_load_game(s_client, s_hash, GameLoaded, NULL);
}

static void RC_CCONV LoggedIn(int result, const char *error, rc_client_t *client, void *data) {
    (void)error;
    (void)data;
    s_signing_in = false;
    const rc_client_user_t *user = rc_client_get_user_info(client);
    if (result != RC_OK || !user) {
        s_hash[0] = 0;
        DiscardProgress();
        if (result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN) {
            s_status = "Sign-in failed. Check your username and password.";
            if (s_saved_login && Lufia2ForgetCredentials()) {
                s_saved_login = false;
                s_status = "Login expired. Please sign in again.";
            }
        } else {
            s_status = "Sign-in failed. Check your connection and try again.";
        }
        Notify("RA  Sign-in failed");
        return;
    }
    if (s_remember) {
        Lufia2Credentials saved = {0};
        if (strlen(user->username) < sizeof(saved.username) && user->token &&
            strlen(user->token) < sizeof(saved.token)) {
            memcpy(saved.username, user->username, strlen(user->username));
            memcpy(saved.token, user->token, strlen(user->token));
        }
        if (!saved.token[0] || !Lufia2SaveCredentials(&saved)) {
            s_status = "Signed in, but the login token could not be saved.";
            Notify("RA  Login token not saved");
        } else {
            s_saved_login = true;
        }
        Lufia2ClearSecret(&saved, sizeof(saved));
    }
    LoadGame();
}

static bool PrepareLogin(bool remember) {
    if (s_signing_in || Lufia2AchievementsUser())
        return false;
    if (!s_client) {
        s_client = rc_client_create(ReadMemory, Lufia2HttpSend);
        if (s_client) {
            rc_client_set_hardcore_enabled(s_client, 0);
            rc_client_set_allow_background_memory_reads(s_client, 0);
            rc_client_set_event_handler(s_client, OnEvent);
            if (!Lufia2HttpInit(s_client)) {
                rc_client_destroy(s_client);
                s_client = NULL;
            }
        }
        if (!s_client) {
            s_status = "RetroAchievements needs HTTPS and asynchronous DNS.";
            return false;
        }
    }
    s_remember = remember;
    s_status = NULL;
    s_signing_in = true;
    return true;
}

void Lufia2AchievementsRestoreLogin(void) {
    Lufia2Credentials saved = {0};
    s_saved_login = Lufia2ReadCredentials(&saved) && saved.username[0] && saved.token[0];
    if (s_saved_login && PrepareLogin(true))
        rc_client_begin_login_with_token(s_client, saved.username, saved.token, LoggedIn, NULL);
    Lufia2ClearSecret(&saved, sizeof(saved));
}

void Lufia2AchievementsLogin(const char *username, const char *password, bool remember) {
    if (PrepareLogin(remember)) {
        if (s_saved_login) {
            s_saved_login = !Lufia2ForgetCredentials();
            if (s_saved_login)
                s_status = "Could not remove the previous saved login.";
        }
        rc_client_begin_login_with_password(s_client, username, password, LoggedIn, NULL);
    }
}

const char *Lufia2AchievementsUser(void) {
    const rc_client_user_t *user = s_client ? rc_client_get_user_info(s_client) : NULL;
    return user ? user->display_name : NULL;
}

const char *Lufia2AchievementsStatus(void) { return s_status; }
bool Lufia2AchievementsSigningIn(void) { return s_signing_in; }
bool Lufia2AchievementsHasToken(void) { return s_saved_login; }

void Lufia2AchievementsLogout(void) {
    if (s_client)
        rc_client_logout(s_client);
    if (s_saved_login)
        s_saved_login = !Lufia2ForgetCredentials();
    s_status = s_saved_login ? "Could not remove the saved login token." : NULL;
}

/* Exported game data can combine several releases. Identify the selected
 * language by its verified source, before graphics repairs or extraction. */
static const char *HashPath(const char *language) {
    if (!*language) return LUFIA2_GAME_DATA_DIRECTORY "/ra-en.hash";
    if (!strcmp(language, "de")) return LUFIA2_GAME_DATA_DIRECTORY "/ra-de.hash";
    if (!strcmp(language, "es")) return LUFIA2_GAME_DATA_DIRECTORY "/ra-es.hash";
    if (!strcmp(language, "nl")) return LUFIA2_GAME_DATA_DIRECTORY "/ra-nl.hash";
    if (!strcmp(language, "ja")) return LUFIA2_GAME_DATA_DIRECTORY "/ra-ja.hash";
    return NULL;
}

void Lufia2AchievementsHashRom(char hash[33], const uint8_t *rom, size_t size) {
    rc_hash_iterator_t iterator;
    rc_hash_initialize_iterator(&iterator, "game.sfc", rom, size);
    if (!rc_hash_generate(hash, RC_CONSOLE_SUPER_NINTENDO, &iterator))
        hash[0] = 0;
    rc_hash_destroy_iterator(&iterator);
}

void Lufia2AchievementsStoreHash(const char *language, const char hash[33]) {
    const char *path = HashPath(language);
    if (path && (!hash[0] || !SDL_SaveFile(path, hash, 32)))
        fprintf(stderr, "[achievements] could not save the ROM identity\n");
}

static bool ReadHash(const char *path, char out[33]) {
    char hash[33] = {0};
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    const size_t size = fread(hash, 1, sizeof(hash), file);
    fclose(file);
    if (size != 32 || strspn(hash, "0123456789abcdef") != 32)
        return false;
    memcpy(out, hash, sizeof(hash));
    return true;
}

static const char *PatchHashPath(Lufia2FruePatch variant) {
    switch (variant) {
    case LUFIA2_FRUE_81: return LUFIA2_GAME_DATA_DIRECTORY "/ra-frue-81.hash";
    case LUFIA2_FRUE_82: return LUFIA2_GAME_DATA_DIRECTORY "/ra-frue-82.hash";
    case LUFIA2_FRUE_FOOMY: return LUFIA2_GAME_DATA_DIRECTORY "/ra-foomy-82.hash";
    default: return NULL;
    }
}

bool Lufia2AchievementsHasPatchHash(Lufia2FruePatch variant) {
    const char *path = PatchHashPath(variant);
    char hash[33];
    return path && ReadHash(path, hash);
}

bool Lufia2AchievementsIdentifyPatch(Lufia2FruePatch variant, const uint8_t *rom, size_t size) {
    const char *path = PatchHashPath(variant);
    char hash[33];
    Lufia2AchievementsHashRom(hash, rom, size);
    return path && hash[0] && SDL_SaveFile(path, hash, 32);
}

void Lufia2AchievementsStart(const char *language, bool us_base, Lufia2FruePatch variant,
                            const uint8_t *wram,
                            const uint8_t *sram, size_t sram_size, void (*notify)(const char *, int)) {
    if (!s_client)
        return;
    s_notify = notify;
    if (!s_signing_in && !Lufia2AchievementsUser()) {
        if (s_status)
            Notify("RA  Not signed in");
        return;
    }
    const bool patched = variant != LUFIA2_FRUE_NONE;
    /* The Japanese program has a separate RAM layout. The US patch hash
     * only describes the program used by the Western releases. */
    if (patched && !strcmp(language, "ja")) {
        Notify("RA  Japanese Frue not supported");
        return;
    }
    const char *path = patched ? PatchHashPath(variant) : HashPath(language);
    if (!path) {
        Notify("RA  Unknown game data");
        return;
    }
    /* ES and NL can be text overlays on a verified US export. A separate
     * Japanese program or a European-only install must use its own hash. */
    if (!patched && us_base && (!strcmp(language, "es") || !strcmp(language, "nl")))
        ReadHash(HashPath(""), s_us_hash);
    if (!ReadHash(path, s_hash)) {
        if (!s_us_hash[0]) {
            Notify(patched ? "RA  Select US ROM for Frue" : "RA  Select original ROM again");
            return;
        }
        memcpy(s_hash, s_us_hash, sizeof(s_hash));
        s_us_hash[0] = 0;
    }
    s_wram = wram;
    s_sram = sram;
    s_sram_size = sram_size;
    LoadGame();
}

bool Lufia2AchievementsConnecting(void) {
    return s_hash[0] && !s_loaded;
}

void Lufia2AchievementsIdle(void) {
    if (!s_client)
        return;
    Lufia2HttpPoll();
    rc_client_idle(s_client);
    if (s_load_us_base) {
        s_load_us_base = false;
        memcpy(s_hash, s_us_hash, sizeof(s_hash));
        s_us_hash[0] = 0;
        LoadGame();
    }
    if (s_count && SDL_GetTicks() >= s_next_message) {
        s_notify(s_messages[s_first], 3500);
        s_next_message = SDL_GetTicks() + 3600;
        s_first = (s_first + 1) % QUEUE_SIZE;
        --s_count;
    }
}

void Lufia2AchievementsFrame(void) {
    if (s_loaded)
        rc_client_do_frame(s_client);
}

/* Stage progress until both the runner and the service accept the load.
 * The account checksum keeps shared slots separate without storing names. */
typedef struct {
    uint32_t magic, game, account, size;
    char hash[32];
} ProgressHeader;

enum { PROGRESS_MAGIC = 0x3141524c, MAX_PROGRESS = 256 * 1024 };

static ProgressHeader s_header;
static uint8_t *s_progress;
static bool s_applied;

static void DiscardProgress(void) {
    free(s_progress);
    s_progress = NULL;
    s_applied = false;
}

static uint32_t AccountChecksum(void) {
    const char *name = rc_client_get_user_info(s_client)->username;
    return SDL_crc32(0, name, strlen(name));
}

static void RestoreProgress(void) {
    if (!s_applied || !s_loaded)
        return;
    if (!s_progress || s_header.game != rc_client_get_game_info(s_client)->id ||
        s_header.account != AccountChecksum() || memcmp(s_header.hash, s_hash, 32) ||
        rc_client_deserialize_progress_sized(s_client, s_progress, s_header.size) != RC_OK)
        rc_client_deserialize_progress_sized(s_client, NULL, 0);
    DiscardProgress();
}

void Lufia2AchievementsReset(void) {
    DiscardProgress();
    if (s_loaded)
        rc_client_reset(s_client);
}

void Lufia2AchievementsSave(SaveLoadInfo *stream) {
    if (!s_loaded)
        return;
    const size_t size = rc_client_progress_size(s_client);
    if (!size || size > MAX_PROGRESS)
        return;
    uint8_t *progress = malloc(size);
    if (progress && rc_client_serialize_progress_sized(s_client, progress, size) == RC_OK) {
        ProgressHeader header = {
            PROGRESS_MAGIC, rc_client_get_game_info(s_client)->id, AccountChecksum(), (uint32_t)size, {0}
        };
        memcpy(header.hash, s_hash, sizeof(header.hash));
        stream->func(stream, &header, sizeof(header));
        stream->func(stream, progress, size);
    }
    free(progress);
}

void Lufia2AchievementsLoad(SaveLoadInfo *stream) {
    DiscardProgress();
    if (!stream->peek || !stream->peek(stream, 0, &s_header, sizeof(s_header)) ||
        s_header.magic != PROGRESS_MAGIC || !s_header.size || s_header.size > MAX_PROGRESS)
        return;
    s_progress = malloc(s_header.size);
    if (!s_progress || !stream->peek(stream, sizeof(s_header), s_progress, s_header.size)) {
        DiscardProgress();
        return;
    }
    stream->func(stream, &s_header, sizeof(s_header));
    stream->func(stream, s_progress, s_header.size);
}

void Lufia2AchievementsApply(bool valid) {
    if (!valid || !s_hash[0]) {
        DiscardProgress();
        return;
    }
    s_applied = true;
    RestoreProgress();
}

unsigned Lufia2AchievementsChallenges(void) {
    return s_challenges;
}

unsigned Lufia2AchievementsCount(void) {
    if (s_loaded) {
        rc_client_user_game_summary_t summary;
        rc_client_get_user_game_summary(s_client, &summary);
        return summary.num_core_achievements;
    }
    return 0;
}

bool Lufia2AchievementsOpenList(void) {
    if (!s_loaded)
        return false;
    s_list = rc_client_create_achievement_list(s_client, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE,
                                                RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_PROGRESS);
    return s_list != NULL;
}

void Lufia2AchievementsCloseList(void) {
    if (s_list) {
        rc_client_destroy_achievement_list(s_list);
        s_list = NULL;
    }
}

static const rc_client_achievement_t *ListItem(unsigned index) {
    if (!s_list)
        return NULL;
    for (unsigned i = 0; i < s_list->num_buckets; ++i) {
        const rc_client_achievement_bucket_t *bucket = &s_list->buckets[i];
        if (index < bucket->num_achievements)
            return bucket->achievements[index];
        index -= bucket->num_achievements;
    }
    return NULL;
}

bool Lufia2AchievementsEntry(unsigned index, Lufia2Achievement *entry) {
    const rc_client_achievement_t *item = ListItem(index);
    if (!item)
        return false;
    entry->title = item->title;
    entry->description = item->description;
    entry->progress = item->bucket == RC_CLIENT_ACHIEVEMENT_BUCKET_ACTIVE_CHALLENGE
        ? "ACTIVE" : item->measured_progress;
    entry->points = item->points;
    entry->unlocked = item->unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE;
    return true;
}

void Lufia2AchievementsPreview(unsigned index) {
    const rc_client_achievement_t *item = ListItem(index);
    if (item && item->unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE)
        Lufia2UnlockEnqueue(item, true);
}

void Lufia2AchievementsShutdown(void) {
    if (!s_client)
        return;
    Lufia2AchievementsCloseList();
    if (s_loaded) {
        const Uint64 deadline = SDL_GetTicks() + 1500;
        while ((s_disconnected || Lufia2HttpPending()) && SDL_GetTicks() < deadline) {
            Lufia2AchievementsIdle();
            SDL_Delay(10);
        }
    }
    Lufia2HttpShutdown();
    Lufia2UnlockClear();
    DiscardProgress();
    rc_client_destroy(s_client);
    s_client = NULL;
    s_loaded = s_disconnected = s_signing_in = false;
    s_status = NULL;
    s_wram = NULL;
    s_notify = NULL;
    s_hash[0] = s_us_hash[0] = 0;
    s_load_us_base = false;
    s_first = s_count = s_challenges = 0;
    s_next_message = 0;
}
