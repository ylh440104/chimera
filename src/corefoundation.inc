typedef struct {
    long version;
    const void *(*retain)(void *, const void *);
    void (*release)(void *, const void *);
    void *(*description)(const void *);
    unsigned char (*equal)(const void *, const void *);
} cf_array_callbacks;

typedef struct cf_owned {
    void *object, *allocator;
    size_t references;
    long string_maximum;
    void (*destroy)(void *);
    int objc_array;
    cf_array_callbacks callbacks;
    struct cf_owned *next;
} cf_owned;

static cf_owned *cf_objects;

static cf_owned *cf_owned_find(void *object)
{
    for (cf_owned *entry = cf_objects; entry; entry = entry->next) if (entry->object == object) return entry;
    return NULL;
}

static int cf_owned_add(void *object, void *allocator, const cf_array_callbacks *callbacks)
{
    cf_owned *entry = calloc(1, sizeof(*entry));
    if (!entry) return 0;
    entry->object = object;
    entry->allocator = allocator;
    entry->references = 1;
    if (callbacks) entry->callbacks = *callbacks;
    entry->next = cf_objects;
    cf_objects = entry;
    return 1;
}

static void *cf_owned_retain(void *object)
{
    cf_owned *entry = cf_owned_find(object);
    if (entry && entry->references < SIZE_MAX) entry->references++;
    return object;
}

static void cf_owned_release(void *object)
{
    cf_owned *entry = cf_owned_find(object);
    if (!entry || --entry->references) return;
    cf_owned **link = &cf_objects;
    while (*link != entry) link = &(*link)->next;
    *link = entry->next;
    if (entry->destroy) entry->destroy(object);
    else if (fo_is_array(object)) {
        fo_array *array = object;
        if (entry->callbacks.release)
            for (int64_t i = 0; i < array->count; i++) entry->callbacks.release(entry->allocator, array->items[i]);
        if (entry->objc_array)
            for (int64_t i = 0; i < array->count; i++) cf_owned_release(array->items[i]);
        free(array->items);
    } else if (fo_is_data(object)) free(((fo_data *)object)->bytes);
    else if (fo_is_string(object)) free(((fo_string *)object)->bytes);
    free(object);
    free(entry);
}

static int cf_array_hold(fo_array *array, void *object)
{
    cf_owned *entry = cf_owned_find(array);
    if (!entry && cf_owned_find(object)) {
        if (!cf_owned_add(array, NULL, NULL)) return 0;
        entry = cf_owned_find(array);
        entry->objc_array = 1;
        for (int64_t i = 0; i < array->count; i++) cf_owned_retain(array->items[i]);
    }
    if (entry && entry->objc_array) cf_owned_retain(object);
    return 1;
}

static void cf_array_drop(fo_array *array, void *object)
{
    cf_owned *entry = cf_owned_find(array);
    if (entry && entry->objc_array) cf_owned_release(object);
}

static int cf_collection_dispose(void *object)
{
    if (!cf_owned_find(object)) return 0;
    cf_owned_release(object);
    return 1;
}

static unsigned long sec_type_id(void *object);

static int sec_is_object(void *object)
{
    return sec_type_id(object) != 0;
}
void *chm_foundation_cf_retain(void *object) { return cf_owned_retain(object); }
void chm_foundation_cf_release(void *object) { cf_owned_release(object); }

static int cf_owned_reset_body(void *context)
{
    (void)context;
    while (cf_objects) { cf_objects->references = 1; cf_owned_release(cf_objects->object); }
    return 0;
}

static void cf_owned_reset(void)
{
    chm_session_callback(g_session, cf_owned_reset_body, NULL);
}

int chm_foundation_data_bytes(void *object, const void **bytes, size_t *length)
{
    if (!bytes || !length || !fo_is_data(object)) return 0;
    fo_data *data = object;
    if (data->length < 0 || (data->length && !data->bytes)) return 0;
    *bytes = data->bytes;
    *length = (size_t)data->length;
    return 1;
}

