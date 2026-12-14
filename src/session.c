#include "chm_session.h"
#include <time.h>
#include <pthread.h>
int chm_guest_trylock(void);
void chm_session_touch(void);
#include "chm_runtime.h"
#include "chm_format.h"
static void trace_to_file(const char *text);

#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <dlfcn.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

#define CHM_DYLIB_BASE UINT64_C(0x200000000)
#define CHM_DYLIB_ALIGN UINT64_C(0x4000)
#define CHM_LC_DYLD_EXPORTS_TRIE 0x80000033u
#define CHM_EXPORT_REEXPORT 0x08u

static uint64_t read_uleb(const uint8_t **pp, const uint8_t *end)
{
    const uint8_t *p = *pp;
    uint64_t v = 0;
    unsigned shift = 0;

    while (p < end) {
        uint8_t b = *p++;

        v |= (uint64_t)(b & 0x7fu) << shift;
        if (!(b & 0x80u))
            break;
        shift += 7;
    }
    *pp = p;
    return v;
}

static void add_export(chm_session *s, int img_idx, const char *name, uint64_t addr)
{
    if (!name || !name[0] || s->export_count >= CHM_MAX_EXPORTS)
        return;
    chm_export_sym *e = &s->exports[s->export_count++];
    snprintf(e->name, sizeof(e->name), "%s", name);
    e->addr = addr;
    e->image_index = img_idx;
}

static __attribute__((unused)) void add_export_alias(chm_session *s, int img_idx, const char *name, uint64_t addr)
{
    if (!name || !name[0] || s->export_count >= CHM_MAX_EXPORTS) return;
    add_export(s, img_idx, name, addr);
}

static void walk_trie(chm_session *s, int img_idx, const uint8_t *start, const uint8_t *end,
                      const uint8_t *node, const char *prefix, uint64_t base, int depth)
{
    const uint8_t *p = node;
    const uint8_t *term_end;
    uint64_t term;
    uint8_t children;
    int i;

    if (depth > 32 || p >= end)
        return;
    term = read_uleb(&p, end);
    if (term) {
        uint64_t flags;

        term_end = p + term;
        if (term_end > end)
            return;
        flags = read_uleb(&p, term_end);
        if ((flags & CHM_EXPORT_REEXPORT) == 0) {
            uint64_t off = read_uleb(&p, term_end);

            add_export(s, img_idx, prefix, base + off);
        }
        p = term_end;
    }
    if (p >= end)
        return;
    children = *p++;
    for (i = 0; i < children && p < end; i++) {
        const char *edge = (const char *)p;
        const uint8_t *nul = memchr(p, 0, (size_t)(end - p));
        char buf[192];
        uint64_t off;

        if (!nul)
            return;
        p = nul + 1;
        if (p >= end)
            return;
        off = read_uleb(&p, end);
        snprintf(buf, sizeof(buf), "%s%s", prefix, edge);
        walk_trie(s, img_idx, start, end, start + off, buf, base, depth + 1);
    }
}

static void collect_exports(chm_session *s, int img_idx)
{
    chm_image *img = &s->images[img_idx];
    const uint8_t *p = (const uint8_t *)img->file + sizeof(struct chm_mach_header);
    const uint8_t *end = (const uint8_t *)img->file + img->filesize;
    const uint8_t *start = NULL;
    const uint8_t *tend = NULL;
    uint64_t base = img->vm_min + img->slide;
    int before = s->export_count;
    uint32_t i;

    for (i = 0; i < img->hdr->ncmds; i++) {
        const struct chm_load_command *lc;

        if ((size_t)(end - p) < sizeof(*lc))
            break;
        lc = (const struct chm_load_command *)p;
        if (lc->cmdsize < sizeof(*lc) || (size_t)lc->cmdsize > (size_t)(end - p))
            break;
        if (lc->cmd == CHM_LC_DYLD_EXPORTS_TRIE) {
            const struct chm_linkedit_data_command *dc = (const struct chm_linkedit_data_command *)p;

            if ((uint64_t)dc->dataoff + dc->datasize <= img->filesize) {
                start = (const uint8_t *)img->file + dc->dataoff;
                tend = start + dc->datasize;
            }
            break;
        }
        p += lc->cmdsize;
    }
    if (!start && img->dyld_info && img->dyld_info->export_size) {
        const struct chm_dyld_info_command *di = img->dyld_info;

        if ((uint64_t)di->export_off + di->export_size <= img->filesize) {
            start = (const uint8_t *)img->file + di->export_off;
            tend = start + di->export_size;
        }
    }
    if (start && tend > start)
        walk_trie(s, img_idx, start, tend, start, "", base, 0);
    chm_session_log(s, "exports[%d]: %d symbols", img_idx, s->export_count - before);
}

