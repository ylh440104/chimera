typedef struct audio_unit_object {
    void *object;
    int component;
    double sample_rate;
    unsigned channels;
    unsigned bits;
    int initialized;
    int running;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    int stopping;
    struct audio_unit_object *next;
} audio_unit_object;

typedef struct audio_graph_node {
    audio_unit_object *unit;
    struct audio_graph_node *next;
} audio_graph_node;

typedef struct audio_graph_object {
    void *object;
    audio_graph_node *nodes;
    int running;
    struct audio_graph_object *next;
} audio_graph_object;

typedef struct audio_file_object {
    void *object;
    void *client;
    long (*read_callback)(void *, long long, unsigned, void *, unsigned *);
    long long (*size_callback)(void *);
    long (*write_callback)(void *, long long, unsigned, const void *, unsigned *);
    long (*set_size_callback)(void *, long long);
    long long position;
    long long length;
    uint32_t file_type;
    struct audio_file_object *next;
} audio_file_object;

static audio_unit_object *audio_units;
static audio_graph_object *audio_graphs;
static audio_file_object *audio_files;

static audio_unit_object *audio_unit_find(void *object)
{
    for (audio_unit_object *u = audio_units; u; u = u->next) if (u->object == object) return u;
    return NULL;
}

static audio_graph_object *audio_graph_find(void *object)
{
    for (audio_graph_object *g = audio_graphs; g; g = g->next) if (g->object == object) return g;
    return NULL;
}

static audio_file_object *audio_file_find(void *object)
{
    for (audio_file_object *f = audio_files; f; f = f->next) if (f->object == object) return f;
    return NULL;
}

static void audio_unit_tick(audio_unit_object *u)
{
    (void)u;
}

static void *audio_unit_thread(void *argument)
{
    audio_unit_object *u = argument;
    pthread_mutex_lock(&u->lock);
    while (!u->stopping) {
        struct timespec wait;
        clock_gettime(CLOCK_REALTIME, &wait);
        wait.tv_nsec += 5000000;
        if (wait.tv_nsec >= 1000000000L) {
            wait.tv_sec += 1;
            wait.tv_nsec -= 1000000000L;
        }
        pthread_cond_timedwait(&u->wake, &u->lock, &wait);
        if (!u->running) continue;
        pthread_mutex_unlock(&u->lock);
        audio_unit_tick(u);
        pthread_mutex_lock(&u->lock);
    }
    pthread_mutex_unlock(&u->lock);
    return NULL;
}

static int AudioComponentInstanceNew_impl(void *component, void **instance_out)
{
    if (!instance_out) return -50;
    audio_unit_object *u = calloc(1, sizeof(*u));
    if (!u) return -108;
    u->object = u;
    u->component = component ? 1 : 0;
    u->sample_rate = 44100;
    u->channels = 2;
    u->bits = 16;
    pthread_mutex_init(&u->lock, NULL);
    pthread_cond_init(&u->wake, NULL);
    u->next = audio_units;
    audio_units = u;
    if (pthread_create(&u->thread, NULL, audio_unit_thread, u) == 0) pthread_detach(u->thread);
    *instance_out = u;
    return 0;
}

static int AudioComponentInstanceDispose_impl(void *instance)
{
    audio_unit_object *u = audio_unit_find(instance);
    if (!u) return -50;
    pthread_mutex_lock(&u->lock);
    u->stopping = 1;
    u->running = 0;
    pthread_cond_signal(&u->wake);
    pthread_mutex_unlock(&u->lock);
    return 0;
}

static int AudioUnitInitialize_impl(void *instance)
{
    audio_unit_object *u = audio_unit_find(instance);
    if (!u) return -50;
    u->initialized = 1;
    return 0;
}

static int AudioUnitUninitialize_impl(void *instance)
{
    audio_unit_object *u = audio_unit_find(instance);
    if (!u) return -50;
    u->initialized = 0;
    u->running = 0;
    return 0;
}

static int AudioUnitSetProperty_impl(void *instance, unsigned property, unsigned scope, unsigned element,
                                     const void *data, unsigned size)
{
    audio_unit_object *u = audio_unit_find(instance);
    (void)scope;
    (void)element;
    if (!u) return -50;
    if (data && size >= 40) {
        const unsigned char *format = data;
        double rate = 0;
        memcpy(&rate, format, sizeof(double));
        if (rate > 0) u->sample_rate = rate;
        uint32_t channels = 0;
        memcpy(&channels, format + 24, sizeof(uint32_t));
        if (channels) u->channels = channels;
        uint32_t bits = 0;
        memcpy(&bits, format + 32, sizeof(uint32_t));
        if (bits) u->bits = bits;
    }
    (void)property;
    return 0;
}

static int AudioUnitGetProperty_impl(void *instance, unsigned property, unsigned scope, unsigned element,
                                     void *data, unsigned *size)
{
    audio_unit_object *u = audio_unit_find(instance);
    (void)scope;
    (void)element;
    (void)property;
    if (!u || !data || !size) return -50;
    if (*size >= 40) {
        unsigned char *format = data;
        memset(format, 0, 40);
        memcpy(format, &u->sample_rate, sizeof(double));
        uint32_t channels = u->channels;
        memcpy(format + 24, &channels, sizeof(uint32_t));
        uint32_t bits = u->bits;
        memcpy(format + 32, &bits, sizeof(uint32_t));
        *size = 40;
    }
    return 0;
}