int chm_foundation_string_bytes(void *object, const void **bytes, size_t *length)
{
    if (!bytes || !length) return 0;
    if (fo_is_string(object) || fo_is_cfstring(object)) {
        const char *text = (const char *)fo_bytes(object);
        if (!text) return 0;
        *bytes = text;
        *length = strlen(text);
        return 1;
    }
    return chm_foundation_data_bytes(object, bytes, length);
}
void *chm_foundation_data(const void *bytes, size_t length)
{
    if (length > 256 * 1024 * 1024 || (!bytes && length)) return NULL;
    fo_data *data = fo_data_new(bytes, (int64_t)length);
    if (data && !cf_owned_add(data, NULL, NULL)) { free(data->bytes); free(data); return NULL; }
    return data;
}

static void *cf_data_create(void *allocator, const unsigned char *bytes, long length)
{
    if (allocator || length < 0) return NULL;
    return chm_foundation_data(bytes, (size_t)length);
}

static const void *cf_data_bytes(void *object)
{
    const void *bytes = NULL; size_t length;
    chm_foundation_data_bytes(object, &bytes, &length);
    return bytes;
}

static long cf_data_length(void *object)
{
    const void *bytes; size_t length = 0;
    chm_foundation_data_bytes(object, &bytes, &length);
    return (long)length;
}

static const void *cf_type_retain(void *allocator, const void *object)
{
    (void)allocator;
    void *(*retain)(void *) = chm_frameworks_lookup("_CFRetain");
    return retain((void *)object);
}

static void cf_type_release(void *allocator, const void *object)
{
    (void)allocator;
    void (*release)(void *) = chm_frameworks_lookup("_CFRelease");
    release((void *)object);
}

static void *cf_type_description(const void *object)
{
    return chm_objc_send0((void *)object, "description");
}

static unsigned char cf_equal(const void *left, const void *right)
{
    if (left == right) return 1;
    if (!left || !right) return 0;
    if (fo_is_data((void *)left) && fo_is_data((void *)right)) {
        const fo_data *a = left, *b = right;
        return a->length == b->length && (!a->length || !memcmp(a->bytes, b->bytes, (size_t)a->length));
    }
    return o_is_equal((void *)left, NULL, (void *)right) != 0;
}

static const cf_array_callbacks cf_type_array_callbacks = {0, cf_type_retain, cf_type_release, cf_type_description, cf_equal};

static void *cf_array_create(void *allocator, const void **values, long count, const cf_array_callbacks *callbacks)
{
    if (allocator || count < 0 || count > 1024 * 1024 || (!values && count) || (callbacks && callbacks->version)) return NULL;
    fo_array *array = collection_with_capacity(chm_foundation_lookup_class("NSArray"), NULL, (unsigned long)count);
    if (!array) return NULL;
    if (!cf_owned_add(array, allocator, callbacks)) { collection_dispose(array); return NULL; }
    for (long i = 0; i < count; i++) {
        void *value = (void *)(callbacks && callbacks->retain ? callbacks->retain(allocator, values[i]) : values[i]);
        if (!value || !a_push(array, value)) {
            if (value && callbacks && callbacks->release) callbacks->release(allocator, value);
            cf_owned_release(array);
            return NULL;
        }
    }
    return array;
}

static long cf_array_count(void *object) { return fo_is_array(object) ? (long)((fo_array *)object)->count : 0; }
static void *cf_array_create_mutable(void *allocator, const void **values, long count, const void *callbacks)
{
    return cf_array_create(allocator, values, count, callbacks);
}
static const void *cf_array_value(void *object, long index) { return a_object_at(object, NULL, index); }
static long cf_dictionary_count(void *object) { return fo_is_dict(object) ? (long)((fo_dict *)object)->count : 0; }
static const void *cf_dictionary_value(void *object, const void *key) { return d_value(object, NULL, (void *)key); }
static void cf_dictionary_values(void *object, const void **keys, const void **values)
{
    if (!fo_is_dict(object)) return;
    fo_dict *dictionary = object;
    for (int64_t i = 0; i < dictionary->count; i++) {
        if (keys) keys[i] = dictionary->keys[i];
        if (values) values[i] = dictionary->values[i];
    }
}