static int find_bundled_dylib(chm_session *s, const char *app_dir, const char *loader_dir, const char *want,
                              char *out, size_t cap)
{
    if (s && want)
        chm_session_log(s, "dylib want=%s", want);
    if (want && strnlen(want, 256) >= 256) {
        if (s) chm_session_log(s, "dylib name is not terminated");
        return -1;
    }
    const char *base;
    char cand[1280];
    char fw_dir[768];
    DIR *dir;
    struct dirent *ent;

    if (strncmp(want, "@executable_path/", 17) == 0) {
        snprintf(cand, sizeof(cand), "%s/%.240s", app_dir, want + 17);
        if (access(cand, R_OK) == 0) {
            snprintf(out, cap, "%.*s", (int)cap - 1, cand);
            return 0;
        }
    }
    if (strncmp(want, "@loader_path/", 13) == 0) {
        snprintf(cand, sizeof(cand), "%s/%.240s", loader_dir, want + 13);
        if (access(cand, R_OK) == 0) {
            snprintf(out, cap, "%.*s", (int)cap - 1, cand);
            return 0;
        }
    }
    if (strncmp(want, "@rpath/", 7) == 0) {
        snprintf(cand, sizeof(cand), "%s/Frameworks/%.240s", app_dir, want + 7);
        if (access(cand, R_OK) == 0) {
            snprintf(out, cap, "%.*s", (int)cap - 1, cand);
            return 0;
        }
    }
    base = strrchr(want, '/');
    base = base ? base + 1 : want;
    snprintf(cand, sizeof(cand), "%s/Frameworks/%.180s", app_dir, base);
    if (access(cand, R_OK) == 0) {
        snprintf(out, cap, "%.*s", (int)cap - 1, cand);
        return 0;
    }
    snprintf(fw_dir, sizeof(fw_dir), "%s/Frameworks", app_dir);
    dir = opendir(fw_dir);
    if (dir) {
        while ((ent = readdir(dir)) != NULL) {
            if (ent->d_name[0] == '.' || !strstr(ent->d_name, ".framework"))
                continue;
            snprintf(cand, sizeof(cand), "%s/%.180s/%.180s", fw_dir, ent->d_name, base);
            if (access(cand, R_OK) == 0) {
                snprintf(out, cap, "%.*s", (int)cap - 1, cand);
                closedir(dir);
                return 0;
            }
        }
        closedir(dir);
    }
    return -1;
}

static bool already_loaded(chm_session *s, const char *path)
{
    int i;

    for (i = 0; i < s->image_count; i++) {
        if (strcmp(s->image_paths[i], path) == 0)
            return true;
    }
    return false;
}

static void record_missing(chm_session *s, int32_t image, const char *name, bool weak)
{
    int i;

    for (i = 0; i < s->missing_count; i++) {
        if (strcmp(s->missing[i].name, name) == 0) {
            s->missing[i].hits++;
            if (image < s->missing[i].image) s->missing[i].image = image;
            return;
        }
    }
    if (s->missing_count < CHM_MAX_MISSING) {
        chm_missing_sym *m = &s->missing[s->missing_count++];

        snprintf(m->name, sizeof(m->name), "%s", name);
        m->hits = 1;
        m->image = image;
        m->weak = weak;
    }
}

static int chm_session_exec_addr(uint64_t addr)
{
    FILE *f = fopen("/proc/self/maps", "re");
    if (!f)
        return 1;
    char line[512];
    int exec = 0;
    while (fgets(line, sizeof line, f)) {
        unsigned long lo = 0, hi = 0;
        char perms[8] = {0};
        if (sscanf(line, "%lx-%lx %7s", &lo, &hi, perms) != 3)
            continue;
        if (addr >= lo && addr < hi) {
            exec = perms[2] == 'x';
            break;
        }
    }
    fclose(f);
    return exec;
}

static int chm_session_runtime_name(const char *name)
{
    static const char *const prefixes[] = {
        "_ivar_", "_method_", "_property_", "_sel_",
        "_class_", "_object_", "_objc_", "_protocol_", NULL
    };
    int i;
    for (i = 0; prefixes[i]; i++)
        if (strncmp(name, prefixes[i], strlen(prefixes[i])) == 0)
            return 1;
    return 0;
}

static void *chm_session_host_imp(chm_session *s, const char *name, void *p, const char *stage)
{
    uint64_t a = (uint64_t)(uintptr_t)p;
    if (!p || a < 0x7000000000ULL || !chm_session_runtime_name(name))
        return p;
    if (chm_session_exec_addr(a))
        return p;
    chm_session_log(s, "non-exec symbol %s -> 0x%llx (stage %s)", name,
                    (unsigned long long)a, stage);
    return NULL;
}

