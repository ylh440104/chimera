#include "chm.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHM_TLV_KEY_LIMIT 256
#define CHM_TLV_DESCRIPTOR_BYTES 24
#define CHM_TLV_SECTION_REGULAR 0x11u
#define CHM_TLV_SECTION_ZEROFILL 0x12u
#define CHM_TLV_SECTION_VARIABLES 0x13u

typedef struct {
    void *func;
    uint32_t key;
    uint32_t offset;
    int32_t delta;
    uint32_t size;
} chm_tlv_runtime_descriptor;

typedef struct chm_tlv_terminator {
    struct chm_tlv_terminator *next;
    void (*func)(void *);
    void *object;
} chm_tlv_terminator;

typedef struct {
    const chm_image *image;
    uint32_t key;
} chm_tlv_key_slot;

static pthread_key_t g_tlv_keys[CHM_TLV_KEY_LIMIT];
static size_t g_tlv_key_count;
static pthread_mutex_t g_tlv_lock = PTHREAD_MUTEX_INITIALIZER;
static chm_tlv_key_slot g_tlv_slots[CHM_TLV_KEY_LIMIT];
static pthread_key_t g_tlv_terminator_key;
static pthread_once_t g_tlv_terminator_once = PTHREAD_ONCE_INIT;
static int g_tlv_terminator_error;
static int g_tlv_exit_registered;

_Static_assert(sizeof(chm_tlv_runtime_descriptor) == CHM_TLV_DESCRIPTOR_BYTES,
               "Darwin TLV runtime descriptor layout");

static void chm_tlv_run_terminators(void *value)
{
    chm_tlv_terminator *node = value;

    if (!node || g_tlv_terminator_error)
        return;
    pthread_setspecific(g_tlv_terminator_key, NULL);
    while (node) {
        chm_tlv_terminator *next = node->next;
        chm_tlv_terminator *added = pthread_getspecific(g_tlv_terminator_key);
        if (added) {
            pthread_setspecific(g_tlv_terminator_key, NULL);
            chm_tlv_run_terminators(added);
        }
        if (node->func)
            node->func(node->object);
        free(node);
        node = next;
    }
}

static void chm_tlv_create_terminator_key(void)
{
    g_tlv_terminator_error = pthread_key_create(&g_tlv_terminator_key, chm_tlv_run_terminators);
}

static int chm_tlv_ensure_terminator_key(void)
{
    pthread_once(&g_tlv_terminator_once, chm_tlv_create_terminator_key);
    return g_tlv_terminator_error;
}

static void chm_tlv_exit_current_thread(void)
{
    if (chm_tlv_ensure_terminator_key())
        return;
    chm_tlv_terminator *node = pthread_getspecific(g_tlv_terminator_key);
    if (node)
        chm_tlv_run_terminators(node);
}

int chm_tlv_atexit(void (*destructor)(void *), void *object)
{
    chm_tlv_terminator *node;

    if (!destructor || chm_tlv_ensure_terminator_key())
        return -1;
    if (!g_tlv_exit_registered) {
        if (atexit(chm_tlv_exit_current_thread) != 0)
            return -1;
        g_tlv_exit_registered = 1;
    }
    node = calloc(1, sizeof(*node));
    if (!node)
        return -1;
    node->func = destructor;
    node->object = object;
    node->next = pthread_getspecific(g_tlv_terminator_key);
    if (pthread_setspecific(g_tlv_terminator_key, node)) {
        free(node);
        return -1;
    }
    return 0;
}

static int chm_tlv_image_key(const chm_image *img, uint32_t *key)
{
    size_t slot;

    pthread_mutex_lock(&g_tlv_lock);
    for (slot = 0; slot < CHM_TLV_KEY_LIMIT; ++slot) {
        if (g_tlv_slots[slot].image == img) {
            *key = g_tlv_slots[slot].key;
            pthread_mutex_unlock(&g_tlv_lock);
            return 0;
        }
    }
    if (g_tlv_key_count + 1 >= CHM_TLV_KEY_LIMIT) {
        pthread_mutex_unlock(&g_tlv_lock);
        return -1;
    }
    for (slot = 0; slot < CHM_TLV_KEY_LIMIT; ++slot) {
        if (!g_tlv_slots[slot].image)
            break;
    }
    if (slot == CHM_TLV_KEY_LIMIT) {
        pthread_mutex_unlock(&g_tlv_lock);
        return -1;
    }
    size_t index = ++g_tlv_key_count;
    if (pthread_key_create(&g_tlv_keys[index], free) != 0) {
        g_tlv_key_count--;
        pthread_mutex_unlock(&g_tlv_lock);
        return -1;
    }
    g_tlv_slots[slot].image = img;
    g_tlv_slots[slot].key = (uint32_t)index;
    *key = (uint32_t)index;
    pthread_mutex_unlock(&g_tlv_lock);
    return 0;
}

