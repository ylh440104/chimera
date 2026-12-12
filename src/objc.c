#include "chm_session.h"
#include "chm_scene.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHM_FAST_DATA_MASK 0x00007ffffffffff8ull
#define CHM_METHOD_LIST_SMALL 0x80000000u

typedef struct {
    uint32_t flags;
    uint32_t instance_start;
    uint32_t instance_size;
    uint32_t reserved;
    const uint8_t *ivar_layout;
    const char *name;
    const void *methods;
    const void *protocols;
    const void *ivars;
    const void *weak_ivar_layout;
    const void *properties;
} chm_class_ro;

typedef struct {
    void *isa;
    void *superclass;
    void *cache;
    void *vtable;
    uint64_t bits;
} chm_objc_class;

typedef struct {
    const char *name;
    const char *types;
    void *imp;
} chm_classic_method;

typedef struct {
    int32_t name_offset;
    int32_t types_offset;
    int32_t imp_offset;
} chm_small_method;

typedef struct {
    uint32_t entsize_and_flags;
    uint32_t count;
} chm_method_list;

extern void chm_objc_msgSend_trampoline(void);
extern void chm_objc_msgSendSuper2_trampoline(void);
static void *alloc_impl(void *cls);
static void *alloc_method(void *cls, const char *sel);
static void *new_method(void *cls, const char *sel);
static void *class_method(void *self, const char *sel);

static chm_session *g_active_session;
static uint8_t g_empty_cache[64];
static uint8_t g_block_isa[64];
static uint8_t g_cfstr_isa[64];

int chm_is_block(void *object)
{
    return object && *(void **)object == g_block_isa;
}

static chm_class_ro *ro_of(chm_objc_class *c)
{
    if (!c)
        return NULL;
    chm_class_ro *host = chm_foundation_class_ro(c);
    if (host)
        return host;
    return (chm_class_ro *)(uintptr_t)(c->bits & CHM_FAST_DATA_MASK);
}

static const char *class_name(chm_objc_class *c)
{
    chm_class_ro *ro = ro_of(c);

    return ro ? ro->name : NULL;
}

typedef struct {
    void *cls;
    size_t size;
} chm_class_size;

static chm_class_size g_class_sizes[1024];
static int g_class_size_count;

typedef struct {
    uint32_t entsize, count;
} chm_ivar_list;

typedef struct {
    uint32_t *offset;
    const char *name;
    const char *type;
    uint32_t align, size;
} chm_ivar;

static size_t class_size(chm_objc_class *c)
{
    chm_class_ro *ro;

    if (!c) return 0;
    for (int i = 0; i < g_class_size_count; i++)
        if (g_class_sizes[i].cls == c) return g_class_sizes[i].size;
    ro = ro_of(c);
    return ro ? (size_t)ro->instance_size : 0;
}

static int pointer_in_session_images(chm_session *s, uint64_t pointer)
{
    int i;
    if (!s) return 0;
    for (i = 0; i < s->image_count; i++) {
        uint64_t start = s->images[i].vm_min + s->images[i].slide;
        uint64_t end = s->images[i].vm_max + s->images[i].slide;
        if (pointer >= start && pointer < end) return 1;
    }
    return 0;
}

static chm_objc_class *correct_class_pointer(chm_objc_class *c)
{
    int i;
    if (!c) return NULL;
    if (chm_foundation_class_ro(c)) return c;
    if (pointer_in_session_images(g_active_session, (uint64_t)(uintptr_t)c)) return c;
    if (!g_active_session) return c;
    for (i = 0; i < g_active_session->image_count; i++) {
        chm_image *img = &g_active_session->images[i];
        uint64_t slide = img->slide;
        uint64_t corrected = (uint64_t)(uintptr_t)c - slide;
        if (corrected >= img->vm_min && corrected < img->vm_max) {
            chm_session_log(g_active_session,
                            "class pointer %p looks double slid in image[%d], corrected to %p",
                            (void *)c, i, (void *)(uintptr_t)corrected);
            return (chm_objc_class *)(uintptr_t)corrected;
        }
    }
    return c;
}

