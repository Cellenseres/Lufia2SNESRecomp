#include "http.h"

#include <curl/curl.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Request {
    struct Request *next;
    CURL *transfer;
    rc_client_server_callback_t callback;
    void *context;
    char *body;
    size_t size;
    size_t capacity;
    bool badge;
} Request;

static CURLM *s_multi;
static Request *s_pending;
static char s_user_agent[192];

bool Lufia2HttpInit(rc_client_t *client) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return false;
    const curl_version_info_data *version = curl_version_info(CURLVERSION_NOW);
    if ((version->features & CURL_VERSION_ASYNCHDNS) && (version->features & CURL_VERSION_SSL))
        s_multi = curl_multi_init();
    if (!s_multi) {
        curl_global_cleanup();
        return false;
    }
    char clause[96];
    rc_client_get_user_agent_clause(client, clause, sizeof(clause));
    snprintf(s_user_agent, sizeof(s_user_agent), "Lufia2Recompiled/" LUFIA2_VERSION " (%s) %s",
             SDL_GetPlatform(), clause);
    return true;
}

static size_t Receive(char *data, size_t size, size_t count, void *context) {
    Request *request = context;
    const size_t bytes = size * count;
    const size_t limit = request->badge ? 256 * 1024 : 8 * 1024 * 1024;
    if (bytes > limit - request->size)
        return 0;
    const size_t needed = request->size + bytes + 1;
    if (needed > request->capacity) {
        const size_t capacity = needed + 16384;
        char *body = realloc(request->body, capacity);
        if (!body)
            return 0;
        request->body = body;
        request->capacity = capacity;
    }
    memcpy(request->body + request->size, data, bytes);
    request->size += bytes;
    request->body[request->size] = 0;
    return bytes;
}

static void Complete(Request *request, int status) {
    const rc_api_server_response_t response = {
        request->body ? request->body : "", request->size, status
    };
    curl_easy_cleanup(request->transfer);
    request->callback(&response, request->context);
    free(request->body);
    free(request);
}

static void Send(const char *url, const char *post, bool badge,
                 rc_client_server_callback_t callback, void *context) {
    Request *request = calloc(1, sizeof(*request));
    if (!request) {
        const rc_api_server_response_t error = {"", 0, RC_API_SERVER_RESPONSE_CLIENT_ERROR};
        callback(&error, context);
        return;
    }
    request->callback = callback;
    request->badge = badge;
    request->context = context;
    CURL *transfer = request->transfer = curl_easy_init();
    /* The SDK releases its form data as soon as this callback returns. */
    if (!transfer || !s_multi || strncmp(url, "https://", 8) != 0 ||
        curl_easy_setopt(transfer, CURLOPT_URL, url) ||
        curl_easy_setopt(transfer, CURLOPT_USERAGENT, s_user_agent) ||
        curl_easy_setopt(transfer, CURLOPT_NOSIGNAL, 1L) ||
        curl_easy_setopt(transfer, CURLOPT_CONNECTTIMEOUT, 8L) ||
        curl_easy_setopt(transfer, CURLOPT_TIMEOUT, badge ? 5L : 20L) ||
        curl_easy_setopt(transfer, CURLOPT_WRITEFUNCTION, Receive) ||
        curl_easy_setopt(transfer, CURLOPT_WRITEDATA, request) ||
        (post && curl_easy_setopt(transfer, CURLOPT_COPYPOSTFIELDS, post)) ||
        curl_multi_add_handle(s_multi, transfer) != CURLM_OK) {
        Complete(request, RC_API_SERVER_RESPONSE_CLIENT_ERROR);
        return;
    }
    request->next = s_pending;
    s_pending = request;
}

void RC_CCONV Lufia2HttpSend(const rc_api_request_t *api, rc_client_server_callback_t callback,
                             void *context, rc_client_t *client) {
    (void)client;
    Send(api->url, api->post_data, false, callback, context);
}

void Lufia2HttpGetBadge(const char *url, rc_client_server_callback_t callback, void *context) {
    Send(url, NULL, true, callback, context);
}

/* Unlink before invoking the SDK. It may immediately enqueue a follow-up. */
static void Finish(CURL *transfer, int status) {
    Request **link = &s_pending;
    while (*link && (*link)->transfer != transfer)
        link = &(*link)->next;
    if (*link) {
        Request *request = *link;
        *link = request->next;
        curl_multi_remove_handle(s_multi, transfer);
        Complete(request, status);
    }
}

void Lufia2HttpPoll(void) {
    if (!s_pending)
        return;
    int running, remaining;
    if (curl_multi_perform(s_multi, &running) != CURLM_OK) {
        while (s_pending)
            Finish(s_pending->transfer, RC_API_SERVER_RESPONSE_CLIENT_ERROR);
        return;
    }
    CURLMsg *message;
    while ((message = curl_multi_info_read(s_multi, &remaining)) != NULL) {
        if (message->msg != CURLMSG_DONE)
            continue;
        long status = 0;
        if (message->data.result == CURLE_OK)
            curl_easy_getinfo(message->easy_handle, CURLINFO_RESPONSE_CODE, &status);
        Finish(message->easy_handle, status ? (int)status : RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR);
    }
}

bool Lufia2HttpPending(void) {
    /* A cosmetic download should never delay shutdown. */
    for (Request *request = s_pending; request; request = request->next) {
        if (!request->badge)
            return true;
    }
    return false;
}

void Lufia2HttpShutdown(void) {
    if (!s_multi)
        return;
    while (s_pending)
        Finish(s_pending->transfer, RC_API_SERVER_RESPONSE_CLIENT_ERROR);
    curl_multi_cleanup(s_multi);
    curl_global_cleanup();
    s_multi = NULL;
}