static void *session_cxx_control(chm_session *s, int32_t image, int32_t ordinal, const char *name)
{
    void *entry = chm_runtime_lookup(name);
    if (entry) {
        chm_session_log(s, "cxx control bind image=%d ordinal=%d %s -> %p", image, ordinal, name, entry);
        return entry;
    }
    return NULL;
}

static int session_resolve(const chm_image *img, int32_t ordinal, const char *name,
                           bool weak, uint64_t *out, void *ctx)
{
    chm_session *s = ctx;
    void *p;
    int i;
    int32_t image = -1;

    if (img >= s->images && img < s->images + CHM_MAX_IMAGES) image = (int32_t)(img - s->images);

    if (!strcmp(name, "dyld_stub_binder")) {
        *out = (uint64_t)(uintptr_t)chm_runtime_lookup("dyld_stub_binder");
        if (*out) return 1;
    }
    /* Always try the host libc++ for C++ standard-library ABI symbols before
       guest image exports: the guest uses Apple's std::string layout while the
       Android libc++ implementation here expects the NDK layout. */
    if (!strcmp(name, "__ZSt17current_exceptionv") ||
        !strcmp(name, "__ZSt9terminatev") ||
        !strcmp(name, "__ZSt13set_terminatePFvvE") ||
        !strcmp(name, "__ZSt17rethrow_exceptionSt13exception_ptr")) {
        p = session_cxx_control(s, image, ordinal, name);
        if (p) {
            *out = (uint64_t)(uintptr_t)p;
            return 1;
        }
    }
    if (!strncmp(name, "__ZNSt3__1", 10) || !strncmp(name, "__ZSt", 5)) {
        p = chm_frameworks_lookup(name);
        if (!p) {
            char mapped[512];
            size_t out = 0;
            const char *scan = name + 3;
            mapped[out++] = '_'; mapped[out++] = 'Z';
            while (*scan && out + 10 < sizeof(mapped)) {
                if (!strncmp(scan, "St3__1", 6)) { memcpy(mapped + out, "St6__ndk1", 9); out += 9; scan += 6; }
                else mapped[out++] = *scan++;
            }
            mapped[out] = 0;
            chm_session_log(s, "cxx lookup %s -> %s", name, mapped);
            void *h = dlopen("libc++_shared.so", RTLD_NOW | RTLD_GLOBAL);
            if (h) p = dlsym(h, mapped);
            if (!p) p = dlsym(RTLD_DEFAULT, mapped);
        }
        if (p) {
            *out = (uint64_t)(uintptr_t)p;
            chm_session_log(s, "cxx override %s -> %p", name, p);
            return 1;
        }
    }
    if (ordinal == 0) {
        p = chm_sym((chm_image *)img, name);
        if (p) {
            *out = (uint64_t)(uintptr_t)p;
            return 1;
        }
    }
    for (i = 0; i < s->export_count; i++) {
        if (strcmp(s->exports[i].name, name) == 0) {
            *out = s->exports[i].addr;
            if ((s->exports[i].addr >> 32) == 0x7au) {
                int ei = s->exports[i].image_index;
                chm_session_log(s, "export %s -> host 0x%llx image=%d path=%s", name,
                                (unsigned long long)s->exports[i].addr, ei,
                                ei >= 0 && ei < s->image_count ? s->image_paths[ei] : "?");
            }
            return 1;
        }
    }
    p = chm_session_host_imp(s, name, chm_objc_session_lookup(s, name), "objc");
    if (p) {
        *out = (uint64_t)(uintptr_t)p;
        return 1;
    }
    p = chm_dispatch_lookup(name);
    if (p) {
        *out = (uint64_t)(uintptr_t)p;
        return 1;
    }
    p = chm_session_host_imp(s, name, chm_runtime_lookup(name), "runtime");
    if (p) {
        *out = (uint64_t)(uintptr_t)p;
        if ((*out >> 32) == 0x7au)
            chm_session_log(s, "sym %s -> host 0x%llx (runtime:%s)", name,
                            (unsigned long long)*out, chm_runtime_kind(name) ? chm_runtime_kind(name) : "?");
        return 1;
    }
    p = chm_session_host_imp(s, name, chm_frameworks_lookup(name), "frameworks");
    if (p) {
        *out = (uint64_t)(uintptr_t)p;
        return 1;
    }
    p = chm_session_host_imp(s, name, chm_swift_lookup(name), "swift");
    if (p) {
        *out = (uint64_t)(uintptr_t)p;
        return 1;
    }
    p = chm_session_host_imp(s, name, chm_gles_lookup(name), "gles");
    if (p) {
        *out = (uint64_t)(uintptr_t)p;
        return 1;
    }
    record_missing(s, image, name, weak);
    *out = 0;
    return 0;
}

