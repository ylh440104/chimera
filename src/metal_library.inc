#include "msl.c"
#ifndef CHM_METAL_LIBRARY_INC
#define CHM_METAL_LIBRARY_INC

static void chm_metal_library_store(void *object, const void *bytes, size_t len)
{
    if (!object || !bytes || !len) return;
    metal_resource *entry = metal_resource_for(object, METAL_DESCRIPTOR);
    if (!entry) return;
    free(entry->bytes);
    entry->bytes = (unsigned char *)malloc(len);
    if (!entry->bytes) return;
    memcpy(entry->bytes, bytes, len);
    entry->length = len;
}

static void *metal_library_new_source(void *self, const char *sel, void *source, void *options, void **error)
{
    (void)self;
    (void)sel;
    (void)options;
    if (error) *error = NULL;
    if (!source) return NULL;
    const void *raw = NULL;
    size_t len = 0;
    if (!chm_foundation_data_bytes(source, &raw, &len) || !raw || !len) return NULL;
    const char *text = (const char *)raw;
    void *object = chm_foundation_alloc_obj("MTLLibrary", 0);
    if (!object) return NULL;
    chm_metal_library_store(object, text, len);
    if (g_sess) chm_session_log(g_sess, "metal: library from source (%zu bytes)", len);
    return object;
}

static void *metal_library_new_data(void *self, const char *sel, void *data, void **error)
{
    (void)self;
    (void)sel;
    if (error) *error = NULL;
    if (!data) return NULL;
    const unsigned char *bytes = NULL;
    size_t length = 0;
    metal_resource *blob = metal_resource_for(data, METAL_DESCRIPTOR);
    if (blob && blob->bytes && blob->length) {
        bytes = blob->bytes;
        length = blob->length;
    } else {
        const void *raw = NULL;
        if (!chm_foundation_data_bytes(data, &raw, &length) || !raw || !length) return NULL;
        bytes = (const unsigned char *)raw;
    }
    if (!bytes || !length) return NULL;
    void *object = chm_foundation_alloc_obj("MTLLibrary", 0);
    if (!object) return NULL;
    chm_metal_library_store(object, bytes, length);
    char *summary = chm_air_probe_library(bytes, length);
    if (g_sess) {
        chm_session_log(g_sess, "metal: library from data (%zu bytes) %s", length,
                        summary ? summary : "(air backend unavailable)");
    }
    chm_air_free(summary);
    return object;
}

static void *metal_function_new(void *self, const char *sel, void *name)
{
    (void)sel;
    if (!self || !name) return NULL;
    metal_resource *library = metal_resource_for(self, METAL_DESCRIPTOR);
    if (!library || !library->bytes) return NULL;
    const void *raw = NULL;
    size_t raw_len = 0;
    if (!chm_foundation_string_bytes(name, &raw, &raw_len) || !raw || !raw_len) return NULL;
    char *entry = (char *)malloc(raw_len + 1);
    if (!entry) return NULL;
    memcpy(entry, raw, raw_len);
    entry[raw_len] = 0;
    void *object = chm_foundation_alloc_obj("MTLFunction", 0);
    if (!object) return NULL;
    metal_resource *function = metal_resource_make(object, METAL_DESCRIPTOR);
    if (!function) return NULL;
    function->bytes = (unsigned char *)entry;
    function->first = library;
    return object;
}

static void *metal_function_name(void *self, const char *sel)
{
    (void)sel;
    metal_resource *function = metal_resource_for(self, METAL_DESCRIPTOR);
    if (!function || !function->bytes) return NULL;
    return chm_foundation_string((const char *)function->bytes);
}

