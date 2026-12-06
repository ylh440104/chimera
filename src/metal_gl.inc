typedef struct metal_resource {
    void *object;
    int kind;
    unsigned int name;
    unsigned int format;
    int width, height;
    size_t length;
    unsigned char *bytes;
    void *first;
    void *second;
    struct metal_resource *next;
} metal_resource;

static metal_resource *metal_resources;

typedef struct metal_attr_layout {
    int count;
    int size[8];
    int offset[8];
    int stride;
    int buf_index[8];
    long stride_of[8];
} metal_attr_layout;
typedef struct metal_vattr {
    unsigned format;
    unsigned long offset;
    unsigned long buffer;
} metal_vattr;
typedef struct metal_vlayout {
    unsigned long stride;
} metal_vlayout;
typedef struct metal_vdesc {
    metal_vattr attrs[8];
    int attr_set[8];
    metal_vlayout layouts[8];
    int layout_set[8];
    unsigned long attr_object[8];
    unsigned long layout_object[8];
} metal_vdesc;

static unsigned int g_metal_array_buffer;
static unsigned int g_metal_buffers[16];
static metal_resource *g_metal_pipeline;

static void metal_parse_vertex_layout(const char *src, metal_attr_layout *out)
{
    out->count = 0;
    out->stride = 0;
    const char *p = src;
    while (p && (p = strstr(p, "layout(location")) != NULL) {
        int loc = -1;
        char type[32];
        type[0] = 0;
        if (sscanf(p, "layout(location = %d) in %31s", &loc, type) == 2 && out->count < 8) {
            int size = 0;
            if (strchr(type, 'v')) {
                const char *digit = strpbrk(type, "234");
                size = digit ? (*digit - '0') : 0;
            } else if (strstr(type, "float") || strstr(type, "int") || strstr(type, "uint")) {
                size = 1;
            }
            if (size > 0) {
                int slot = out->count++;
                out->size[slot] = size;
                out->offset[slot] = out->stride;
                out->buf_index[slot] = 0;
                out->stride_of[slot] = 0;
                out->stride += size * 4;
            }
        }
        p += 8;
    }
    for (int i = 0; i < out->count; i++) out->stride_of[i] = out->stride;
}

#define METAL_BUFFER 1
#define METAL_TEXTURE 2
#define METAL_PROGRAM 3
#define METAL_FRAMEBUFFER 4
#define METAL_DEPTHBUFFER 5
#define METAL_DESCRIPTOR 6

static metal_resource *metal_resource_for(void *object, int kind)
{
    for (metal_resource *entry = metal_resources; entry; entry = entry->next)
        if (entry->object == object && entry->kind == kind) return entry;
    return NULL;
}

static metal_resource *metal_resource_make(void *object, int kind)
{
    metal_resource *entry = metal_resource_for(object, kind);
    if (entry) return entry;
    entry = calloc(1, sizeof(*entry));
    if (!entry) return NULL;
    entry->object = object;
    entry->kind = kind;
    entry->next = metal_resources;
    metal_resources = entry;
    return entry;
}

static int metal_layout_from_descriptor(metal_vdesc *desc, metal_attr_layout *out)
{
    out->count = 0;
    out->stride = 0;
    if (!desc) return 0;
    for (int i = 0; i < 8; i++) {
        if (!desc->attr_set[i]) continue;
        metal_vattr *attr = &desc->attrs[i];
        metal_resource *owned = desc->attr_object[i]
                                    ? metal_resource_for((void *)desc->attr_object[i], METAL_DESCRIPTOR)
                                    : NULL;
        if (owned && owned->second) attr = (metal_vattr *)owned->second;
        int comps = (attr->format >= 28 && attr->format <= 31) ? (int)(attr->format - 27) : 0;
        if (comps <= 0) continue;
        unsigned long b = attr->buffer < 8 ? attr->buffer : 0;
        unsigned long stride = 0;
        metal_resource *layout_owned = desc->layout_object[b]
                                           ? metal_resource_for((void *)desc->layout_object[b], METAL_DESCRIPTOR)
                                           : NULL;
        if (layout_owned && layout_owned->second) {
            stride = ((metal_vlayout *)layout_owned->second)->stride;
        } else if (desc->layout_set[b]) {
            stride = desc->layouts[b].stride;
        }
        int slot = out->count++;
        out->size[slot] = comps;
        out->offset[slot] = (int)attr->offset;
        out->buf_index[slot] = (int)b;
        out->stride_of[slot] = (long)stride;
        if ((int)stride > out->stride) out->stride = (int)stride;
    }
    return out->count;
}

