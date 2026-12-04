typedef struct mach_port_entry {
    unsigned name;
    int refs;
    unsigned notify;
    uint32_t notify_id;
    unsigned char *message;
    size_t message_size;
    struct mach_port_entry *next;
} mach_port_entry;

static mach_port_entry *mach_port_table;
static unsigned mach_port_next = 0x0103;
static pthread_mutex_t mach_port_lock = PTHREAD_MUTEX_INITIALIZER;

static mach_port_entry *mach_port_find_locked(unsigned name)
{
    for (mach_port_entry *p = mach_port_table; p; p = p->next) if (p->name == name) return p;
    return NULL;
}

static mach_port_entry *mach_port_create_locked(unsigned name)
{
    mach_port_entry *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    p->name = name;
    p->refs = 1;
    p->next = mach_port_table;
    mach_port_table = p;
    return p;
}

static int chm_mach_port_allocate(unsigned task, int right, unsigned *name)
{
    (void)task;
    (void)right;
    if (!name) return 4;
    pthread_mutex_lock(&mach_port_lock);
    unsigned value = mach_port_next++;
    int ok = mach_port_create_locked(value) != NULL;
    pthread_mutex_unlock(&mach_port_lock);
    if (!ok) return 3;
    *name = value;
    return 0;
}

static int chm_mach_port_deallocate(unsigned task, unsigned name)
{
    (void)task;
    pthread_mutex_lock(&mach_port_lock);
    mach_port_entry **link = &mach_port_table;
    int result = 15;
    while (*link) {
        if ((*link)->name == name) {
            mach_port_entry *p = *link;
            if (--p->refs > 0) {
                result = 0;
            } else {
                *link = p->next;
                free(p->message);
                free(p);
                result = 0;
            }
            break;
        }
        link = &(*link)->next;
    }
    pthread_mutex_unlock(&mach_port_lock);
    return result;
}

static int chm_mach_port_insert_right(unsigned task, unsigned name, unsigned right, int type)
{
    (void)task;
    (void)right;
    (void)type;
    pthread_mutex_lock(&mach_port_lock);
    mach_port_entry *p = mach_port_find_locked(name);
    if (p) p->refs++;
    else if (mach_port_create_locked(name)) p = mach_port_find_locked(name);
    pthread_mutex_unlock(&mach_port_lock);
    return p ? 0 : 3;
}

static int chm_mach_port_mod_refs(unsigned task, unsigned name, int right, int delta)
{
    (void)task;
    (void)right;
    pthread_mutex_lock(&mach_port_lock);
    mach_port_entry *p = mach_port_find_locked(name);
    if (p) p->refs += delta;
    if (p && p->refs <= 0) p->refs = 1;
    pthread_mutex_unlock(&mach_port_lock);
    return p ? 0 : 15;
}

static int chm_mach_port_move_member(unsigned task, unsigned member, unsigned after)
{
    (void)task;
    (void)after;
    pthread_mutex_lock(&mach_port_lock);
    mach_port_entry *p = mach_port_find_locked(member);
    pthread_mutex_unlock(&mach_port_lock);
    return p ? 0 : 15;
}

static int chm_mach_port_request_notification(unsigned task, unsigned name, uint32_t msg_id, int sync,
                                              unsigned notify, unsigned msgh, int reserved)
{
    (void)task;
    (void)sync;
    (void)msgh;
    (void)reserved;
    pthread_mutex_lock(&mach_port_lock);
    mach_port_entry *p = mach_port_find_locked(name);
    if (p) {
        p->notify = notify;
        p->notify_id = msg_id;
    }
    pthread_mutex_unlock(&mach_port_lock);
    return p ? 0 : 15;
}

static int chm_mach_make_memory_entry_64(unsigned task, unsigned *memory_object, uint64_t size,
                                         unsigned offset, int permission, unsigned *object)
{
    (void)task;
    (void)offset;
    (void)permission;
    if (!object) return 4;
    void *buffer = size ? calloc(1, (size_t)size) : NULL;
    if (size && !buffer) return 3;
    pthread_mutex_lock(&mach_port_lock);
    unsigned name = mach_port_next++;
    mach_port_entry *p = mach_port_create_locked(name);
    if (p) {
        p->message = buffer;
        p->message_size = (size_t)size;
    }
    pthread_mutex_unlock(&mach_port_lock);
    if (!p) {
        free(buffer);
        return 3;
    }
    if (memory_object) *memory_object = name;
    *object = name;
    return 0;
}

static int chm_mach_msg(void *message, int option, unsigned send_size, unsigned receive_size,
                        unsigned receive_name, unsigned timeout, unsigned notify)
{
    (void)option;
    (void)receive_name;
    (void)timeout;
    (void)notify;
    if (!message) return 4;
    struct chm_mach_header { uint32_t bits, size, remote, local, id; } *header = message;
    uint32_t remote = header->bits >> 16;
    pthread_mutex_lock(&mach_port_lock);
    mach_port_entry *p = mach_port_find_locked(remote);
    int result = 0;
    if (!p) {
        result = 0x1000000c;
    } else {
        unsigned char *copy = malloc(send_size ? send_size : header->size);
        if (copy) {
            memcpy(copy, message, send_size ? send_size : header->size);
            free(p->message);
            p->message = copy;
            p->message_size = send_size ? send_size : header->size;
        }
    }
    pthread_mutex_unlock(&mach_port_lock);
    if (receive_size > 0) {
        pthread_mutex_lock(&mach_port_lock);
        mach_port_entry *target = mach_port_find_locked((unsigned)((uintptr_t)receive_name));
        pthread_mutex_unlock(&mach_port_lock);
        if (!target) result = 0x10004002;
    }
    return result;
}