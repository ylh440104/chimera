static size_t chm_malloc_size(void *pointer)
{
    return pointer ? malloc_usable_size(pointer) : 0;
}

static unsigned chm_arc4random_uniform(unsigned bound)
{
    if (bound < 2) return 0;
    return (unsigned)(arc4random() % bound);
}

static double chm_exp10(double value)
{
    return pow(10.0, value);
}

static float chm_exp10f(float value)
{
    return (float)pow(10.0, (double)value);
}

typedef struct { double sine, cosine; } chm_sincos_pair;
typedef struct { float sine, cosine; } chm_sincosf_pair;

static chm_sincos_pair chm_sincos_stret(double value)
{
    chm_sincos_pair pair;
    pair.sine = sin(value);
    pair.cosine = cos(value);
    return pair;
}

static chm_sincosf_pair chm_sincosf_stret(float value)
{
    chm_sincosf_pair pair;
    pair.sine = sinf(value);
    pair.cosine = cosf(value);
    return pair;
}

static int chm_maskrune(int character, int type)
{
    unsigned char c = (unsigned char)character;
    if (type & 0x100) return 1;
    if (c >= '0' && c <= '9') return type & (4 | 0x4000);
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return type & (1 | 0x200);
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v') return type & 8;
    return type & 0x10;
}

static int chm_snprintf_chk(char *buffer, size_t length, int flag, size_t bound, const char *format, ...)
{
    va_list args;
    int written;
    (void)flag;
    (void)bound;
    if (!buffer || !length) return 0;
    va_start(args, format);
    written = vsnprintf(buffer, length, format, args);
    va_end(args);
    return written;
}

static int chm_vsnprintf_chk(char *buffer, size_t length, int flag, size_t bound, const char *format, va_list args)
{
    (void)flag;
    (void)bound;
    if (!buffer || !length) return 0;
    return vsnprintf(buffer, length, format, args);
}

static size_t chm_strlcpy_chk(char *destination, const char *source, size_t length, size_t bound)
{
    (void)bound;
    return chm_strlcpy(destination, source, length);
}

#define CHM_SEMAPHORE_SLOTS 64
static sem_t *g_semaphore_slots[CHM_SEMAPHORE_SLOTS];

static int chm_semaphore_create(unsigned task, unsigned *semaphore, int policy, int value)
{
    int slot;
    (void)task;
    (void)policy;
    if (!semaphore || value < 0) return 4;
    for (slot = 0; slot < CHM_SEMAPHORE_SLOTS; slot++) {
        if (g_semaphore_slots[slot]) continue;
        g_semaphore_slots[slot] = calloc(1, sizeof(sem_t));
        if (!g_semaphore_slots[slot]) return 3;
        if (sem_init(g_semaphore_slots[slot], 0, (unsigned)value)) {
            free(g_semaphore_slots[slot]);
            g_semaphore_slots[slot] = NULL;
            return 4;
        }
        *semaphore = (unsigned)(slot + 1);
        return 0;
    }
    return 3;
}

static int chm_semaphore_destroy(unsigned task, unsigned semaphore)
{
    (void)task;
    if (semaphore == 0 || semaphore > CHM_SEMAPHORE_SLOTS) return 4;
    sem_t *sem = g_semaphore_slots[semaphore - 1];
    if (!sem) return 4;
    sem_destroy(sem);
    free(sem);
    g_semaphore_slots[semaphore - 1] = NULL;
    return 0;
}

static int chm_semaphore_signal(unsigned task, unsigned semaphore)
{
    (void)task;
    if (semaphore == 0 || semaphore > CHM_SEMAPHORE_SLOTS) return 4;
    sem_t *sem = g_semaphore_slots[semaphore - 1];
    if (!sem) return 4;
    sem_post(sem);
    return 0;
}

static int chm_semaphore_wait(unsigned task, unsigned semaphore, int milliseconds)
{
    struct timespec deadline;
    (void)task;
    if (semaphore == 0 || semaphore > CHM_SEMAPHORE_SLOTS) return 4;
    sem_t *sem = g_semaphore_slots[semaphore - 1];
    if (!sem) return 4;
    if (milliseconds <= 0) return sem_wait(sem) ? 4 : 0;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += milliseconds / 1000;
    deadline.tv_nsec += (long)(milliseconds % 1000) * 1000000L;
    if (deadline.tv_nsec >= 1000000000L) {
        deadline.tv_sec += 1;
        deadline.tv_nsec -= 1000000000L;
    }
    return sem_timedwait(sem, &deadline) ? 4 : 0;
}

static uint64_t chm_pthread_from_mach_thread(unsigned port)
{
    (void)port;
    return (uint64_t)(uintptr_t)pthread_self();
}

