typedef struct dispatch_source {
    int kind;
    unsigned long handle;
    unsigned long mask;
    void *event_block;
    void (*event_function)(void *);
    void *event_context;
    void *cancel_block;
    void (*cancel_function)(void *);
    void *cancel_context;
    uint64_t interval;
    uint64_t leeway;
    uint64_t next_fire;
    void *target;
    unsigned long data;
    int suspended;
    int cancelled;
    int running;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    struct dispatch_source *next;
} dispatch_source;

typedef struct dispatch_label {
    void *queue;
    const char *label;
    struct dispatch_label *next;
} dispatch_label;

typedef struct dispatch_specific {
    void *queue;
    const void *key;
    void *value;
    struct dispatch_specific *next;
} dispatch_specific;

static dispatch_source *dispatch_sources;
static dispatch_label *dispatch_labels;
static dispatch_specific *dispatch_specifics;
static pthread_mutex_t source_lock = PTHREAD_MUTEX_INITIALIZER;

static dispatch_source *source_find(void *object)
{
    for (dispatch_source *s = dispatch_sources; s; s = s->next) if (s == object) return s;
    return NULL;
}

static void *source_timer_thread(void *argument)
{
    dispatch_source *s = argument;
    pthread_mutex_lock(&s->lock);
    while (!s->cancelled) {
        uint64_t wait = s->interval ? s->interval : UINT64_C(1000000);
        if (s->next_fire > queue_clock()) wait = s->next_fire - queue_clock();
        struct timespec deadline;
        clock_gettime(CLOCK_MONOTONIC, &deadline);
        deadline.tv_sec += (time_t)(wait / UINT64_C(1000000000));
        deadline.tv_nsec += (long)(wait % UINT64_C(1000000000));
        if (deadline.tv_nsec >= 1000000000L) {
            deadline.tv_sec += 1;
            deadline.tv_nsec -= 1000000000L;
        }
        pthread_cond_timedwait(&s->wake, &s->lock, &deadline);
        if (s->cancelled) break;
        if (s->suspended) continue;
        if (s->next_fire > queue_clock() && s->next_fire) continue;
        s->next_fire = s->interval ? queue_clock() + s->interval : 0;
        void *block = s->event_block;
        void (*function)(void *) = s->event_function;
        void *context = s->event_context;
        void *target = s->target;
        pthread_mutex_unlock(&s->lock);
        queue_put(target, block, function, context, 0, NULL, NULL);
        pthread_mutex_lock(&s->lock);
        if (!s->interval) break;
    }
    pthread_mutex_unlock(&s->lock);
    return NULL;
}

static void *source_create(void *type, unsigned long handle, unsigned long mask, void *target)
{
    dispatch_source *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->kind = chm_framework_source_kind(type);
    s->handle = handle;
    s->mask = mask;
    s->target = target ? target : &global_queue;
    pthread_mutex_init(&s->lock, NULL);
    pthread_cond_init(&s->wake, NULL);
    pthread_mutex_lock(&source_lock);
    s->next = dispatch_sources;
    dispatch_sources = s;
    pthread_mutex_unlock(&source_lock);
    return s;
}

static void source_set_event_handler(void *object, void *block)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->event_block = block;
    s->event_function = NULL;
    pthread_mutex_unlock(&s->lock);
}

static void source_set_event_handler_f(void *object, void (*function)(void *))
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->event_block = NULL;
    s->event_function = function;
    pthread_mutex_unlock(&s->lock);
}

static void source_set_cancel_handler(void *object, void *block)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->cancel_block = block;
    s->cancel_function = NULL;
    pthread_mutex_unlock(&s->lock);
}

static void source_set_cancel_handler_f(void *object, void (*function)(void *))
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->cancel_block = NULL;
    s->cancel_function = function;
    pthread_mutex_unlock(&s->lock);
}

static void source_set_timer(void *object, uint64_t start, uint64_t interval, uint64_t leeway)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->interval = interval;
    s->leeway = leeway;
    s->next_fire = start > UINT64_C(1000000000) ? start : queue_clock() + start;
    pthread_cond_signal(&s->wake);
    pthread_mutex_unlock(&s->lock);
}

static void source_resume(void *object)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->suspended = 0;
    if (s->kind == 2 && !s->running && !s->cancelled) {
        s->running = 1;
        if (pthread_create(&s->thread, NULL, source_timer_thread, s) == 0) pthread_detach(s->thread);
        else s->running = 0;
    }
    pthread_cond_signal(&s->wake);
    pthread_mutex_unlock(&s->lock);
}

static void source_suspend(void *object)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->suspended = 1;
    pthread_mutex_unlock(&s->lock);
}

static void source_cancel(void *object)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    if (s->cancelled) {
        pthread_mutex_unlock(&s->lock);
        return;
    }
    s->cancelled = 1;
    void *block = s->cancel_block;
    void (*function)(void *) = s->cancel_function;
    void *context = s->cancel_context;
    void *target = s->target;
    pthread_cond_signal(&s->wake);
    pthread_mutex_unlock(&s->lock);
    if (block || function) queue_put(target, block, function, context, 0, NULL, NULL);
}