chm_session *chm_session_create(void)
{
    chm_session *s = calloc(1, sizeof(*s));

    if (!s)
        return NULL;
    atomic_init(&s->exit_code, 0);
    s->exports = calloc(CHM_MAX_EXPORTS, sizeof(*s->exports));
    s->missing = calloc(CHM_MAX_MISSING, sizeof(*s->missing));
    s->classes = calloc(CHM_MAX_CLASSES, sizeof(*s->classes));
    s->methods = calloc(CHM_MAX_METHOD_REGS, sizeof(*s->methods));
    s->sels = calloc(CHM_MAX_SELS, sizeof(*s->sels));
    s->log_cap = 16384;
    s->log_buf = calloc(1, s->log_cap);
    if (!s->exports || !s->missing || !s->classes || !s->methods || !s->sels || !s->log_buf) {
        chm_session_destroy(s);
        return NULL;
    }
    chm_runtime_init();
    chm_pthread_init();
    chm_libc_set_session(s);
    chm_objc_session_init(s);
    if (!s->objc_methods) { chm_session_destroy(s); return NULL; }
    chm_foundation_init(s);
    chm_ui_init(s);
    chm_dispatch_set_session(s);
    return s;
}

void chm_session_destroy(chm_session *s)
{
    int i;

    if (!s)
        return;
    chm_pthread_stop();
    chm_dispatch_stop();
    chm_pthread_drain();
    chm_dispatch_reset();
    chm_guest_lock();
    chm_pthread_reset();
    chm_ui_shutdown(s);
    chm_foundation_shutdown();
    chm_objc_methods_reset(s);
    chm_blocks_reset();
    chm_io_reset();
    for (i = 0; i < s->image_count; i++)
        chm_close(&s->images[i]);
    if (s->sels) {
        for (i = 0; i < s->sel_count; i++)
            free(s->sels[i]);
        free(s->sels);
    }
    free(s->exports);
    free(s->missing);
    free(s->classes);
    free(s->methods);
    free(s->log_buf);
    chm_libc_set_session(NULL);
    free(s);
    chm_guest_unlock();
}

void chm_session_log(chm_session *s, const char *fmt, ...)
{
    if (!s) return;
    chm_guest_lock();
    va_list ap;
    char line[512];
    chm_session_touch();
    va_start(ap, fmt);
    chm_format(line, sizeof(line), fmt, ap);
    va_end(ap);
    trace_to_file(line);
#ifdef __ANDROID__
    __android_log_write(ANDROID_LOG_INFO, "ChimeraProbe", line);
#endif
    if (!s->log_buf) {
        chm_guest_unlock();
        return;
    }
    size_t n = strlen(line);
    if (s->log_len + n + 2 >= s->log_cap && n + 2 < s->log_cap) {
        const char *cut = strchr(s->log_buf + s->log_len / 4, '\n');
        size_t drop = cut ? (size_t)(cut + 1 - s->log_buf) : s->log_len;
        memmove(s->log_buf, s->log_buf + drop, s->log_len - drop + 1);
        s->log_len -= drop;
    }
    if (s->log_len + n + 2 < s->log_cap) {
        memcpy(s->log_buf + s->log_len, line, n);
        s->log_len += n;
        s->log_buf[s->log_len++] = '\n';
        s->log_buf[s->log_len] = 0;
    }
    chm_guest_unlock();
}

static void dir_of(const char *path, char *out, size_t cap)
{
    const char *slash = strrchr(path, '/');

    if (slash && (size_t)(slash - path) < cap) {
        size_t n = (size_t)(slash - path);

        memcpy(out, path, n);
        out[n] = 0;
    } else {
        snprintf(out, cap, ".");
    }
}

typedef struct {
    uintptr_t address;
} chm_initializer_call;

static int invoke_initializer(void *context)
{
    chm_initializer_call *call = context;
    void (*function)(void) = (void (*)(void))call->address;
    function();
    return 0;
}

static int image_has_executable_address(chm_session *s, uint64_t address)
{
    if (!s || !address) return 0;
    for (int i = 0; i < s->image_count; i++) {
        chm_image *img = &s->images[i];
        for (uint32_t j = 0; j < img->nsegs; j++) {
            chm_segment *seg = &img->segs[j];
            uint64_t start = seg->vmaddr + img->slide;
            if (seg->mapped && (seg->initprot & 4) && address >= start && address - start < seg->vmsize)
                return 1;
        }
    }
    return 0;
}