static void metal_backend_reset(void)
{
    for (metal_resource *entry = metal_resources; entry; entry = entry->next) {
        if (entry->name == 0) continue;
        if (entry->kind == METAL_BUFFER && mg.delete_buffers) mg.delete_buffers(1, &entry->name);
        if (entry->kind == METAL_TEXTURE && mg.delete_textures) mg.delete_textures(1, &entry->name);
        if (entry->kind == METAL_PROGRAM && mg.delete_program) mg.delete_program(entry->name);
        if (entry->kind == METAL_FRAMEBUFFER && mg.delete_framebuffers) mg.delete_framebuffers(1, &entry->name);
        if (entry->kind == METAL_DEPTHBUFFER && mg.delete_renderbuffers) mg.delete_renderbuffers(1, &entry->name);
    }
    while (metal_resources) {
        metal_resource *next = metal_resources->next;
        free(metal_resources->bytes);
        if (metal_resources->kind == METAL_PROGRAM) free(metal_resources->second);
        free(metal_resources);
        metal_resources = next;
    }
}

static void *metal_device_default(void)
{
    if (!mg_gl_load()) {
        if (g_sess) chm_session_log(g_sess, "metal: GLES context unavailable, device is nil");
        return NULL;
    }
    static void *device;
    if (!device) device = chm_foundation_alloc_obj("MTLDevice", 0);
    return device;
}

static void *metal_devices_all(void)
{
    void *device = metal_device_default();
    void *list = chm_objc_send0(chm_objc_get_class("NSMutableArray"), "array");
    if (device && list) chm_objc_send1(list, "addObject:", device);
    return list;
}

static __attribute__((unused)) void metal_descriptor_stage(void *self, const char *sel, void *texture)
{
    (void)self;
    (void)sel;
    metal_resource *entry = texture ? metal_resource_for(texture, METAL_DESCRIPTOR) : NULL;
    if (!entry) return;
    if (g_sess) chm_session_log(g_sess, "metal: descriptor stage texture %dx%d", entry->width, entry->height);
}

static void *metal_queue_new(void *self, const char *sel, unsigned long count)
{
    (void)self;
    (void)sel;
    (void)count;
    if (!mg.ready) return NULL;
    return chm_foundation_alloc_obj("MTLCommandQueue", 0);
}

static void *metal_buffer_new_length(void *self, const char *sel, unsigned long length, unsigned long options)
{
    (void)self;
    (void)sel;
    (void)options;
    if (!mg.ready || length == 0 || length > (64u << 20)) return NULL;
    void *object = chm_foundation_alloc_obj("MTLBuffer", 0);
    if (!object) return NULL;
    metal_resource *entry = metal_resource_make(object, METAL_BUFFER);
    if (!entry) return NULL;
    entry->length = length;
    entry->bytes = calloc(1, length);
    if (!entry->bytes) return NULL;
    mg.gen_buffers(1, &entry->name);
    if (!entry->name) return NULL;
    mg.bind_buffer(MG_ARRAY_BUFFER, entry->name);
    mg.buffer_data(MG_ARRAY_BUFFER, (long)length, entry->bytes, MG_DYNAMIC_DRAW);
    return object;
}

static void *metal_buffer_new_bytes(void *self, const char *sel, const void *bytes, unsigned long length, unsigned long options)
{
    void *buffer = metal_buffer_new_length(self, sel, length, options);
    metal_resource *entry = buffer ? metal_resource_for(buffer, METAL_BUFFER) : NULL;
    if (entry && bytes) {
        memcpy(entry->bytes, bytes, length);
        mg.bind_buffer(MG_ARRAY_BUFFER, entry->name);
        mg.buffer_sub_data(MG_ARRAY_BUFFER, 0, (long)length, bytes);
    }
    return buffer;
}