static size_t reconcile_class(chm_objc_class *c, int depth)
{
    chm_class_ro *ro;
    size_t start, size, own, super_size;

    if (!c || depth > 32) return 0;
    c = correct_class_pointer(c);
    if (!chm_foundation_class_ro(c) && !pointer_in_session_images(g_active_session, (uint64_t)(uintptr_t)c)) {
        if (g_active_session && depth < 2)
            chm_session_log(g_active_session, "class %p is outside every image, skipped", (void *)c);
        return 0;
    }
    for (int i = 0; i < g_class_size_count; i++)
        if (g_class_sizes[i].cls == c) return g_class_sizes[i].size;
    ro = ro_of(c);
    if (!ro) return 0;
    if (c->superclass && !chm_foundation_class_ro(c->superclass) &&
        !pointer_in_session_images(g_active_session, (uint64_t)(uintptr_t)c->superclass)) {
        chm_objc_class *fixed = correct_class_pointer(c->superclass);
        if (fixed != c->superclass && pointer_in_session_images(g_active_session, (uint64_t)(uintptr_t)fixed)) {
            c->superclass = fixed;
        }
    }
    if (c->superclass &&
        !chm_foundation_class_ro(c->superclass) &&
        !pointer_in_session_images(g_active_session, (uint64_t)(uintptr_t)c->superclass)) {
        if (g_active_session) {
            const char *owner = class_name(c);
            chm_session_log(g_active_session, "class %s has superclass %p outside every image",
                            owner ? owner : "?", (void *)c->superclass);
        }
        super_size = 0;
    } else {
        super_size = c->superclass ? reconcile_class(c->superclass, depth + 1) : 0;
    }
    start = ro->instance_start;
    size = ro->instance_size;
    own = size > start ? size - start : size;
    if (start && start < super_size && size > start) {
        size_t delta = super_size - start;
        chm_ivar_list *list = (chm_ivar_list *)ro->ivars;
        if (list && list->count < 4096) {
            size_t stride = list->entsize & 0xfffcu;
            if (stride < sizeof(chm_ivar)) stride = sizeof(chm_ivar);
            for (uint32_t i = 0; i < list->count; i++) {
                chm_ivar ivar;
                memcpy(&ivar, (const char *)list + sizeof(*list) + (size_t)i * stride, sizeof(ivar));
                if (ivar.offset) *ivar.offset += (uint32_t)delta;
            }
        }
        size = super_size + own;
    }
    if (g_class_size_count < (int)(sizeof(g_class_sizes) / sizeof(*g_class_sizes))) {
        g_class_sizes[g_class_size_count].cls = c;
        g_class_sizes[g_class_size_count].size = size;
        g_class_size_count++;
    }
    return size;
}

void chm_objc_reconcile_classes(chm_session *s)
{
    g_class_size_count = 0;
    if (!s) return;
    for (int i = 0; i < s->class_count; i++) reconcile_class(s->classes[i].cls, 0);
}

static int chm_page_readable(const void *pointer);
#include "objc_methods.inc"
#include "objc_extra.inc"

#define CHM_TRACE_RING 48

typedef struct {
    char cls[64];
    char sel[64];
    void *imp;
} chm_trace_entry;

static chm_trace_entry g_trace[CHM_TRACE_RING];
static unsigned g_trace_pos;
static unsigned g_trace_total;

static void trace_msg(const char *cls, const char *sel, void *imp)
{
    chm_trace_entry *e = &g_trace[g_trace_pos % CHM_TRACE_RING];

    snprintf(e->cls, sizeof(e->cls), "%s", cls ? cls : "?");
    snprintf(e->sel, sizeof(e->sel), "%s", sel ? sel : "?");
    e->imp = imp;
    if (g_trace_total < 400 && g_active_session)
        chm_session_log(g_active_session, "msg %s %s -> %p",
                        cls ? cls : "?", sel ? sel : "?", imp);
    g_trace_pos++;
    g_trace_total++;
}

static const char *class_name_of(chm_objc_class *c)
{
    chm_class_ro *ro = ro_of(c);

    return ro && ro->name ? ro->name : "?";
}

void chm_objc_dump_trace(chm_session *s)
{
    unsigned start;
    unsigned i;

    if (!s)
        return;
    chm_session_log(s, "msg trace (last %u of %u):", g_trace_total < CHM_TRACE_RING ? g_trace_total : CHM_TRACE_RING, g_trace_total);
    start = g_trace_total > CHM_TRACE_RING ? g_trace_total - CHM_TRACE_RING : 0;
    for (i = start; i < g_trace_total; i++) {
        chm_trace_entry *e = &g_trace[i % CHM_TRACE_RING];

        chm_session_log(s, "  [%s %s] -> %p", e->cls, e->sel, e->imp);
    }
}

int chm_objc_session_add_method(chm_session *s, const chm_method_reg *m)
{
    if (!s || !m || !m->sel[0])
        return -1;
    if (s->method_count >= CHM_MAX_METHOD_REGS)
        return -1;
    s->methods[s->method_count] = *m;
    s->methods[s->method_count].owner = m->owner ? m->owner : NULL;
    s->method_count++;
    return 0;
}

