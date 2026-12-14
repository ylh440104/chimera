typedef struct pt_condition {
    void *object;
    pthread_cond_t native;
    unsigned waiters;
    struct pt_condition *next;
} pt_condition;

static pt_condition *pt_conditions;
static unsigned pt_wait_notes;

static pt_condition *pt_condition_find(void *object)
{
    for (pt_condition *entry = pt_conditions; entry; entry = entry->next) {
        if (entry->object == object) return entry;
    }
    return NULL;
}

static int pt_condition_new(void *object, pt_condition **out)
{
    pt_condition *entry = calloc(1, sizeof(*entry));
    if (!entry) return ENOMEM;
    int result = pthread_cond_init(&entry->native, NULL);
    if (result) {
        free(entry);
        return result;
    }
    entry->object = object;
    entry->next = pt_conditions;
    pt_conditions = entry;
    *out = entry;
    return 0;
}

static int pt_condition_init(void *object, const void *attributes)
{
    (void)attributes;
    if (!object) return EINVAL;
    pthread_mutex_lock(&pt_lock);
    pt_condition *entry = pt_condition_find(object);
    int result = entry ? EBUSY : pt_condition_new(object, &entry);
    pthread_mutex_unlock(&pt_lock);
    return pt_error(result);
}

static int pt_condition_destroy(void *object)
{
    if (!object) return EINVAL;
    pthread_mutex_lock(&pt_lock);
    pt_condition **link = &pt_conditions;
    while (*link && (*link)->object != object) link = &(*link)->next;
    pt_condition *entry = *link;
    int result = 0;
    if (entry) {
        result = entry->waiters ? EBUSY : pthread_cond_destroy(&entry->native);
        if (!result) {
            *link = entry->next;
            free(entry);
        }
    }
    pthread_mutex_unlock(&pt_lock);
    return pt_error(result);
}

static int pt_condition_notify(void *object, int all)
{
    if (!object) return EINVAL;
    pthread_mutex_lock(&pt_lock);
    pt_condition *entry = pt_condition_find(object);
    int result = 0;
    if (entry && entry->waiters) {
        result = all ? pthread_cond_broadcast(&entry->native) : pthread_cond_signal(&entry->native);
    }
    pthread_mutex_unlock(&pt_lock);
    return pt_error(result);
}

static int pt_condition_signal(void *object)
{
    return pt_condition_notify(object, 0);
}

static int pt_condition_broadcast(void *object)
{
    return pt_condition_notify(object, 1);
}

static int pt_condition_block(void *object, void *lock, const struct timespec *deadline, void *caller)
{
    if (!object || !lock) return EINVAL;
    if (deadline && (deadline->tv_nsec < 0 || deadline->tv_nsec >= 1000000000L)) return EINVAL;
    pthread_mutex_lock(&pt_lock);
    pt_mutex *mutex = pt_mutex_find(lock);
    if (!mutex || !mutex->count || !pthread_equal(mutex->owner, pthread_self())) {
        pthread_mutex_unlock(&pt_lock);
        return EPERM;
    }
    pt_condition *entry = pt_condition_find(object);
    int result = entry ? 0 : pt_condition_new(object, &entry);
    if (result || chm_pthread_stopping()) {
        pthread_mutex_unlock(&pt_lock);
        return pt_error(result ? result : ECANCELED);
    }
    unsigned depth = chm_guest_suspend();
    unsigned count = mutex->count;
    entry->waiters++;
    mutex->waiters++;
    mutex->count = 0;
    pthread_cond_broadcast(&pt_changed);
    int trace = pt_wait_notes < 12;
    if (trace) {
        pt_wait_notes++;
        chm_session_log(g_null_log_session, "cond wait tid=%ld cond=%p mutex=%p caller=%p", (long)gettid(), object, lock, caller);
    }
    if (deadline) result = pthread_cond_timedwait(&entry->native, &pt_lock, deadline);
    else result = pthread_cond_wait(&entry->native, &pt_lock);
    entry->waiters--;
    while (mutex->count && !chm_pthread_stopping()) pthread_cond_wait(&pt_changed, &pt_lock);
    mutex->waiters--;
    if (!mutex->count) {
        mutex->owner = pthread_self();
        mutex->count = count;
    }
    if (chm_pthread_stopping()) result = ECANCELED;
    if (trace) chm_session_log(g_null_log_session, "cond wake tid=%ld cond=%p result=%d", (long)gettid(), object, result);
    pthread_mutex_unlock(&pt_lock);
    chm_guest_resume(depth);
    return pt_error(result);
}

static int pt_condition_wait(void *object, void *lock)
{
    return pt_condition_block(object, lock, NULL, __builtin_return_address(0));
}

static int pt_condition_timed(void *object, void *lock, const struct timespec *deadline)
{
    return pt_condition_block(object, lock, deadline, __builtin_return_address(0));
}

int chm_cond_timedwait_relative(void *object, void *lock, const struct timespec *relative)
{
    void *caller = __builtin_return_address(0);
    if (!relative) return pt_condition_block(object, lock, NULL, caller);
    if (relative->tv_sec < 0 || relative->tv_nsec < 0 || relative->tv_nsec >= 1000000000L) return EINVAL;
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_nsec += relative->tv_nsec;
    until.tv_sec += until.tv_nsec / 1000000000L;
    until.tv_nsec %= 1000000000L;
    if (__builtin_add_overflow(until.tv_sec, relative->tv_sec, &until.tv_sec)) return EINVAL;
    return pt_condition_block(object, lock, &until, caller);
}

static void pt_conditions_stop(void)
{
    for (pt_condition *entry = pt_conditions; entry; entry = entry->next)
        pthread_cond_broadcast(&entry->native);
}

static void pt_conditions_reset(void)
{
    while (pt_conditions) {
        pt_condition *entry = pt_conditions;
        pt_conditions = entry->next;
        pthread_cond_destroy(&entry->native);
        free(entry);
    }
    pt_wait_notes = 0;
}