static void chm_metal_descriptor_stage(void *descriptor, void *function, int is_vertex)
{
    if (!descriptor || !function) return;
    metal_resource *target = metal_resource_for(descriptor, METAL_DESCRIPTOR);
    metal_resource *entry = metal_resource_for(function, METAL_DESCRIPTOR);
    if (!target || !entry || !entry->first) return;
    metal_resource *library = (metal_resource *)entry->first;
    char *error = NULL;
    char *glsl = NULL;
    if (library->length >= 4 && !memcmp(library->bytes, "BC\xc0\xde", 4))
        glsl = chm_air_translate(library->bytes, library->length, (const char *)entry->bytes, NULL, &error);
    else
        glsl = msl_translate((const char *)library->bytes, library->length, (const char *)entry->bytes, &error);
    if (!glsl) {
        if (g_sess) chm_session_log(g_sess, "metal2gl: %s failed: %s", (const char *)entry->bytes, error ? error : "?");
        free(error);
        return;
    }
    size_t len = strlen(glsl);
    size_t offset = is_vertex ? 0 : target->length;
    size_t stride = is_vertex ? len + 1 : target->length;
    size_t need = offset + len + 1;
    unsigned char *merged = (unsigned char *)malloc(need);
    if (!merged) {
        chm_air_free(glsl);
        return;
    }
    memset(merged, 0, need);
    if (target->bytes && target->length && target->length <= offset) {
        memcpy(merged, target->bytes, target->length);
    }
    memcpy(merged + offset, glsl, len);
    free(target->bytes);
    target->bytes = merged;
    target->length = stride ? stride : (len + 1);
    chm_air_free(glsl);
    if (g_sess) chm_session_log(g_sess, "metal2gl: %s -> %zu bytes of GLSL", (const char *)entry->bytes, len);
}

static metal_vdesc *metal_vertex_descriptor_of(void *object, int create)
{
    metal_resource *entry = metal_resource_for(object, METAL_DESCRIPTOR);
    if (!entry) return NULL;
    if (!entry->second && create) entry->second = calloc(1, sizeof(metal_vdesc));
    return (metal_vdesc *)entry->second;
}

static metal_vattr *metal_vertex_attribute_of(void *object)
{
    metal_resource *entry = metal_resource_for(object, METAL_DESCRIPTOR);
    if (!entry) return NULL;
    if (!entry->second) entry->second = calloc(1, sizeof(metal_vattr));
    return (metal_vattr *)entry->second;
}

static metal_vlayout *metal_vertex_layout_of(void *object)
{
    metal_resource *entry = metal_resource_for(object, METAL_DESCRIPTOR);
    if (!entry) return NULL;
    if (!entry->second) entry->second = calloc(1, sizeof(metal_vlayout));
    return (metal_vlayout *)entry->second;
}

static void metal_pipeline_vertex_descriptor(void *self, const char *sel, void *descriptor)
{
    (void)sel;
    metal_resource *target = metal_resource_for(self, METAL_DESCRIPTOR);
    if (!target) return;
    target->second = descriptor ? metal_vertex_descriptor_of(descriptor, 1) : NULL;
}

static void metal_vertex_set_attribute(void *self, const char *sel, void *attribute, unsigned long index)
{
    (void)sel;
    metal_vdesc *desc = metal_vertex_descriptor_of(self, 1);
    if (!desc || index >= 8 || !attribute) return;
    desc->attr_object[index] = (unsigned long)attribute;
    desc->attr_set[index] = 1;
}

static void metal_vertex_set_layout(void *self, const char *sel, void *layout, unsigned long index)
{
    (void)sel;
    metal_vdesc *desc = metal_vertex_descriptor_of(self, 1);
    if (!desc || index >= 8 || !layout) return;
    desc->layout_object[index] = (unsigned long)layout;
    desc->layout_set[index] = 1;
}

static void metal_vertex_attribute_format(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    metal_vattr *attr = metal_vertex_attribute_of(self);
    if (attr) attr->format = (unsigned)value;
}

static void metal_vertex_attribute_offset(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    metal_vattr *attr = metal_vertex_attribute_of(self);
    if (attr) attr->offset = value;
}

static void metal_vertex_attribute_buffer(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    metal_vattr *attr = metal_vertex_attribute_of(self);
    if (attr) attr->buffer = value;
}

static void metal_vertex_layout_stride(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    metal_vlayout *layout = metal_vertex_layout_of(self);
    if (layout) layout->stride = value;
}
static void *metal_descriptor_set_vertex_function(void *self, const char *sel, void *function)
{
    (void)sel;
    chm_metal_descriptor_stage(self, function, 1);
    return NULL;
}

static void *metal_descriptor_set_fragment_function(void *self, const char *sel, void *function)
{
    (void)sel;
    chm_metal_descriptor_stage(self, function, 0);
    return NULL;
}

#endif