static void *lookup_registered(chm_session *s, const char *sel, int class_only, void *target_class)
{
    if (!s || !sel)
        return NULL;
    for (int i = 0; i < s->method_count; ++i) {
        if (strcmp(s->methods[i].sel, sel) != 0)
            continue;
        if (class_only) {
            if (target_class && s->methods[i].cls == target_class)
                return s->methods[i].imp;
        } else if (!s->methods[i].cls) {
            return s->methods[i].imp;
        }
    }
    return NULL;
}

static int chm_page_readable(const void *pointer)
{
    unsigned char residency = 0;
    uintptr_t address = (uintptr_t)pointer;
    long page = sysconf(_SC_PAGESIZE);
    if (!address) return 0;
    if (page <= 0) page = 4096;
    address &= ~((uintptr_t)page - 1);
    return mincore((void *)address, (size_t)page, &residency) == 0;
}

static void *readable_class_pointer(void *object)
{
    void *isa;
    if (!object) return NULL;
    if ((uintptr_t)object & 1u) return NULL;
    if (!chm_page_readable(object)) return NULL;
    isa = *(void **)object;
    if (!isa || ((uintptr_t)isa & 7u)) return NULL;
    if (!chm_page_readable(isa)) return NULL;
    {
        void *superclass = ((chm_objc_class *)isa)->superclass;
        if (superclass && (((uintptr_t)superclass & 7u) || !chm_page_readable(superclass)))
            return NULL;
        uint64_t bits = ((chm_objc_class *)isa)->bits;
        if (bits) {
            void *ro = (void *)(uintptr_t)(bits & 0x00007ffffffffff8ull);
            if (((uintptr_t)ro & 7u) || !chm_page_readable(ro))
                return NULL;
        }
    }
    return isa;
}

static void log_bad_receiver(const char *sel, void *object)
{
    char preview[64];
    size_t used = 0;
    uintptr_t value = (uintptr_t)object;
    if (!g_active_session) return;
    preview[0] = 0;
    for (int i = 0; i < 32; i++) {
        unsigned char byte = (unsigned char)((value >> (i * 8)) & 0xff);
        if (!byte) break;
        preview[used++] = (byte >= 0x20 && byte < 0x7f) ? (char)byte : '.';
        if (used + 1 >= sizeof(preview)) break;
    }
    preview[used] = 0;
    chm_session_log(g_active_session, "receiver 0x%llx for %s is not an object (bytes \"%s\") from lr 0x%llx",
                    (unsigned long long)value, sel ? sel : "?", preview, (unsigned long long)chm_trap_lr());
}

/* Tencent's MSDK performs network/attribution work during launch and dereferences
   configuration that only exists in a real iOS account environment.  Unity does
   not need it to render; keep the lifecycle object alive but skip the work. */
static void *msdk_lifecycle_stub(void *self, const char *sel)
{
    if (g_active_session)
        chm_session_log(g_active_session, "msdk: skipping %s", sel ? sel : "?");
    if (sel && !strcmp(sel, "sharedInstance"))
        return chm_foundation_alloc_obj("MSDKLifeCycle", 0);
    return self;
}

static int msdk_override(const char *cls, const char *sel, void **out)
{
    if (!cls || !sel)
        return 0;
    /* Analytics/push SDKs only add networking and attribution.  They are not
       required to render a single-player title, and their C++ internals
       dereference live-account state we cannot provide.  Neutralise their
       Objective-C entry points. */
    if (!strncmp(cls, "MSDK", 4) || !strncmp(cls, "TGP", 3) ||
        !strncmp(cls, "TPNS", 4) || !strncmp(cls, "XGTPNS", 6)) {
        *out = (void *)msdk_lifecycle_stub;
        return 1;
    }
    return 0;
}

static void *chm_missing_imp(void *self, const char *sel)
{
    if (g_active_session)
        chm_session_log(g_active_session, "missing imp: %c[%s %s]",
                        '+',
                        class_name_of((chm_objc_class *)self), sel ? sel : "?");
    return NULL;
}