static int run_image_initializers(chm_session *s, int image_index)
{
    chm_image *img;
    uint32_t count = 0;
    if (!s || image_index < 0 || image_index >= s->image_count) return -1;
    img = &s->images[image_index];
    if (img->initializers_run) return 0;
    img->initializers_run = true;
    if (!img->executable) {
        chm_session_log(s, "initializer pass skipped image[%d]: unresolved fixups", image_index);
        return 0;
    }
    const char *limit_text = getenv("CHM_INIT_LIMIT");
    unsigned long limit = limit_text ? strtoul(limit_text, NULL, 10) : 0;
    for (uint32_t i = 0; i < img->nsegs; i++) {
        chm_segment *segment = &img->segs[i];
        for (uint32_t j = 0; j < segment->nsects; j++) {
            chm_section *section = &segment->sects[j];
            uint64_t section_start;
            uint64_t section_end;
            uint64_t *slots;
            uint64_t slot_count;
            if (strcmp(section->sect, "__mod_init_func") != 0 || section->size < sizeof(uint64_t)) continue;
            if (!segment->mapped || section->addr < segment->vmaddr ||
                section->addr - segment->vmaddr > segment->vmsize ||
                section->size > segment->vmsize - (section->addr - segment->vmaddr)) {
                chm_session_log(s, "initializer section invalid image[%d] segment[%u]", image_index, i);
                continue;
            }
            section_start = section->addr + img->slide;
            section_end = section_start + section->size;
            if (section_end < section_start) continue;
            slots = (uint64_t *)(uintptr_t)section_start;
            slot_count = section->size / sizeof(uint64_t);
            for (uint64_t k = 0; k < slot_count; k++) {
                uint64_t address = slots[k];
                chm_initializer_call call;
                int result;
                if (!address) continue;
                if (limit && count >= limit) {
                    chm_session_log(s, "initializer image[%d] stopped at configured limit=%lu", image_index, limit);
                    return 0;
                }
                if (!image_has_executable_address(s, address)) {
                    chm_session_log(s, "initializer image[%d] slot[%llu] target 0x%llx outside executable images",
                                    image_index, (unsigned long long)k, (unsigned long long)address);
                    continue;
                }
                call.address = (uintptr_t)address;
                chm_session_log(s, "initializer image[%d] slot[%llu] at 0x%llx",
                                image_index, (unsigned long long)k, (unsigned long long)address);
                result = chm_session_callback(s, invoke_initializer, &call);
                if (result < 0) {
                    chm_session_log(s, "initializer image[%d] slot[%llu] trapped rc=%d",
                                    image_index, (unsigned long long)k, result);
                    return -1;
                }
                count++;
            }
        }
    }
    chm_session_log(s, "initializer image[%d] completed count=%u", image_index, count);
    return 0;
}