static unsigned long cf_hash(void *object)
{
    if (sec_is_object(object)) return sec_hash(object);
    if (fo_is_string(object) || fo_is_cfstring(object)) {
        const unsigned char *p = (const unsigned char *)fo_bytes(object);
        unsigned long hash = 5381;
        while (*p) hash = hash * 33 ^ *p++;
        return hash;
    }
    if (fo_is_data(object)) {
        fo_data *data = object;
        unsigned long hash = 5381;
        for (int64_t i = 0; i < data->length; i++) hash = hash * 33 ^ data->bytes[i];
        return hash;
    }
    if (fo_is_number(object)) {
        double value = o_double(object);
        if (!value) return 0;
        uint64_t bits; memcpy(&bits, &value, sizeof(bits));
        return (unsigned long)(bits ^ (bits >> 32));
    }
    return (unsigned long)(uintptr_t)object;
}

static unsigned long cf_type_id(void *object)
{
    if (!object) return 0;
    if (sec_is_object(object)) return sec_type_id(object);
    if (fo_is_string(object) || fo_is_cfstring(object)) return 7;
    if (fo_is_data(object)) return 19;
    if (fo_is_array(object)) return 18;
    if (fo_is_dict(object)) return 17;
    if (fo_is_number(object)) return ((fo_number *)object)->type == 'B' ? 21 : 22;
    return 1;
}

static void *cf_runloop_main(void) { return main_run_loop(); }

static uint32_t cf_bundle_version(void *bundle)
{
    if (!bundle || !fo_isa_is(bundle, "NSBundle")) return 0;
    void *info = bundle_metadata(bundle);
    void *value = d_value(info, NULL, fo_string_new("CFBundleVersion"));
    if (fo_is_number(value)) return (uint32_t)o_integer(value);
    if (!fo_is_string(value) && !fo_is_cfstring(value)) return 0;
    const char *text = fo_bytes(value);
    size_t length = strlen(text);
    if (!length || length > 10) return 0;
    unsigned major = 0, minor = 0, patch = 0, stage = 0x80, build = 0;
    const char *p = text;
    int more = 1;
    if (*p >= '0' && *p <= '9') {
        major = (unsigned)(*p++ - '0');
        if (*p >= '0' && *p <= '9') major = major * 10 + (unsigned)(*p++ - '0');
        if (*p == '.') p++;
        else more = 0;
    } else if (*p == '.') p++;
    else more = 0;
    if (more && *p >= '0' && *p <= '9') {
        minor = (unsigned)(*p++ - '0');
        if (*p == '.') p++;
        else more = 0;
    } else more = 0;
    if (more && *p >= '0' && *p <= '9') patch = (unsigned)(*p++ - '0');
    if (*p) {
        stage = *p == 'd' ? 0x20 : *p == 'a' ? 0x40 : *p == 'b' ? 0x60 : *p == 'f' ? 0x80 : 0;
        if (!stage) return 0;
        p++;
        unsigned digits = 0;
        while (*p >= '0' && *p <= '9' && digits++ < 3) build = build * 10 + (unsigned)(*p++ - '0');
        if (*p || build > 255) return 0;
    }
    return (major / 10 << 28) | (major % 10 << 24) | (minor << 20) | (patch << 16) | (stage << 8) | build;
}

static void *cf_bundle_main(void) { return singleton("__main_bundle", "NSBundle"); }
static void *cf_bundle_identifier(void *identifier) { return bundle_by_identifier(NULL, NULL, identifier); }

#include "corefoundation_strings.inc"
#include "corefoundation_uttype.inc"
#include "corefoundation_security.inc"
#include "corefoundation_reachability.inc"


