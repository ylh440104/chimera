#ifndef CHM_METAL_DEMO_INC
#define CHM_METAL_DEMO_INC
#include "metal_demo_lib.h"
#include <stdarg.h>
#include <stdio.h>
static char g_demo_text[512];

static void demo_note(const char *fmt, ...)
{
    size_t used = strlen(g_demo_text);
    if (used + 2 >= sizeof(g_demo_text)) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_demo_text + used, sizeof(g_demo_text) - used - 2, fmt, ap);
    va_end(ap);
    size_t len = strlen(g_demo_text);
    g_demo_text[len] = '\n';
    g_demo_text[len + 1] = 0;
}

const char *chm_metal_demo_log(void)
{
    return g_demo_text;
}

#define DEMO_LOG(...) demo_note(__VA_ARGS__)

static void *g_demo_pipeline;
static void *g_demo_buffer;
static void *g_demo_texture;
static int g_demo_ready;
static int g_demo_failed;

static void *demo_object(const char *cls, int kind)
{
    void *object = chm_foundation_alloc_obj(cls, 0);
    if (!object) {
        DEMO_LOG("demo: no class %s", cls);
        return NULL;
    }
    if (!metal_resource_make(object, kind)) return NULL;
    return object;
}

static int metal_demo_build(void)
{
    chm_foundation_init(NULL);
    void *device = metal_device_default();
    if (!device) {
        DEMO_LOG("demo: no device");
        return 0;
    }
    void *library = demo_object("MTLLibrary", METAL_DESCRIPTOR);
    if (!library) return 0;
    chm_metal_library_store(library, k_metal_demo_lib, k_metal_demo_lib_len);
    char *summary = chm_air_probe_library(k_metal_demo_lib, k_metal_demo_lib_len);
    DEMO_LOG("lib %s", summary ? summary : "(no air backend)");
    chm_air_free(summary);
    void *vname = chm_foundation_string("vs_main");
    void *fname = chm_foundation_string("fs_main");
    void *vertex = vname ? metal_function_new(library, "", vname) : NULL;
    void *fragment = fname ? metal_function_new(library, "", fname) : NULL;
    if (!vertex || !fragment) {
        DEMO_LOG("demo: entry lookup failed v=%p f=%p", vertex, fragment);
        return 0;
    }
    void *descriptor = demo_object("MTLRenderPipelineDescriptor", METAL_DESCRIPTOR);
    if (!descriptor) return 0;
    metal_descriptor_set_vertex_function(descriptor, "", vertex);
    metal_descriptor_set_fragment_function(descriptor, "", fragment);
    void *vertex_layout = demo_object("MTLVertexDescriptor", METAL_DESCRIPTOR);
    void *attr_position = demo_object("MTLVertexAttributeDescriptor", METAL_DESCRIPTOR);
    void *attr_uv = demo_object("MTLVertexAttributeDescriptor", METAL_DESCRIPTOR);
    void *buffer_layout = demo_object("MTLVertexBufferLayoutDescriptor", METAL_DESCRIPTOR);
    if (vertex_layout && attr_position && attr_uv && buffer_layout) {
        metal_vertex_attribute_format(attr_position, "", 30);
        metal_vertex_attribute_offset(attr_position, "", 0);
        metal_vertex_attribute_buffer(attr_position, "", 0);
        metal_vertex_attribute_format(attr_uv, "", 29);
        metal_vertex_attribute_offset(attr_uv, "", 12);
        metal_vertex_attribute_buffer(attr_uv, "", 0);
        metal_vertex_layout_stride(buffer_layout, "", 20);
        metal_vertex_set_attribute(vertex_layout, "", attr_position, 0);
        metal_vertex_set_attribute(vertex_layout, "", attr_uv, 1);
        metal_vertex_set_layout(vertex_layout, "", buffer_layout, 0);
        metal_pipeline_vertex_descriptor(descriptor, "", vertex_layout);
    }
    metal_resource *stages = metal_resource_for(descriptor, METAL_DESCRIPTOR);
    DEMO_LOG("glsl %zu bytes", stages ? stages->length : 0);
    g_demo_pipeline = metal_pipeline_new(device, "", descriptor, NULL);
    if (!g_demo_pipeline) {
        DEMO_LOG("demo: pipeline null");
        return 0;
    }

    static const float vertices[] = {
        0.0f, 0.75f, 0.0f, 0.5f, 0.0f,
        -0.72f, -0.62f, 0.0f, 0.0f, 1.0f,
        0.72f, -0.62f, 0.0f, 1.0f, 1.0f,
    };
    g_demo_buffer = metal_buffer_new_bytes(device, "", vertices, sizeof(vertices), 0);
    if (!g_demo_buffer) {
        DEMO_LOG("demo: buffer null");
        return 0;
    }

    void *texture_descriptor = demo_object("MTLTextureDescriptor", METAL_DESCRIPTOR);
    if (texture_descriptor) {
        metal_resource *info = metal_resource_for(texture_descriptor, METAL_DESCRIPTOR);
        if (info) {
            info->width = 1;
            info->height = 1;
            info->format = MG_RGBA8;
        }
        g_demo_texture = metal_texture_new(device, "", texture_descriptor);
        metal_resource *tex = g_demo_texture ? metal_resource_for(g_demo_texture, METAL_TEXTURE) : NULL;
        if (tex && tex->name) {
            static const unsigned char white[4] = {255, 255, 255, 255};
            mg.bind_texture(MG_TEXTURE_2D, tex->name);
            mg.tex_image_2d(MG_TEXTURE_2D, 0, MG_RGBA8, 1, 1, 0, MG_RGBA, MG_UNSIGNED_BYTE, white);
            mg.tex_parameteri(MG_TEXTURE_2D, MG_TEXTURE_MIN_FILTER, MG_LINEAR);
            mg.tex_parameteri(MG_TEXTURE_2D, MG_TEXTURE_MAG_FILTER, MG_LINEAR);
        } else {
            DEMO_LOG("demo: texture null");
        }
    }
    DEMO_LOG("built p=%d b=%d t=%d", g_demo_pipeline != NULL, g_demo_buffer != NULL, g_demo_texture != NULL);
    return g_demo_pipeline && g_demo_buffer && g_demo_texture;
}

int chm_metal_demo_frame(int width, int height)
{
    if (g_demo_failed) return -1;
    if (!mg_gl_load()) return -2;
    if (!chm_metal_drawable_ensure(width, height)) return -3;
    if (!g_demo_ready) {
        g_demo_ready = metal_demo_build();
        if (!g_demo_ready) {
            g_demo_failed = 1;
            DEMO_LOG("demo: pipeline build failed");
            return -4;
        }
        DEMO_LOG("demo: pipeline ready");
    }
    chm_metal_drawable_bind();
    mg.clear_color(0.06f, 0.07f, 0.09f, 1.0f);
    mg.clear(MG_COLOR_BUFFER_BIT);
    mg.viewport(0, 0, width, height);
    metal_encoder_pipeline(NULL, "", g_demo_pipeline);
    metal_encoder_buffer(NULL, "", g_demo_buffer, 0, 0);
    metal_encoder_texture(NULL, "", g_demo_texture, 0);
    metal_encoder_draw(NULL, "", 3, 0, 3);
    return 0;
}

#endif