static void *chm_pthread_stack_address(uint64_t thread)
{
    pthread_attr_t attributes;
    void *address = NULL;
    size_t size = 0;
    if (pthread_getattr_np((pthread_t)(uintptr_t)thread, &attributes)) return NULL;
    if (pthread_attr_getstack(&attributes, &address, &size)) address = NULL;
    pthread_attr_destroy(&attributes);
    return address ? (char *)address + size : NULL;
}

static int chm_pthread_threadid(uint64_t thread, uint64_t *identifier)
{
    (void)thread;
    if (!identifier) return 22;
    *identifier = (uint64_t)gettid();
    return 0;
}

static uint64_t chm_clock_gettime_nsec_np(int clock_id)
{
    struct timespec now;
    if (clock_gettime((clockid_t)clock_id, &now)) return 0;
    return (uint64_t)now.tv_sec * 1000000000ull + (uint64_t)now.tv_nsec;
}

static int chm_vm_allocate(unsigned task, uint64_t *address, uint64_t size, int flags)
{
    void *mapped;
    (void)task;
    (void)flags;
    if (!address || !size) return 4;
    mapped = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mapped == MAP_FAILED) return 3;
    *address = (uint64_t)(uintptr_t)mapped;
    if (size >= (uint64_t)(1u << 20)) {
        chm_session *session = chm_foundation_session();
        if (session)
            chm_session_log(session, "vm_allocate size=0x%llx -> 0x%llx lr=0x%llx",
                            (unsigned long long)size, (unsigned long long)*address,
                            (unsigned long long)(uintptr_t)__builtin_return_address(0));
    }
    return 0;
}

static int chm_vm_deallocate(unsigned task, uint64_t address, uint64_t size)
{
    (void)task;
    if (!address || !size) return 4;
    munmap((void *)(uintptr_t)address, (size_t)size);
    return 0;
}

static int chm_vm_map(unsigned target, uint64_t *address, uint64_t size, uint64_t mask, int flags, void *object,
                      uint64_t offset, int copy, int current, int maximum, int inheritance)
{
    (void)mask;
    (void)object;
    (void)offset;
    (void)copy;
    (void)current;
    (void)maximum;
    (void)inheritance;
    return chm_vm_allocate(target, address, size, flags);
}

static int chm_vm_read_overwrite(unsigned task, uint64_t address, uint64_t size, uint64_t destination,
                                 uint64_t *copied)
{
    (void)task;
    if (!address || !destination) return 4;
    memcpy((void *)(uintptr_t)destination, (const void *)(uintptr_t)address, (size_t)size);
    if (copied) *copied = size;
    return 0;
}

static int chm_host_page_size(unsigned host, uint64_t *size)
{
    (void)host;
    if (!size) return 4;
    *size = 4096;
    return 0;
}

static int chm_host_info(unsigned host, int flavor, void *info, unsigned *count)
{
    (void)host;
    (void)flavor;
    if (info && count && *count) memset(info, 0, *count);
    return 0;
}

static int chm_host_statistics(unsigned host, int flavor, void *stats, unsigned *count)
{
    (void)host;
    (void)flavor;
    if (stats && count && *count) memset(stats, 0, *count);
    return 0;
}

static int chm_task_threads(unsigned task, unsigned *list, unsigned *count)
{
    (void)task;
    if (list) *list = 0;
    if (count) *count = 0;
    return 0;
}

static int chm_thread_failure(unsigned thread, void *state, unsigned *count, int flavor)
{
    (void)thread;
    (void)state;
    (void)count;
    (void)flavor;
    return 5;
}

static int chm_thread_resume(unsigned thread)
{
    (void)thread;
    return 0;
}

static int chm_thread_suspend(unsigned thread)
{
    (void)thread;
    return 0;
}

static int chm_task_exception_ports(unsigned task, void *masks, unsigned *count)
{
    (void)task;
    (void)masks;
    if (count) *count = 0;
    return 0;
}

static cg_transform chm_affine_concat(cg_transform t, cg_transform u)
{
    cg_transform out;
    out.a = t.a * u.a + t.b * u.c;
    out.b = t.a * u.b + t.b * u.d;
    out.c = t.c * u.a + t.d * u.c;
    out.d = t.c * u.b + t.d * u.d;
    out.tx = t.tx * u.a + t.ty * u.c + u.tx;
    out.ty = t.tx * u.b + t.ty * u.d + u.ty;
    return out;
}

static cg_transform chm_affine_invert(cg_transform t)
{
    double determinant = t.a * t.d - t.b * t.c;
    cg_transform out = g_transform_identity;
    if (determinant == 0 || !isfinite(determinant)) return t;
    out.a = t.d / determinant;
    out.b = -t.b / determinant;
    out.c = -t.c / determinant;
    out.d = t.a / determinant;
    out.tx = (t.c * t.ty - t.d * t.tx) / determinant;
    out.ty = (t.b * t.tx - t.a * t.ty) / determinant;
    return out;
}

