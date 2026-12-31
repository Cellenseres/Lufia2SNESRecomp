#include "android_host.h"

#include <SDL3/SDL.h>
#include <android/log.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "common/launcher_files.h"

#define JAVA(name) Java_com_cellenseres_lufia2recomp_GameActivity_##name

int Lufia2Main(int argc, char **argv);

static SDL_AtomicU32 s_buttons;
static SDL_AtomicInt s_turbo;
static SDL_AtomicInt s_menu_tap;

JNIEXPORT void JNICALL JAVA(nativeSetButtons)(JNIEnv *env, jclass cls, jint buttons) {
    (void)env; (void)cls;
    SDL_SetAtomicU32(&s_buttons, (Uint32)buttons);
}

JNIEXPORT void JNICALL JAVA(nativeSetTurbo)(JNIEnv *env, jclass cls, jboolean held) {
    (void)env; (void)cls;
    SDL_SetAtomicInt(&s_turbo, held ? 1 : 0);
}

JNIEXPORT void JNICALL JAVA(nativeMenuTap)(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    SDL_SetAtomicInt(&s_menu_tap, 1);
}

uint32_t Lufia2AndroidTouchButtons(void) {
    return SDL_GetAtomicU32(&s_buttons);
}

bool Lufia2AndroidTurboHeld(void) {
    return SDL_GetAtomicInt(&s_turbo) != 0;
}

bool Lufia2AndroidTakeMenuTap(void) {
    return SDL_SetAtomicInt(&s_menu_tap, 0) != 0;
}

void Lufia2AndroidSetGameRunning(bool running) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if (!env || !activity)
        return;
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID method = (*env)->GetMethodID(env, cls, "setGameRunning", "(Z)V");
    if (method)
        (*env)->CallVoidMethod(env, activity, method, (jboolean)running);
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
}

/* The launcher checks the file extension, which a content URI does not have. */
static bool DocumentName(const char *uri, char *name, size_t capacity) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    bool ok = false;
    if (!env || !activity)
        return false;
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID method = (*env)->GetMethodID(
        env, cls, "documentName", "(Ljava/lang/String;)Ljava/lang/String;");
    jstring text = method ? (*env)->NewStringUTF(env, uri) : NULL;
    if (text) {
        jstring result = (jstring)(*env)->CallObjectMethod(env, activity, method, text);
        if (!(*env)->ExceptionCheck(env) && result) {
            const char *chars = (*env)->GetStringUTFChars(env, result, NULL);
            if (chars) {
                ok = SDL_strlcpy(name, chars, capacity) < capacity && name[0];
                (*env)->ReleaseStringUTFChars(env, result, chars);
            }
            (*env)->DeleteLocalRef(env, result);
        }
        (*env)->DeleteLocalRef(env, text);
    }
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return ok;
}

static bool CopyDocument(const char *uri, const char *path) {
    enum { CHUNK = 256 * 1024 };
    SDL_IOStream *in = SDL_IOFromFile(uri, "rb");
    SDL_IOStream *out = in ? SDL_IOFromFile(path, "wb") : NULL;
    void *buffer = out ? SDL_malloc(CHUNK) : NULL;
    bool ok = buffer != NULL;
    while (ok) {
        const size_t count = SDL_ReadIO(in, buffer, CHUNK);
        if (!count) {
            ok = SDL_GetIOStatus(in) == SDL_IO_STATUS_EOF;
            break;
        }
        ok = SDL_WriteIO(out, buffer, count) == count;
    }
    SDL_free(buffer);
    if (in)
        SDL_CloseIO(in);
    if (out && !SDL_CloseIO(out))
        ok = false;
    if (!ok) {
        fprintf(stderr, "[import] could not copy the file: %s\n", SDL_GetError());
        remove(path);
    }
    return ok;
}

typedef struct {
    SDL_AtomicInt done;
    char uri[4096];
} PickResult;

static void SDLCALL FilePicked(void *context, const char *const *files, int filter) {
    PickResult *result = (PickResult *)context;
    (void)filter;
    if (files && files[0])
        SDL_strlcpy(result->uri, files[0], sizeof(result->uri));
    SDL_SetAtomicInt(&result->done, 1);
}

static int PickFile(const char *title, const char *const *patterns, int pattern_count,
                    char *out_path, size_t capacity) {
    /* Static, because the activity can go away while the picker is open. */
    static PickResult result;
    (void)title; (void)patterns; (void)pattern_count;

    SDL_SetAtomicInt(&result.done, 0);
    result.uri[0] = '\0';
    SDL_ShowOpenFileDialog(FilePicked, &result, NULL, NULL, 0, NULL, false);
    while (!SDL_GetAtomicInt(&result.done)) {
        SDL_PumpEvents();
        if (SDL_HasEvent(SDL_EVENT_QUIT))
            return 0;
        SDL_Delay(10);
    }
    if (!result.uri[0])
        return 0;

    char name[256];
    if (!DocumentName(result.uri, name, sizeof(name)))
        SDL_strlcpy(name, "import", sizeof(name));
    for (char *c = name; *c; ++c)
        if (*c == '/' || *c == '\\')
            *c = '_';
    const char *cache = SDL_GetAndroidCachePath();
    if (!cache || snprintf(out_path, capacity, "%s/import", cache) >= (int)capacity)
        return -1;
    mkdir(out_path, 0700);
    if (snprintf(out_path, capacity, "%s/import/%s", cache, name) >= (int)capacity)
        return -1;
    return CopyDocument(result.uri, out_path) ? 1 : 0;
}

static void *ForwardLog(void *context) {
    FILE *in = fdopen((int)(intptr_t)context, "r");
    FILE *file = fopen("log.txt", "w");
    char line[1024];
    while (in && fgets(line, sizeof(line), in)) {
        if (file) {
            fputs(line, file);
            fflush(file);
        }
        line[strcspn(line, "\n")] = '\0';
        __android_log_write(ANDROID_LOG_INFO, "Lufia2", line);
    }
    return NULL;
}

static void StartLog(void) {
    int ends[2];
    pthread_t thread;
    if (pipe(ends) != 0)
        return;
    if (pthread_create(&thread, NULL, ForwardLog, (void *)(intptr_t)ends[0]) != 0) {
        close(ends[0]);
        close(ends[1]);
        return;
    }
    pthread_detach(thread);
    dup2(ends[1], STDOUT_FILENO);
    dup2(ends[1], STDERR_FILENO);
    close(ends[1]);
    setvbuf(stdout, NULL, _IOLBF, 0);
    setvbuf(stderr, NULL, _IOLBF, 0);
}

SDL_DECLSPEC int SDL_main(int argc, char **argv) {
    const char *files = SDL_GetAndroidInternalStoragePath();
    char anchor[1024];
    if (!files || chdir(files) != 0)
        return 1;
    StartLog();

    /* The process runs from /system/bin. The runner keeps config, saves and
     * assets next to $APPIMAGE instead, so point it at the app's data. */
    snprintf(anchor, sizeof(anchor), "%s/lufia2", files);
    setenv("APPIMAGE", anchor, 1);

    launcher_set_android_open_file_picker(PickFile);
    const int status = Lufia2Main(argc, argv);
    Lufia2AndroidSetGameRunning(false);
    return status;
}
