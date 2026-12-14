static pt_thread *pt_live_thread(void *handle)
{
    pt_thread *thread = pt_find(handle);
    if (!thread && handle == (void *)(uintptr_t)pthread_self())
        thread = pt_local();
    if (!thread || thread->done || thread->reaping || thread->reaped)
        return NULL;
    return thread;
}

static int pt_setname(const char *name)
{
    if (!name) return EINVAL;
    pt_thread *thread = pt_self();
    if (!thread) return ENOMEM;
    size_t length = strnlen(name, sizeof(thread->name));
    if (length == sizeof(thread->name)) return ERANGE;
    char short_name[16];
    size_t bytes = length < sizeof(short_name) ? length : sizeof(short_name) - 1;
    while (bytes && ((unsigned char)name[bytes] & 0xc0) == 0x80) bytes--;
    memcpy(short_name, name, bytes);
    short_name[bytes] = 0;
    int result = pthread_setname_np(pthread_self(), short_name);
    if (result) return pt_error(result);
    pthread_mutex_lock(&pt_lock);
    memcpy(thread->name, name, length + 1);
    pthread_mutex_unlock(&pt_lock);
    return 0;
}

static int pt_getname(void *handle, char *name, size_t capacity)
{
    if (!name || !capacity) return EINVAL;
    pthread_mutex_lock(&pt_lock);
    pt_thread *thread = pt_live_thread(handle);
    int result = ESRCH;
    if (thread) {
        size_t length = strlen(thread->name);
        result = length >= capacity ? ERANGE : 0;
        if (!result) memcpy(name, thread->name, length + 1);
    }
    pthread_mutex_unlock(&pt_lock);
    return result;
}

static int pt_valid_policy(int policy)
{
    return policy == 1 || policy == 2 || policy == 4;
}

static int pt_attr_getinherit(const void *object, int *value)
{
    pt_attribute attribute;
    if (!value || pt_attr_read(object, &attribute)) return EINVAL;
    *value = attribute.inherit ? attribute.inherit : 1;
    return 0;
}

static int pt_attr_setinherit(void *object, int value)
{
    pt_attribute attribute;
    if (pt_attr_read(object, &attribute) || (value != 1 && value != 2)) return EINVAL;
    attribute.inherit = value;
    memcpy(object, &attribute, sizeof(attribute));
    return 0;
}

static int pt_attr_setpolicy(void *object, int policy)
{
    pt_attribute attribute;
    if (pt_attr_read(object, &attribute) || !pt_valid_policy(policy)) return EINVAL;
    attribute.policy = policy;
    memcpy(object, &attribute, sizeof(attribute));
    return 0;
}

static int pt_attr_getparam(const void *object, int *priority)
{
    pt_attribute attribute;
    if (!priority || pt_attr_read(object, &attribute)) return EINVAL;
    *priority = attribute.priority;
    return 0;
}

static int pt_attr_setparam(void *object, const int *priority)
{
    pt_attribute attribute;
    if (!priority || pt_attr_read(object, &attribute)) return EINVAL;
    attribute.priority = *priority;
    memcpy(object, &attribute, sizeof(attribute));
    return 0;
}

static int pt_getsched(void *handle, int *policy, int *priority)
{
    if (!policy || !priority) return EINVAL;
    pthread_mutex_lock(&pt_lock);
    pt_thread *thread = pt_live_thread(handle);
    if (thread) {
        *policy = thread->policy ? thread->policy : 1;
        *priority = thread->priority;
    }
    pthread_mutex_unlock(&pt_lock);
    return thread ? 0 : ESRCH;
}

static int pt_setsched(void *handle, int policy, const int *priority)
{
    if (!priority || !pt_valid_policy(policy)) return EINVAL;
    pthread_mutex_lock(&pt_lock);
    pt_thread *thread = pt_live_thread(handle);
    if (thread) {
        thread->policy = policy;
        thread->priority = *priority;
    }
    pthread_mutex_unlock(&pt_lock);
    return thread ? 0 : ESRCH;
}