int chm_session_load(chm_session *s, const char *exe_path)
{
    uint64_t next_base = CHM_DYLIB_BASE;
    int idx;
    uint32_t d;

    snprintf(s->exe_path, sizeof(s->exe_path), "%s", exe_path);
    dir_of(exe_path, s->app_dir, sizeof(s->app_dir));
    chm_frameworks_set_program_name(exe_path);
    chm_foundation_set_bundle(s->app_dir);

    if (chm_open(&s->images[0], exe_path)) {
        chm_session_log(s, "open main failed: %s", s->images[0].error);
        return -1;
    }
    snprintf(s->image_paths[0], sizeof(s->image_paths[0]), "%s", exe_path);
    s->image_count = 1;
    if (chm_map_default(&s->images[0])) {
        chm_session_log(s, "map main failed: %s", s->images[0].error);
        return -1;
    }

    for (idx = 0; idx < s->image_count; idx++) {
        char loader_dir[512];

        dir_of(s->image_paths[idx], loader_dir, sizeof(loader_dir));
        for (d = 0; d < s->images[idx].ndylibs && s->image_count < CHM_MAX_IMAGES; d++) {
            char path[512];
            int slot;
            uint64_t span;
            uint64_t slide;

            if (find_bundled_dylib(s, s->app_dir, loader_dir, s->images[idx].dylibs[d].name,
                                   path, sizeof(path)) != 0)
                continue;
            if (already_loaded(s, path))
                continue;
            if (strstr(path, "AltKit.framework/AltKit")) {
                chm_session_log(s, "altkit: using built-in replacement instead of %s", path);
                continue;
            }
            slot = s->image_count;
            if (chm_open(&s->images[slot], path)) {
                chm_session_log(s, "open dylib %s failed: %s", path, s->images[slot].error);
                continue;
            }
            span = (s->images[slot].vm_max - s->images[slot].vm_min + CHM_DYLIB_ALIGN - 1) &
                   ~(CHM_DYLIB_ALIGN - 1);
            if (!span)
                span = CHM_DYLIB_ALIGN;
            slide = next_base - s->images[slot].vm_min;
            if (chm_map(&s->images[slot], slide)) {
                chm_session_log(s, "map dylib %s failed: %s", path, s->images[slot].error);
                chm_close(&s->images[slot]);
                continue;
            }
            snprintf(s->image_paths[slot], sizeof(s->image_paths[slot]), "%s", path);
            s->image_count++;
            next_base += span;
            chm_session_log(s, "loaded dylib[%d]: %s", slot, path);
        }
    }

    for (idx = 0; idx < s->image_count; idx++)
        collect_exports(s, idx);

    for (idx = s->image_count - 1; idx >= 0; idx--) {
        s->images[idx].resolver = session_resolve;
        s->images[idx].resolver_context = s;
        if (chm_bind_image(&s->images[idx]) || chm_protect(&s->images[idx])) {
            chm_session_log(s, "bind[%d] failed: %s", idx, s->images[idx].error);
            return -1;
        }
        if (chm_tlv_setup_image(&s->images[idx])) {
            chm_session_log(s, "tlv[%d] failed: %s", idx, s->images[idx].error);
            return -1;
        }
        chm_session_log(s, "bound[%d]: bind=%u missing=%u rebase=%u exec=%d",
                        idx, s->images[idx].nfixup_bind, s->images[idx].nfixup_missing,
                        s->images[idx].nfixup_rebase, s->images[idx].executable);
    }

    for (idx = s->image_count - 1; idx >= 0; idx--)
        chm_objc_session_scan(s, idx);
    chm_objc_reconcile_classes(s);
    chm_objc_index_methods(s);
    chm_libc_publish_images(s);
    s->prepared = true;
    for (idx = s->image_count - 1; idx >= 0; idx--) {
        if (run_image_initializers(s, idx) < 0) {
            s->prepared = false;
            return -1;
        }
    }
    return 0;
}

int chm_session_load_image(chm_session *s, const char *path)
{
    uint64_t base = CHM_DYLIB_BASE;
    uint64_t slide;
    int idx;
    int slot;
    if (!s || !path || !s->prepared) return -1;
    if (already_loaded(s, path)) return 0;
    if (s->image_count >= CHM_MAX_IMAGES) {
        chm_session_log(s, "bundle load: image table full at %s", path);
        return -1;
    }
    for (idx = 0; idx < s->image_count; idx++) {
        uint64_t span = (s->images[idx].vm_max - s->images[idx].vm_min + CHM_DYLIB_ALIGN - 1) &
                        ~(CHM_DYLIB_ALIGN - 1);
        if (!span) span = CHM_DYLIB_ALIGN;
        base += span;
    }
    slot = s->image_count;
    if (chm_open(&s->images[slot], path)) {
        chm_session_log(s, "bundle load: open %s failed: %s", path, s->images[slot].error);
        return -1;
    }
    slide = base - s->images[slot].vm_min;
    if (chm_map(&s->images[slot], slide)) {
        chm_session_log(s, "bundle load: map %s failed: %s", path, s->images[slot].error);
        chm_close(&s->images[slot]);
        return -1;
    }
    snprintf(s->image_paths[slot], sizeof(s->image_paths[slot]), "%s", path);
    s->image_count = slot + 1;
    collect_exports(s, slot);
    s->images[slot].resolver = session_resolve;
    s->images[slot].resolver_context = s;
    if (chm_bind_image(&s->images[slot]) || chm_protect(&s->images[slot])) {
        chm_session_log(s, "bundle load: bind %s failed: %s", path, s->images[slot].error);
        return -1;
    }
    if (chm_tlv_setup_image(&s->images[slot])) {
        chm_session_log(s, "bundle load: tlv %s failed: %s", path, s->images[slot].error);
        return -1;
    }
    chm_session_log(s, "bound[%d]: bind=%u missing=%u rebase=%u exec=%d",
                    slot, s->images[slot].nfixup_bind, s->images[slot].nfixup_missing,
                    s->images[slot].nfixup_rebase, s->images[slot].executable);
    chm_objc_session_scan(s, slot);
    chm_objc_reconcile_classes(s);
    chm_objc_index_methods(s);
    chm_libc_publish_images(s);
    if (run_image_initializers(s, slot) < 0) return -1;
    chm_session_log(s, "loaded image[%d]: %s", slot, path);
    return slot;
}