static uint8_t *chm_tlv_mapped(const chm_image *img, uint64_t address)
{
    if (!img->reservation || address < img->vm_min)
        return NULL;
    if (address - img->vm_min >= img->reservation_size)
        return NULL;
    return (uint8_t *)img->reservation + (address - img->vm_min);
}

int chm_tlv_setup_image(chm_image *img)
{
    uint64_t lo = UINT64_MAX;
    uint64_t hi = 0;
    uint32_t key = 0;
    int have_template = 0;
    int have_variables = 0;

    if (!img || !img->reservation)
        return 0;
    for (uint32_t i = 0; i < img->nsegs; ++i) {
        const chm_segment *segment = &img->segs[i];
        for (uint32_t j = 0; j < segment->nsects; ++j) {
            const chm_section *section = &segment->sects[j];
            uint32_t type = section->flags & 0xffu;
            if (type == CHM_TLV_SECTION_REGULAR || type == CHM_TLV_SECTION_ZEROFILL) {
                if (!section->size || section->addr > UINT64_MAX - section->size)
                    return chm_fail(img, "TLV template section is invalid");
                if (section->addr < lo)
                    lo = section->addr;
                if (section->addr + section->size > hi)
                    hi = section->addr + section->size;
                have_template = 1;
            } else if (type == CHM_TLV_SECTION_VARIABLES) {
                if (section->size % CHM_TLV_DESCRIPTOR_BYTES)
                    return chm_fail(img, "TLV descriptor section is misaligned");
                have_variables = 1;
            }
        }
    }
    if (!have_variables)
        return 0;
    if (!have_template || hi <= lo)
        return chm_fail(img, "TLV image has no initializer template");
    if (chm_tlv_image_key(img, &key))
        return chm_fail(img, "TLV thread key allocation failed");
    for (uint32_t i = 0; i < img->nsegs; ++i) {
        const chm_segment *segment = &img->segs[i];
        for (uint32_t j = 0; j < segment->nsects; ++j) {
            const chm_section *section = &segment->sects[j];
            if ((section->flags & 0xffu) != CHM_TLV_SECTION_VARIABLES)
                continue;
            uint8_t *base = chm_tlv_mapped(img, section->addr);
            if (!base)
                return chm_fail(img, "TLV descriptor section is not mapped");
            for (uint64_t k = 0; k < section->size / CHM_TLV_DESCRIPTOR_BYTES; ++k) {
                uint8_t *disk = base + k * CHM_TLV_DESCRIPTOR_BYTES;
                uint64_t offset;
                uint64_t template_size = hi - lo;
                uint8_t *template;
                chm_tlv_runtime_descriptor runtime;
                uint8_t *field;

                memcpy(&offset, disk + 16, sizeof(offset));
                if (offset >= template_size)
                    return chm_fail(img, "TLV offset is outside the template");
                if (template_size > UINT32_MAX)
                    return chm_fail(img, "TLV image template exceeds 4GB");
                template = chm_tlv_mapped(img, lo);
                field = base + k * CHM_TLV_DESCRIPTOR_BYTES + 16;
                if (!template)
                    return chm_fail(img, "TLV initializer template is not mapped");
                memset(&runtime, 0, sizeof(runtime));
                runtime.func = (void *)(uintptr_t)chm_tlv_bootstrap_entry;
                runtime.key = key;
                runtime.offset = (uint32_t)offset;
                runtime.size = (uint32_t)template_size;
                intptr_t delta = (intptr_t)template - (intptr_t)field;
                if (delta < INT32_MIN || delta > INT32_MAX)
                    return chm_fail(img, "TLV initializer delta out of range");
                runtime.delta = (int32_t)delta;
                memcpy(disk, &runtime, sizeof(runtime));
            }
        }
    }
    return 0;
}

void *chm_tlv_get_addr(void *descriptor)
{
    chm_tlv_runtime_descriptor runtime;
    void *block;

    if (!descriptor)
        return NULL;
    memcpy(&runtime, descriptor, sizeof(runtime));
    if (!runtime.key || runtime.key >= CHM_TLV_KEY_LIMIT || !runtime.size)
        return NULL;
    if (runtime.offset >= runtime.size)
        return NULL;
    block = pthread_getspecific(g_tlv_keys[runtime.key]);
    if (!block) {
        block = calloc(1, runtime.size);
        if (!block)
            return NULL;
        if (runtime.delta) {
            const uint8_t *initial = (const uint8_t *)descriptor + 16 + runtime.delta;
            memcpy(block, initial, runtime.size);
        }
        if (pthread_setspecific(g_tlv_keys[runtime.key], block)) {
            free(block);
            return NULL;
        }
    }
    return (uint8_t *)block + runtime.offset;
}

void chm_tlv_thread_exit(void)
{
    chm_tlv_exit_current_thread();
}