static unsigned long source_get_data(void *object)
{
    dispatch_source *s = source_find(object);
    if (!s) return 0;
    pthread_mutex_lock(&s->lock);
    unsigned long value = s->data;
    s->data = 0;
    pthread_mutex_unlock(&s->lock);
    return value;
}

static void source_merge_data(void *object, unsigned long value)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->data |= value;
    pthread_mutex_unlock(&s->lock);
}

static void source_release(void *object)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&source_lock);
    for (dispatch_source **link = &dispatch_sources; *link; link = &(*link)->next)
        if (*link == s) {
            *link = s->next;
            break;
        }
    pthread_mutex_unlock(&source_lock);
    pthread_mutex_lock(&s->lock);
    s->cancelled = 1;
    pthread_cond_signal(&s->wake);
    pthread_mutex_unlock(&s->lock);
}

static void source_set_target_queue(void *object, void *queue)
{
    dispatch_source *s = source_find(object);
    if (!s) return;
    pthread_mutex_lock(&s->lock);
    s->target = queue ? queue : &global_queue;
    pthread_mutex_unlock(&s->lock);
}

static uint64_t dispatch_walltime_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    uint64_t seconds = (uint64_t)ts.tv_sec;
    if (seconds > UINT64_C(978307200)) seconds -= UINT64_C(978307200);
    else seconds = 0;
    return seconds * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static void queue_set_specific(void *queue, const void *key, void *value, unsigned long destructor)
{
    (void)destructor;
    pthread_mutex_lock(&source_lock);
    dispatch_specific *entry = NULL;
    for (dispatch_specific *s = dispatch_specifics; s; s = s->next)
        if (s->queue == queue && s->key == key) {
            entry = s;
            break;
        }
    if (!entry) {
        entry = calloc(1, sizeof(*entry));
        if (entry) {
            entry->queue = queue;
            entry->key = key;
            entry->next = dispatch_specifics;
            dispatch_specifics = entry;
        }
    }
    if (entry) entry->value = value;
    pthread_mutex_unlock(&source_lock);
}

static void *queue_get_specific(const void *key)
{
    struct label_holder { void *queue; } *holder = (struct label_holder *)&key;
    (void)holder;
    pthread_mutex_lock(&source_lock);
    void *value = NULL;
    for (dispatch_specific *s = dispatch_specifics; s; s = s->next)
        if (s->queue == current_queue && s->key == key) {
            value = s->value;
            break;
        }
    pthread_mutex_unlock(&source_lock);
    return value;
}

static const char *queue_get_label(void *queue)
{
    pthread_mutex_lock(&source_lock);
    const char *label = NULL;
    for (dispatch_label *l = dispatch_labels; l; l = l->next)
        if (l->queue == queue) {
            label = l->label;
            break;
        }
    pthread_mutex_unlock(&source_lock);
    return label ? label : "";
}

void queue_note_label(void *queue, const char *label)
{
    if (!queue || !label) return;
    pthread_mutex_lock(&source_lock);
    dispatch_label *entry = calloc(1, sizeof(*entry));
    if (entry) {
        entry->queue = queue;
        entry->label = label;
        entry->next = dispatch_labels;
        dispatch_labels = entry;
    }
    pthread_mutex_unlock(&source_lock);
}

void *chm_dispatch_extra_lookup(const char *name)
{
    static const struct { const char *name; void *address; } entries[] = {
        {"_dispatch_source_create", (void *)source_create},
        {"_dispatch_source_set_event_handler", (void *)source_set_event_handler},
        {"_dispatch_source_set_event_handler_f", (void *)source_set_event_handler_f},
        {"_dispatch_source_set_cancel_handler", (void *)source_set_cancel_handler},
        {"_dispatch_source_set_cancel_handler_f", (void *)source_set_cancel_handler_f},
        {"_dispatch_source_set_timer", (void *)source_set_timer},
        {"_dispatch_source_cancel", (void *)source_cancel},
        {"_dispatch_source_get_data", (void *)source_get_data},
        {"_dispatch_source_merge_data", (void *)source_merge_data},
        {"_dispatch_resume", (void *)source_resume},
        {"_dispatch_suspend", (void *)source_suspend},
        {"_dispatch_release", (void *)source_release},
        {"_dispatch_retain", (void *)source_release},
        {"_dispatch_set_target_queue", (void *)source_set_target_queue},
        {"_dispatch_walltime", (void *)dispatch_walltime_now},
        {"_dispatch_queue_set_specific", (void *)queue_set_specific},
        {"_dispatch_queue_get_specific", (void *)queue_get_specific},
        {"_dispatch_get_specific", (void *)queue_get_specific},
        {"_dispatch_queue_get_label", (void *)queue_get_label},
        {NULL, NULL}
    };
    for (int i = 0; name && entries[i].name; i++)
        if (!strcmp(name, entries[i].name)) return entries[i].address;
    return NULL;
}