static void *resolve_imp(void *self, const char *sel, int report)
{
    chm_objc_class *c;
    int depth = 0;
    void *fallback;
    const char *origin;

    if (!self || !sel)
        return NULL;
    if ((uintptr_t)self < 0x10000u) {
        if (g_active_session)
            chm_session_log(g_active_session, "invalid receiver %p for %s", self, sel);
        return NULL;
    }
    {
        void *isa = readable_class_pointer(self);
        if (!isa) {
            if (report) log_bad_receiver(sel, self);
            return NULL;
        }
        origin = class_name_of((chm_objc_class *)isa);
        c = (chm_objc_class *)isa;
    }
    if (!c) {
        trace_msg("nil-isa", sel, NULL);
        return NULL;
    }
    {
        void *override = NULL;
        if (msdk_override(origin, sel, &override)) {
            trace_msg(origin, sel, override);
            return override;
        }
        if (origin && !strncmp(origin, "UnityAppController", 19) &&
            (!strcmp(sel, "createUnityViewImpl") ||
             !strcmp(sel, "createViewHierarchyImpl") ||
             !strcmp(sel, "createViewHierarchy"))) {
            /* These are Unity's optional private hooks.  Returning a concrete
               IMP instead of nil makes the launcher take its normal fallback
               route to createUnityView/createRootViewController. */
            chm_session_log(g_active_session, "unity: optional %s absent; using no-op hook", sel);
            trace_msg(origin, sel, (void *)chm_missing_imp);
            return (void *)chm_missing_imp;
        }
    }
    while (c && depth < 64) {
        if (((uintptr_t)c & 7u) || !chm_page_readable(c)) {
            if (report && g_active_session)
                chm_session_log(g_active_session, "broken superclass for %s at %p", sel, (void *)c);
            break;
        }
        objc_method *method = method_local(c, sel);
        void *imp = method ? method->imp : NULL;

        if (imp) {
            trace_msg(origin, sel, imp);
            return imp;
        }
        c = (chm_objc_class *)c->superclass;
        depth++;
    }
    if (!strcmp(sel, "alloc") || !strcmp(sel, "allocWithZone:"))
        fallback = (void *)alloc_method;
    else if (!strcmp(sel, "new"))
        fallback = (void *)new_method;
    else if (!strcmp(sel, "class"))
        fallback = (void *)class_method;
    else {
        fallback = chm_scene_method(self, sel);
        if (!fallback)
            fallback = lookup_registered(g_active_session, sel, 0, NULL);
    }
    if (!fallback && class_receiver(self)) {
        void *lookup_class_object = NULL;
        const char *lookup_class = origin;
        for (int i = 0; g_active_session && i < g_active_session->class_count; ++i) {
            if (g_active_session->classes[i].meta == self) {
                lookup_class = g_active_session->classes[i].name;
                lookup_class_object = g_active_session->classes[i].cls;
                break;
            }
        }
        if (class_receiver(((chm_objc_class *)self)->isa))
            lookup_class = class_name((chm_objc_class *)((chm_objc_class *)self)->isa);
        if (!lookup_class_object)
            lookup_class_object = chm_foundation_lookup_class(lookup_class);
        if (!fallback)
            fallback = lookup_registered(g_active_session, sel, 1, lookup_class_object);
        if (!fallback)
            fallback = chm_foundation_lookup_method(lookup_class, sel);
    }
    if (!fallback && report) {
        /* A guest class asked for a selector we never registered.  Returning
           NULL makes callers that cache IMPs branch to address zero, which
           kills the whole launch.  Hand back a stub that logs and yields nil
           so the surrounding Objective-C code can continue. */
        int guest = 0;
        for (int i = 0; g_active_session && i < g_active_session->class_count; ++i)
            if (g_active_session->classes[i].cls == (void *)c ||
                g_active_session->classes[i].meta == (void *)c) {
                guest = 1;
                break;
            }
        if (guest) {
            chm_session_log(g_active_session, "selector miss: %c[%s %s] (stubbed)",
                            class_receiver(self) ? '+' : '-', origin, sel);
            fallback = (void *)chm_missing_imp;
        }
    }
    trace_msg(origin, sel, fallback);
    return fallback;
}

void *chm_objc_resolve_imp(void *self, const char *sel)
{
    return resolve_imp(self, sel, 1);
}

void *chm_objc_find_imp(void *self, const char *sel)
{
    return resolve_imp(self, sel, 0);
}

int chm_objc_class_responds_to_selector(void *cls, const char *sel)
{
    chm_objc_class *c = (chm_objc_class *)cls;
    int depth = 0;
    if (!c || !sel) return 0;
    while (c && depth < 64) {
        if (method_local(c, sel) != NULL) return 1;
        c = (chm_objc_class *)c->superclass;
        depth++;
    }
    if (class_receiver(cls)) {
        const char *name = class_receiver((void *)((chm_objc_class *)cls)->isa) ?
            class_name((chm_objc_class *)((chm_objc_class *)cls)->isa) : class_name((chm_objc_class *)cls);
        void *class_object = chm_foundation_lookup_class(name);
        if (chm_foundation_lookup_method(name, sel)) return 1;
        if (lookup_registered(g_active_session, sel, 1, class_object)) return 1;
    }
    return 0;
}

void chm_objc_record_probe(const char *sel, int answer)
{
    trace_msg("probe", sel, (void *)(intptr_t)answer);
}

