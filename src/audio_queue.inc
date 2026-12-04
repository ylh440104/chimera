typedef struct aq_buffer_object {
    void *audio_data;
    uint32_t capacity;
    uint32_t size;
    void *user_data;
    uint32_t packet_capacity;
    void *packets;
    uint32_t packet_count;
    int in_use;
    struct aq_buffer_object *next;
} aq_buffer_object;

typedef struct aq_queue_object {
    void *callback;
    void *user_data;
    double sample_rate;
    unsigned channels;
    unsigned bits;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    aq_buffer_object *pending[128];
    int pending_count;
    int running;
    int stopping;
    struct aq_queue_object *next;
} aq_queue_object;

static aq_queue_object *aq_queues;

static aq_queue_object *aq_find(void *pointer)
{
    for (aq_queue_object *q = aq_queues; q; q = q->next) if (q == pointer) return q;
    return NULL;
}

static double aq_buffer_seconds(aq_queue_object *q, aq_buffer_object *buffer)
{
    double frames_per_second = q->sample_rate > 0 ? q->sample_rate : 44100;
    double bytes_per_frame = (double)(q->channels ? q->channels : 2) * (double)(q->bits ? q->bits : 16) / 8.0;
    if (bytes_per_frame <= 0) bytes_per_frame = 4;
    double frames = (double)buffer->size / bytes_per_frame;
    double seconds = frames / frames_per_second;
    if (seconds < 0.001) seconds = 0.001;
    if (seconds > 0.5) seconds = 0.5;
    return seconds;
}

static void *aq_thread(void *argument)
{
    aq_queue_object *q = argument;
    pthread_mutex_lock(&q->lock);
    while (!q->stopping) {
        if (!q->running || q->pending_count == 0) {
            struct timespec wait;
            clock_gettime(CLOCK_REALTIME, &wait);
            wait.tv_nsec += 20000000;
            if (wait.tv_nsec >= 1000000000L) {
                wait.tv_sec += 1;
                wait.tv_nsec -= 1000000000L;
            }
            pthread_cond_timedwait(&q->wake, &q->lock, &wait);
            continue;
        }
        aq_buffer_object *buffer = q->pending[0];
        for (int i = 1; i < q->pending_count; i++) q->pending[i - 1] = q->pending[i];
        q->pending_count--;
        double seconds = aq_buffer_seconds(q, buffer);
        pthread_mutex_unlock(&q->lock);
        struct timespec pause;
        pause.tv_sec = (time_t)seconds;
        pause.tv_nsec = (long)((seconds - (double)pause.tv_sec) * 1000000000.0);
        nanosleep(&pause, NULL);
        if (q->callback) {
            void (*callback)(void *, void *, void *) = q->callback;
            callback(q->user_data, q, buffer);
        }
        pthread_mutex_lock(&q->lock);
    }
    pthread_mutex_unlock(&q->lock);
    return NULL;
}

static int AudioQueueNewOutput_impl(const void *format, void *callback, void *user_data,
                                    void *run_loop, void *run_loop_mode, unsigned flags, void **queue_out)
{
    (void)run_loop;
    (void)run_loop_mode;
    (void)flags;
    aq_queue_object *q = calloc(1, sizeof(*q));
    if (!q) return -108;
    const unsigned char *asbd = format;
    if (asbd) {
        double rate = 0;
        memcpy(&rate, asbd, sizeof(double));
        q->sample_rate = rate > 0 ? rate : 44100;
        uint32_t channels = 0;
        memcpy(&channels, asbd + 24, sizeof(uint32_t));
        q->channels = channels ? channels : 2;
        uint32_t bits = 0;
        memcpy(&bits, asbd + 32, sizeof(uint32_t));
        q->bits = bits ? bits : 16;
    } else {
        q->sample_rate = 44100;
        q->channels = 2;
        q->bits = 16;
    }
    q->callback = callback;
    q->user_data = user_data;
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->wake, NULL);
    pthread_mutex_lock(&q->lock);
    q->next = aq_queues;
    aq_queues = q;
    pthread_mutex_unlock(&q->lock);
    if (pthread_create(&q->thread, NULL, aq_thread, q) == 0) pthread_detach(q->thread);
    if (queue_out) *queue_out = q;
    return 0;
}

static int AudioQueueAllocateBuffer_impl(void *queue, unsigned size, void **buffer_out)
{
    aq_queue_object *q = aq_find(queue);
    if (!q || !buffer_out) return -50;
    aq_buffer_object *buffer = calloc(1, sizeof(*buffer));
    if (!buffer) return -108;
    buffer->audio_data = calloc(1, size ? size : 4096);
    if (!buffer->audio_data) {
        free(buffer);
        return -108;
    }
    buffer->capacity = size;
    buffer->size = 0;
    pthread_mutex_lock(&q->lock);
    buffer->next = NULL;
    pthread_mutex_unlock(&q->lock);
    *buffer_out = buffer;
    return 0;
}

static int AudioQueueEnqueueBuffer_impl(void *queue, void *buffer_pointer, unsigned packets, const void *descriptions)
{
    (void)packets;
    (void)descriptions;
    aq_queue_object *q = aq_find(queue);
    aq_buffer_object *buffer = buffer_pointer;
    if (!q || !buffer) return -50;
    pthread_mutex_lock(&q->lock);
    if (q->pending_count < 128) {
        q->pending[q->pending_count++] = buffer;
        pthread_cond_signal(&q->wake);
    }
    pthread_mutex_unlock(&q->lock);
    return 0;
}

static int AudioQueueStart_impl(void *queue, const void *start_time)
{
    (void)start_time;
    aq_queue_object *q = aq_find(queue);
    if (!q) return -50;
    pthread_mutex_lock(&q->lock);
    q->running = 1;
    pthread_cond_signal(&q->wake);
    pthread_mutex_unlock(&q->lock);
    return 0;
}

static int AudioQueueStop_impl(void *queue, signed char immediate)
{
    aq_queue_object *q = aq_find(queue);
    if (!q) return -50;
    pthread_mutex_lock(&q->lock);
    q->running = 0;
    if (immediate) q->pending_count = 0;
    pthread_mutex_unlock(&q->lock);
    return 0;
}

static int AudioQueueFlush_impl(void *queue)
{
    aq_queue_object *q = aq_find(queue);
    if (!q) return -50;
    pthread_mutex_lock(&q->lock);
    q->pending_count = 0;
    pthread_mutex_unlock(&q->lock);
    return 0;
}

static int AudioQueueDispose_impl(void *queue, signed char immediate)
{
    aq_queue_object *q = aq_find(queue);
    (void)immediate;
    if (!q) return -50;
    pthread_mutex_lock(&q->lock);
    q->stopping = 1;
    q->running = 0;
    pthread_cond_signal(&q->wake);
    pthread_mutex_unlock(&q->lock);
    return 0;
}

static int AudioQueueSetProperty_impl(void *queue, unsigned identifier, const void *data, unsigned size)
{
    (void)identifier;
    (void)data;
    (void)size;
    return aq_find(queue) ? 0 : -50;
}

static double AudioQueueGetCurrentTime_impl(void *queue, void *timeline, void *time_out)
{
    (void)queue;
    (void)timeline;
    (void)time_out;
    return 0;
}

static int AudioQueueOfflineRender_impl(void *queue, const void *timestamp, void *buffer, unsigned frames)
{
    (void)timestamp;
    (void)buffer;
    (void)frames;
    return aq_find(queue) ? 0 : -50;
}