static cg_transform chm_affine_make_rotation(double radians)
{
    cg_transform out;
    out.a = cos(radians);
    out.b = sin(radians);
    out.c = -sin(radians);
    out.d = cos(radians);
    out.tx = 0;
    out.ty = 0;
    return out;
}

static cg_transform chm_affine_make_scale(double sx, double sy)
{
    cg_transform out = g_transform_identity;
    out.a = sx;
    out.d = sy;
    return out;
}

static double chm_rect_min_x(cg_rect rect) { return rect.w < 0 ? rect.x + rect.w : rect.x; }
static double chm_rect_min_y(cg_rect rect) { return rect.h < 0 ? rect.y + rect.h : rect.y; }

static cg_rect chm_rect_inset(cg_rect rect, double dx, double dy)
{
    cg_rect out;
    if (cg_rect_is_null(rect)) return g_rect_null;
    out = rect;
    out.x += dx;
    out.y += dy;
    out.w -= dx * 2;
    out.h -= dy * 2;
    if (out.w < 0) out.w = 0;
    if (out.h < 0) out.h = 0;
    return out;
}

static cg_rect chm_rect_union(cg_rect a, cg_rect b)
{
    cg_rect out;
    double left, top, right, bottom;
    if (cg_rect_is_null(a)) return b;
    if (cg_rect_is_null(b)) return a;
    left = fmin(chm_rect_min_x(a), chm_rect_min_x(b));
    top = fmin(chm_rect_min_y(a), chm_rect_min_y(b));
    right = fmax(a.x + (a.w < 0 ? 0 : a.w), b.x + (b.w < 0 ? 0 : b.w));
    bottom = fmax(a.y + (a.h < 0 ? 0 : a.h), b.y + (b.h < 0 ? 0 : b.h));
    out.x = left;
    out.y = top;
    out.w = right - left;
    out.h = bottom - top;
    return out;
}

typedef struct {
    uint8_t bytes[16];
} chm_uuid_bytes;
typedef struct {
    uint8_t bytes[16];
} chm_uuid_object;

static chm_uuid_object *chm_uuid_create(void)
{
    chm_uuid_object *uuid = calloc(1, sizeof(*uuid));
    if (!uuid) return NULL;
    for (int i = 0; i < 16; i += 4) {
        uint32_t value = arc4random();
        memcpy(uuid->bytes + i, &value, 4);
    }
    uuid->bytes[6] = (uint8_t)((uuid->bytes[6] & 0x0f) | 0x40);
    uuid->bytes[8] = (uint8_t)((uuid->bytes[8] & 0x3f) | 0x80);
    return uuid;
}

static chm_uuid_object *chm_uuid_from_bytes(chm_uuid_bytes bytes)
{
    chm_uuid_object *uuid = calloc(1, sizeof(*uuid));
    if (!uuid) return NULL;
    memcpy(uuid->bytes, bytes.bytes, 16);
    return uuid;
}

static chm_uuid_bytes chm_uuid_get_bytes(chm_uuid_object *uuid)
{
    chm_uuid_bytes bytes;
    memset(&bytes, 0, sizeof(bytes));
    if (uuid) memcpy(bytes.bytes, uuid->bytes, 16);
    return bytes;
}

typedef struct {
    int level;
    char message[512];
} chm_asl_entry;

#define CHM_ASL_RING 128
static chm_asl_entry g_asl_entries[CHM_ASL_RING];
static unsigned g_asl_count;

static void *chm_asl_open(const char *ident, const char *facility, uint32_t options)
{
    chm_asl_entry *client = calloc(1, sizeof(*client));
    (void)facility;
    (void)options;
    if (!client) return NULL;
    snprintf(client->message, sizeof(client->message), "%s", ident ? ident : "chimera");
    client->level = -1;
    return client;
}

static int chm_asl_close(void *client)
{
    free(client);
    return 0;
}

static int chm_asl_set(void *client, const char *key, const char *value)
{
    (void)client;
    (void)key;
    (void)value;
    return 0;
}

static int chm_asl_log(void *client, void *message, int level, const char *format, ...)
{
    chm_asl_entry *entry;
    va_list args;
    (void)client;
    (void)message;
    entry = &g_asl_entries[g_asl_count % CHM_ASL_RING];
    entry->level = level;
    va_start(args, format);
    vsnprintf(entry->message, sizeof(entry->message), format ? format : "", args);
    va_end(args);
    g_asl_count++;
    return 0;
}

static void *chm_asl_new(int type, const char *format, ...)
{
    chm_asl_entry *entry = calloc(1, sizeof(*entry));
    va_list args;
    (void)type;
    if (!entry) return NULL;
    va_start(args, format);
    vsnprintf(entry->message, sizeof(entry->message), format ? format : "", args);
    va_end(args);
    return entry;
}