static uintptr_t darwin_thread_pointer(void)
{
    uintptr_t value = 0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0, tpidrro_el0" : "=r"(value));
#endif
    return value;
}

static void chm_tls_prepare(chm_session *s)
{
    uintptr_t tp = darwin_thread_pointer() & ~(uintptr_t)0x3fff;
    size_t span = 1u << 20;
    if (!tp) {
        /* Android sets tpidrro_el0 to zero; guest code still reads it for
           local-exec thread locals.  Reserve a private block and point the
           register at it so those reads land on writable memory instead of
           faulting, then report it once. */
        void *anon = mmap(NULL, span, PROT_READ | PROT_WRITE,
                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (anon == MAP_FAILED) {
            if (s) chm_session_log(s, "tls: anonymous fallback failed: %s", strerror(errno));
            return;
        }
        tp = (uintptr_t)anon;
        if (s) chm_session_log(s, "tls: guest thread pointer at 0x%llx (register left untouched)",
                               (unsigned long long)tp);
        return;
#if defined(__aarch64__)
        __asm__ volatile("msr tpidrro_el0, %0" : : "r"(tp));
#endif
        if (s) chm_session_log(s, "tls: installed guest thread pointer at 0x%llx",
                               (unsigned long long)tp);
        return;
    }
    void *area = mmap((void *)tp, span, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (area == MAP_FAILED) {
        if (s && errno != EEXIST)
            chm_session_log(s, "tls: could not reserve %zu bytes at 0x%llx: %s",
                            span, (unsigned long long)tp, strerror(errno));
        return;
    }
    if (s) chm_session_log(s, "tls: reserved %zu bytes at 0x%llx", span, (unsigned long long)tp);
}

static int setup_env(void)
{
    char root[1024], path[1280], tmp[1024];
    if (!chm_foundation_prepare_home() ||
        !chm_foundation_map_path("/var/mobile", root, sizeof(root)) ||
        !chm_foundation_map_path("/var/mobile/tmp", tmp, sizeof(tmp))) return 0;
    snprintf(path, sizeof(path), "%s/Library/Caches", root);
    return setenv("HOME", root, 1) == 0 && setenv("CMC_HOME", root, 1) == 0 &&
           setenv("TMPDIR", tmp, 1) == 0 && setenv("CFFIXED_USER_HOME", root, 1) == 0 &&
           setenv("XDG_CACHE_HOME", path, 1) == 0;
}

/* Diagnostics appended after the normal log so the Android side can follow the
   launch past `run: entry returned 0`.  The main buffer is a ring that drops
   older lines once the guest starts producing messages, which hides exactly the
   part we need. */
static char g_trail[64 * 1024];
static size_t g_trail_len;


static volatile int g_watchdog_run;
static volatile uint64_t g_last_activity_ms;

static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

void chm_session_touch(void)
{
    g_last_activity_ms = monotonic_ms();
}

static void *session_watchdog(void *arg)
{
    chm_session *s = arg;
    (void)s;
    while (g_watchdog_run) {
        struct timespec pause = { 3, 0 };
        nanosleep(&pause, NULL);
        if (!g_watchdog_run)
            break;
        if (monotonic_ms() - g_last_activity_ms < 6000)
            continue;
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "ChimeraWatch", "idle for %llu ms",
                            (unsigned long long)(monotonic_ms() - g_last_activity_ms));
#else
        chm_session_log(s, "watchdog: guest idle for %llu ms",
                        (unsigned long long)(monotonic_ms() - g_last_activity_ms));
#endif
        DIR *dir = opendir("/proc/self/task");
        if (dir) {
            struct dirent *ent;
            int shown = 0;
            while ((ent = readdir(dir)) != NULL && shown < 14) {
                char path[128], comm[64] = {0}, stat[512] = {0};
                FILE *f;
                if (ent->d_name[0] < '0' || ent->d_name[0] > '9')
                    continue;
                snprintf(path, sizeof(path), "/proc/self/task/%s/comm", ent->d_name);
                f = fopen(path, "re");
                if (f) {
                    if (fgets(comm, sizeof(comm), f)) {
                        size_t n = strlen(comm);
                        if (n && comm[n - 1] == '\n')
                            comm[n - 1] = 0;
                    }
                    fclose(f);
                }
                snprintf(path, sizeof(path), "/proc/self/task/%s/stat", ent->d_name);
                f = fopen(path, "re");
                if (f) {
                    size_t n = fread(stat, 1, sizeof(stat) - 1, f);
                    stat[n] = 0;
                    fclose(f);
                }
                const char *close_paren = strrchr(stat, ')');
                char state = close_paren && close_paren[1] == ' ' ? close_paren[2] : '?';
#ifdef __ANDROID__
                __android_log_print(ANDROID_LOG_INFO, "ChimeraWatch", "tid=%s %s %c",
                                    ent->d_name, comm, state);
#else
                chm_session_log(s, "watchdog: tid=%s %s %c", ent->d_name, comm, state);
#endif
                shown++;
            }
            closedir(dir);
        }
    }
    return NULL;
}

static void trace_to_file(const char *text)
{
    const char *home = getenv("HOME");
    char path[600];
    FILE *f;
    if (!home || !text)
        return;
    snprintf(path, sizeof(path), "%s/../trace.log", home);
    f = fopen(path, "a");
    if (!f)
        return;
    fputs(text, f);
    fputc('\n', f);
    fclose(f);
}

void chm_session_note(const char *fmt, ...)
{
    va_list ap;
    size_t space, written;
    if (!fmt)
        return;
    space = sizeof(g_trail) - g_trail_len;
    if (space < 8)
        return;
    va_start(ap, fmt);
    written = (size_t)vsnprintf(g_trail + g_trail_len, space, fmt, ap);
    va_end(ap);
    if (written >= space)
        written = space - 1;
    g_trail_len += written;
    g_trail[g_trail_len++] = '\n';
    g_trail[g_trail_len] = 0;
}

const char *chm_session_trail(void)
{
    return g_trail;
}

int chm_session_run(chm_session *s, int argc, char **argv)
{
    if (!s || !s->prepared || !s->images[0].executable)
        return -1;
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "ChimeraWatch", "session run enter");
    chm_session_note("session run enter images=%d exec=%d", s->image_count, s->images[0].executable);
#endif
    g_watchdog_run = 1;
    chm_session_touch();
    {
        pthread_t watchdog;
        pthread_create(&watchdog, NULL, session_watchdog, s);
        pthread_detach(watchdog);
    }
    if (!setup_env()) {
        chm_session_log(s, "sandbox: could not prepare application directories: %s", strerror(errno));
        return -1;
    }
    chm_session_note("run: environment ready");
    chm_tls_prepare(s);
    chm_session_note("run: tls prepared, about to transfer to guest");
    s->exit_code = chm_session_execute(s, &s->images[0], argc, argv);
    g_watchdog_run = 0;
    chm_session_note("run: entry returned %d", s->exit_code);
    chm_objc_dump_trace(s);
    return s->exit_code;
}


