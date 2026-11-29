#include "chm_session.h"
#include <dlfcn.h>
#include <pthread.h>
#include <string.h>

static int g_gles_state;

static void gles_open(void)
{
    if (g_gles_state) return;
    g_gles_state = 1;
    dlopen("libEGL.so", RTLD_NOW | RTLD_GLOBAL);
    dlopen("libGLESv3.so", RTLD_NOW | RTLD_GLOBAL);
    dlopen("libGLESv2.so", RTLD_NOW | RTLD_GLOBAL);
}

void *chm_gles_lookup(const char *name)
{
    if (!name || name[0] != '_') return NULL;
    const char *bare = name + 1;
    if (strncmp(bare, "gl", 2) && strncmp(bare, "egl", 3)) return NULL;
    gles_open();
    return dlsym(RTLD_DEFAULT, bare);
}