#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/time.h>

typedef struct alt_server {
    void *object;
    char identifier[128];
    char name[256];
    char host[256];
    int port;
    int preferred;
    struct alt_server *next;
} alt_server;

typedef struct {
    void *manager;
    void *delegate;
    int discovering;
    int stop;
    pthread_t thread;
    alt_server *servers;
    void *connection;
    int fd;
} alt_state;

static alt_state alt;

static void *alt_manager(void)
{
    return singleton("__alt_manager", "ALTServerManager");
}

static alt_server *alt_server_find(const char *identifier)
{
    for (alt_server *server = alt.servers; server; server = server->next)
        if (!strcmp(server->identifier, identifier)) return server;
    return NULL;
}

static alt_server *alt_server_add(const char *identifier)
{
    alt_server *server = alt_server_find(identifier);
    if (server) return server;
    server = calloc(1, sizeof(*server));
    if (!server) return NULL;
    snprintf(server->identifier, sizeof(server->identifier), "%.127s", identifier);
    server->object = chm_foundation_alloc_obj("ALTServer", 0);
    server->next = alt.servers;
    alt.servers = server;
    return server;
}

static void alt_servers_clear(void)
{
    while (alt.servers) {
        alt_server *next = alt.servers->next;
        free(alt.servers);
        alt.servers = next;
    }
}

static int alt_read_name(const uint8_t *packet, size_t length, size_t offset, char *out, size_t capacity, size_t *next)
{
    size_t position = offset;
    size_t written = 0;
    int jumped = 0;
    size_t limit = 0;
    while (position < length && limit++ < 128) {
        uint8_t size = packet[position];
        if ((size & 0xc0) == 0xc0) {
            if (position + 1 >= length) return -1;
            size_t target = ((size & 0x3f) << 8) | packet[position + 1];
            if (!jumped && next) *next = position + 2;
            jumped = 1;
            position = target;
            if (target >= length) return -1;
            continue;
        }
        position++;
        if (size == 0) break;
        if (position + size > length) return -1;
        if (written + size + 2 >= capacity) return -1;
        if (written) out[written++] = '.';
        memcpy(out + written, packet + position, size);
        written += size;
        position += size;
    }
    if (!written) return -1;
    out[written] = 0;
    if (!jumped && next) *next = position;
    return 0;
}

static uint16_t alt_read16(const uint8_t *packet, size_t position)
{
    return (uint16_t)((packet[position] << 8) | packet[position + 1]);
}

static uint32_t alt_read32(const uint8_t *packet, size_t position)
{
    return ((uint32_t)packet[position] << 24) | ((uint32_t)packet[position + 1] << 16) |
           ((uint32_t)packet[position + 2] << 8) | packet[position + 3];
}