static void *metal_buffer_contents(void *self, const char *sel)
{
    (void)sel;
    metal_resource *entry = metal_resource_for(self, METAL_BUFFER);
    return entry ? entry->bytes : NULL;
}

static unsigned long metal_buffer_length(void *self, const char *sel)
{
    (void)sel;
    metal_resource *entry = metal_resource_for(self, METAL_BUFFER);
    return entry ? (unsigned long)entry->length : 0;
}

static void metal_buffer_sync(void *self, const char *sel)
{
    (void)sel;
    metal_resource *entry = metal_resource_for(self, METAL_BUFFER);
    if (!entry || !entry->name) return;
    mg.bind_buffer(MG_ARRAY_BUFFER, entry->name);
    mg.buffer_sub_data(MG_ARRAY_BUFFER, 0, (long)entry->length, entry->bytes);
}

static void *metal_texture_new(void *self, const char *sel, void *descriptor)
{
    (void)self;
    (void)sel;
    if (!mg.ready || !descriptor) return NULL;
    metal_resource *source = metal_resource_for(descriptor, METAL_DESCRIPTOR);
    if (!source) return NULL;
    int width = source->width;
    int height = source->height;
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) return NULL;
    void *object = chm_foundation_alloc_obj("MTLTexture", 0);
    if (!object) return NULL;
    metal_resource *entry = metal_resource_make(object, METAL_TEXTURE);
    if (!entry) return NULL;
    entry->width = width;
    entry->height = height;
    entry->format = source->format;
    mg.gen_textures(1, &entry->name);
    mg.bind_texture(MG_TEXTURE_2D, entry->name);
    mg.tex_image_2d(MG_TEXTURE_2D, 0, (mg_int)entry->format, width, height, 0, MG_RGBA, MG_UNSIGNED_BYTE, NULL);
    mg.tex_parameteri(MG_TEXTURE_2D, MG_TEXTURE_MIN_FILTER, MG_LINEAR);
    mg.tex_parameteri(MG_TEXTURE_2D, MG_TEXTURE_MAG_FILTER, MG_LINEAR);
    mg.tex_parameteri(MG_TEXTURE_2D, MG_TEXTURE_WRAP_S, MG_CLAMP_TO_EDGE);
    mg.tex_parameteri(MG_TEXTURE_2D, MG_TEXTURE_WRAP_T, MG_CLAMP_TO_EDGE);
    return object;
}

static unsigned long metal_texture_width(void *self, const char *sel)
{
    (void)sel;
    metal_resource *entry = metal_resource_for(self, METAL_TEXTURE);
    return entry ? (unsigned long)entry->width : 0;
}

static unsigned long metal_texture_height(void *self, const char *sel)
{
    (void)sel;
    metal_resource *entry = metal_resource_for(self, METAL_TEXTURE);
    return entry ? (unsigned long)entry->height : 0;
}

static mg_uint metal_program_from_shader(const char *vertex, const char *fragment)
{
    if (!mg.create_shader || !mg.compile_shader) return 0;
    mg_uint stages[2];
    const char *sources[2] = {vertex, fragment};
    const mg_uint kinds[2] = {MG_VERTEX_SHADER, MG_FRAGMENT_SHADER};
    for (int i = 0; i < 2; i++) {
        stages[i] = mg.create_shader(kinds[i]);
        if (!stages[i]) return 0;
        mg_int length = (mg_int)strlen(sources[i]);
        mg.shader_source(stages[i], 1, &sources[i], &length);
        mg.compile_shader(stages[i]);
        mg_int compiled = 0;
        mg.get_shader_iv(stages[i], MG_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char log[384];
            mg_int written = 0;
            mg.get_shader_info_log(stages[i], (mg_int)sizeof(log), &written, log);
            if (written > 0 && written < (mg_int)sizeof(log)) log[written] = 0;
            else log[0] = 0;
            if (g_sess) chm_session_log(g_sess, "metal: %s shader failed: %s", i ? "fragment" : "vertex", log);
            mg.delete_shader(stages[0]);
            if (i) mg.delete_shader(stages[1]);
            return 0;
        }
    }
    mg_uint program = mg.create_program();
    if (!program) {
        mg.delete_shader(stages[0]);
        mg.delete_shader(stages[1]);
        return 0;
    }
    mg.attach_shader(program, stages[0]);
    mg.attach_shader(program, stages[1]);
    mg.link_program(program);
    mg_int linked = 0;
    mg.get_program_iv(program, MG_LINK_STATUS, &linked);
    if (!linked) {
        char log[384];
        mg_int written = 0;
        mg.get_program_info_log(program, (mg_int)sizeof(log), &written, log);
        if (written > 0 && written < (mg_int)sizeof(log)) log[written] = 0;
        else log[0] = 0;
        if (g_sess) chm_session_log(g_sess, "metal: program link failed: %s", log);
        mg.delete_shader(stages[0]);
        mg.delete_shader(stages[1]);
        return 0;
    }
    mg.delete_shader(stages[0]);
    mg.delete_shader(stages[1]);
    return program;
}