static void chm_asl_free(void *message)
{
    free(message);
}

static int chm_asl_get(void *message, const char *key, const char **value)
{
    chm_asl_entry *entry = (chm_asl_entry *)message;
    (void)value;
    if (!entry || !key) return 0;
    if (!strcmp(key, "Message")) {
        const char *text = entry->message;
        if (value) *value = text;
        return 1;
    }
    return 0;
}

static int chm_asl_send(void *client, void *message)
{
    (void)client;
    (void)message;
    return 0;
}

static void chm_asl_set_query(void *message, const char *query)
{
    (void)message;
    (void)query;
}

static void *chm_asl_search(void *message)
{
    (void)message;
    return calloc(1, sizeof(unsigned));
}

static void chm_asl_response_free(void *response)
{
    free(response);
}

static void *chm_asl_response_next(void *response)
{
    unsigned *cursor = (unsigned *)response;
    chm_asl_entry *entry;
    if (!cursor) return NULL;
    if (*cursor >= g_asl_count || *cursor >= CHM_ASL_RING) return NULL;
    entry = &g_asl_entries[*cursor % CHM_ASL_RING];
    (*cursor)++;
    return entry;
}

static int chm_atexit_impl(void (*function)(void))
{
    return atexit(function);
}

static int chm_cxa_atexit_impl(void (*function)(void), void *argument, void *dso)
{
    (void)argument;
    (void)dso;
    return atexit(function);
}

static unsigned __int128 chm_udivti3(unsigned __int128 numerator, unsigned __int128 denominator)
{
    if (!denominator) return 0;
    return numerator / denominator;
}

static void ***chm_environ_address(void)
{
    return (void ***)&environ;
}

typedef struct {
    int type;
    int subtype;
    const char *name;
    uint32_t pagesize;
    int flags;
} chm_arch_info;

static chm_arch_info *chm_local_arch_info(void)
{
    static chm_arch_info info;
    info.type = 12;
    info.subtype = 2;
    info.name = "arm64";
    info.pagesize = 4096;
    info.flags = 1;
    return &info;
}

typedef struct {
    uint8_t signature[16];
    uint32_t cpu_type;
    uint32_t cpu_subtype;
    uint32_t file_type;
    uint32_t command_count;
    uint32_t command_size;
    uint32_t flags;
    uint32_t reserved;
} chm_mach_header64;

typedef struct {
    uint32_t command;
    uint32_t size;
    uint8_t segment_name[16];
    uint64_t vm_address;
    uint64_t vm_size;
    uint64_t file_offset;
    uint64_t file_size;
    uint32_t max_protection;
    uint32_t initial_protection;
    uint32_t section_count;
    uint32_t flags;
} chm_segment_command64;

typedef struct {
    uint8_t section_name[16];
    uint8_t segment_name[16];
    uint64_t address;
    uint64_t size;
    uint32_t offset;
    uint32_t alignment;
    uint32_t relocation_offset;
    uint32_t relocation_count;
    uint32_t flags;
    uint32_t reserved1;
    uint32_t reserved2;
    uint32_t reserved3;
} chm_section64;

static void *chm_section_by_name(const chm_mach_header64 *header, const char *segment, const char *section)
{
    const char *cursor;
    uint32_t index;
    if (!header || !section) return NULL;
    cursor = (const char *)header + sizeof(*header);
    for (index = 0; index < header->command_count; index++) {
        const chm_segment_command64 *command = (const chm_segment_command64 *)cursor;
        if (command->size < sizeof(*command)) break;
        if (command->command == 0x19 && command->section_count) {
            const chm_section64 *entries = (const chm_section64 *)(cursor + sizeof(*command));
            for (uint32_t i = 0; i < command->section_count; i++) {
                if (section[0] && strncmp((const char *)entries[i].section_name, section, 16)) continue;
                if (segment && segment[0] && strncmp((const char *)entries[i].segment_name, segment, 16)) continue;
                return (void *)&entries[i];
            }
        }
        cursor += command->size;
    }
    return NULL;
}

static int chm_connectx(int descriptor, const void *endpoints, unsigned count, uint32_t flags,
                        void *source, uint32_t source_length, void *destination, uint32_t destination_length,
                        void *identifier)
{
    (void)endpoints;
    (void)count;
    (void)flags;
    (void)source;
    (void)source_length;
    (void)destination;
    (void)destination_length;
    (void)identifier;
    errno = ENOTSUP;
    (void)descriptor;
    return -1;
}

static int chm_pthread_cancel(uint64_t thread)
{
    (void)thread;
    return 0;
}

static int chm_pthread_setcancelstate(int state, int *previous)
{
    if (previous) *previous = 0;
    (void)state;
    return 0;
}

static int chm_dlclose_impl(void *handle)
{
    return dlclose(handle);
}