int chm_objc_is_kind(void *obj, const char *name)
{
    if (!obj || !name) return 0;
    chm_objc_class *cls = *(chm_objc_class **)obj;
    for (int depth = 0; cls && depth < 64; depth++, cls = cls->superclass) {
        const char *current = class_name(cls);
        if (current && !strcmp(current, name)) return 1;
    }
    return 0;
}

void *chm_objc_resolve_super2_imp(void *super_ptr, const char *sel)
{
    void **s = (void **)super_ptr;
    chm_objc_class *c;
    int depth = 0;

    if (!s || !sel)
        return NULL;
    c = (chm_objc_class *)s[1];
    if (c)
        c = (chm_objc_class *)c->superclass;
    while (c && depth < 64) {
        objc_method *method = method_local(c, sel);
        void *imp = method ? method->imp : NULL;

        if (imp)
            return imp;
        c = (chm_objc_class *)c->superclass;
        depth++;
    }
    void *fallback = lookup_registered(g_active_session, sel, 0, NULL);
    return fallback ? fallback : chm_foundation_lookup_method(class_name(c), sel);
}

void chm_objc_session_init(chm_session *s)
{
    g_active_session = s;
    s->objc_methods = calloc(1, sizeof(*s->objc_methods));
    g_trace_pos = g_trace_total = 0;
    s->class_count = 0;
    s->sel_count = 0;
}

static bool in_image(chm_image *img, uint64_t addr, uint64_t size)
{
    uint32_t i;

    if (!addr || addr + size < addr)
        return false;
    for (i = 0; i < img->nsegs; i++) {
        chm_segment *seg = &img->segs[i];

        if (!seg->vmsize || !strcmp(seg->name, "__PAGEZERO"))
            continue;
        uint64_t start = seg->vmaddr + img->slide;

        if (addr >= start && addr + size <= start + seg->vmsize)
            return true;
    }
    return false;
}

void chm_objc_session_scan(chm_session *s, int img_idx)
{
    chm_image *img = &s->images[img_idx];
    uint32_t i;
    uint32_t k;
    int added = 0;

    for (i = 0; i < img->nsegs; i++) {
        chm_segment *seg = &img->segs[i];

        for (k = 0; k < seg->nsects; k++) {
            chm_section *sec = &seg->sects[k];
            uint64_t *slots;
            uint64_t count;
            uint64_t j;

            if (strcmp(sec->sect, "__objc_classlist") != 0)
                continue;
            slots = (uint64_t *)(uintptr_t)(sec->addr + img->slide);
            count = sec->size / 8;
            for (j = 0; j < count; j++) {
                uint64_t raw = slots[j];
                chm_objc_class *c;
                const char *name;

                if (!raw || !in_image(img, raw, sizeof(chm_objc_class)))
                    continue;
                c = (chm_objc_class *)(uintptr_t)raw;
                name = class_name(c);
                if (!name || !in_image(img, (uint64_t)(uintptr_t)name, 1))
                    continue;
                if (s->class_count >= CHM_MAX_CLASSES)
                    continue;
                chm_objc_cls_entry *e = &s->classes[s->class_count++];
                snprintf(e->name, sizeof(e->name), "%s", name);
                e->cls = c;
                e->meta = c->isa;
                e->image_index = img_idx;
                added++;
            }
        }
    }
    if (added)
        chm_session_log(s, "objc[%d]: registered %d classes", img_idx, added);
}

void *chm_objc_session_get_class(chm_session *s, const char *name)
{
    int i;

    if (!s || !name)
        return NULL;
    for (i = 0; i < s->class_count; i++) {
        if (strcmp(s->classes[i].name, name) == 0)
            return s->classes[i].cls;
    }
    return NULL;
}

void *chm_objc_session_get_metaclass(chm_session *s, const char *name)
{
    int i;

    if (!s || !name)
        return NULL;
    for (i = 0; i < s->class_count; i++) {
        if (strcmp(s->classes[i].name, name) == 0)
            return s->classes[i].meta;
    }
    return NULL;
}

static void *sel_register_impl(const char *name)
{
    chm_session *s = g_active_session;
    int i;

    if (!name)
        return NULL;
    if (!s)
        return (void *)name;
    for (i = 0; i < s->sel_count; i++) {
        if (strcmp(s->sels[i], name) == 0)
            return s->sels[i];
    }
    if (s->sel_count < CHM_MAX_SELS) {
        char *copy = strdup(name);

        if (copy) {
            s->sels[s->sel_count++] = copy;
            return copy;
        }
    }
    return (void *)name;
}

const char *chm_objc_class_name(void *cls)
{
    return cls ? class_name(cls) : NULL;
}