static void *metal_pipeline_new(void *self, const char *sel, void *descriptor, void **error)
{
    (void)self;
    (void)sel;
    if (error) *error = NULL;
    if (!mg.ready || !descriptor) return NULL;
    metal_resource *source = metal_resource_for(descriptor, METAL_DESCRIPTOR);
    if (!source || !source->bytes) {
        if (g_sess) chm_session_log(g_sess, "metal: pipeline descriptor carries no GLSL stages");
        return NULL;
    }
    const char *vertex = (const char *)source->bytes;
    const char *fragment = source->length ? vertex + source->length : NULL;
    if (!fragment) return NULL;
    mg_uint program = metal_program_from_shader(vertex, fragment);
    if (!program) return NULL;
    void *object = chm_foundation_alloc_obj("MTLRenderPipelineState", 0);
    if (!object) return NULL;
    metal_resource *entry = metal_resource_make(object, METAL_PROGRAM);
    if (!entry) return NULL;
    entry->name = program;
    metal_attr_layout *layout = (metal_attr_layout *)calloc(1, sizeof(*layout));
    if (layout) {
        metal_vdesc *vdesc = (metal_vdesc *)source->second;
        if (metal_layout_from_descriptor(vdesc, layout) <= 0) {
            metal_parse_vertex_layout(vertex, layout);
        }
        entry->second = layout;
    }
    return object;
}

static void *metal_pipeline_from_functions(void *vertex_function, void *fragment_function)
{
    metal_resource *v = vertex_function ? metal_resource_for(vertex_function, METAL_DESCRIPTOR) : NULL;
    metal_resource *f = fragment_function ? metal_resource_for(fragment_function, METAL_DESCRIPTOR) : NULL;
    metal_resource *vlib = v && v->first ? (metal_resource *)v->first : NULL;
    metal_resource *flib = f && f->first ? (metal_resource *)f->first : NULL;
    if (!v || !v->bytes || !vlib || !vlib->bytes) return NULL;
    char *vglsl = NULL;
    char *fglsl = NULL;
    char *error = NULL;
    if (vlib->length >= 4 && !memcmp(vlib->bytes, "BC\xc0\xde", 4))
        vglsl = chm_air_translate(vlib->bytes, vlib->length, (const char *)v->bytes, "vert", &error);
    else
        vglsl = msl_translate((const char *)vlib->bytes, vlib->length, (const char *)v->bytes, &error);
    if (!vglsl) {
        if (g_sess) chm_session_log(g_sess, "metal: vertex %s translate failed: %s",
                                    (const char *)v->bytes, error ? error : "?");
        free(error);
        return NULL;
    }
    if (f && f->bytes && flib && flib->bytes) {
        error = NULL;
        if (flib->length >= 4 && !memcmp(flib->bytes, "BC\xc0\xde", 4))
            fglsl = chm_air_translate(flib->bytes, flib->length, (const char *)f->bytes, "frag", &error);
        else
            fglsl = msl_translate((const char *)flib->bytes, flib->length, (const char *)f->bytes, &error);
        if (!fglsl && g_sess)
            chm_session_log(g_sess, "metal: fragment %s translate failed: %s",
                            (const char *)f->bytes, error ? error : "?");
        free(error);
    }
    if (!fglsl) fglsl = strdup("void main() {}\n");
    mg_uint program = metal_program_from_shader(vglsl, fglsl);
    metal_attr_layout *layout = (metal_attr_layout *)calloc(1, sizeof(*layout));
    if (layout) metal_parse_vertex_layout(vglsl, layout);
    chm_air_free(vglsl);
    chm_air_free(fglsl);
    if (!program) {
        free(layout);
        return NULL;
    }
    void *object = chm_foundation_alloc_obj("MTLRenderPipelineState", 0);
    if (!object) {
        free(layout);
        return NULL;
    }
    metal_resource *entry = metal_resource_make(object, METAL_PROGRAM);
    if (!entry) {
        free(layout);
        return NULL;
    }
    entry->name = program;
    entry->second = layout;
    return object;
}

