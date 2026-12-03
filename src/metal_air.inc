#ifndef CHM_METAL_AIR_INC
#define CHM_METAL_AIR_INC

#include <dlfcn.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef int (*chm_air_probe_fn)(const unsigned char *, size_t, char **);
typedef int (*chm_air_translate_fn)(const unsigned char *, size_t, const char *, const char *, char **, char **);
typedef void (*chm_air_free_fn)(char *);
typedef int (*chm_air_version_fn)(void);

typedef struct chm_air_api {
    void *handle;
    chm_air_probe_fn probe;
    chm_air_translate_fn translate;
    chm_air_free_fn release;
    chm_air_version_fn version;
    int ready;
} chm_air_api;

static chm_air_api g_air;

static int chm_air_init(void)
{
    if (g_air.ready) return 1;
    const char *names[] = {"libmetal2gl.so", "metal2gl", NULL};
    int i;
    for (i = 0; names[i]; i++) {
        void *h = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
        if (!h) continue;
        g_air.probe = (chm_air_probe_fn)dlsym(h, "m2g_probe");
        g_air.translate = (chm_air_translate_fn)dlsym(h, "m2g_translate");
        g_air.release = (chm_air_free_fn)dlsym(h, "m2g_free");
        g_air.version = (chm_air_version_fn)dlsym(h, "m2g_version");
        if (!g_air.probe || !g_air.translate || !g_air.release) {
            dlclose(h);
            memset(&g_air, 0, sizeof(g_air));
            continue;
        }
        g_air.handle = h;
        g_air.ready = 1;
        if (g_sess) {
            chm_session_log(g_sess, "metal2gl: air backend v%d loaded", g_air.version ? g_air.version() : 0);
        }
        return 1;
    }
    if (g_sess) chm_session_log(g_sess, "metal2gl: libmetal2gl.so not present");
    return 0;
}

static __attribute__((unused)) char *chm_air_probe_library(const void *bytes, size_t len)
{
    if (!chm_air_init()) return NULL;
    char *summary = NULL;
    if (g_air.probe((const unsigned char *)bytes, len, &summary) != 0) return NULL;
    return summary;
}

static __attribute__((unused)) char *chm_air_translate(const void *bytes, size_t len, const char *entry, const char *want, char **error)
{
    if (error) *error = NULL;
    if (!chm_air_init()) {
        if (error) *error = strdup("metal2gl backend unavailable");
        return NULL;
    }
    char *glsl = NULL;
    char *err = NULL;
    int rc = g_air.translate((const unsigned char *)bytes, len, entry, want, &glsl, &err);
    if (rc != 0) {
        if (error) *error = err ? strdup(err) : strdup("translate failed");
        if (err) g_air.release(err);
        if (glsl) g_air.release(glsl);
        return NULL;
    }
    if (err) g_air.release(err);
    return glsl;
}

static __attribute__((unused)) void chm_air_free(char *text)
{
    if (text && g_air.release) g_air.release(text);
}

#endif
