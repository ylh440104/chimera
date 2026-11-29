#include "chm_session.h"
#include <dlfcn.h>
#include <pthread.h>
#include <string.h>

static void *g_swift_handle;
static int g_swift_state;

static const char *g_swift_libraries[] = {
    "libc++_shared.so",
    "libswiftCore.so",
    "libswiftAndroid.so",
    "libswiftDispatch.so",
    "libdispatch.so",
    "libswift_Concurrency.so",
    "libswift_StringProcessing.so",
    "libswift_RegexParser.so",
    "libswiftSwiftOnoneSupport.so",
    "libFoundationEssentials.so",
    "libFoundationInternationalization.so",
    "libFoundationNetworking.so",
    "libFoundation.so",
    NULL
};

static void swift_open(void)
{
    if (g_swift_state) return;
    g_swift_state = 1;
    for (int i = 0; g_swift_libraries[i]; i++) {
        void *handle = dlopen(g_swift_libraries[i], RTLD_NOW | RTLD_GLOBAL);
        if (handle && !strcmp(g_swift_libraries[i], "libswiftCore.so")) g_swift_handle = handle;
    }
}

void *chm_swift_lookup(const char *name)
{
    if (!name || name[0] != '_' || !name[1]) return NULL;
    swift_open();
    if (!g_swift_handle) return NULL;
    void *symbol = dlsym(RTLD_DEFAULT, name + 1);
    if (symbol) return symbol;
    symbol = dlsym(RTLD_DEFAULT, name);
    return symbol;
}