static void *metal_command_buffer_new(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    if (!mg.ready) return NULL;
    return chm_foundation_alloc_obj("MTLCommandBuffer", 0);
}

static void metal_command_buffer_present(void *self, const char *sel, void *drawable)
{
    (void)self;
    (void)sel;
    (void)drawable;
    if (!gles.ready) return;
    p_swap_buffers(gles.display, gles.surface);
}

static void metal_command_buffer_commit(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void *metal_encoder_new(void *self, const char *sel, void *descriptor)
{
    (void)self;
    (void)sel;
    if (!mg.ready || !descriptor) return NULL;
    metal_resource *source = metal_resource_for(descriptor, METAL_DESCRIPTOR);
    if (!source) return NULL;
    void *object = chm_foundation_alloc_obj("MTLRenderCommandEncoder", 0);
    if (!object) return NULL;
    metal_resource *entry = metal_resource_make(object, METAL_FRAMEBUFFER);
    if (!entry) return NULL;
    entry->width = source->width;
    entry->height = source->height;
    mg.bind_framebuffer(MG_FRAMEBUFFER, 0);
    mg.viewport(0, 0, source->width, source->height);
    return object;
}

static void metal_encoder_end(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void metal_encoder_pipeline(void *self, const char *sel, void *state)
{
    (void)self;
    (void)sel;
    metal_resource *entry = state ? metal_resource_for(state, METAL_PROGRAM) : NULL;
    if (entry && entry->name) {
        mg.use_program(entry->name);
        g_metal_pipeline = entry;
    }
}

static void metal_encoder_buffer(void *self, const char *sel, void *buffer, unsigned long offset, unsigned long index)
{
    (void)self;
    (void)sel;
    metal_resource *entry = buffer ? metal_resource_for(buffer, METAL_BUFFER) : NULL;
    if (!entry || !entry->name || index >= 16) return;
    g_metal_array_buffer = entry->name;
    if (index < 16) g_metal_buffers[index] = entry->name;
    mg.bind_buffer(MG_ARRAY_BUFFER, entry->name);
    (void)offset;
}

static void metal_encoder_texture(void *self, const char *sel, void *texture, unsigned long index)
{
    (void)self;
    (void)sel;
    metal_resource *entry = texture ? metal_resource_for(texture, METAL_TEXTURE) : NULL;
    if (!entry || !entry->name || index >= 16) return;
    if (!mg.active_texture) return;
    mg.active_texture(MG_TEXTURE0 + (mg_uint)index);
    mg.bind_texture(MG_TEXTURE_2D, entry->name);
}

static void metal_encoder_viewport(void *self, const char *sel, double x, double y, double w, double h, double near, double far)
{
    (void)self;
    (void)sel;
    (void)near;
    (void)far;
    if (!mg.viewport) return;
    mg.viewport((mg_int)x, (mg_int)y, (mg_int)w, (mg_int)h);
}

static void metal_encoder_draw(void *self, const char *sel, unsigned long type, unsigned long start, unsigned long count)
{
    (void)self;
    (void)sel;
    static const unsigned int primitives[] = {MG_POINTS, MG_LINES, MG_LINE_STRIP, MG_TRIANGLES, MG_TRIANGLE_STRIP};
    unsigned int mode = type < 5 ? primitives[type] : MG_TRIANGLES;
    metal_attr_layout *layout = g_metal_pipeline ? (metal_attr_layout *)g_metal_pipeline->second : NULL;
    if (layout && layout->count > 0 && mg.vertex_attrib_pointer && mg.enable_vertex_attrib_array) {
        for (int i = 0; i < layout->count; i++) {
            int slot = layout->buf_index[i];
            unsigned int buffer = g_metal_buffers[slot < 16 ? slot : 0];
            if (!buffer) buffer = g_metal_array_buffer;
            if (!buffer) continue;
            long stride = layout->stride_of[i] > 0 ? layout->stride_of[i] : layout->stride;
            mg.bind_buffer(MG_ARRAY_BUFFER, buffer);
            mg.enable_vertex_attrib_array((mg_uint)i);
            mg.vertex_attrib_pointer((mg_uint)i, layout->size[i], MG_FLOAT, 0, (mg_int)stride,
                                     (const void *)(long)layout->offset[i]);
        }
    }
    mg.draw_arrays(mode, (mg_int)start, (mg_int)count);
}

typedef struct metal_drawable {
    unsigned int framebuffer;
    unsigned int renderbuffer;
    int width, height;
} metal_drawable;

static metal_drawable g_metal_drawable;

int chm_metal_drawable_ready(void)
{
    return g_metal_drawable.renderbuffer != 0;
}

int chm_metal_drawable_ensure(int width, int height)
{
    if (!mg_gl_load()) return 0;
    if (width <= 0 || height <= 0) return 0;
    if (g_metal_drawable.renderbuffer && g_metal_drawable.width == width && g_metal_drawable.height == height)
        return 1;
    if (g_metal_drawable.renderbuffer) {
        mg.delete_renderbuffers(1, &g_metal_drawable.renderbuffer);
        g_metal_drawable.renderbuffer = 0;
    }
    mg_uint renderbuffer = 0;
    mg.gen_renderbuffers(1, &renderbuffer);
    if (!renderbuffer) return 0;
    mg.bind_renderbuffer(MG_RENDERBUFFER, renderbuffer);
    mg.renderbuffer_storage(MG_RENDERBUFFER, MG_RGBA8, width, height);
    g_metal_drawable.renderbuffer = renderbuffer;
    g_metal_drawable.width = width;
    g_metal_drawable.height = height;
    mg.bind_framebuffer(MG_FRAMEBUFFER, 0);
    return 1;
}

void chm_metal_drawable_bind(void)
{
    if (!g_metal_drawable.renderbuffer) return;
    mg.bind_framebuffer(MG_FRAMEBUFFER, 0);
    mg.viewport(0, 0, g_metal_drawable.width, g_metal_drawable.height);
}

static void metal_descriptor_noop(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void *metal_pass_descriptor_new(void *cls, const char *sel)
{
    (void)cls;
    (void)sel;
    void *object = chm_foundation_alloc_obj("MTLRenderPassDescriptor", 0);
    if (!object) return NULL;
    metal_resource *entry = metal_resource_make(object, METAL_DESCRIPTOR);
    if (!entry) return NULL;
    entry->width = g_metal_drawable.width ? g_metal_drawable.width : g_vw;
    entry->height = g_metal_drawable.height ? g_metal_drawable.height : g_vh;
    return object;
}

static void metal_pass_color_texture(void *self, const char *sel, void *texture)
{
    (void)self;
    (void)sel;
    metal_resource *entry = texture ? metal_resource_for(texture, METAL_TEXTURE) : NULL;
    if (!entry) return;
    if (g_sess) chm_session_log(g_sess, "metal: pass target %dx%d", entry->width, entry->height);
}

static void metal_pass_clear_color(void *self, const char *sel, double r, double g, double b, double a)
{
    (void)self;
    (void)sel;
    mg.clear_color((mg_float)r, (mg_float)g, (mg_float)b, (mg_float)a);
}

void *chm_metal_default_device(void)
{
    return metal_device_default();
}

void *chm_metal_copy_devices(void)
{
    return metal_devices_all();
}

int chm_metal_in_use(void)
{
    return mg.ready;
}

void chm_metal_reset(void)
{
    metal_backend_reset();
}

