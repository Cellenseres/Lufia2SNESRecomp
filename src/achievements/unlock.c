#include "unlock.h"
#include "http.h"

#include <SDL3/SDL.h>
#include <string.h>

enum { QUEUE_SIZE = 16, MAX_DIMENSION = 256 };

typedef struct {
    uint32_t id;
    bool pending, active;
    uint32_t pixels[LUFIA2_BADGE_SIZE * LUFIA2_BADGE_SIZE];
} Badge;

typedef struct {
    Lufia2Unlock card;
    Badge *badge;
    Uint64 queued;
} Notification;

static Notification s_queue[QUEUE_SIZE];
static Badge s_badges[QUEUE_SIZE];
static unsigned s_first, s_count, s_next_badge;
static Uint64 s_started;
static bool s_showing;

static bool ValidSize(const char *data) {
    Uint32 size;
    memcpy(&size, data, sizeof(size));
    size = SDL_Swap32BE(size);
    return size > 0 && size <= MAX_DIMENSION;
}

static void RC_CCONV BadgeLoaded(const rc_api_server_response_t *response, void *context) {
    Badge *badge = context;
    badge->pending = false;
    const uint32_t id = badge->id;
    badge->id = 0;
    const char *data = response->body;
    if (response->http_status_code != 200 || response->body_length < 33 ||
        response->body_length > 256 * 1024 ||
        memcmp(data, "\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16) ||
        !ValidSize(data + 16) || !ValidSize(data + 20))
        return;

    SDL_Surface *image = SDL_LoadPNG_IO(SDL_IOFromConstMem(data, response->body_length), true);
    if (!image)
        return;
    SDL_Surface *target = SDL_CreateSurfaceFrom(LUFIA2_BADGE_SIZE, LUFIA2_BADGE_SIZE,
        SDL_PIXELFORMAT_ARGB8888, badge->pixels, LUFIA2_BADGE_SIZE * sizeof(uint32_t));
    if (target) {
        SDL_FillSurfaceRect(target, NULL, 0xff17203a);
        if (SDL_BlitSurfaceScaled(image, NULL, target, NULL, SDL_SCALEMODE_NEAREST))
            badge->id = id;
        SDL_DestroySurface(target);
    }
    SDL_DestroySurface(image);
}

/* Transfers can outlive a popup. Keep their buffers stable until completion. */
static Badge *RequestBadge(const rc_client_achievement_t *achievement) {
    static const char prefix[] = "https://media.retroachievements.org/Badge/";
    char url[512];
    if (!achievement->id || !achievement->badge_name[0] ||
        rc_client_achievement_get_image_url(achievement, RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED,
                                             url, sizeof(url)) != RC_OK ||
        strncmp(url, prefix, sizeof(prefix) - 1))
        return NULL;
    for (unsigned i = 0; i < QUEUE_SIZE; ++i) {
        if (s_badges[i].id == achievement->id && !s_badges[i].active) {
            s_badges[i].active = true;
            return &s_badges[i];
        }
    }
    for (unsigned i = 0; i < QUEUE_SIZE; ++i) {
        Badge *badge = &s_badges[s_next_badge++ % QUEUE_SIZE];
        if (badge->pending || badge->active)
            continue;
        badge->id = achievement->id;
        badge->pending = badge->active = true;
        Lufia2HttpGetBadge(url, BadgeLoaded, badge);
        return badge;
    }
    return NULL;
}

void Lufia2UnlockEnqueue(const rc_client_achievement_t *achievement, bool preview) {
    if (s_count == QUEUE_SIZE || (preview && s_count))
        return;
    Notification *item = &s_queue[(s_first + s_count++) % QUEUE_SIZE];
    item->card = (Lufia2Unlock){.points = achievement->points, .preview = preview};
    SDL_strlcpy(item->card.title, achievement->title, sizeof(item->card.title));
    SDL_strlcpy(item->card.description, achievement->description, sizeof(item->card.description));
    item->badge = RequestBadge(achievement);
    item->queued = SDL_GetTicks();
}

bool Lufia2UnlockPending(void) {
    return s_count != 0;
}

const Lufia2Unlock *Lufia2UnlockCurrent(void) {
    const Uint64 now = SDL_GetTicks();
    if (!s_count)
        return NULL;
    if (s_showing && now - s_started >= LUFIA2_UNLOCK_MS) {
        if (s_queue[s_first].badge)
            s_queue[s_first].badge->active = false;
        --s_count;
        s_first = (s_first + 1) % QUEUE_SIZE;
        s_showing = false;
        if (!s_count)
            return NULL;
    }
    Notification *item = &s_queue[s_first];
    Badge *badge = item->badge;
    if (!s_showing) {
        if (badge && badge->pending && now - item->queued < 200)
            return NULL;
        s_started = now;
        s_showing = true;
        Lufia2UnlockPlaySound();
    }
    item->card.elapsed_ms = (unsigned)(now - s_started);
    item->card.badge = badge && badge->id && !badge->pending ? badge->pixels : NULL;
    return &item->card;
}

void Lufia2UnlockClear(void) {
    s_first = s_count = s_next_badge = 0;
    s_showing = false;
    memset(s_badges, 0, sizeof(s_badges));
}