static int alt_parse_records(const uint8_t *packet, size_t length, size_t position, int count, size_t limit)
{
    (void)length;
    char names[64][256];
    char hosts[64][256];
    int ports[64];
    char identifiers[64][128];
    int entries = 0;
    char pending_name[256] = "";
    int pending_port = 0;
    char pending_host[256] = "";
    for (int i = 0; i < count && position + 10 <= limit; i++) {
        char label[256];
        size_t next = 0;
        if (alt_read_name(packet, limit, position, label, sizeof(label), &next)) return -1;
        if (next + 10 > limit) return -1;
        uint16_t type = alt_read16(packet, next);
        uint16_t klass = alt_read16(packet, next + 2);
        uint32_t ttl = alt_read32(packet, next + 4);
        uint16_t size = alt_read16(packet, next + 8);
        size_t data = next + 10;
        (void)klass;
        (void)ttl;
        if (data + size > limit) return -1;
        if (type == 12 && entries < 64) {
            char instance[256];
            size_t after = 0;
            if (!alt_read_name(packet, limit, data, instance, sizeof(instance), &after)) {
                snprintf(names[entries], sizeof(names[entries]), "%.255s", instance);
                hosts[entries][0] = 0;
                ports[entries] = 0;
                identifiers[entries][0] = 0;
                entries++;
            }
        } else if (type == 33) {
            char target[256];
            size_t after = 0;
            if (data + 6 <= limit && !alt_read_name(packet, limit, data + 6, target, sizeof(target), &after)) {
                snprintf(pending_name, sizeof(pending_name), "%.255s", label);
                pending_port = alt_read16(packet, data);
                snprintf(pending_host, sizeof(pending_host), "%.255s", target);
                for (int j = 0; j < entries; j++)
                    if (!strcmp(names[j], label)) {
                        snprintf(hosts[j], sizeof(hosts[j]), "%.255s", target);
                        ports[j] = pending_port;
                    }
            }
        } else if (type == 16) {
            for (size_t index = 0; index + 1 < size;) {
                uint8_t item = packet[data + index];
                if (!item || index + item > size) break;
                if (!strncmp((const char *)packet + data + index + 1, "serverID=", 9) && index + item > 9) {
                    size_t value = index + 10;
                    size_t copy = item - 9;
                    if (copy >= sizeof(identifiers[0])) copy = sizeof(identifiers[0]) - 1;
                    memcpy(identifiers[entries ? entries - 1 : 0], packet + data + value, copy);
                }
                index += item + 1;
            }
            for (int j = 0; j < entries; j++)
                if (!strcmp(names[j], label)) {
                    size_t item_index = 0;
                    while (item_index + 1 < size) {
                        uint8_t item = packet[data + item_index];
                        if (!item || item_index + item > size) break;
                        if (item > 9 && !strncmp((const char *)packet + data + item_index + 1, "serverID=", 9)) {
                            size_t copy = item - 9;
                            if (copy >= sizeof(identifiers[0])) copy = sizeof(identifiers[0]) - 1;
                            memcpy(identifiers[j], packet + data + item_index + 10, copy);
                            identifiers[j][copy] = 0;
                        }
                        item_index += item + 1;
                    }
                }
        } else if (type == 1 && size == 4 && pending_name[0]) {
            char address[64];
            snprintf(address, sizeof(address), "%u.%u.%u.%u", packet[data], packet[data + 1], packet[data + 2], packet[data + 3]);
            for (int j = 0; j < entries; j++)
                if (!strcmp(names[j], pending_name)) snprintf(hosts[j], sizeof(hosts[j]), "%.63s", address);
            if (pending_host[0] && !strcmp(pending_host, label)) {
                for (int j = 0; j < entries; j++)
                    if (!strcmp(hosts[j], pending_host) || !hosts[j][0]) snprintf(hosts[j], sizeof(hosts[j]), "%.63s", address);
            }
        }
        position = data + size;
    }
    for (int i = 0; i < entries; i++) {
        if (!identifiers[i][0] || !hosts[i][0]) continue;
        alt_server *server = alt_server_add(identifiers[i]);
        if (!server) continue;
        snprintf(server->host, sizeof(server->host), "%.255s", hosts[i]);
        snprintf(server->name, sizeof(server->name), "%.255s", names[i]);
        server->port = ports[i];
    }
    return 0;
}

static void *alt_discovery(void *context)
{
    (void)context;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return NULL;
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(5353);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    int reuse = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    if (bind(fd, (struct sockaddr *)&address, sizeof(address))) {
        close(fd);
        return NULL;
    }
    struct ip_mreq group;
    group.imr_multiaddr.s_addr = inet_addr("224.0.0.251");
    group.imr_interface.s_addr = htonl(INADDR_ANY);
    setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &group, sizeof(group));
    struct timeval timeout = {0, 400000};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    uint8_t query[128];
    size_t position = 0;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 1;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 0;
    const char *service = "_altserver";
    query[position++] = (uint8_t)strlen(service);
    memcpy(query + position, service, strlen(service));
    position += strlen(service);
    query[position++] = 4;
    memcpy(query + position, "_tcp", 4);
    position += 4;
    query[position++] = 5;
    memcpy(query + position, "local", 5);
    position += 5;
    query[position++] = 0;
    query[position++] = 0;
    query[position++] = 12;
    query[position++] = 0;
    query[position++] = 1;
    struct sockaddr_in multicast;
    memset(&multicast, 0, sizeof(multicast));
    multicast.sin_family = AF_INET;
    multicast.sin_port = htons(5353);
    multicast.sin_addr.s_addr = inet_addr("224.0.0.251");
    uint8_t packet[4096];
    while (!alt.stop) {
        sendto(fd, query, position, 0, (struct sockaddr *)&multicast, sizeof(multicast));
        long limit = (long)time(NULL) + 2;
        while (!alt.stop && time(NULL) <= limit) {
            ssize_t got = recv(fd, packet, sizeof(packet), 0);
            if (got < 12) continue;
            uint16_t flags = alt_read16(packet, 2);
            uint16_t questions = alt_read16(packet, 4);
            uint16_t answers = alt_read16(packet, 6);
            uint16_t authority = alt_read16(packet, 8);
            uint16_t additional = alt_read16(packet, 10);
            if (flags & 0x8000) {
                size_t cursor = 12;
                int valid = 1;
                for (int i = 0; i < questions && valid; i++) {
                    char label[256];
                    size_t next = 0;
                    if (alt_read_name(packet, (size_t)got, cursor, label, sizeof(label), &next)) { valid = 0; break; }
                    cursor = next + 4;
                    if (cursor > (size_t)got) valid = 0;
                }
                if (valid)
                    alt_parse_records(packet, (size_t)got, cursor, answers + authority + additional, (size_t)got);
            }
        }
    }
    close(fd);
    return NULL;
}