void *chm_objc_get_class(const char *name)
{
    void *cls = chm_objc_session_get_class(g_active_session, name);
    return cls ? cls : chm_foundation_lookup_class(name);
}

static void *get_class_impl(const char *name)
{
    return chm_objc_get_class(name);
}

static void *get_metaclass_impl(const char *name)
{
    void *cls = chm_objc_session_get_metaclass(g_active_session, name);
    return cls ? cls : chm_foundation_lookup_metaclass(name);
}

static void *object_get_class_impl(void *obj)
{
    return obj ? *(void **)obj : NULL;
}

static int class_receiver(void *obj)
{
    if (!obj) return 0;
    if (chm_foundation_class_ro(obj)) return 1;
    if (g_active_session)
        for (int i = 0; i < g_active_session->class_count; ++i)
            if (g_active_session->classes[i].cls == obj || g_active_session->classes[i].meta == obj)
                return 1;
    return 0;
}

static void *class_method(void *self, const char *sel)
{
    (void)sel;
    return class_receiver(self) ? self : object_get_class_impl(self);
}

static void *alloc_impl(void *cls)
{
    if (!cls) return NULL;
    if (chm_foundation_class_ro(cls)) return chm_foundation_alloc_class(cls, 0);
    size_t sz = class_size(cls);
    if (sz < 16) sz = 16;
    void *obj = calloc(1, sz);
    if (obj) *(void **)obj = cls;
    return obj;
}

static void *alloc_method(void *cls, const char *sel)
{
    (void)sel;
    return class_receiver(cls) ? alloc_impl(cls) : NULL;
}

static void *alloc_init_impl(void *cls)
{
    void *obj = alloc_impl(cls);
    return obj ? chm_objc_send0(obj, "init") : NULL;
}

static void *new_method(void *cls, const char *sel)
{
    (void)sel;
    return class_receiver(cls) ? alloc_init_impl(cls) : NULL;
}

static void *alloc_zone_impl(void *cls, void *zone)
{
    (void)zone;
    return alloc_impl(cls);
}

static void *retain_impl(void *obj)
{
    return obj;
}

static void release_impl(void *obj)
{
    chm_foundation_cf_release(obj);
}

static void store_strong_impl(void **slot, void *obj)
{
    if (!slot || *slot == obj) return;
    void *previous = *slot;
    *slot = chm_foundation_cf_retain(obj);
    release_impl(previous);
}

static void *autorelease_push_impl(void)
{
    return NULL;
}

static void autorelease_pop_impl(void *ctx)
{
    (void)ctx;
}

#include "blocks.inc"

void *chm_objc_msgSend_bridge(void)
{
    return (void *)chm_objc_msgSend_trampoline;
}

void *chm_objc_msgSendSuper2_bridge(void)
{
    return (void *)chm_objc_msgSendSuper2_trampoline;
}

void *chm_objc_cfstr_isa(void)
{
    return g_cfstr_isa;
}

void chm_objc_set_cfstr_isa(void *isa)
{
    memset(g_cfstr_isa, 0, sizeof(g_cfstr_isa));
    if (isa)
        memcpy(g_cfstr_isa, isa, sizeof(chm_objc_class));
}

void *chm_objc_send0(void *obj, const char *sel)
{
    void *(*fn)(void *, const char *);

    if (!obj || !sel)
        return NULL;
    fn = (void *(*)(void *, const char *))chm_objc_resolve_imp(obj, sel);
    if (!fn)
        return NULL;
    return fn(obj, sel);
}

void *chm_objc_send1(void *obj, const char *sel, void *a)
{
    void *(*fn)(void *, const char *, void *);
    if (!obj || !sel)
        return NULL;
    fn = (void *(*)(void *, const char *, void *))chm_objc_resolve_imp(obj, sel);
    if (!fn) {
        signed char (*pred)(void *, const char *, void *) =
            (signed char (*)(void *, const char *, void *))chm_objc_find_imp(obj, sel);
        if (pred)
            return (void *)(intptr_t)pred(obj, sel, a);
        return NULL;
    }
    return fn(obj, sel, a);
}

void *chm_objc_send2(void *obj, const char *sel, void *a, void *b)
{
    void *(*fn)(void *, const char *, void *, void *);

    if (!obj || !sel)
        return NULL;
    fn = (void *(*)(void *, const char *, void *, void *))chm_objc_resolve_imp(obj, sel);
    if (!fn)
        return NULL;
    return fn(obj, sel, a, b);
}

void *chm_objc_send3(void *obj, const char *sel, void *a, void *b, void *c)
{
    void *(*fn)(void *, const char *, void *, void *, void *);

    if (!obj || !sel)
        return NULL;
    fn = (void *(*)(void *, const char *, void *, void *, void *))chm_objc_resolve_imp(obj, sel);
    if (!fn)
        return NULL;
    return fn(obj, sel, a, b, c);
}

