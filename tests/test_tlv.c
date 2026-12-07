#include "chm.h"
#include "chm_session.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *(*tlv_access_fn)(void *);

typedef struct {
    chm_image *image;
    void *descriptor;
    size_t index;
} worker_args;

static int test_resolver(const chm_image *img, int32_t ordinal, const char *name,
                         bool weak, uint64_t *out, void *context)
{
    (void)img;
    (void)ordinal;
    (void)weak;
    (void)context;
    if (!strcmp(name, "__tlv_bootstrap")) {
        *out = (uint64_t)(uintptr_t)chm_tlv_bootstrap_entry;
        return 1;
    }
    if (!strcmp(name, "dyld_stub_binder")) {
        *out = (uint64_t)(uintptr_t)chm_tlv_bootstrap_entry;
        return 1;
    }
    *out = 0;
    return 0;
}

static void *descriptor_at(chm_image *img, size_t index)
{
    for (uint32_t i = 0; i < img->nsegs; ++i) {
        chm_segment *segment = &img->segs[i];
        for (uint32_t j = 0; j < segment->nsects; ++j) {
            chm_section *section = &segment->sects[j];
            if ((section->flags & 0xffu) != 0x13u)
                continue;
            size_t count = (size_t)(section->size / 24);
            if (index >= count)
                return NULL;
            if (!img->reservation || section->addr < img->vm_min)
                return NULL;
            return (uint8_t *)img->reservation + (section->addr - img->vm_min) + index * 24;
        }
    }
    return NULL;
}

static size_t descriptor_count(chm_image *img)
{
    size_t total = 0;
    for (uint32_t i = 0; i < img->nsegs; ++i) {
        chm_segment *segment = &img->segs[i];
        for (uint32_t j = 0; j < segment->nsects; ++j)
            if ((segment->sects[j].flags & 0xffu) == 0x13u)
                total += (size_t)(segment->sects[j].size / 24);
    }
    return total;
}

static void *worker(void *argument)
{
    worker_args *args = argument;
    tlv_access_fn access = (tlv_access_fn)(*(void **)args->descriptor);
    void *value = access(args->descriptor);
    if (!value)
        return (void *)1;
    if (value == args->image)
        return (void *)1;
    unsigned long long *slot = value;
    if (*slot != 0x1122334455667788ull)
        return (void *)1;
    *slot = 0xdeadbeefcafebabeull;
    args->image = value;
    return NULL;
}

int main(int argc, char **argv)
{
    chm_image image;
    chm_image *img = &image;
    tlv_access_fn access;
    void *descriptor;
    void *value;
    void *again;

    if (argc != 2) {
        fprintf(stderr, "usage: %s <mach-o-with-tlv>\n", argv[0]);
        return 2;
    }
    if (chm_open(img, argv[1])) {
        fprintf(stderr, "open: %s\n", img->error);
        return 1;
    }
    img->resolver = test_resolver;
    if (chm_map_default(img) || chm_bind_image(img)) {
        fprintf(stderr, "map/bind: %s\n", img->error);
        chm_close(img);
        return 1;
    }
    if (descriptor_count(img) == 0) {
        fprintf(stderr, "fixture has no thread-local variables\n");
        chm_close(img);
        return 1;
    }
    if (chm_tlv_setup_image(img)) {
        fprintf(stderr, "tlv setup: %s\n", img->error);
        chm_close(img);
        return 1;
    }
    descriptor = descriptor_at(img, 0);
    if (!descriptor) {
        fprintf(stderr, "descriptor not found\n");
        chm_close(img);
        return 1;
    }
    access = (tlv_access_fn)(*(void **)descriptor);
    if (access != chm_tlv_bootstrap_entry) {
        fprintf(stderr, "descriptor func was not rewritten\n");
        chm_close(img);
        return 1;
    }
    value = access(descriptor);
    if (!value) {
        fprintf(stderr, "first access returned NULL\n");
        chm_close(img);
        return 1;
    }
    if (*(unsigned long long *)value != 0x1122334455667788ull) {
        fprintf(stderr, "initial content mismatch: 0x%llx\n", *(unsigned long long *)value);
        chm_close(img);
        return 1;
    }
    again = access(descriptor);
    if (again != value) {
        fprintf(stderr, "second access returned a different address\n");
        chm_close(img);
        return 1;
    }
    *(unsigned long long *)value = 0x0123456789abcdefull;
    worker_args args = { img, descriptor, 0 };
    pthread_t thread;
    void *status = NULL;
    if (pthread_create(&thread, NULL, worker, &args) || pthread_join(thread, &status)) {
        fprintf(stderr, "worker thread failed\n");
        chm_close(img);
        return 1;
    }
    if (status || args.image == value) {
        fprintf(stderr, "thread-local storage was not isolated\n");
        chm_close(img);
        return 1;
    }
    if (*(unsigned long long *)value != 0x0123456789abcdefull) {
        fprintf(stderr, "main thread value was modified by the worker\n");
        chm_close(img);
        return 1;
    }
    chm_tlv_thread_exit();
    chm_close(img);
    printf("tlv ok\n");
    return 0;
}