static void alt_start_discovering(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    if (alt.discovering) return;
    alt.discovering = 1;
    alt.stop = 0;
    if (pthread_create(&alt.thread, NULL, alt_discovery, NULL)) alt.discovering = 0;
}

static void alt_stop_discovering(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    if (!alt.discovering) return;
    alt.discovering = 0;
    alt.stop = 1;
    pthread_join(alt.thread, NULL);
    alt_servers_clear();
}

static signed char alt_is_discovering(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return alt.discovering ? 1 : 0;
}

static void *alt_discovered_servers(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    fo_array *array = fo_array_new();
    if (!array) return NULL;
    for (alt_server *server = alt.servers; server; server = server->next) a_push(array, server->object);
    return array;
}

static void alt_set_delegate(void *self, const char *sel, void *delegate)
{
    (void)self;
    (void)sel;
    alt.delegate = delegate;
}

static void *alt_delegate(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return alt.delegate;
}

static void *alt_server_name(void *self, const char *sel)
{
    (void)sel;
    for (alt_server *server = alt.servers; server; server = server->next)
        if (server->object == self) return chm_foundation_string(server->name);
    return NULL;
}

static void *alt_server_identifier(void *self, const char *sel)
{
    (void)sel;
    for (alt_server *server = alt.servers; server; server = server->next)
        if (server->object == self) return chm_foundation_string(server->identifier);
    return NULL;
}