static uint8_t *cf_uuid_create(void *allocator)
{
    uint8_t *uuid = malloc(16);
    (void)allocator;
    if (uuid) {
        for (int i = 0; i < 16; i++)
            uuid[i] = (uint8_t)(arc4random() >> (i & 7));
        uuid[6] = (uint8_t)((uuid[6] & 0x0f) | 0x40);
        uuid[8] = (uint8_t)((uuid[8] & 0x3f) | 0x80);
    }
    return uuid;
}

static uint8_t *cf_uuid_from_bytes(void *allocator, const uint8_t *bytes)
{
    uint8_t *uuid;
    (void)allocator;
    if (!bytes) return NULL;
    uuid = malloc(16);
    if (uuid) memcpy(uuid, bytes, 16);
    return uuid;
}

static void *cf_uuid_create_string(void *allocator, const uint8_t *uuid)
{
    char text[40];
    (void)allocator;
    if (!uuid) return NULL;
    snprintf(text, sizeof text,
             "%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X",
             uuid[0], uuid[1], uuid[2], uuid[3], uuid[4], uuid[5], uuid[6], uuid[7],
             uuid[8], uuid[9], uuid[10], uuid[11], uuid[12], uuid[13], uuid[14], uuid[15]);
    return fo_string_new(text);
}


static void *cf_url_replace_percent_escapes(void *allocator, void *string,
                                            void *legal, unsigned encoding)
{
    const char *src = fo_is_string(string) ? fo_bytes(string) : NULL;
    char *out;
    size_t i, o = 0, n;
    (void)allocator;
    (void)legal;
    (void)encoding;
    if (!src) return NULL;
    n = strlen(src);
    out = malloc(n + 1);
    if (!out) return NULL;
    for (i = 0; i < n; i++) {
        if (src[i] == '%' && i + 2 < n + 1 &&
            ((src[i + 1] >= '0' && src[i + 1] <= '9') ||
             (src[i + 1] >= 'a' && src[i + 1] <= 'f') ||
             (src[i + 1] >= 'A' && src[i + 1] <= 'F')) &&
            ((src[i + 2] >= '0' && src[i + 2] <= '9') ||
             (src[i + 2] >= 'a' && src[i + 2] <= 'f') ||
             (src[i + 2] >= 'A' && src[i + 2] <= 'F'))) {
            int hi = src[i + 1] <= '9' ? src[i + 1] - '0' : (src[i + 1] | 32) - 'a' + 10;
            int lo = src[i + 2] <= '9' ? src[i + 2] - '0' : (src[i + 2] | 32) - 'a' + 10;
            out[o++] = (char)((hi << 4) | lo);
            i += 2;
        } else {
            out[o++] = src[i];
        }
    }
    out[o] = 0;
    {
        void *result = fo_string_new(out);
        free(out);
        return result;
    }
}

static signed char cf_url_file_system_representation(void *url, signed char resolve,
                                                     char *buffer, long capacity)
{
    const char *path = fo_is_string(url) ? fo_bytes(url) : NULL;
    size_t n;
    int mapped = 0;
    char host[1024];
    (void)resolve;
    if (!path || !buffer || capacity <= 0) return 0;
    if (chm_foundation_map_path(path, host, sizeof host)) {
        path = host;
        mapped = 1;
    }
    (void)mapped;
    n = strlen(path) + 1;
    if ((long)n > capacity) return 0;
    memcpy(buffer, path, n);
    return 1;
}

static void cf_array_remove_all_cf(void *array)
{
    fo_array *a = (fo_array *)array;
    if (!fo_is_array(a)) return;
    a->count = 0;
    a->mutations++;
}