void *chm_objc_new_object(const char *cls_name)
{
    void *cls = chm_objc_session_get_class(g_active_session, cls_name);
    void *obj;

    if (!cls)
        cls = chm_foundation_lookup_class(cls_name);
    if (!cls)
        return NULL;
    obj = alloc_impl(cls);
    if (!obj)
        return NULL;
    return chm_objc_send0(obj, "init");
}

static void *hook_get_class;

static int set_hook_get_class(void *hook, void **previous)
{
    if (previous) *previous = hook_get_class;
    hook_get_class = hook;
    return 1;
}


static void *class_superclass_impl(void *cls)
{
    return cls ? ((chm_objc_class *)cls)->superclass : NULL;
}

static void *sel_get_uid_impl(const char *name)
{
    return sel_register_impl(name);
}

static signed char class_responds_impl(void *cls, void *selector)
{
    return instance_method((chm_objc_class *)cls, (const char *)selector) ? 1 : 0;
}

static signed char class_conforms_impl(void *cls, void *protocol)
{
    (void)cls;
    return protocol ? 1 : 0;
}

static void *construct_instance_impl(void *cls, void *bytes, size_t extra)
{
    void *object = alloc_impl(cls);
    (void)bytes;
    (void)extra;
    return object;
}

static void *allocate_object_impl(void *cls, size_t extra)
{
    (void)extra;
    return alloc_impl(cls);
}

static void *get_size_alignment_impl(const char *type, size_t *size, size_t *alignment)
{
    size_t width = 8;
    size_t align = 8;
    if (type && type[0] == 'c') width = 1;
    else if (type && type[0] == 's') width = 2;
    else if (type && type[0] == 'i') { width = 4; align = 4; }
    else if (type && type[0] == 'I') { width = 4; align = 4; }
    else if (type && type[0] == 'f') { width = 4; align = 4; }
    else if (type && type[0] == 'q') { width = 8; }
    else if (type && type[0] == 'd') { width = 8; }
    if (size) *size = width;
    if (alignment) *alignment = align;
    if (!type) return NULL;
    while (*type && *type != '}') type++;
    return (void *)type;
}

static void ns_logv_impl(void *arguments)
{
    (void)arguments;
}

