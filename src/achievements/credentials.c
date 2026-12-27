#include "credentials.h"

#include <stdio.h>
#include <string.h>

void Lufia2ClearSecret(void *data, size_t size) {
    volatile unsigned char *p = data;
    while (size--)
        *p++ = 0;
}

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincred.h>

static char s_target[] = "Lufia2Recompiled/RetroAchievements";

bool Lufia2ReadCredentials(Lufia2Credentials *saved) {
    PCREDENTIALA entry;
    if (!CredReadA(s_target, CRED_TYPE_GENERIC, 0, &entry))
        return false;
    bool ok = entry->UserName && strlen(entry->UserName) < sizeof(saved->username) &&
              entry->CredentialBlobSize > 0 && entry->CredentialBlobSize < sizeof(saved->token);
    if (ok) {
        memcpy(saved->username, entry->UserName, strlen(entry->UserName) + 1);
        memcpy(saved->token, entry->CredentialBlob, entry->CredentialBlobSize);
        saved->token[entry->CredentialBlobSize] = 0;
    }
    CredFree(entry);
    return ok;
}

bool Lufia2SaveCredentials(const Lufia2Credentials *saved) {
    CREDENTIALA entry = {0};
    entry.Type = CRED_TYPE_GENERIC;
    entry.TargetName = s_target;
    entry.UserName = (LPSTR)saved->username;
    entry.CredentialBlob = (LPBYTE)saved->token;
    entry.CredentialBlobSize = (DWORD)strlen(saved->token);
    entry.Persist = CRED_PERSIST_LOCAL_MACHINE;
    return CredWriteA(&entry, 0) != FALSE;
}

bool Lufia2ForgetCredentials(void) {
    return CredDeleteA(s_target, CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
}

#else

#include <SDL3/SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static bool TokenPath(char path[4096]) {
    char *dir = SDL_GetPrefPath("Cellenseres", "Lufia2Recompiled");
    if (!dir)
        return false;
    int length = snprintf(path, 4096, "%sretroachievements.token", dir);
    SDL_free(dir);
    return length > 0 && length < 4096;
}

bool Lufia2ReadCredentials(Lufia2Credentials *saved) {
    char path[4096];
    if (!TokenPath(path))
        return false;
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return false;
    struct stat st;
    bool ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_uid == geteuid() &&
              !(st.st_mode & 077) && st.st_size == sizeof(*saved) &&
              read(fd, saved, sizeof(*saved)) == sizeof(*saved) &&
              !saved->username[sizeof(saved->username) - 1] && !saved->token[sizeof(saved->token) - 1];
    close(fd);
    return ok;
}

bool Lufia2SaveCredentials(const Lufia2Credentials *saved) {
    char path[4096], temp[4112];
    if (!TokenPath(path))
        return false;
    snprintf(temp, sizeof(temp), "%s.XXXXXX", path);
    int fd = mkstemp(temp);
    if (fd < 0)
        return false;
    bool ok = write(fd, saved, sizeof(*saved)) == sizeof(*saved);
    if (close(fd) == 0 && ok && rename(temp, path) == 0)
        return true;
    unlink(temp);
    return false;
}

bool Lufia2ForgetCredentials(void) {
    char path[4096];
    return TokenPath(path) && (unlink(path) == 0 || errno == ENOENT);
}

#endif
