#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "chm_session.h"
#include "chm_scene.h"
#include <ctype.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <semaphore.h>
#include <malloc.h>
#include <stdarg.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#if defined(__ANDROID__) && defined(__aarch64__)
extern void chm_darwin_setjmp(void);
extern void chm_darwin_fast_setjmp(void);
extern void chm_darwin_longjmp(void);
_Static_assert(sizeof(sigset_t) == 8, "Unexpected arm64 signal mask size");

void chm_darwin_save_mask(unsigned char *state)
{
    sigset_t mask;
    int saved = pthread_sigmask(SIG_SETMASK, NULL, &mask) == 0;
    if (saved) memcpy(state + 168, &mask, sizeof(mask));
    memcpy(state + 176, &saved, sizeof(saved));
}

void chm_darwin_restore_mask(const unsigned char *state)
{
    sigset_t mask;
    memcpy(&mask, state + 168, sizeof(mask));
    pthread_sigmask(SIG_SETMASK, &mask, NULL);
}
#endif

#include "mach_port.inc"
#include "audio_queue.inc"
#include "audio_unit.inc"
#include "commoncrypto.inc"
#include "securetransport.inc"

static uint64_t g_task_self;
static uint64_t g_stack_guard;
uint64_t g_stdout_obj;
static uint64_t g_stdin_obj;
static unsigned char g_in6_any[16];
static double g_size_zero[2];
static char g_empty_vtable[64];
static char g_ehtype_id[32];
static unsigned char g_in6_loopback[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
static uint32_t g_vm_page_size = 16384;
static uint32_t g_vm_page_mask = 16383;
static uint64_t g_ndr_record;
static uint64_t g_fenv_default = UINT64_C(0xffffffffffffffff);
static uint32_t g_rune_locale[264];
static uint64_t g_dst_read;
static uint64_t g_dst_write;
static uint64_t g_dst_timer;
static uint64_t g_dst_vnode;
uint64_t g_stderr_obj;
static uint64_t g_environ_ptr;
static uint64_t g_empty_array;
static uint64_t g_empty_dictionary;
static uint64_t g_ca_filter_nearest;
static uint64_t g_cf_allocator;
static uint64_t g_cf_boolean_true;
static uint64_t g_iomaster_port;
static uint64_t g_dispatch_main_q_alias;
static uint64_t g_ehtype_nsexception;
static uint64_t g_ksec[10];
static uint64_t g_gcnote[4];
static uint64_t g_avcat[3];

static void *av_category(int index)
{
    static const char *names[3] = {"AVAudioSessionCategoryPlayAndRecord", "AVAudioSessionCategorySoloAmbient", "AVAudioSessionCategoryPlayback"};
    if (index < 0 || index > 2) return NULL;
    if (!g_avcat[index]) {
        void *value = chm_foundation_string(names[index]);
        if (!value) return NULL;
        g_avcat[index] = (uint64_t)(uintptr_t)value;
    }
    return &g_avcat[index];
}
static uint64_t g_edge_zero[4];
static uint64_t g_af_key;

static const double g_rect_zero[4];

static long cf_zero_l(void)
{
    return 0;
}

static int cf_fail_int(void)
{
    return -1;
}

typedef struct { double x, y, w, h; } cg_rect;

#include "coregraphics.inc"

static void *cf_retain(void *object)
{
    if (!object) return NULL;
    return cg_find(object, 0) ? cg_retain(object) : chm_objc_send0(object, "retain");
}

static void cf_release(void *object)
{
    if (cg_find(object, 0)) cg_release(object);
    else if (object) chm_objc_send0(object, "release");
}
typedef struct { double x, y; } cg_point;
typedef struct { double a, b, c, d, tx, ty; } cg_transform;

_Static_assert(sizeof(cg_rect) == 32 && sizeof(cg_point) == 16 && sizeof(cg_transform) == 48,
               "64-bit CoreGraphics geometry required");

static const cg_point g_point_zero;
static const cg_rect g_rect_null = {INFINITY, INFINITY, 0, 0};
static const cg_transform g_transform_identity = {1, 0, 0, 1, 0, 0};

static int cg_rect_is_null(cg_rect r)
{
    return r.x == INFINITY || r.y == INFINITY;
}

static double CGRectGetWidth_impl(cg_rect r)
{
    return fabs(r.w);
}

static double CGRectGetHeight_impl(cg_rect r)
{
    return fabs(r.h);
}

static cg_rect CGRectOffset_impl(cg_rect r, double dx, double dy)
{
    if (cg_rect_is_null(r)) return g_rect_null;
    r.x += dx;
    r.y += dy;
    return r;
}

static _Bool CGRectEqualToRect_impl(cg_rect a, cg_rect b)
{
    if (cg_rect_is_null(a) && cg_rect_is_null(b)) return 1;
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static cg_transform CGAffineTransformScale_impl(cg_transform t, double sx, double sy)
{
    t.a *= sx;
    t.b *= sx;
    t.c *= sy;
    t.d *= sy;
    return t;
}

static int CGRectContainsPoint_impl(cg_rect r, cg_point p)
{
    double left = r.w < 0 ? r.x + r.w : r.x;
    double top = r.h < 0 ? r.y + r.h : r.y;
    double right = r.w < 0 ? r.x : r.x + r.w;
    double bottom = r.h < 0 ? r.y : r.y + r.h;
    return p.x >= left && p.x < right && p.y >= top && p.y < bottom;
}

static double CGRectGetMaxX_impl(cg_rect r)
{
    return r.w < 0 ? r.x : r.x + r.w;
}

static double CGRectGetMaxY_impl(cg_rect r)
{
    return r.h < 0 ? r.y : r.y + r.h;
}

static void *CFCopyHomeDirectoryURLForUser_impl(void)
{
    return NULL;
}

static void *CFCopySystemVersionDictionary_impl(void)
{
    return NULL;
}

static void *CFDataGetBytePtr_impl(void *data)
{
    (void)data;
    return NULL;
}

static int64_t CFDataGetLength_impl(void *data)
{
    (void)data;
    return 0;
}

static long CFDictionaryGetCount_impl(void *dict)
{
    (void)dict;
    return 0;
}

static void CFDictionaryGetKeysAndValues_impl(void *dict, void *keys, void *values)
{
    (void)dict;
    (void)keys;
    (void)values;
}

static void *CFDictionaryGetValue_impl(void *dict, void *key)
{
    (void)dict;
    (void)key;
    return NULL;
}

static void *CFPreferencesCopyAppValue_impl(void)
{
    return NULL;
}

static void *CFStringCreateWithBytes_impl(void)
{
    return NULL;
}

static void *CFStringCapitalize_impl(void *s)
{
    return s;
}

static int64_t CFStringGetMaximumSizeForEncoding_impl(void)
{
    return 0;
}

static void *CFURLCopyPath_impl(void *url)
{
    (void)url;
    return NULL;
}

static void *CFURLCreateCopyAppendingPathComponent_impl(void)
{
    return NULL;
}

static int SecItemAdd_impl(void)
{
    return -25300;
}

static int SecItemCopyMatching_impl(void)
{
    return -25300;
}

static int SecItemDelete_impl(void)
{
    return -25300;
}

static void *SecTaskCreateFromSelf_impl(void)
{
    return NULL;
}

static void *SecTaskCopyValueForEntitlement_impl(void)
{
    return NULL;
}

static int IOObjectRelease_impl(void *obj)
{
    (void)obj;
    return -1;
}

static void *IORegistryEntryCreateCFProperty_impl(void)
{
    return NULL;
}

static void *IORegistryEntryFromPath_impl(void)
{
    return NULL;
}

static void objc_note(const char *what)
{
    (void)what;
}

static void class_setSuperclass_impl(void *cls, void *super)
{
    (void)cls;
    (void)super;
    objc_note("class_setSuperclass");
}

static void objc_setProperty_impl(void *self, const char *sel, void *value, long offset)
{
    (void)sel;
    if (self && offset >= 0) *(void **)((char *)self + offset) = value;
}

static void objc_setProperty_copy_impl(void *self, const char *sel, void *value, long offset)
{
    if (!self || offset < 0) return;
    void *old = *(void **)((char *)self + offset);
    void *copy = chm_is_block(value) ? chm_block_copy(value) : value ? chm_objc_send0(value, "copy") : NULL;
    objc_setProperty_impl(self, sel, copy, offset);
    if (chm_is_block(old)) chm_block_release(old);
}

static void objc_copyStruct_impl(void *dst, const void *src, long size, int atomic, int hasStrong)
{
    (void)atomic;
    (void)hasStrong;
    if (dst && src && size > 0)
        memcpy(dst, src, (size_t)size);
}

static void *objc_initWeak_impl(void *slot, void *obj)
{
    if (slot)
        *(void **)slot = obj;
    return obj;
}

static void *objc_loadWeakRetained_impl(void *slot)
{
    return slot ? *(void **)slot : NULL;
}

static void objc_destroyWeak_impl(void *slot)
{
    if (slot)
        *(void **)slot = NULL;
}

static void *objc_storeWeak_impl(void *slot, void *obj)
{
    if (slot)
        *(void **)slot = obj;
    return obj;
}

static void objc_enumerationMutation_impl(void *obj)
{
    (void)obj;
}

static void *objc_getProperty_impl(void *self, const char *sel, long offset, int atomic)
{
    (void)sel;
    (void)atomic;
    if (!self)
        return NULL;
    return *(void **)((uint8_t *)self + offset);
}

static void *objc_begin_catch_impl(void *exc)
{
    return exc;
}

static void objc_end_catch_impl(void)
{
}

static void *objc_exception_throw_impl(void *exc)
{
    return exc;
}

#include "sha1.inc"

static double CACurrentMediaTime_impl(void)
{
    struct timespec now;
    return clock_gettime(CLOCK_MONOTONIC, &now) ? 0.0 : (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

typedef struct {
    const char *name;
    void *addr;
} fw_entry;

static void *string_const(const char *text)
{
    return chm_foundation_string(text);
}

static void *NSLog_impl(const char *fmt, ...)
{
    (void)fmt;
    return NULL;
}

static void NSSetUncaughtExceptionHandler_impl(void *handler)
{
    (void)handler;
}

static void *NSSearchPathForDirectoriesInDomains_impl(unsigned long dir, unsigned long mask, signed char expand)
{
    return chm_foundation_search_paths(dir, mask, expand);
}

static void *NSUserName_impl(void)
{
    return string_const("mobile");
}

static void *NSHomeDirectory_impl(void)
{
    return chm_foundation_home_directory();
}

static void *NSTemporaryDirectory_impl(void)
{
    return string_const("/var/mobile/tmp/");
}

static void *NSStringFromClass_impl(void *cls)
{
    const char *name = chm_objc_class_name(cls);
    return name ? string_const(name) : NULL;
}

static void *NSStringFromSelector_impl(const char *sel)
{
    return string_const(sel ? sel : "");
}

static void *NSClassFromString_impl(void *name)
{
    return name ? chm_objc_get_class(chm_foundation_cstr(name)) : NULL;
}

static void *NSSelectorFromString_impl(void *name)
{
    if (!name) return NULL;
    void *(*register_name)(const char *) = chm_objc_session_lookup(NULL, "_sel_registerName");
    return register_name ? register_name(chm_foundation_cstr(name)) : NULL;
}

static void *NSStringFromUIEdgeInsets_impl(void)
{
    return string_const("{0, 0, 0, 0}");
}

static void *UIEdgeInsetsFromString_impl(const char *s)
{
    (void)s;
    return NULL;
}

static void UIGraphicsBeginImageContextWithOptions_impl(void)
{
}

static void UIGraphicsEndImageContext_impl(void)
{
}

static void *UIGraphicsGetImageFromCurrentImageContext_impl(void)
{
    return NULL;
}


static int UIApplicationMain_impl(int argc, char **argv, void *principal, void *delegate)
{
    chm_session *session = chm_foundation_session();
    if (session)
        chm_session_log(session, "ui: UIApplicationMain impl argc=%d delegate=%p", argc, delegate);
    return chm_ui_main(argc, argv, principal, delegate);
}

static void *CAFrameRateRangeMake_impl(void)
{
    return NULL;
}

static void *objc_copyWeak_impl(void *dst, void *src)
{
    if (dst)
        *(void **)dst = src ? *(void **)src : NULL;
    return dst;
}

static void *metal_default_device(void)
{
    return chm_metal_default_device();
}

static void *metal_copy_devices(void)
{
    return chm_metal_copy_devices();
}

static int chm_cond_timedwait_relative(pthread_cond_t *cond, pthread_mutex_t *mutex,
                                       const struct timespec *relative)
{
    struct timespec absolute;
    int rc;
    unsigned depth = chm_guest_suspend();
    if (!relative) {
        rc = pthread_cond_wait(cond, mutex);
        chm_guest_resume(depth);
        return rc;
    }
    clock_gettime(CLOCK_REALTIME, &absolute);
    absolute.tv_sec += relative->tv_sec;
    absolute.tv_nsec += relative->tv_nsec;
    if (absolute.tv_nsec >= 1000000000L) {
        absolute.tv_sec += 1;
        absolute.tv_nsec -= 1000000000L;
    }
    rc = pthread_cond_timedwait(cond, mutex, &absolute);
    chm_guest_resume(depth);
    return rc;
}

static uint64_t chm_absolute_time(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static int chm_timebase_info(void *info)
{
    uint32_t *fields = info;
    if (!fields) return 1;
    fields[0] = 1;
    fields[1] = 1;
    return 0;
}

static unsigned chm_host_self(void)
{
    return 1;
}

static unsigned chm_thread_self(void)
{
    return (unsigned)pthread_self();
}

static void *objc_getProtocol_impl(const char *name)
{
    static char protocol_token;
    (void)name;
    return &protocol_token;
}

static void *object_get_indexed_ivars_impl(void *object)
{
    return object ? (char *)object + 16 : NULL;
}

static void chm_memset_pattern16(void *destination, const void *pattern, size_t length)
{
    unsigned char *out = destination;
    for (size_t i = 0; i < length; i++) out[i] = ((const unsigned char *)pattern)[i % 16];
}

static size_t chm_strlcpy(char *destination, const char *source, size_t capacity)
{
    size_t length = strlen(source);
    if (capacity) {
        size_t copy = length + 1 < capacity ? length + 1 : capacity;
        memcpy(destination, source, copy);
        destination[copy - 1] = 0;
    }
    return length;
}

static int chm_lower(int character) { return tolower(character); }
#include "darwin_misc.inc"
#include "platform_bridge.inc"
static int chm_upper(int character) { return toupper(character); }

static int chm_atomic_pointer_ok(const void *pointer)
{
    uintptr_t address = (uintptr_t)pointer;

    /* Guest objects live in mapped images, the sandbox heap or the stack; all
       of them sit far above the low placeholder values Darwin never sees. */
    return address >= UINT64_C(0x100000000);
}

/* Darwin spells these as OSAtomicAdd32(amount, address): the amount comes
   first.  Keeping that order matters, Unity passes the object field address
   and a counter, and a swapped signature corrupts both. */
static int32_t chm_atomic_add32(int32_t amount, int32_t *value)
{
    if (!chm_atomic_pointer_ok(value)) {
        chm_session *session = chm_foundation_session();
        if (session)
            chm_session_log(session, "atomic32 on invalid pointer 0x%llx amount 0x%x from lr 0x%llx",
                            (unsigned long long)(uintptr_t)value, (unsigned)amount,
                            (unsigned long long)(uintptr_t)__builtin_return_address(0));
        return 0;
    }
    return __atomic_fetch_add(value, amount, __ATOMIC_SEQ_CST) + amount;
}

static int64_t chm_atomic_add64(int64_t amount, int64_t *value)
{
    if (!chm_atomic_pointer_ok(value)) {
        chm_session *session = chm_foundation_session();
        if (session)
            chm_session_log(session, "atomic64 on invalid pointer 0x%llx amount 0x%llx from lr 0x%llx",
                            (unsigned long long)(uintptr_t)value, (unsigned long long)amount,
                            (unsigned long long)(uintptr_t)__builtin_return_address(0));
        return 0;
    }
    return __atomic_fetch_add(value, amount, __ATOMIC_SEQ_CST) + amount;
}

static signed char chm_atomic_cas32(int32_t expected, int32_t desired, int32_t *value)
{
    if (!chm_atomic_pointer_ok(value))
        return 0;
    return __atomic_compare_exchange_n(value, &expected, desired, 0,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static signed char chm_atomic_cas_ptr(void *expected, void *desired, void **value)
{
    if (!chm_atomic_pointer_ok(value))
        return 0;
    return __atomic_compare_exchange_n(value, &expected, desired, 0,
                                       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

static void chm_memory_barrier(void)
{
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

static void chm_spin_lock(int32_t *lock)
{
    while (__atomic_exchange_n(lock, 1, __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(lock, __ATOMIC_RELAXED)) { }
    }
}

static void chm_spin_unlock(int32_t *lock)
{
    __atomic_store_n(lock, 0, __ATOMIC_RELEASE);
}

static char g_program_name[256];
static void *chm_getprogname_impl(void)
{
    return g_program_name[0] ? g_program_name : (void *)"chimera";
}

static int chm_pthread_atfork_impl(void (*prepare)(void), void (*parent)(void), void (*child)(void))
{
    return pthread_atfork(prepare, parent, child);
}

void chm_frameworks_set_program_name(const char *path)
{
    const char *base = path ? strrchr(path, '/') : NULL;
    base = base ? base + 1 : (path ? path : "chimera");
    snprintf(g_program_name, sizeof(g_program_name), "%s", base);
}

static const fw_entry g_fw[] = {
    { "_CFCopyHomeDirectoryURLForUser", (void *)CFCopyHomeDirectoryURLForUser_impl },
    { "_CFCopySystemVersionDictionary", (void *)CFCopySystemVersionDictionary_impl },
    { "__CFCopySystemVersionDictionary", (void *)CFCopySystemVersionDictionary_impl },
    { "_CFDataGetBytePtr", (void *)CFDataGetBytePtr_impl },
    { "_CFDataGetLength", (void *)CFDataGetLength_impl },
    { "_CFDictionaryGetCount", (void *)CFDictionaryGetCount_impl },
    { "_CFDictionaryGetKeysAndValues", (void *)CFDictionaryGetKeysAndValues_impl },
    { "_CFDictionaryGetValue", (void *)CFDictionaryGetValue_impl },
    { "_CFPreferencesCopyAppValue", (void *)CFPreferencesCopyAppValue_impl },
    { "_CFStringCreateWithBytes", (void *)CFStringCreateWithBytes_impl },
    { "_CFStringCapitalize", (void *)CFStringCapitalize_impl },
    { "_CFStringGetMaximumSizeForEncoding", (void *)CFStringGetMaximumSizeForEncoding_impl },
    { "_CFURLCopyPath", (void *)CFURLCopyPath_impl },
    { "_CFURLCreateCopyAppendingPathComponent", (void *)CFURLCreateCopyAppendingPathComponent_impl },
    { "_CFRelease", (void *)cf_release },
    { "_CFRetain", (void *)cf_retain },
    { "_CFEqual", (void *)cf_fail_int },
    { "_CFHash", (void *)cf_zero_l },
    { "_CGColorGetAlpha", CGColorGetAlpha_impl },
    { "_CGColorGetComponents", CGColorGetComponents_impl },
    { "_CGColorGetNumberOfComponents", CGColorGetNumberOfComponents_impl },
    { "_CGColorCreate", CGColorCreate_impl },
    { "_CGColorRetain", cg_retain },
    { "_CGColorRelease", cg_release },
    { "_CGColorSpaceCreateDeviceRGB", CGColorSpaceCreateDeviceRGB_impl },
    { "_CGColorSpaceCreateDeviceGray", CGColorSpaceCreateDeviceGray_impl },
    { "_CGColorSpaceGetModel", CGColorSpaceGetModel_impl },
    { "_CGColorSpaceGetNumberOfComponents", CGColorSpaceGetNumberOfComponents_impl },
    { "_CGColorSpaceRetain", cg_retain },
    { "_CGColorSpaceRelease", cg_release },
    { "_CGDataProviderCreateWithData", CGDataProviderCreateWithData_impl },
    { "_CGDataProviderCreateWithCFData", CGDataProviderCreateWithCFData_impl },
    { "_CGDataProviderCreateDirect", CGDataProviderCreateDirect_impl },
    { "_CGDataProviderCopyData", CGDataProviderCopyData_impl },
    { "_CGDataProviderRetain", cg_retain },
    { "_CGDataProviderRelease", cg_release },
    { "_CGImageCreate", chm_cg_image_create_entry },
    { "_CGImageCreateCopy", CGImageCreateCopy_impl },
    { "_CGImageCreateWithPNGDataProvider", CGImageCreateWithPNGDataProvider_impl },
    { "_CGImageCreateWithJPEGDataProvider", CGImageCreateWithJPEGDataProvider_impl },
    { "_CGImageGetWidth", cg_width },
    { "_CGImageGetHeight", cg_height },
    { "_CGImageGetBitsPerComponent", cg_bits_component },
    { "_CGImageGetBitsPerPixel", cg_bits_pixel },
    { "_CGImageGetBytesPerRow", cg_stride },
    { "_CGImageGetBitmapInfo", cg_bitmap_info },
    { "_CGImageGetAlphaInfo", cg_alpha_info },
    { "_CGImageGetColorSpace", cg_color_space },
    { "_CGImageGetShouldInterpolate", CGImageGetShouldInterpolate_impl },
    { "_CGImageGetRenderingIntent", CGImageGetRenderingIntent_impl },
    { "_CGImageRetain", cg_retain },
    { "_CGImageRelease", cg_release },
    { "_CGBitmapContextCreate", CGBitmapContextCreate_impl },
    { "_CGBitmapContextCreateWithData", CGBitmapContextCreateWithData_impl },
    { "_CGBitmapContextCreateImage", CGBitmapContextCreateImage_impl },
    { "_CGBitmapContextGetData", CGBitmapContextGetData_impl },
    { "_CGBitmapContextGetWidth", cg_width },
    { "_CGBitmapContextGetHeight", cg_height },
    { "_CGBitmapContextGetBitsPerComponent", cg_bits_component },
    { "_CGBitmapContextGetBitsPerPixel", cg_bits_pixel },
    { "_CGBitmapContextGetBytesPerRow", cg_stride },
    { "_CGBitmapContextGetBitmapInfo", cg_bitmap_info },
    { "_CGBitmapContextGetAlphaInfo", cg_alpha_info },
    { "_CGBitmapContextGetColorSpace", cg_color_space },
    { "_CGContextDrawImage", CGContextDrawImage_impl },
    { "_CCCrypt", (void *)CCCrypt_impl },
    { "_CCHmac", (void *)CCHmac_impl },
    { "_CC_MD4", (void *)CC_MD4_impl },
    { "_CC_MD5", (void *)CC_MD5_impl },
    { "_CC_MD5_Init", (void *)CC_MD5_Init_impl },
    { "_CC_MD5_Update", (void *)CC_MD5_Update_impl },
    { "_CC_MD5_Final", (void *)CC_MD5_Final_impl },
    { "_CC_SHA1_Init", (void *)CC_SHA1_Init_impl },
    { "_CC_SHA1_Update", (void *)CC_SHA1_Update_impl },
    { "_CC_SHA1_Final", (void *)CC_SHA1_Final_impl },
    { "_CC_SHA224", (void *)CC_SHA224_impl },
    { "_CC_SHA256", (void *)CC_SHA256_impl },
    { "_CC_SHA384", (void *)CC_SHA384_impl },
    { "_CC_SHA512", (void *)CC_SHA512_impl },
    { "_CFHostCreateWithName", (void *)CFHostCreateWithName_impl },
    { "_CFHostStartInfoResolution", (void *)CFHostStartInfoResolution_impl },
    { "_CFHostSetClient", (void *)CFHostSetClient_impl },
    { "_CFHostScheduleWithRunLoop", (void *)CFHostScheduleWithRunLoop_impl },
    { "_CFHostUnscheduleFromRunLoop", (void *)CFHostUnscheduleFromRunLoop_impl },
    { "_CFMakeCollectable", (void *)CFMakeCollectable_impl },
    { "_AudioComponentFindNext", (void *)AudioComponentFindNext_impl },
    { "_AudioComponentInstanceNew", (void *)AudioComponentInstanceNew_impl },
    { "_AudioComponentInstanceDispose", (void *)AudioComponentInstanceDispose_impl },
    { "_AudioUnitInitialize", (void *)AudioUnitInitialize_impl },
    { "_AudioUnitUninitialize", (void *)AudioUnitUninitialize_impl },
    { "_AudioUnitSetProperty", (void *)AudioUnitSetProperty_impl },
    { "_AudioUnitGetProperty", (void *)AudioUnitGetProperty_impl },
    { "_AudioUnitRender", (void *)AudioUnitRender_impl },
    { "_AudioOutputUnitStart", (void *)AudioOutputUnitStart_impl },
    { "_AudioOutputUnitStop", (void *)AudioOutputUnitStop_impl },
    { "_AUGraphStop", (void *)AUGraphStop_impl },
    { "_AUGraphClose", (void *)AUGraphClose_impl },
    { "_DisposeAUGraph", (void *)AUGraphClose_impl },
    { "_AudioFileOpenWithCallbacks", (void *)AudioFileOpenWithCallbacks_impl },
    { "_AudioFileClose", (void *)AudioFileClose_impl },
    { "_AudioFileGetPropertyInfo", (void *)AudioFileGetPropertyInfo_impl },
    { "_AudioFileGetProperty", (void *)AudioFileGetProperty_impl },
    { "_AudioFileReadPacketData", (void *)AudioFileReadPacketData_impl },
    { "_AudioQueueNewOutput", (void *)AudioQueueNewOutput_impl },
    { "_AudioQueueAllocateBuffer", (void *)AudioQueueAllocateBuffer_impl },
    { "_AudioQueueAllocateBufferWithPacketDescriptions", (void *)AudioQueueAllocateBuffer_impl },
    { "_AudioQueueEnqueueBuffer", (void *)AudioQueueEnqueueBuffer_impl },
    { "_AudioQueueEnqueueBufferWithParameters", (void *)AudioQueueEnqueueBuffer_impl },
    { "_AudioQueueStart", (void *)AudioQueueStart_impl },
    { "_AudioQueueStop", (void *)AudioQueueStop_impl },
    { "_AudioQueueFlush", (void *)AudioQueueFlush_impl },
    { "_AudioQueueDispose", (void *)AudioQueueDispose_impl },
    { "_AudioQueueSetProperty", (void *)AudioQueueSetProperty_impl },
    { "_AudioQueueGetCurrentTime", (void *)AudioQueueGetCurrentTime_impl },
    { "_AudioQueueOfflineRender", (void *)AudioQueueOfflineRender_impl },
    { "_CGContextFillPath", (void *)CGContextFillPath_impl },
    { "_CGContextStrokePath", (void *)CGContextStrokePath_impl },
    { "_CGContextAddLineToPoint", (void *)CGContextAddLineToPoint_impl },
    { "_CGContextBeginPath", (void *)CGContextBeginPath_impl },
    { "_CGContextSetRGBFillColor", (void *)CGContextSetRGBFillColor_impl },
    { "_CGContextSetRGBStrokeColor", (void *)CGContextSetRGBStrokeColor_impl },
    { "_CGContextSetGrayFillColor", (void *)CGContextSetGrayFillColor_impl },
    { "_CGContextSetLineWidth", (void *)CGContextSetLineWidth_impl },
    { "_CGContextMoveToPoint", (void *)CGContextMoveToPoint_impl },
    { "_CGContextAddArc", (void *)CGContextAddArc_impl },
    { "_CGContextFillEllipseInRect", (void *)CGContextFillEllipseInRect_impl },
    { "_CGContextStrokeEllipseInRect", (void *)CGContextStrokeEllipseInRect_impl },
    { "_CGContextDrawRadialGradient", (void *)CGContextDrawRadialGradient_impl },
    { "_CGGradientCreateWithColorComponents", (void *)CGGradientCreateWithColorComponents_impl },
    { "_CGGradientRelease", (void *)CGGradientRelease_impl },
    { "_CGContextRetain", cg_retain },
    { "_CGContextRelease", cg_release },
    { "_CGRectContainsPoint", (void *)CGRectContainsPoint_impl },
    { "_CGRectGetMaxX", (void *)CGRectGetMaxX_impl },
    { "_CGRectGetMaxY", (void *)CGRectGetMaxY_impl },
    { "_CGRectGetWidth", (void *)CGRectGetWidth_impl },
    { "_CGRectGetHeight", (void *)CGRectGetHeight_impl },
    { "_CGRectOffset", (void *)CGRectOffset_impl },
    { "_CGRectEqualToRect", (void *)CGRectEqualToRect_impl },
    { "_CGAffineTransformScale", (void *)CGAffineTransformScale_impl },
    { "_CGRectZero", (void *)g_rect_zero },
    { "_SecItemAdd", (void *)SecItemAdd_impl },
    { "_SecItemCopyMatching", (void *)SecItemCopyMatching_impl },
    { "_SecItemDelete", (void *)SecItemDelete_impl },
    { "_SecTaskCreateFromSelf", (void *)SecTaskCreateFromSelf_impl },
    { "_SecTaskCopyValueForEntitlement", (void *)SecTaskCopyValueForEntitlement_impl },
    { "_IOObjectRelease", (void *)IOObjectRelease_impl },
    { "_IORegistryEntryCreateCFProperty", (void *)IORegistryEntryCreateCFProperty_impl },
    { "_IORegistryEntryFromPath", (void *)IORegistryEntryFromPath_impl },
    { "_CC_SHA1", (void *)CC_SHA1_impl },
    { "_CACurrentMediaTime", (void *)CACurrentMediaTime_impl },
    { "_class_setSuperclass", (void *)class_setSuperclass_impl },
    { "_objc_setProperty_atomic", (void *)objc_setProperty_impl },
    { "_objc_setProperty_nonatomic", (void *)objc_setProperty_impl },
    { "_objc_setProperty_nonatomic_copy", (void *)objc_setProperty_copy_impl },
    { "_objc_setProperty_atomic_copy", (void *)objc_setProperty_copy_impl },
    { "_objc_copyStruct", (void *)objc_copyStruct_impl },
    { "_objc_initWeak", (void *)objc_initWeak_impl },
    { "_objc_loadWeakRetained", (void *)objc_loadWeakRetained_impl },
    { "_objc_destroyWeak", (void *)objc_destroyWeak_impl },
    { "_objc_storeWeak", (void *)objc_storeWeak_impl },
    { "_objc_enumerationMutation", (void *)objc_enumerationMutation_impl },
    { "_objc_getProperty", (void *)objc_getProperty_impl },
    { "_objc_begin_catch", (void *)objc_begin_catch_impl },
    { "_objc_end_catch", (void *)objc_end_catch_impl },
    { "_objc_exception_throw", (void *)objc_exception_throw_impl },
    { "_objc_copyWeak", (void *)objc_copyWeak_impl },
    { "_NSLog", (void *)NSLog_impl },
    { "_NSSetUncaughtExceptionHandler", (void *)NSSetUncaughtExceptionHandler_impl },
    { "_MTLCreateSystemDefaultDevice", (void *)metal_default_device },
    { "_MTLCopyAllDevices", (void *)metal_copy_devices },
    { "_NSSearchPathForDirectoriesInDomains", (void *)NSSearchPathForDirectoriesInDomains_impl },
    { "_NSUserName", (void *)NSUserName_impl },
    { "_NSHomeDirectory", (void *)NSHomeDirectory_impl },
    { "_NSTemporaryDirectory", (void *)NSTemporaryDirectory_impl },
    { "_NSStringFromClass", (void *)NSStringFromClass_impl },
    { "_NSStringFromSelector", (void *)NSStringFromSelector_impl },
    { "_NSClassFromString", (void *)NSClassFromString_impl },
    { "_NSSelectorFromString", (void *)NSSelectorFromString_impl },
    { "_NSStringFromUIEdgeInsets", (void *)NSStringFromUIEdgeInsets_impl },
    { "_UIEdgeInsetsFromString", (void *)UIEdgeInsetsFromString_impl },
    { "_UIGraphicsBeginImageContextWithOptions", (void *)UIGraphicsBeginImageContextWithOptions_impl },
    { "_UIGraphicsEndImageContext", (void *)UIGraphicsEndImageContext_impl },
    { "_UIGraphicsGetImageFromCurrentImageContext", (void *)UIGraphicsGetImageFromCurrentImageContext_impl },
    { "_UIApplicationMain", (void *)UIApplicationMain_impl },
    { "_CAFrameRateRangeMake", (void *)CAFrameRateRangeMake_impl },
    { "_AFNetworkingOperationFailingURLResponseDataErrorKey", &g_af_key },
    { "_pthread_cond_timedwait_relative_np", (void *)chm_cond_timedwait_relative },
    { "_mach_absolute_time", (void *)chm_absolute_time },
    { "_mach_timebase_info", (void *)chm_timebase_info },
    { "_mach_host_self", (void *)chm_host_self },
    { "_mach_thread_self", (void *)chm_thread_self },
    { "_memset_pattern16", (void *)chm_memset_pattern16 },
    { "_strlcpy", (void *)chm_strlcpy },
    { "__tolower", (void *)chm_lower },
    { "__toupper", (void *)chm_upper },
    { "_OSAtomicAdd32", (void *)chm_atomic_add32 },
    { "_OSAtomicAdd32Barrier", (void *)chm_atomic_add32 },
    { "_OSAtomicAdd64", (void *)chm_atomic_add64 },
    { "_OSAtomicAdd64Barrier", (void *)chm_atomic_add64 },
    { "_OSAtomicCompareAndSwap32", (void *)chm_atomic_cas32 },
    { "_OSAtomicCompareAndSwap32Barrier", (void *)chm_atomic_cas32 },
    { "_OSAtomicCompareAndSwapPtrBarrier", (void *)chm_atomic_cas_ptr },
    { "_OSMemoryBarrier", (void *)chm_memory_barrier },
    { "_OSSpinLockLock", (void *)chm_spin_lock },
    { "_OSSpinLockUnlock", (void *)chm_spin_unlock },
    { "_malloc_size", (void *)chm_malloc_size },
    { "_arc4random_uniform", (void *)chm_arc4random_uniform },
    { "_exp10", (void *)chm_exp10 },
    { "_exp10f", (void *)chm_exp10f },
    { "_sincos_stret", (void *)chm_sincos_stret },
    { "_sincosf_stret", (void *)chm_sincosf_stret },
    { "___maskrune", (void *)chm_maskrune },
    { "___snprintf_chk", (void *)chm_snprintf_chk },
    { "___vsnprintf_chk", (void *)chm_vsnprintf_chk },
    { "___strlcpy_chk", (void *)chm_strlcpy_chk },
    { "_semaphore_create", (void *)chm_semaphore_create },
    { "_semaphore_destroy", (void *)chm_semaphore_destroy },
    { "_semaphore_signal", (void *)chm_semaphore_signal },
    { "_semaphore_wait", (void *)chm_semaphore_wait },
    { "_pthread_from_mach_thread_np", (void *)chm_pthread_from_mach_thread },
    { "_pthread_get_stackaddr_np", (void *)chm_pthread_stack_address },
    { "_pthread_threadid_np", (void *)chm_pthread_threadid },
    { "_clock_gettime_nsec_np", (void *)chm_clock_gettime_nsec_np },
    { "_vm_allocate", (void *)chm_vm_allocate },
    { "_vm_deallocate", (void *)chm_vm_deallocate },
    { "_vm_map", (void *)chm_vm_map },
    { "_vm_read_overwrite", (void *)chm_vm_read_overwrite },
    { "_host_page_size", (void *)chm_host_page_size },
    { "_host_info", (void *)chm_host_info },
    { "_host_statistics", (void *)chm_host_statistics },
    { "_task_threads", (void *)chm_task_threads },
    { "_task_get_exception_ports", (void *)chm_task_exception_ports },
    { "_task_swap_exception_ports", (void *)chm_task_exception_ports },
    { "_thread_get_state", (void *)chm_thread_failure },
    { "_thread_info", (void *)chm_thread_failure },
    { "_thread_get_exception_ports", (void *)chm_task_exception_ports },
    { "_thread_swap_exception_ports", (void *)chm_task_exception_ports },
    { "_thread_resume", (void *)chm_thread_resume },
    { "_thread_suspend", (void *)chm_thread_suspend },
    { "_CGAffineTransformConcat", (void *)chm_affine_concat },
    { "_CGAffineTransformInvert", (void *)chm_affine_invert },
    { "_CGAffineTransformMakeRotation", (void *)chm_affine_make_rotation },
    { "_CGAffineTransformMakeScale", (void *)chm_affine_make_scale },
    { "_CGRectGetMinX", (void *)chm_rect_min_x },
    { "_CGRectGetMinY", (void *)chm_rect_min_y },
    { "_CGRectInset", (void *)chm_rect_inset },
    { "_CGRectUnion", (void *)chm_rect_union },
    { "_CFUUIDCreate", (void *)chm_uuid_create },
    { "_CFUUIDCreateFromUUIDBytes", (void *)chm_uuid_from_bytes },
    { "_CFUUIDGetUUIDBytes", (void *)chm_uuid_get_bytes },
    { "_SSLCreateContext", (void *)chm_ssl_create_context },
    { "_SSLDisposeContext", (void *)chm_ssl_dispose },
    { "_SSLSetConnection", (void *)chm_ssl_set_connection },
    { "_SSLSetIOFuncs", (void *)chm_ssl_set_io_funcs },
    { "_SSLHandshake", (void *)chm_ssl_handshake },
    { "_SSLRead", (void *)chm_ssl_read },
    { "_SSLWrite", (void *)chm_ssl_write },
    { "_SSLClose", (void *)chm_ssl_close },
    { "_SSLGetBufferedReadSize", (void *)chm_ssl_buffered },
    { "_SSLGetNegotiatedCipher", (void *)chm_ssl_negotiated_cipher },
    { "_SSLGetSupportedCiphers", (void *)chm_ssl_supported_ciphers },
    { "_SSLSetEnabledCiphers", (void *)chm_ssl_set_enabled_ciphers },
    { "_SSLSetALPNProtocols", (void *)chm_ssl_set_alpn },
    { "_SSLSetCertificate", (void *)chm_ssl_set_certificate },
    { "_SSLSetPeerID", (void *)chm_ssl_set_peer_id },
    { "_SSLCopyPeerTrust", (void *)chm_ssl_copy_peer_trust },
    { "_SecRandomCopyBytes", (void *)chm_sec_random_copy_bytes },
    { "_SecTrustSetAnchorCertificatesOnly", (void *)chm_sec_trust_anchor_only },
    { "_SecItemUpdate", (void *)chm_sec_item_update },
    { "_SecCertificateCopySubjectSummary", (void *)chm_sec_certificate_summary },
    { "_SecIdentityCopyCertificate", (void *)chm_sec_identity_certificate },
    { "_SecPKCS12Import", (void *)chm_sec_pkcs12_import },
    { "___exp10", (void *)chm_exp10 },
    { "___exp10f", (void *)chm_exp10f },
    { "___sincos_stret", (void *)chm_sincos_stret },
    { "___sincosf_stret", (void *)chm_sincosf_stret },
    { "___tolower", (void *)chm_lower },
    { "___toupper", (void *)chm_upper },
    { "___udivti3", (void *)chm_udivti3 },
    { "___cxa_atexit", (void *)chm_cxa_atexit_impl },
    { "_atexit", (void *)chm_atexit_impl },
    { "__NSGetEnviron", (void *)chm_environ_address },
    { "_NXGetLocalArchInfo", (void *)chm_local_arch_info },
    { "_getsectbynamefromheader_64", (void *)chm_section_by_name },
    { "_connectx", (void *)chm_connectx },
    { "_pthread_cancel", (void *)chm_pthread_cancel },
    { "_pthread_setcancelstate", (void *)chm_pthread_setcancelstate },
    { "_dlclose", (void *)chm_dlclose_impl },
    { "_hash_create", (void *)chm_hash_create },
    { "_hash_search", (void *)chm_hash_search },
    { "__dyld_register_func_for_remove_image", (void *)chm_dyld_register_remove_image },
    { "__ZNKSt3__123__match_any_but_newlineIcE6__execERNS_7__stateIcEE", (void *)chm_match_any_but_newline },
    { "__ZNSt3__17codecvtIcc11__mbstate_tE2idE", (void *)&chm_codecvt_char_id },
    { "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIjEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK23plcrash_async_byteordermb", (void *)chm_plcrash_fde_init32 },
    { "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIyEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK23plcrash_async_byteordermb", (void *)chm_plcrash_fde_init64 },
    { "_asl_open", (void *)chm_asl_open },
    { "_asl_close", (void *)chm_asl_close },
    { "_asl_set", (void *)chm_asl_set },
    { "_asl_log", (void *)chm_asl_log },
    { "_asl_new", (void *)chm_asl_new },
    { "_asl_free", (void *)chm_asl_free },
    { "_asl_get", (void *)chm_asl_get },
    { "_asl_send", (void *)chm_asl_send },
    { "_asl_set_query", (void *)chm_asl_set_query },
    { "_asl_search", (void *)chm_asl_search },
    { "_aslresponse_free", (void *)chm_asl_response_free },
    { "_aslresponse_next", (void *)chm_asl_response_next },
    { "_lbase_setApolloSendMessageCallback", (void *)chm_lbase_set_message_callback },
    { "_lbase_setApolloSendResultCallback", (void *)chm_lbase_set_result_callback },
    { "_lbase_setApolloSendCommandCallback", (void *)chm_lbase_set_command_callback },
    { "_lbase_setApolloSendStructCallback", (void *)chm_lbase_set_struct_callback },
    { "_lbase_setApolloSendResultBufferCallback", (void *)chm_lbase_set_result_struct_buffer_callback },
    { "_lbase_setApolloSendBufferCallback", (void *)chm_lbase_set_struct_buffer_callback },
    { "_lbase_setApolloSendResultStructCallback", (void *)chm_lbase_set_result_struct_callback },
    { "_lbase_setApolloSendResultStructBufferCallback", (void *)chm_lbase_set_result_struct_buffer_callback },
    { "_lbase_setApolloSendVoidMethodCallback", (void *)chm_lbase_set_void_callback },
    { "_lbase_addPlatformObject", (void *)chm_lbase_add_platform_object },
    { "_lbase_removePlatformObject", (void *)chm_lbase_remove_platform_object },
    { "_gcloud_leap_initialize", (void *)chm_leap_initialize },
    { "_gcloud_leap_set_loginret", (void *)chm_leap_set_login_result },
    { "_gcloud_leap_cancel_task", (void *)chm_leap_unavailable },
    { "_gcloud_leap_download_profile", (void *)chm_leap_unavailable },
    { "_gcloud_leap_extend_CheckSession", (void *)chm_leap_unavailable },
    { "_gcloud_leap_extend_GetRecord", (void *)chm_leap_unavailable },
    { "_gcloud_leap_extend_GetVoteResult", (void *)chm_leap_unavailable },
    { "_gcloud_leap_extend_ReportExcute", (void *)chm_leap_unavailable },
    { "_gcloud_leap_extend_Vote", (void *)chm_leap_unavailable },
    { "_gcloud_leap_get_package_items", (void *)chm_leap_unavailable },
    { "_gcloud_leap_get_profiles", (void *)chm_leap_unavailable },
    { "_gcloud_leap_get_prop_items", (void *)chm_leap_unavailable },
    { "_gcloud_leap_pause_task", (void *)chm_leap_unavailable },
    { "_gcloud_leap_pay_Initialize", (void *)chm_leap_unavailable },
    { "_gcloud_leap_pay_Pay", (void *)chm_leap_unavailable },
    { "_gcloud_leap_pay_SetDelivered", (void *)chm_leap_unavailable },
    { "_gcloud_leap_pay_Uninitialize", (void *)chm_leap_unavailable },
    { "_gcloud_leap_profile_load", (void *)chm_leap_unavailable },
    { "_gcloud_leap_profile_save", (void *)chm_leap_unavailable },
    { "_gcloud_leap_quit", (void *)chm_leap_unavailable },
    { "_gcloud_leap_remove_profile", (void *)chm_leap_unavailable },
    { "_gcloud_leap_resume_task", (void *)chm_leap_unavailable },
    { "_gcloud_leap_signin", (void *)chm_leap_unavailable },
    { "_gcloud_leap_signout", (void *)chm_leap_unavailable },
    { "_gcloud_leap_update", (void *)chm_leap_unavailable },
    { "_gcloud_leap_upload_profile", (void *)chm_leap_unavailable },
    { "__ZN7plcrash5async15dwarf_cfa_stateIjiE12eval_programEP21plcrash_async_mobjectjjPNS0_28plcrash_async_dwarf_cie_infoEPNS0_16gnu_ehptr_readerIjEEPK23plcrash_async_byteordermlm", (void *)chm_plcrash_cfa_state_eval32 },
    { "__ZN7plcrash5async15dwarf_cfa_stateIyxE12eval_programEP21plcrash_async_mobjectyyPNS0_28plcrash_async_dwarf_cie_infoEPNS0_16gnu_ehptr_readerIyEEPK23plcrash_async_byteordermlm", (void *)chm_plcrash_cfa_state_eval64 },
    { "__ZN7plcrash5async33plcrash_async_dwarf_cie_info_initIjEE15plcrash_error_tPNS0_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS0_16gnu_ehptr_readerIT_EEm", (void *)chm_plcrash_cie_init32 },
    { "__ZN7plcrash5async33plcrash_async_dwarf_cie_info_initIyEE15plcrash_error_tPNS0_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS0_16gnu_ehptr_readerIT_EEm", (void *)chm_plcrash_cie_init64 },
    { "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIjEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb", (void *)chm_plcrash_fde_init32 },
    { "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIyEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb", (void *)chm_plcrash_fde_init64 },
    { "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIjiE11apply_stateEjPNS1_28plcrash_async_dwarf_cie_infoEPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteorderPS6_", (void *)chm_plcrash_flurry_cfa_apply32 },
    { "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIyxE11apply_stateEjPNS1_28plcrash_async_dwarf_cie_infoEPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteorderPS6_", (void *)chm_plcrash_flurry_cfa_apply64 },
    { "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIjiE12eval_programEP21plcrash_async_mobjectjjPNS1_28plcrash_async_dwarf_cie_infoEPNS1_16gnu_ehptr_readerIjEEPK29Flurryplcrash_async_byteordermlm", (void *)chm_plcrash_flurry_cfa_eval32 },
    { "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIyxE12eval_programEP21plcrash_async_mobjectyyPNS1_28plcrash_async_dwarf_cie_infoEPNS1_16gnu_ehptr_readerIyEEPK29Flurryplcrash_async_byteordermlm", (void *)chm_plcrash_flurry_cfa_eval64 },
    { "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_cie_info_initIjEE15plcrash_error_tPNS1_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteorderPNS1_16gnu_ehptr_readerIT_EEm", (void *)chm_plcrash_flurry_cie_init32 },
    { "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_cie_info_initIyEE15plcrash_error_tPNS1_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteorderPNS1_16gnu_ehptr_readerIT_EEm", (void *)chm_plcrash_flurry_cie_init64 },
    { "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_fde_info_initIjEE15plcrash_error_tPNS1_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb", (void *)chm_plcrash_flurry_fde_init32 },
    { "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_fde_info_initIyEE15plcrash_error_tPNS1_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb", (void *)chm_plcrash_flurry_fde_init64 },
    { "__ZN7plcrash6Flurry5async35plcrash_async_dwarf_expression_evalIjiEE15plcrash_error_tP21plcrash_async_mobjectjPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteordermlmPT_mSD_", (void *)chm_plcrash_flurry_expression_eval32 },
    { "__ZN7plcrash6Flurry5async35plcrash_async_dwarf_expression_evalIyxEE15plcrash_error_tP21plcrash_async_mobjectjPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteordermlmPT_mSD_", (void *)chm_plcrash_flurry_expression_eval64 },
    { "_objc_getProtocol", (void *)objc_getProtocol_impl },
    { "_object_getIndexedIvars", (void *)object_get_indexed_ivars_impl },
    { "_mach_port_allocate", (void *)chm_mach_port_allocate },
    { "_mach_port_deallocate", (void *)chm_mach_port_deallocate },
    { "_mach_port_insert_right", (void *)chm_mach_port_insert_right },
    { "_mach_port_mod_refs", (void *)chm_mach_port_mod_refs },
    { "_mach_port_move_member", (void *)chm_mach_port_move_member },
    { "_mach_port_request_notification", (void *)chm_mach_port_request_notification },
    { "_mach_make_memory_entry_64", (void *)chm_mach_make_memory_entry_64 },
    { "_mach_msg", (void *)chm_mach_msg },
    { NULL, NULL }
};

static const fw_entry g_data[] = {
    { "_CGPointZero", (void *)&g_point_zero },
    { "_CGRectNull", (void *)&g_rect_null },
    { "_CGAffineTransformIdentity", (void *)&g_transform_identity },
    { "_mach_task_self_", &g_task_self },
    { "___stack_chk_guard", &g_stack_guard },
    { "___stdoutp", &g_stdout_obj },
    { "___stderrp", &g_stderr_obj },
    { "___stdinp", &g_stdin_obj },
    { "_in6addr_any", g_in6_any },
    { "_CGSizeZero", g_size_zero },
    { "__objc_empty_vtable", g_empty_vtable },
    { "_OBJC_EHTYPE_id", g_ehtype_id },
    { "_in6addr_loopback", g_in6_loopback },
    { "_vm_page_size", &g_vm_page_size },
    { "_vm_page_mask", &g_vm_page_mask },
    { "_NDR_record", &g_ndr_record },
    { "__FE_DFL_ENV", &g_fenv_default },
    { "__DefaultRuneLocale", g_rune_locale },
    { "__dispatch_source_type_read", &g_dst_read },
    { "__dispatch_source_type_write", &g_dst_write },
    { "__dispatch_source_type_timer", &g_dst_timer },
    { "__dispatch_source_type_vnode", &g_dst_vnode },
    { "_environ", &g_environ_ptr },
    { "___NSArray0__", &g_empty_array },
    { "___NSDictionary0__", &g_empty_dictionary },
    { "_kCAFilterNearest", &g_ca_filter_nearest },
    { "_kCFAllocatorDefault", &g_cf_allocator },
    { "_kCFBooleanTrue", &g_cf_boolean_true },
    { "_kIOMasterPortDefault", &g_iomaster_port },
    { "_dispatch_main_q", &g_dispatch_main_q_alias },
    { "_OBJC_EHTYPE_$_NSException", &g_ehtype_nsexception },
    { "_kSecAttrAccount", &g_ksec[0] },
    { "_kSecAttrService", &g_ksec[1] },
    { "_kSecClassGenericPassword", &g_ksec[2] },
    { "_kSecClass", &g_ksec[3] },
    { "_kSecReturnData", &g_ksec[4] },
    { "_kSecMatchLimitOne", &g_ksec[5] },
    { "_kSecMatchLimit", &g_ksec[6] },
    { "_kSecValueData", &g_ksec[7] },
    { "_kSecAttrAccessibleWhenUnlockedThisDeviceOnly", &g_ksec[8] },
    { "_kSecAttrAccessible", &g_ksec[9] },
    { "_UIEdgeInsetsZero", &g_edge_zero[0] },
    { "_UIWindowSceneSessionRoleApplication", &chm_scene_application_role },
    { "_GCControllerDidConnectNotification", &g_gcnote[0] },
    { "_GCControllerDidDisconnectNotification", &g_gcnote[1] },
    { "_GCMouseDidConnectNotification", &g_gcnote[2] },
    { "_GCMouseDidDisconnectNotification", &g_gcnote[3] },
    { "_AVAudioSessionCategoryPlayAndRecord", &g_avcat[0] },
    { "_AVAudioSessionCategorySoloAmbient", &g_avcat[1] },
    { "_AVAudioSessionCategoryPlayback", &g_avcat[2] },
    { NULL, NULL }
};

typedef struct chm_dlextinfo {
    uint64_t flags;
    void *reserved_addr;
    size_t reserved_size;
    int relro_fd;
    int library_fd;
    int64_t library_fd_offset;
    void *library_namespace;
} chm_dlextinfo;

static void *chm_open_host_library(const char *path)
{
    typedef void *(*dlopen_ext_fn)(const char *, int, const chm_dlextinfo *);
    static dlopen_ext_fn open_ext;
    chm_dlextinfo info;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    void *handle;
    if (fd < 0) return NULL;
    if (!open_ext) open_ext = (dlopen_ext_fn)dlsym(RTLD_DEFAULT, "android_dlopen_ext");
    if (!open_ext) {
        close(fd);
        return NULL;
    }
    memset(&info, 0, sizeof(info));
    info.flags = 0x10;
    info.library_fd = fd;
    handle = open_ext(path, RTLD_NOW | RTLD_GLOBAL, &info);
    close(fd);
    return handle;
}

static const char *host_libc_names[] = {
    "_tolower",
    "_toupper",
    "accept",
    "acosf",
    "asinf",
    "asprintf",
    "atanf",
    "atof",
    "atoi",
    "atol",
    "atoll",
    "bind",
    "bsearch",
    "chmod",
    "clock",
    "connect",
    "cosf",
    "difftime",
    "div",
    "dup",
    "exp",
    "exp10f",
    "exp2f",
    "expf",
    "fegetenv",
    "fesetenv",
    "flock",
    "fmod",
    "fmodf",
    "fork",
    "freeaddrinfo",
    "freeifaddrs",
    "freelocale",
    "fsync",
    "ftruncate",
    "gai_strerror",
    "getaddrinfo",
    "getcwd",
    "geteuid",
    "gethostbyaddr",
    "gethostbyname",
    "gethostbyname2",
    "gethostname",
    "getifaddrs",
    "getnameinfo",
    "getpagesize",
    "getpeername",
    "getppid",
    "getrlimit",
    "getrusage",
    "getsockname",
    "getsockopt",
    "getuid",
    "gmtime",
    "gmtime_r",
    "if_nametoindex",
    "inet_addr",
    "inet_ntoa",
    "inet_ntop",
    "inet_pton",
    "ioctl",
    "isatty",
    "ldexp",
    "ldexpf",
    "link",
    "listen",
    "localtime",
    "log",
    "log10f",
    "log2f",
    "logb",
    "logf",
    "lstat",
    "madvise",
    "memset_pattern16",
    "mkstemp",
    "mktime",
    "modf",
    "modff",
    "nanosleep",
    "newlocale",
    "pclose",
    "perror",
    "poll",
    "popen",
    "powf",
    "qsort",
    "raise",
    "rand",
    "random",
    "recv",
    "recvfrom",
    "recvmsg",
    "rename",
    "rmdir",
    "scalbn",
    "select",
    "send",
    "sendmsg",
    "sendto",
    "setlocale",
    "setsockopt",
    "shutdown",
    "sigaction",
    "sigaltstack",
    "sinf",
    "socket",
    "socketpair",
    "sprintf",
    "statfs",
    "statvfs",
    "strcasecmp",
    "strchr",
    "strerror_r",
    "strftime",
    "strlcpy",
    "strncasecmp",
    "strncat",
    "strncpy",
    "strnlen",
    "strpbrk",
    "strrchr",
    "strspn",
    "strtok_r",
    "strtol",
    "strtoul",
    "sysconf",
    "tanf",
    "tolower",
    "toupper",
    "truncate",
    "uname",
    "vfprintf",
};

static const char *const host_extra_names[] = {
    "__cxa_allocate_exception",
    "__cxa_begin_catch",
    "__cxa_call_unexpected",
    "__cxa_current_exception_type",
    "__cxa_demangle",
    "__cxa_end_catch",
    "__cxa_free_exception",
    "__cxa_guard_abort",
    "__cxa_guard_acquire",
    "__cxa_guard_release",
    "__cxa_rethrow",
    "__dynamic_cast",
    "__udivti3",
    "atexit",
    "backtrace",
    "backtrace_symbols",
    "execl",
    "fsetpos",
    "getprogname",
    "getpwuid",
    "getpwuid_r",
    "gzclose",
    "gzopen",
    "gzread",
    "pthread_cancel",
    "pthread_setcancelstate",
    "removexattr",
    "sched_get_priority_max",
    "sched_get_priority_min",
    "sched_yield",
    "setjmp",
    "setxattr",
    "tcflush",
    "tcgetattr",
    "tcsetattr",
    "utime",
    "wcslen",
    "wcstombs",
};

static int host_extra_symbol(const char *name)
{
    for (size_t i = 0; i < sizeof(host_extra_names) / sizeof(*host_extra_names); i++)
        if (strcmp(host_extra_names[i], name) == 0) return 1;
    return 0;
}
static int host_libc_symbol(const char *name)
{
    int low = 0;
    int high = (int)(sizeof(host_libc_names) / sizeof(*host_libc_names)) - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        int order = strcmp(host_libc_names[mid], name);
        if (!order) return 1;
        if (order < 0) low = mid + 1;
        else high = mid - 1;
    }
    return 0;
}

int chm_framework_source_kind(void *type)
{
    if (type == &g_dst_timer) return 2;
    if (type == &g_dst_vnode) return 3;
    if (type == &g_dst_write) return 1;
    return 0;
}

#include "cxx_string.inc"

static void *chm_host_symbol(const char *name)
{
    static void *sqlite_lib;
    static void *zlib_lib;
    const char *symbol;
    if (!name || name[0] != '_') return NULL;
    symbol = name + 1;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6appendEPKc")) return (void *)chm_str_append_cstr;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6appendEPKcm")) return (void *)chm_str_append_len;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6appendERKS5_mm")) return (void *)chm_str_append_range;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6appendEmc")) return (void *)chm_str_append_fill_entry;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6assignEPKc")) return (void *)chm_str_assign_cstr;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6assignEPKcm")) return (void *)chm_str_assign_len;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6insertEmPKc")) return (void *)chm_str_insert_cstr;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6resizeEmc")) return (void *)chm_str_resize;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE7replaceEmmPKcm")) return (void *)chm_str_replace_range;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE7reserveEm")) return (void *)chm_str_reserve_entry;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE9__grow_byEmmmmmm")) return (void *)chm_str_grow_by;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE9push_backEc")) return (void *)chm_str_push_back;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6__initEPKcm")) return (void *)chm_str_init;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE2atEm")) return (void *)chm_str_at;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE5eraseEmm")) return (void *)chm_str_erase_range;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1ERKS5_")) return (void *)chm_str_copy;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC2ERKS5_")) return (void *)chm_str_copy;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC1ERKS5_mmRKS4_")) return (void *)chm_str_substr_copy;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEC2ERKS5_mmRKS4_")) return (void *)chm_str_substr_copy;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEED1Ev")) return (void *)chm_str_destroy;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEED2Ev")) return (void *)chm_str_destroy;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEaSERKS5_")) return (void *)chm_str_assign_string;
    if (!strcmp(name, "__ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEaSEc")) return (void *)chm_str_assign_char;
    if (!strcmp(name, "__ZNKSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE4findEcm")) return (void *)chm_str_find;
    if (!strcmp(name, "__ZNKSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE5rfindEcm")) return (void *)chm_str_rfind;
    if (!strcmp(name, "__ZNKSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE7compareEPKc")) return (void *)chm_str_compare_cstr;
    if (!strcmp(name, "__ZNKSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE7compareEmmPKcm")) return (void *)chm_str_compare_range;
    if (!strcmp(name, "__ZNKSt3__121__basic_string_commonILb1EE20__throw_length_errorEv")) return (void *)chm_str_throw_length;
    if (!strcmp(name, "__ZNKSt3__121__basic_string_commonILb1EE20__throw_out_of_rangeEv")) return (void *)chm_str_throw_range;
    if (!strcmp(name, "__ZNSt3__1plIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_12basic_stringIT_T0_T1_EEPKS6_RKS9_")) return (void *)chm_str_concat;
    if (!strcmp(name, "_getprogname")) return (void *)chm_getprogname_impl;
    if (!strcmp(name, "_pthread_atfork")) return (void *)chm_pthread_atfork_impl;
    if (!strcmp(name, "_OBJC_CLASS_$_NSBundle")) return chm_foundation_lookup_class("NSBundle");
    if (!strncmp(symbol, "sqlite3_", 8)) {
        void *local = dlsym(RTLD_DEFAULT, symbol);
        if (local) return local;
        if (!sqlite_lib) sqlite_lib = dlopen("libsqlite.so", RTLD_NOW | RTLD_GLOBAL);
        if (!sqlite_lib) sqlite_lib = chm_open_host_library("/system/lib64/libsqlite.so");
        if (!sqlite_lib) sqlite_lib = chm_open_host_library("/system/lib/libsqlite.so");
        if (sqlite_lib) {
            void *resolved = dlsym(sqlite_lib, symbol);
            if (resolved) return resolved;
        }
    }
    if (!strncmp(symbol, "zlib", 4) || !strncmp(symbol, "inflate", 7) ||
        !strncmp(symbol, "deflate", 7) || !strncmp(symbol, "compress", 8) ||
        !strncmp(symbol, "uncompress", 10) || !strncmp(symbol, "crc32", 5) ||
        !strncmp(symbol, "gz", 2) || !strncmp(symbol, "adler32", 7)) {
        if (!zlib_lib) zlib_lib = dlopen("libz.so", RTLD_NOW | RTLD_GLOBAL);
        if (!zlib_lib) zlib_lib = dlopen("/system/lib64/libz.so", RTLD_NOW | RTLD_GLOBAL);
        if (zlib_lib) {
            void *resolved = dlsym(zlib_lib, symbol);
            if (resolved) return resolved;
        }
    }
    if (!strncmp(name, "__Z", 3)) {
        char mapped[512];
        size_t out = 0;
        const char *scan = name + 3;
        mapped[out++] = '_';
        mapped[out++] = 'Z';
        while (*scan && out + 10 < sizeof(mapped)) {
            if (!strncmp(scan, "St3__1", 6)) {
                memcpy(mapped + out, "St6__ndk1", 9);
                out += 9;
                scan += 6;
                continue;
            }
            mapped[out++] = *scan++;
        }
        mapped[out] = 0;
        static void *cxx_lib;
        if (!cxx_lib) {
            cxx_lib = dlopen("libc++_shared.so", RTLD_NOW | RTLD_GLOBAL);
            if (!cxx_lib) cxx_lib = dlopen("/data/app/~~/lib/arm64/libc++_shared.so", RTLD_NOW | RTLD_GLOBAL);
        }
        void *symbol_address = cxx_lib ? dlsym(cxx_lib, mapped) : NULL;
        if (strstr(name, "basic_string"))
            fprintf(stderr, "CXXDL %p\n", cxx_lib);
        if (!symbol_address)
            symbol_address = dlsym(RTLD_DEFAULT, mapped);
        if (strstr(name, "basic_string") && symbol_address)
            fprintf(stderr, "CXXSTRING %s -> %p\n", name, symbol_address);
        if (!symbol_address) symbol_address = dlsym(RTLD_DEFAULT, name + 1);
        if (symbol_address) return symbol_address;
    }