static int alt_connect_socket(const char *host, int port)
{
    char service[16];
    snprintf(service, sizeof(service), "%d", port);
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *result = NULL;
    if (getaddrinfo(host, service, &hints, &result)) return -1;
    int fd = -1;
    for (struct addrinfo *address = result; address; address = address->ai_next) {
        fd = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (fd < 0) continue;
        struct timeval timeout = {4, 0};
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        if (!connect(fd, address->ai_addr, address->ai_addrlen)) break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(result);
    return fd;
}

static int alt_write_all(int fd, const void *bytes, size_t length)
{
    const uint8_t *data = bytes;
    while (length) {
        ssize_t written = write(fd, data, length);
        if (written <= 0) return 0;
        data += written;
        length -= (size_t)written;
    }
    return 1;
}

static int alt_read_all(int fd, void *bytes, size_t length)
{
    uint8_t *data = bytes;
    while (length) {
        ssize_t got = read(fd, data, length);
        if (got <= 0) return 0;
        data += got;
        length -= (size_t)got;
    }
    return 1;
}

static void alt_finish(int ok, void *error, void *completion)
{
    struct { void *isa; int flags, reserved; void (*invoke)(void *, signed char, void *); } *block = completion;
    if (block && block->invoke) block->invoke(block, ok ? 1 : 0, error);
}

static void alt_connect_completion(void *server_object, void *completion)
{
    alt_server *server = NULL;
    for (alt_server *item = alt.servers; item; item = item->next)
        if (item->object == server_object) server = item;
    if (!server) {
        alt_finish(0, make_error("AltKit", 1, "Could not find AltServer."), completion);
        return;
    }
    int fd = alt_connect_socket(server->host, server->port);
    if (fd < 0) {
        alt_finish(0, make_error("AltKit", 2, "Could not connect to AltServer."), completion);
        return;
    }
    alt.fd = fd;
    void *connection = chm_foundation_alloc_obj("ALTServerConnection", 0);
    alt.connection = connection;
    struct { void *isa; int flags, reserved; void (*invoke)(void *, void *, void *); } *block = completion;
    if (block && block->invoke) block->invoke(block, connection, NULL);
}

static void alt_autoconnect(void *self, const char *sel, void *completion)
{
    (void)self;
    (void)sel;
    if (!alt.servers) {
        alt_finish(0, make_error("AltKit", 1, "Could not find AltServer."), completion);
        return;
    }
    alt_connect_completion(alt.servers->object, completion);
}

static void alt_enable_unsigned(void *self, const char *sel, void *completion)
{
    (void)self;
    (void)sel;
    if (alt.fd <= 0) {
        alt_finish(0, make_error("AltKit", 3, "The connection to AltServer was dropped."), completion);
        return;
    }
    void *info = chm_objc_send0(chm_foundation_lookup_class("NSBundle"), "mainBundle");
    void *dictionary = info ? chm_objc_send0(info, "infoDictionary") : NULL;
    void *udid_object = dictionary ? d_value(dictionary, NULL, fo_string_new("ALTDeviceID")) : NULL;
    const char *udid = udid_object && fo_is_string(udid_object) ? fo_bytes(udid_object) : NULL;
    if (!udid || !*udid) {
        alt_finish(0, make_error("AltKit", 4, "This device's UDID could not be determined."), completion);
        return;
    }
    fo_dict *request = fo_dict_new();
    if (!request) {
        alt_finish(0, make_error("AltKit", 5, "Could not create request."), completion);
        return;
    }
    d_put(request, fo_string_new("identifier"), fo_string_new("EnableUnsignedCodeExecutionRequest"));
    d_put(request, fo_string_new("version"), n_signed(NULL, NULL, 1));
    d_put(request, fo_string_new("udid"), fo_string_new(udid));
    d_put(request, fo_string_new("processID"), n_signed(NULL, NULL, (int64_t)getpid()));
    fo_buffer buffer = {0};
    if (!json_encode(&buffer, request, 0)) {
        free(buffer.data);
        alt_finish(0, make_error("AltKit", 5, "Could not encode request."), completion);
        return;
    }
    int32_t size = (int32_t)buffer.size;
    int ok = alt_write_all(alt.fd, &size, sizeof(size)) && alt_write_all(alt.fd, buffer.data, buffer.size);
    free(buffer.data);
    if (!ok) {
        alt_finish(0, make_error("AltKit", 3, "The connection to AltServer was dropped."), completion);
        return;
    }
    int32_t reply = 0;
    if (!alt_read_all(alt.fd, &reply, sizeof(reply)) || reply <= 0 || reply > 1024 * 1024) {
        alt_finish(0, make_error("AltKit", 3, "The connection to AltServer was dropped."), completion);
        return;
    }
    char *payload = malloc((size_t)reply + 1);
    if (!payload || !alt_read_all(alt.fd, payload, (size_t)reply)) {
        free(payload);
        alt_finish(0, make_error("AltKit", 3, "The connection to AltServer was dropped."), completion);
        return;
    }
    payload[reply] = 0;
    void *error = NULL;
    int success = 0;
    fo_data *data = fo_data_new(payload, reply);
    if (data) {
        void *response = json_read(NULL, NULL, data, 0, &error);
        if (fo_is_dict(response)) {
            void *identifier = d_value(response, NULL, fo_string_new("identifier"));
            const char *name = identifier && fo_is_string(identifier) ? fo_bytes(identifier) : "";
            if (!strcmp(name, "EnableUnsignedCodeExecutionResponse")) success = 1;
            else alt_finish(0, make_error("AltKit", 6, "AltServer returned an error."), completion);
        } else {
            alt_finish(0, make_error("AltKit", 6, "Invalid response."), completion);
        }
    }
    free(payload);
    if (success) alt_finish(1, NULL, completion);
}

static void alt_disconnect(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    if (alt.fd > 0) close(alt.fd);
    alt.fd = -1;
    alt.connection = NULL;
}

static void *alt_connection_manager(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return alt_manager();
}

static const chm_host_method altkit_methods[] = {
    {"ALTServerManager", "sharedManager", "@@:", (void *)alt_manager, 1},
    {"ALTServerManager", "startDiscovering", "v@:", alt_start_discovering, 0},
    {"ALTServerManager", "stopDiscovering", "v@:", alt_stop_discovering, 0},
    {"ALTServerManager", "isDiscovering", "c@:", alt_is_discovering, 0},
    {"ALTServerManager", "discoveredServers", "@@:", alt_discovered_servers, 0},
    {"ALTServerManager", "setDelegate:", "v@:@", alt_set_delegate, 0},
    {"ALTServerManager", "delegate", "@@:", alt_delegate, 0},
    {"ALTServerManager", "autoconnectWithCompletionHandler:", "v@:@?", alt_autoconnect, 0},
    {"ALTServer", "name", "@@:", alt_server_name, 0},
    {"ALTServer", "id", "@@:", alt_server_identifier, 0},
    {"ALTServerConnection", "enableUnsignedCodeExecutionWithCompletionHandler:", "v@:@?", alt_enable_unsigned, 0},
    {"ALTServerConnection", "disconnect", "v@:", alt_disconnect, 0},
    {"ALTServerConnection", "manager", "@@:", alt_connection_manager, 0}
};