static void *cf_array_value_at(void *array, long index)
{
    fo_array *a = (fo_array *)array;
    if (!fo_is_array(a) || index < 0 || index >= a->count) return NULL;
    return a->items[index];
}
static void cf_array_append(void *array, void *value)
{
    if (fo_is_array(array) && value) a_push((fo_array *)array, value);
}
static void cf_array_set(void *array, long index, void *value)
{
    fo_array *a = (fo_array *)array;
    if (!fo_is_array(a) || !value || index < 0 || index >= a->count) return;
    a->items[index] = value;
    a->mutations++;
}
static void cf_array_insert(void *array, long index, void *value)
{
    fo_array *a = (fo_array *)array;
    if (!fo_is_array(a) || !value || index < 0 || index > a->count) return;
    if (!a_reserve(a, (size_t)a->count + 1)) return;
    memmove(&a->items[index + 1], &a->items[index], (size_t)(a->count - index) * sizeof(void *));
    a->items[index] = value;
    a->count++;
    a->mutations++;
}
static void cf_array_remove_at(void *array, long index)
{
    fo_array *a = (fo_array *)array;
    if (!fo_is_array(a) || index < 0 || index >= a->count) return;
    memmove(&a->items[index], &a->items[index + 1], (size_t)(a->count - index - 1) * sizeof(void *));
    a->count--;
    a->mutations++;
}
void *chm_foundation_cf_lookup(const char *symbol)
{
    static const struct { const char *name; void *function; } entries[] = {
        {"_CFURLCreateStringByReplacingPercentEscapesUsingEncoding", cf_url_replace_percent_escapes},
        {"_CFURLCreateStringByReplacingPercentEscapes", cf_url_replace_percent_escapes},
        {"_CFURLGetFileSystemRepresentation", cf_url_file_system_representation},
        {"_CFArrayCreate", cf_array_create},
        {"_CFArrayGetCount", cf_array_count},
        {"_CFArrayGetValueAtIndex", cf_array_value_at},
        {"_CFArrayAppendValue", cf_array_append},
        {"_CFArraySetValueAtIndex", cf_array_set},
        {"_CFArrayInsertValueAtIndex", cf_array_insert},
        {"_CFArrayRemoveValueAtIndex", cf_array_remove_at},
        {"_CFArrayRemoveAllValues", cf_array_remove_all_cf},
        {"_CFUUIDCreate", cf_uuid_create},
        {"_CFUUIDCreateFromUUIDBytes", cf_uuid_from_bytes},
        {"_CFUUIDCreateString", cf_uuid_create_string},
        {"_SecCertificateCreateWithData", sec_certificate_create},
        {"_CFHostGetAddressing", cf_host_addressing},
        {"_CFNetworkCopySystemProxySettings", cf_proxy_settings},
        {"_CFReadStreamCreateWithFile", cf_read_stream_create},
        {"_CFReadStreamOpen", cf_stream_open},
        {"_CFReadStreamClose", cf_stream_close},
        {"_CFReadStreamRead", cf_stream_read},
        {"_CFReadStreamHasBytesAvailable", cf_stream_available},
        {"_CFReadStreamSetProperty", cf_stream_set_property},
        {"_CFReadStreamSetClient", cf_stream_set_client},
        {"_CFReadStreamScheduleWithRunLoop", cf_stream_schedule},
        {"_CFReadStreamUnscheduleFromRunLoop", cf_stream_schedule},
        {"_CFReadStreamSetDispatchQueue", cf_stream_set_queue},
        {"_CFWriteStreamCreateWithFile", cf_write_stream_create},
        {"_CFWriteStreamOpen", cf_stream_open},
        {"_CFWriteStreamClose", cf_stream_close},
        {"_CFWriteStreamWrite", cf_stream_write},
        {"_CFWriteStreamCanAcceptBytes", cf_stream_accepts},
        {"_CFWriteStreamSetProperty", cf_stream_set_property},
        {"_CFWriteStreamSetClient", cf_stream_set_client},
        {"_CFWriteStreamScheduleWithRunLoop", cf_stream_schedule},
        {"_CFWriteStreamUnscheduleFromRunLoop", cf_stream_schedule},
        {"_CFWriteStreamSetDispatchQueue", cf_stream_set_queue},
        {"_SecCertificateCopyData", sec_certificate_data},
        {"_SecPolicyCreateBasicX509", sec_policy_basic},
        {"_SecPolicyCreateSSL", sec_policy_ssl},
        {"_SecTrustCreateWithCertificates", sec_trust_create},
        {"_SecTrustSetPolicies", sec_trust_policies},
        {"_SecTrustSetAnchorCertificates", sec_trust_anchors},
        {"_SecTrustEvaluate", sec_trust_evaluate},
        {"_SecTrustGetCertificateCount", sec_trust_count},
        {"_SecTrustGetCertificateAtIndex", sec_trust_certificate},
        {"_SecTrustCopyPublicKey", sec_trust_key},
        {"_SCNetworkReachabilityCreateWithAddress", sc_create_address},
        {"_SCNetworkReachabilityCreateWithName", sc_create_name},
        {"_SCNetworkReachabilityGetFlags", sc_get_flags},
        {"_SCNetworkReachabilitySetCallback", sc_set_callback},
        {"_SCNetworkReachabilityScheduleWithRunLoop", sc_schedule},
        {"_SCNetworkReachabilityUnscheduleFromRunLoop", sc_unschedule},
        {"_UTTypeCreatePreferredIdentifierForTag", ut_create_identifier},
        {"_UTTypeCopyPreferredTagWithClass", ut_copy_tag},
        {"_CFStringCreateMutableCopy", cf_string_copy},
        {"_CFStringCreateCopy", cf_string_immutable_copy},
        {"_CFStringGetLength", cf_string_length},
        {"_CFStringGetCString", cf_string_cstring},
        {"_CFStringGetCStringPtr", cf_string_cstring_ptr},
        {"_CFStringTransform", cf_string_transform},
        {"_CFDataCreate", cf_data_create},
        {"_CFDataGetBytePtr", cf_data_bytes},
        {"_CFDataGetLength", cf_data_length},
        {"_CFArrayCreate", cf_array_create},
        {"_CFDictionaryCreate", cf_dictionary_create},
{ "_CFArrayCreateMutable", cf_array_create_mutable },
        { "_CFRunLoopGetCurrent", chm_runloop_get_current },
        { "_CFRunLoopRun", chm_runloop_run },
        { "_CFRunLoopStop", chm_runloop_stop },
        { "_CFRunLoopObserverCreate", chm_runloop_observer_create },
        { "_CFRunLoopAddObserver", chm_runloop_add_observer },
        { "_CFRunLoopRemoveObserver", chm_runloop_remove_observer },
        { "_CFSocketCreateWithNative", chm_socket_create_with_native },
        { "_CFSocketGetNative", chm_socket_get_native },
        { "_CFSocketGetSocketFlags", chm_socket_get_flags },
        { "_CFSocketInvalidate", chm_socket_invalidate },
        { "_CFStreamCreatePairWithSocket", cf_stream_with_socket },
        { "_CFStreamCreatePairWithSocketToHost", cf_stream_with_socket_to_host },
        { "_CFStreamCreateBoundPair", cf_stream_create_bound_pair },
        {"_CFLocaleCopyCurrent", cf_locale_current},
        {"_CFBundleGetInfoDictionary", cf_bundle_info_dictionary},
        {"_CFArrayGetCount", cf_array_count},
        {"_CFArrayGetValueAtIndex", cf_array_value},
        {"_CFDictionaryGetCount", cf_dictionary_count},
        {"_CFDictionaryGetValue", cf_dictionary_value},
        {"_CFDictionaryGetKeysAndValues", cf_dictionary_values},
        {"_CFEqual", cf_equal},
        {"_CFHash", cf_hash},
        {"_CFGetTypeID", cf_type_id},
        {"_CFRunLoopGetMain", cf_runloop_main},
        {"_CFBundleGetVersionNumber", cf_bundle_version},
        {"_CFBundleGetMainBundle", cf_bundle_main},
        {"_CFBundleGetBundleWithIdentifier", cf_bundle_identifier},
        {"_kCFTypeArrayCallBacks", (void *)&cf_type_array_callbacks}
    };
    for (size_t i = 0; i < sizeof(entries) / sizeof(*entries); i++)
        if (!strcmp(symbol, entries[i].name)) return entries[i].function;
    return NULL;
}