#pragma once

#include <stdbool.h>
#include <rc_client.h>

bool Lufia2HttpInit(rc_client_t *client);
void RC_CCONV Lufia2HttpSend(const rc_api_request_t *api, rc_client_server_callback_t callback,
                             void *context, rc_client_t *client);
void Lufia2HttpGetBadge(const char *url, rc_client_server_callback_t callback, void *context);
void Lufia2HttpPoll(void);
bool Lufia2HttpPending(void);
void Lufia2HttpShutdown(void);