int chm_session_symbolize(chm_session *s, uint64_t address, char *out, size_t cap)
{
    int i;
    if (!s || !out || !cap) return 0;
    out[0] = 0;
    for (i = 0; i < s->image_count; i++) {
        chm_image *img = &s->images[i];
        uint64_t start = img->vm_min + img->slide;
        uint64_t end = img->vm_max + img->slide;
        uint64_t offset;
        const char *best = NULL;
        uint64_t best_value = 0;
        uint32_t k;
        if (address < start || address >= end) continue;
        offset = address - img->slide;
        for (k = 0; k < img->nsyms; k++) {
            chm_symbol *sym = &img->syms[k];
            if ((sym->type & 0x0e) != 0x0e) continue;
            if (!sym->name[0] || sym->value < img->vm_min || sym->value > offset) continue;
            if (best && sym->value <= best_value) continue;
            best = sym->name;
            best_value = sym->value;
        }
        if (best)
            snprintf(out, cap, "%s+0x%llx", best, (unsigned long long)(offset - best_value));
        else
            snprintf(out, cap, "image[%d]+0x%llx", i, (unsigned long long)(address - start));
        return 1;
    }
    return 0;
}

void chm_session_report(chm_session *s, char *out, size_t cap)
{
    if (!s || !out || !cap) return;
    /* Reporting must never deadlock the UI thread if the guest still holds
       the gate; read the buffer unlocked in that case. */
    int locked = chm_guest_trylock();
    out[0] = 0;
    snprintf(out, cap, "%s%s%s", s->fault[0] ? s->fault : "", s->fault[0] ? "\n" : "", s->log_buf ? s->log_buf : "");
    if (s->missing_count > 0) {
        size_t used = strlen(out);
        snprintf(out + used, cap - used, "missing distinct=%d:", s->missing_count);
        for (int i = 0; i < s->missing_count; i++) {
            used = strlen(out);
            snprintf(out + used, cap - used, " %s", s->missing[i].name);
        }
        used = strlen(out);
        snprintf(out + used, cap - used, "\n");
    }
    if (locked)
        chm_guest_unlock();
}
