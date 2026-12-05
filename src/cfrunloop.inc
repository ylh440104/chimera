#include <pthread.h>
#include <time.h>
typedef void (*chm_runloop_observer_callback)(void *observer, unsigned long activity, void *info);

typedef struct chm_runloop_observer {
    void *object;
    chm_runloop_observer_callback callback;
    void *info;
    unsigned long activities;
    long order;
    int repeats;
    int invalidated;
    struct chm_runloop_observer *next;
} chm_runloop_observer;

typedef struct chm_runloop {
    void *object;
    pthread_mutex_t lock;
    chm_runloop_observer *observers;
    uint64_t owner;
    volatile int stopped;
    int registered;
} chm_runloop;

#define CHM_MAX_RUNLOOPS 8
static chm_runloop g_runloops[CHM_MAX_RUNLOOPS];
static pthread_mutex_t g_runloop_registry = PTHREAD_MUTEX_INITIALIZER;

static chm_runloop *chm_runloop_current_state(void)
{
    uint64_t self = (uint64_t)(uintptr_t)pthread_self();
    pthread_mutex_lock(&g_runloop_registry);
    for (int i = 0; i < CHM_MAX_RUNLOOPS; i++) {
        if (g_runloops[i].registered && g_runloops[i].owner == self) {
            pthread_mutex_unlock(&g_runloop_registry);
            return &g_runloops[i];
        }
    }
    for (int i = 0; i < CHM_MAX_RUNLOOPS; i++) {
        if (g_runloops[i].registered) continue;
        memset(&g_runloops[i], 0, sizeof(g_runloops[i]));
        pthread_mutex_init(&g_runloops[i].lock, NULL);
        g_runloops[i].owner = self;
        g_runloops[i].registered = 1;
        pthread_mutex_unlock(&g_runloop_registry);
        return &g_runloops[i];
    }
    pthread_mutex_unlock(&g_runloop_registry);
    return &g_runloops[0];
}

static void *chm_runloop_get_current(void)
{
    chm_runloop *loop = chm_runloop_current_state();
    return loop->object ? loop->object : (loop->object = chm_foundation_string("__cf_runloop_current"));
}

static void chm_runloop_fire(chm_runloop *loop, unsigned long activity)
{
    for (chm_runloop_observer *observer = loop->observers; observer; observer = observer->next) {
        if (observer->invalidated || !(observer->activities & activity)) continue;
        if (observer->callback) observer->callback(observer->object, activity, observer->info);
        if (!observer->repeats) observer->invalidated = 1;
    }
}

static void chm_runloop_run(void)
{
    chm_runloop *loop = chm_runloop_current_state();
    struct timespec pause;
    loop->stopped = 0;
    chm_runloop_fire(loop, 0x01);
    while (!loop->stopped) {
        chm_runloop_fire(loop, 0x02);
        chm_runloop_fire(loop, 0x20);
        pause.tv_sec = 0;
        pause.tv_nsec = 5000000L;
        nanosleep(&pause, NULL);
        chm_runloop_fire(loop, 0x40);
    }
    chm_runloop_fire(loop, 0x80);
}

static void chm_runloop_stop(void)
{
    chm_runloop *loop = chm_runloop_current_state();
    loop->stopped = 1;
}

static void *chm_runloop_observer_create(void *allocator, unsigned long activities, int repeats,
                                         long order, chm_runloop_observer_callback callback, void *info)
{
    chm_runloop_observer *observer;
    (void)allocator;
    if (!callback) return NULL;
    observer = calloc(1, sizeof(*observer));
    if (!observer) return NULL;
    observer->object = observer;
    observer->activities = activities;
    observer->repeats = repeats;
    observer->order = order;
    observer->callback = callback;
    observer->info = info;
    return observer;
}

static void chm_runloop_add_observer(void *loop_object, void *observer_object)
{
    chm_runloop *loop = chm_runloop_current_state();
    chm_runloop_observer *observer = observer_object;
    (void)loop_object;
    if (!observer) return;
    pthread_mutex_lock(&loop->lock);
    observer->next = loop->observers;
    loop->observers = observer;
    pthread_mutex_unlock(&loop->lock);
}

static void chm_runloop_remove_observer(void *loop_object, void *observer_object)
{
    chm_runloop *loop = chm_runloop_current_state();
    chm_runloop_observer *target = observer_object;
    (void)loop_object;
    if (!target) return;
    pthread_mutex_lock(&loop->lock);
    for (chm_runloop_observer **slot = &loop->observers; *slot; slot = &(*slot)->next) {
        if (*slot != target) continue;
        *slot = target->next;
        target->next = NULL;
        break;
    }
    target->invalidated = 1;
    pthread_mutex_unlock(&loop->lock);
}

typedef struct chm_cfsocket {
    void *object;
    int native;
    unsigned long flags;
    void *info;
    void (*callback)(void *socket, unsigned long type, void *address, void *data, void *info);
    int invalidated;
} chm_cfsocket;

static void *chm_socket_create_with_native(int protocol_family, int socket_type, int protocol, int native,
                                           unsigned long flags, const void *callbacks)
{
    chm_cfsocket *socket = calloc(1, sizeof(*socket));
    (void)protocol_family;
    (void)socket_type;
    (void)protocol;
    (void)callbacks;
    if (!socket) return NULL;
    socket->native = native;
    socket->flags = flags;
    socket->object = socket;
    return socket;
}

static int chm_socket_get_native(void *handle)
{
    chm_cfsocket *socket = handle;
    return socket ? socket->native : -1;
}

static unsigned long chm_socket_get_flags(void *handle)
{
    chm_cfsocket *socket = handle;
    return socket ? socket->flags : 0;
}

static void chm_socket_invalidate(void *handle)
{
    chm_cfsocket *socket = handle;
    if (socket) socket->invalidated = 1;
}