static int AudioUnitRender_impl(void *instance, unsigned *flags, unsigned bus, unsigned frames,
                                const void *timestamp, void *buffer_list)
{
    audio_unit_object *u = audio_unit_find(instance);
    (void)timestamp;
    (void)bus;
    if (!u || !buffer_list) return -50;
    unsigned char *list = buffer_list;
    uint32_t count = 0;
    memcpy(&count, list, sizeof(uint32_t));
    for (uint32_t i = 0; i < count && i < 8; i++) {
        uint32_t size = 0;
        memcpy(&size, list + 8 + i * 16 + 8, sizeof(uint32_t));
        void *data = NULL;
        memcpy(&data, list + 8 + i * 16, sizeof(void *));
        if (data && size) memset(data, 0, size < frames * 4 ? size : frames * 4);
    }
    if (flags) *flags = 0;
    return 0;
}

static int AudioOutputUnitStart_impl(void *instance)
{
    audio_unit_object *u = audio_unit_find(instance);
    if (!u) return -50;
    pthread_mutex_lock(&u->lock);
    u->running = 1;
    pthread_cond_signal(&u->wake);
    pthread_mutex_unlock(&u->lock);
    return 0;
}

static int AudioOutputUnitStop_impl(void *instance)
{
    audio_unit_object *u = audio_unit_find(instance);
    if (!u) return -50;
    pthread_mutex_lock(&u->lock);
    u->running = 0;
    pthread_mutex_unlock(&u->lock);
    return 0;
}

static void *AudioComponentFindNext_impl(void *component, const void *description)
{
    (void)component;
    (void)description;
    static int component_token;
    return &component_token;
}

static int AUGraphStop_impl(void *graph)
{
    audio_graph_object *g = audio_graph_find(graph);
    if (!g) return -50;
    g->running = 0;
    for (audio_graph_node *n = g->nodes; n; n = n->next)
        if (n->unit) n->unit->running = 0;
    return 0;
}

static int AUGraphClose_impl(void *graph)
{
    audio_graph_object *g = audio_graph_find(graph);
    if (!g) return -50;
    AUGraphStop_impl(graph);
    return 0;
}

static int AudioFileOpenWithCallbacks_impl(void *client, void *read_callback, void *write_callback,
                                           void *size_callback, void *set_size_callback,
                                           uint32_t file_type, void **file_out)
{
    if (!file_out || !read_callback || !size_callback) return -50;
    audio_file_object *file = calloc(1, sizeof(*file));
    if (!file) return -108;
    file->object = file;
    file->client = client;
    file->read_callback = read_callback;
    file->write_callback = write_callback;
    file->size_callback = size_callback;
    file->set_size_callback = set_size_callback;
    file->file_type = file_type;
    file->length = file->size_callback(client);
    file->next = audio_files;
    audio_files = file;
    *file_out = file;
    return 0;
}

static int AudioFileClose_impl(void *file_pointer)
{
    audio_file_object *file = audio_file_find(file_pointer);
    if (!file) return -50;
    for (audio_file_object **link = &audio_files; *link; link = &(*link)->next)
        if (*link == file) {
            *link = file->next;
            break;
        }
    free(file);
    return 0;
}

static int AudioFileGetPropertyInfo_impl(void *file_pointer, unsigned property, unsigned *size, unsigned *writable)
{
    audio_file_object *file = audio_file_find(file_pointer);
    if (!file) return -50;
    if (writable) *writable = 0;
    if (property == 0x64666d74) {
        if (size) *size = 40;
        return 0;
    }
    if (property == 0x66666d74 || property == 0x62636e74) {
        if (size) *size = 4;
        return 0;
    }
    if (size) *size = 8;
    return 0;
}

static int AudioFileGetProperty_impl(void *file_pointer, unsigned property, unsigned *size, void *data)
{
    audio_file_object *file = audio_file_find(file_pointer);
    if (!file || !data) return -50;
    if (property == 0x64666d74) {
        unsigned char *format = data;
        double rate = 44100;
        memset(format, 0, 40);
        memcpy(format, &rate, sizeof(double));
        uint32_t channels = 2;
        memcpy(format + 24, &channels, sizeof(uint32_t));
        uint32_t frames = 1024;
        memcpy(format + 28, &frames, sizeof(uint32_t));
        uint32_t bits = 16;
        memcpy(format + 32, &bits, sizeof(uint32_t));
        if (size) *size = 40;
        return 0;
    }
    if (property == 0x66666d74) {
        uint32_t type = file->file_type;
        memcpy(data, &type, sizeof(type));
        if (size) *size = 4;
        return 0;
    }
    if (property == 0x62636e74) {
        long long bytes = file->length;
        uint32_t count = (uint32_t)bytes;
        memcpy(data, &count, sizeof(count));
        if (size) *size = 4;
        return 0;
    }
    if (size) *size = 0;
    return 0;
}

static int AudioFileReadPacketData_impl(void *file_pointer, signed char use_cache, unsigned *bytes,
                                        void *descriptions, long long starting_packet, unsigned *packets,
                                        void *buffer)
{
    audio_file_object *file = audio_file_find(file_pointer);
    (void)use_cache;
    (void)descriptions;
    (void)starting_packet;
    if (!file || !bytes || !buffer) return -50;
    unsigned request = *bytes;
    unsigned actual = 0;
    long status = file->read_callback(file->client, file->position, request, buffer, &actual);
    if (status) return -39;
    file->position += actual;
    *bytes = actual;
    if (packets) *packets = 1;
    return 0;
}