#if defined(__ANDROID__) && defined(__aarch64__)
    if (!strcmp(name, "__setjmp")) return (void *)chm_darwin_fast_setjmp;
    if (!strcmp(name, "_setjmp")) return (void *)chm_darwin_setjmp;
    if (!strcmp(name, "_longjmp") || !strcmp(name, "__longjmp"))
        return (void *)chm_darwin_longjmp;
#else
    if (!strcmp(name, "__setjmp")) return dlsym(RTLD_DEFAULT, "_setjmp");
    if (!strcmp(symbol, "longjmp") || !strcmp(symbol, "setjmp"))
        return dlsym(RTLD_DEFAULT, symbol);
#endif
    if (!strcmp(name, "___gxx_personality_v0")) return dlsym(RTLD_DEFAULT, "__gxx_personality_v0");
    if (!strcmp(name, "___cxa_pure_virtual")) return dlsym(RTLD_DEFAULT, "__cxa_pure_virtual");
    if (!strcmp(name, "___cxa_throw")) return dlsym(RTLD_DEFAULT, "__cxa_throw");
    if (host_libc_symbol(symbol) || host_extra_symbol(symbol)) {
        void *host_address = dlsym(RTLD_DEFAULT, symbol);
        if (host_address) return host_address;
    }
    if (!strncmp(symbol, "pthread_cond", 12) || !strncmp(symbol, "sem_", 4) ||
        !strcmp(symbol, "select") || !strcmp(symbol, "poll")) {
        if (chm_foundation_session())
            chm_session_log(chm_foundation_session(), "host wait: %s", symbol);
    }
    if (!strncmp(symbol, "pthread_", 8) || !strncmp(symbol, "sem_", 4) ||
        !strncmp(symbol, "posix_", 6) || !strncmp(symbol, "gettimeofday", 12) ||
        !strncmp(symbol, "clock_gettime", 13) || !strncmp(symbol, "clock_getres", 12))
        return dlsym(RTLD_DEFAULT, symbol);
    return NULL;
}

void *chm_frameworks_lookup(const char *name)
{
    int i;
    void *host;
    if (!name)
        return NULL;
    host = chm_host_symbol(name);
    if (host) return host;
    if (strstr(name, "basic_string"))
        fprintf(stderr, "CXXLOOKUP %s unresolved-host\n", name);
    void *foundation = chm_foundation_cf_lookup(name);
    if (foundation) return foundation;
    for (i = 0; g_fw[i].name; i++) {
        if (strcmp(g_fw[i].name, name) == 0)
            return g_fw[i].addr;
    }
    for (i = 0; g_data[i].name; i++)
        if (!strcmp(g_data[i].name, name)) {
            for (int k = 0; k < 3; k++)
                if (g_data[i].addr == &g_avcat[k]) return av_category(k);
            return g_data[i].addr;
        }
    return chm_foundation_constant(name);
}

int chm_frameworks_count(void)
{
    int n = 0;

    while (g_fw[n].name)
        n++;
    return n;
}