void *chm_objc_session_lookup(chm_session *s, const char *name)
{
    static const struct {
        const char *name;
        void *addr;
    } table[] = {
        { "_class_addIvar", class_add_ivar_impl },
        { "_class_addProperty", class_add_property_impl },
        { "_class_addProtocol", class_add_protocol_impl },
        { "_class_copyIvarList", class_copy_ivars_impl },
        { "_class_copyPropertyList", class_copy_properties_impl },
        { "_class_getInstanceVariable", class_ivar_impl },
        { "_class_replaceMethod", class_replace_method_impl },
        { "_ivar_getOffset", ivar_offset_impl },
        { "_object_getIvar", object_get_ivar_impl },
        { "_object_setIvar", object_set_ivar_impl },
        { "_method_setImplementation", method_set_imp_impl },
        { "_protocol_getMethodDescription", protocol_method_description },
        { "_objc_loadWeak", load_weak_impl },
        { "_objc_setProperty", set_property_impl },
        { "_objc_msgSendSuper", (void *)chm_objc_msgSendSuper2_trampoline },
        { "_exception_raise", exception_raise_impl },
        { "_exception_raise_state", exception_raise_impl },
        { "_exception_raise_state_identity", exception_raise_impl },
        { "_objc_exception_rethrow", objc_terminate_impl },
        { "_objc_terminate", objc_terminate_impl },
        { "_NSGetUncaughtExceptionHandler", uncaught_handler_impl },
        { "_imp_implementationWithBlock", imp_from_block_impl },
        { "_class_getSuperclass", class_superclass_impl },
        { "_sel_getUid", sel_get_uid_impl },
        { "_class_respondsToSelector", class_responds_impl },
        { "_class_conformsToProtocol", class_conforms_impl },
        { "_objc_constructInstance", construct_instance_impl },
        { "_NSAllocateObject", allocate_object_impl },
        { "_NSGetSizeAndAlignment", get_size_alignment_impl },
        { "_NSLogv", ns_logv_impl },
        { "_class_getName", class_get_name_impl },
        { "_class_isMetaClass", class_is_meta_impl },
        { "_object_isClass", object_is_class_impl },
        { "_object_setClass", object_set_class_impl },
        { "_ivar_getName", ivar_get_name_impl },
        { "_sel_getName", sel_get_name_impl },
        { "_protocol_getName", protocol_get_name_impl },
        { "_method_copyReturnType", method_copy_return_type_impl },
        { "_property_getName", property_get_name_impl },
        { "_property_getAttributes", property_get_attrs_impl },
        { "_property_copyAttributeValue", property_copy_attr_value_impl },
        { "_property_copyAttributeList", property_copy_attr_list_impl },
        { "_objc_getRequiredClass", objc_required_class_impl },
        { "_objc_copyClassNamesForImage", objc_class_names_for_image_impl },
        { "_objc_allocateClassPair", objc_allocate_pair_impl },
        { "_objc_registerClassPair", objc_register_pair_impl },
        { "_objc_initializeClassPair", objc_initialize_pair_impl },
        { "_objc_readClassPair", objc_read_pair_impl },
        { "_class_addMethod", add_method },
        { "_class_getInstanceMethod", instance_method },
        { "_class_getClassMethod", meta_method },
        { "_class_copyMethodList", copy_methods },
        { "_method_getImplementation", method_implementation },
        { "_method_getName", method_name },
        { "_method_getTypeEncoding", method_types },
        { "_method_exchangeImplementations", exchange_methods },
        { "_objc_getAssociatedObject", associated_get },
        { "_objc_setAssociatedObject", associated_set },
        { "_objc_msgSend", (void *)chm_objc_msgSend_trampoline },
        { "_objc_msgSendSuper2", (void *)chm_objc_msgSendSuper2_trampoline },
        { "_objc_getClass", (void *)get_class_impl },
        { "_objc_lookUpClass", (void *)get_class_impl },
        { "_objc_getMetaClass", (void *)get_metaclass_impl },
        { "_object_getClass", (void *)object_get_class_impl },
        { "_objc_sel_registerName", (void *)sel_register_impl },
        { "_sel_registerName", (void *)sel_register_impl },
        { "_objc_alloc", (void *)alloc_impl },
        { "_objc_alloc_init", (void *)alloc_init_impl },
        { "_objc_allocWithZone", (void *)alloc_zone_impl },
        { "_objc_opt_new", (void *)alloc_init_impl },
        { "_objc_retain", (void *)chm_foundation_cf_retain },
        { "_objc_release", (void *)chm_foundation_cf_release },
        { "_objc_autorelease", (void *)retain_impl },
        { "_objc_autoreleaseReturnValue", (void *)retain_impl },
        { "_objc_retainAutoreleasedReturnValue", (void *)retain_impl },
        { "_objc_retainAutorelease", (void *)retain_impl },
        { "_objc_retainAutoreleaseReturnValue", (void *)retain_impl },
        { "_objc_unsafeClaimAutoreleasedReturnValue", (void *)retain_impl },
        { "_objc_claimAutoreleasedReturnValue", (void *)retain_impl },
        { "_objc_retainBlock", (void *)chm_block_copy },
        { "_objc_copyWeak", (void *)copy_weak_impl },
        { "_objc_moveWeak", (void *)move_weak_impl },
        { "_objc_storeStrong", (void *)store_strong_impl },
        { "_objc_setHook_getClass", (void *)set_hook_get_class },
        { "_objc_autoreleasePoolPush", (void *)autorelease_push_impl },
        { "_objc_autoreleasePoolPop", (void *)autorelease_pop_impl },
        { "__Block_copy", (void *)chm_block_copy },
        { "__Block_release", (void *)chm_block_release },
        { "__Block_object_assign", (void *)block_object_assign_impl },
        { "__Block_object_dispose", (void *)block_object_dispose_impl },
        { "__objc_empty_cache", (void *)g_empty_cache },
        { "__NSConcreteStackBlock", (void *)g_block_isa },
        { "__NSConcreteGlobalBlock", (void *)g_block_isa },
        { "__NSConcreteMallocBlock", (void *)g_block_isa },
        { "___CFConstantStringClassReference", (void *)g_cfstr_isa },
        { NULL, NULL }
    };
    int i;

    if (!name)
        return NULL;
    if (!strcmp(name, "___CFConstantStringClassReference")) return (void *)&g_cfstr_isa;
    for (i = 0; table[i].name; i++) {
        if (strcmp(table[i].name, name) == 0)
            return table[i].addr;
    }
    if (strncmp(name, "_OBJC_CLASS_$_", 14) == 0) {
        void *c = chm_objc_session_get_class(s, name + 14);

        return c ? c : chm_foundation_lookup_class(name + 14);
    }
    if (strncmp(name, "_OBJC_METACLASS_$_", 18) == 0) {
        void *m = chm_objc_session_get_metaclass(s, name + 18);

        return m ? m : chm_foundation_lookup_metaclass(name + 18);
    }
    return NULL;
}