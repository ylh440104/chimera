#ifndef CHM_METAL_API_INC
#define CHM_METAL_API_INC
#include <stdlib.h>
#include <string.h>
#include "metal_state.inc"

#define MA_TEXTURE_2D 0x0DE1
#define MA_TEXTURE_CUBE 0x8513
#define MA_TEXTURE_2D_ARRAY 0x8C1A
#define MA_TEXTURE_3D 0x806F
#define MA_TEXTURE_2D_MULTISAMPLE 0x9100
#define MA_UNPACK_ALIGNMENT 0x0CF5
#define MA_PACK_ALIGNMENT 0x0D05
#define MA_DEPTH_TEST 0x0B71
#define MA_STENCIL_TEST 0x0B90
#define MA_BLEND 0x0BE2
#define MA_SCISSOR_TEST 0x0C11
#define MA_CULL_FACE 0x0B44

static void ma_apply_texture_state(ms_object *texture)
{
    if (!texture || !texture->name || !mg.ready) return;
    unsigned int target = texture->texture_type == 1 ? MA_TEXTURE_2D : MA_TEXTURE_2D;
    mg.bind_texture(target, texture->name);
    unsigned int minf = texture->min_filter == MS_FILTER_LINEAR ? MG_LINEAR : MG_NEAREST;
    if (texture->mip_filter != MS_MIP_NEAREST && texture->mip_count > 1)
        minf = texture->min_filter == MS_FILTER_LINEAR ? 0x2703 : 0x2700;
    mg.tex_parameteri(target, MG_TEXTURE_MIN_FILTER, (mg_int)minf);
    mg.tex_parameteri(target, MG_TEXTURE_MAG_FILTER,
                      (mg_int)(texture->mag_filter == MS_FILTER_LINEAR ? MG_LINEAR : MG_NEAREST));
    mg.tex_parameteri(target, MG_TEXTURE_WRAP_S, (mg_int)mg_wrap(texture->wrap_s, MG_CLAMP_TO_EDGE, 0x2901, 0x8370, 0x812D));
    mg.tex_parameteri(target, MG_TEXTURE_WRAP_T, (mg_int)mg_wrap(texture->wrap_t, MG_CLAMP_TO_EDGE, 0x2901, 0x8370, 0x812D));
}

static void ma_note_missing(const char *what)
{
    if (g_sess) chm_session_log(g_sess, "metal: %s", what);
}

static void ma_descriptor_set(void *descriptor, unsigned int *field, unsigned int value)
{
    ms_object *entry = ms_get(descriptor, MS_TEXTUREDESC);
    if (entry) *field = value;
}

static unsigned int ma_descriptor_get(void *descriptor, unsigned int *field)
{
    ms_object *entry = ms_find(descriptor, MS_TEXTUREDESC);
    return entry ? *field : 0;
}

static void ma_texture_descriptor_pixel_format(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->pixel_format = (unsigned int)value;
}

static void ma_texture_descriptor_width(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->width = (int)value;
}

static void ma_texture_descriptor_height(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->height = (int)value;
}

static void ma_texture_descriptor_depth(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->depth = (int)value;
}

static void ma_texture_descriptor_mipmaps(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->mip_count = (int)value;
}

static void ma_texture_descriptor_sample_count(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->sample_count = (int)value;
}

static void ma_texture_descriptor_array_length(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->array_length = (int)value;
}

static void ma_texture_descriptor_type(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->texture_type = (unsigned int)value;
}

static void ma_texture_descriptor_usage(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->usage = (unsigned int)value;
}

static void ma_texture_descriptor_storage(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_TEXTUREDESC);
    if (entry) entry->storage_mode = (unsigned int)value;
}

static void *ma_texture_2d_descriptor(void *cls, const char *sel, unsigned long format, unsigned long width,
                                      unsigned long height, unsigned char mipmapped)
{
    (void)cls;
    (void)sel;
    void *descriptor = chm_foundation_alloc_obj("MTLTextureDescriptor", 0);
    if (!descriptor) return NULL;
    ms_object *entry = ms_get(descriptor, MS_TEXTUREDESC);
    if (!entry) return descriptor;
    entry->pixel_format = (unsigned int)format;
    entry->width = (int)width;
    entry->height = (int)height;
    entry->depth = 1;
    entry->mip_count = mipmapped ? 0 : 1;
    entry->texture_type = 1;
    entry->array_length = 1;
    entry->sample_count = 1;
    return descriptor;
}

static void *ma_texture_cube_descriptor(void *cls, const char *sel, unsigned long format, unsigned long size,
                                       unsigned char mipmapped)
{
    (void)cls;
    (void)sel;
    void *descriptor = chm_foundation_alloc_obj("MTLTextureDescriptor", 0);
    if (!descriptor) return NULL;
    ms_object *entry = ms_get(descriptor, MS_TEXTUREDESC);
    if (!entry) return descriptor;
    entry->pixel_format = (unsigned int)format;
    entry->width = (int)size;
    entry->height = (int)size;
    entry->depth = 1;
    entry->mip_count = mipmapped ? 0 : 1;
    entry->texture_type = 2;
    entry->array_length = 6;
    entry->sample_count = 1;
    return descriptor;
}

static void *ma_sampler_descriptor_init(void *self, const char *sel)
{
    (void)sel;
    ms_get(self, MS_SAMPLERDESC);
    return self;
}

static void ma_sampler_min_filter(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->min_filter = (unsigned int)value;
}

static void ma_sampler_mag_filter(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->mag_filter = (unsigned int)value;
}

static void ma_sampler_mip_filter(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->mip_filter = (unsigned int)value;
}

static void ma_sampler_max_anisotropy(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->max_anisotropy = (float)value;
}

static void ma_sampler_address_mode_s(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->wrap_s = (unsigned int)value;
}

static void ma_sampler_address_mode_t(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->wrap_t = (unsigned int)value;
}

static void ma_sampler_address_mode_r(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->wrap_r = (unsigned int)value;
}

static void ma_sampler_compare_function(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->compare = (unsigned int)value;
}

static void ma_sampler_lod_min(void *self, const char *sel, double value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->lod_min = (float)value;
}

static void ma_sampler_lod_max(void *self, const char *sel, double value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->lod_max = (float)value;
}

static void ma_sampler_normalized(void *self, const char *sel, unsigned char value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_SAMPLERDESC);
    if (entry) entry->extra = value ? 1u : 0u;
}

static void *ma_device_new_sampler(void *self, const char *sel, void *descriptor)
{
    (void)self;
    (void)sel;
    if (!descriptor) return NULL;
    void *object = chm_foundation_alloc_obj("MTLSamplerState", 0);
    if (!object) return NULL;
    ms_object *source = ms_find(descriptor, MS_SAMPLERDESC);
    ms_object *entry = ms_get(object, MS_SAMPLER);
    if (!entry) return object;
    if (source) {
        entry->min_filter = source->min_filter;
        entry->mag_filter = source->mag_filter;
        entry->mip_filter = source->mip_filter;
        entry->wrap_s = source->wrap_s;
        entry->wrap_t = source->wrap_t;
        entry->wrap_r = source->wrap_r;
        entry->lod_min = source->lod_min;
        entry->lod_max = source->lod_max;
        entry->max_anisotropy = source->max_anisotropy;
    }
    if (mg.ready && mg.gen_samplers) {
        mg.gen_samplers(1, &entry->name);
        if (entry->name && mg.bind_sampler && mg.sampler_parameteri) {
            mg.sampler_parameteri(entry->name, MG_TEXTURE_MIN_FILTER,
                                  (mg_int)(entry->min_filter == MS_FILTER_LINEAR ? MG_LINEAR : MG_NEAREST));
            mg.sampler_parameteri(entry->name, MG_TEXTURE_MAG_FILTER,
                                  (mg_int)(entry->mag_filter == MS_FILTER_LINEAR ? MG_LINEAR : MG_NEAREST));
            mg.sampler_parameteri(entry->name, MG_TEXTURE_WRAP_S,
                                  (mg_int)mg_wrap(entry->wrap_s, MG_CLAMP_TO_EDGE, 0x2901, 0x8370, 0x812D));
            mg.sampler_parameteri(entry->name, MG_TEXTURE_WRAP_T,
                                  (mg_int)mg_wrap(entry->wrap_t, MG_CLAMP_TO_EDGE, 0x2901, 0x8370, 0x812D));
        }
    }
    return object;
}

static void ma_depth_descriptor_depth_compare(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (entry) entry->depth_compare = (unsigned int)value;
}

static void ma_depth_descriptor_depth_write(void *self, const char *sel, unsigned char value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (entry) entry->depth_write = value ? 1u : 0u;
}

static void ma_stencil_compare(void *self, const char *sel, unsigned long value, unsigned char back)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (!entry) return;
    if (back) entry->back_compare = (unsigned int)value;
    else entry->front_compare = (unsigned int)value;
}

static void ma_stencil_fail(void *self, const char *sel, unsigned long value, unsigned char back)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (!entry) return;
    if (back) entry->back_fail = (unsigned int)value;
    else entry->front_fail = (unsigned int)value;
}

static void ma_stencil_depth_fail(void *self, const char *sel, unsigned long value, unsigned char back)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (!entry) return;
    if (back) entry->back_depth_fail = (unsigned int)value;
    else entry->front_depth_fail = (unsigned int)value;
}

static void ma_stencil_pass(void *self, const char *sel, unsigned long value, unsigned char back)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (!entry) return;
    if (back) entry->back_pass = (unsigned int)value;
    else entry->front_pass = (unsigned int)value;
}

static void ma_stencil_read_mask(void *self, const char *sel, unsigned long value, unsigned char back)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (!entry) return;
    if (back) entry->back_read_mask = (unsigned int)value;
    else entry->front_read_mask = (unsigned int)value;
}

static void ma_stencil_write_mask(void *self, const char *sel, unsigned long value, unsigned char back)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_DEPTHDESC);
    if (!entry) return;
    if (back) entry->back_write_mask = (unsigned int)value;
    else entry->front_write_mask = (unsigned int)value;
}

static void *ma_device_new_depth(void *self, const char *sel, void *descriptor)
{
    (void)self;
    (void)sel;
    if (!descriptor) return NULL;
    void *object = chm_foundation_alloc_obj("MTLDepthStencilState", 0);
    if (!object) return NULL;
    ms_object *source = ms_find(descriptor, MS_DEPTHDESC);
    ms_object *entry = ms_get(object, MS_DEPTH);
    if (entry && source) {
        entry->depth_compare = source->depth_compare;
        entry->depth_write = source->depth_write;
        entry->front_compare = source->front_compare;
        entry->back_compare = source->back_compare;
        entry->front_fail = source->front_fail;
        entry->back_fail = source->back_fail;
        entry->front_depth_fail = source->front_depth_fail;
        entry->back_depth_fail = source->back_depth_fail;
        entry->front_pass = source->front_pass;
        entry->back_pass = source->back_pass;
        entry->front_read_mask = source->front_read_mask;
        entry->back_read_mask = source->back_read_mask;
        entry->front_write_mask = source->front_write_mask;
        entry->back_write_mask = source->back_write_mask;
    }
    return object;
}

static void ma_pipeline_vertex_function(void *self, const char *sel, void *value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_PIPELINEDESC);
    if (entry) entry->first = value;
}

static void ma_pipeline_fragment_function(void *self, const char *sel, void *value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_PIPELINEDESC);
    if (entry) entry->second = value;
}

static void ma_pipeline_vertex_descriptor(void *self, const char *sel, void *value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_PIPELINEDESC);
    if (entry) entry->vertex_descriptor = (unsigned int)(uintptr_t)value;
}

static void ma_pipeline_color_format(void *self, const char *sel, unsigned long index, unsigned long format)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_PIPELINEDESC);
    if (!entry || index >= 8) return;
    entry->color_format[index] = (unsigned int)format;
    if ((int)index + 1 > entry->color_attachment_count) entry->color_attachment_count = (int)index + 1;
}

static void ma_pipeline_depth_format(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_PIPELINEDESC);
    if (entry) entry->depth_format = (unsigned int)value;
}

static void ma_pipeline_stencil_format(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_PIPELINEDESC);
    if (entry) entry->stencil_format = (unsigned int)value;
}

static void ma_pipeline_sample_count(void *self, const char *sel, unsigned long value)
{
    (void)sel;
    ms_object *entry = ms_get(self, MS_PIPELINEDESC);
    if (entry) entry->sample_count = (int)value;
}

static void *ma_device_new_pipeline(void *self, const char *sel, void *descriptor, void **error)
{
    (void)self;
    (void)sel;
    if (error) *error = NULL;
    if (!descriptor) return NULL;
    ms_object *source = ms_find(descriptor, MS_PIPELINEDESC);
    void *vertex = source ? source->first : NULL;
    void *fragment = source ? source->second : NULL;
    if (!vertex) {
        ma_note_missing("pipeline without a vertex function");
        return NULL;
    }
    void *state = metal_pipeline_from_functions(vertex, fragment);
    if (!state) {
        ma_note_missing("pipeline GLSL stages unavailable");
        return NULL;
    }
    ms_object *entry = ms_get(state, MS_PIPELINE);
    if (entry && source) {
        entry->vertex_descriptor = source->vertex_descriptor;
        entry->color_attachment_count = source->color_attachment_count;
        entry->depth_format = source->depth_format;
        entry->stencil_format = source->stencil_format;
        entry->sample_count = source->sample_count;
        for (int i = 0; i < 8; i++) entry->color_format[i] = source->color_format[i];
    }
    return state;
}

static void *ma_encoder_set_pipeline(void *self, const char *sel, void *state)
{
    (void)self;
    (void)sel;
    ms_object *entry = state ? ms_find(state, MS_PIPELINE) : NULL;
    if (entry && entry->name) {
        mg.use_program(entry->name);
        g_metal_pipeline = metal_resource_for(state, METAL_PROGRAM);
    }
    return NULL;
}

static void ma_encoder_vertex_buffer(void *self, const char *sel, void *buffer, unsigned long offset, unsigned long index)
{
    (void)self;
    (void)sel;
    metal_encoder_buffer(NULL, NULL, buffer, offset, index);
}

static void ma_encoder_fragment_buffer(void *self, const char *sel, void *buffer, unsigned long offset, unsigned long index)
{
    (void)self;
    (void)sel;
    metal_encoder_buffer(NULL, NULL, buffer, offset, index);
}

static void ma_encoder_vertex_bytes(void *self, const char *sel, const void *bytes, unsigned long length, unsigned long index)
{
    (void)self;
    (void)sel;
    if (!bytes || length == 0 || length > 65536) return;
    static unsigned int transient[1024];
    unsigned long words = (length + 3) / 4;
    if (words > 1024) words = 1024;
    memcpy(transient, bytes, words * 4);
    static metal_resource *scratch;
    if (!scratch) {
        void *object = chm_foundation_alloc_obj("MTLBuffer", 0);
        scratch = object ? metal_resource_make(object, METAL_BUFFER) : NULL;
        if (scratch && mg.ready) {
            scratch->length = 4096;
            scratch->bytes = calloc(1, scratch->length);
            if (scratch->bytes) {
                mg.gen_buffers(1, &scratch->name);
                mg.bind_buffer(MG_ARRAY_BUFFER, scratch->name);
                mg.buffer_data(MG_ARRAY_BUFFER, 4096, scratch->bytes, MG_DYNAMIC_DRAW);
            }
        }
    }
    if (!scratch || !scratch->name) return;
    mg.bind_buffer(MG_ARRAY_BUFFER, scratch->name);
    mg.buffer_sub_data(MG_ARRAY_BUFFER, 0, (long)(words * 4), transient);
    g_metal_array_buffer = scratch->name;
    if (index < 16) g_metal_buffers[index] = scratch->name;
}

static void ma_encoder_vertex_texture(void *self, const char *sel, void *texture, unsigned long index)
{
    (void)self;
    (void)sel;
    metal_encoder_texture(NULL, NULL, texture, index);
}

static void ma_encoder_fragment_texture(void *self, const char *sel, void *texture, unsigned long index)
{
    (void)self;
    (void)sel;
    metal_encoder_texture(NULL, NULL, texture, index);
}

static void ma_encoder_vertex_sampler(void *self, const char *sel, void *sampler, unsigned long index)
{
    (void)self;
    (void)sel;
    ms_object *entry = sampler ? ms_find(sampler, MS_SAMPLER) : NULL;
    if (!entry || !entry->name || !mg.bind_sampler) return;
    mg.bind_sampler((mg_uint)index, entry->name);
}

static void ma_encoder_fragment_sampler(void *self, const char *sel, void *sampler, unsigned long index)
{
    ma_encoder_vertex_sampler(self, sel, sampler, index);
}

static void ma_encoder_set_scissor(void *self, const char *sel, double x, double y, double w, double h)
{
    (void)sel;
    (void)self;
    ms_object *entry = ms_get(self, MS_ENCODER);
    if (!entry) return;
    entry->scissor_x = (int)x;
    entry->scissor_y = (int)y;
    entry->scissor_w = (int)w;
    entry->scissor_h = (int)h;
    if (mg.scissor && mg.enable) {
        mg.enable(MA_SCISSOR_TEST);
        mg.scissor(entry->scissor_x, entry->scissor_y, entry->scissor_w, entry->scissor_h);
    }
}

static void ma_encoder_set_cull(void *self, const char *sel, unsigned long mode)
{
    (void)self;
    (void)sel;
    ms_object *entry = ms_get(self, MS_ENCODER);
    if (!entry) return;
    entry->cull_mode = (unsigned int)mode;
    if (!mg.cull_face || !mg.enable || !mg.disable) return;
    if (mode == MS_CULL_NONE) mg.disable(MA_CULL_FACE);
    else {
        mg.enable(MA_CULL_FACE);
        mg.cull_face((mg_uint)(mode == MS_CULL_BACK ? 0x0405 : 0x0404));
    }
}

static void ma_encoder_set_winding(void *self, const char *sel, unsigned long winding)
{
    (void)self;
    (void)sel;
    ms_object *entry = ms_get(self, MS_ENCODER);
    if (!entry) return;
    entry->winding = (unsigned int)winding;
    if (mg.front_face) mg.front_face((mg_uint)(winding == MS_WINDING_CCW ? 0x0901 : 0x0900));
}

static void ma_encoder_set_depth_state(void *self, const char *sel, void *state)
{
    (void)self;
    (void)sel;
    ms_object *source = state ? ms_find(state, MS_DEPTH) : NULL;
    if (!source || !mg.ready) return;
    if (mg.enable && mg.depth_func) {
        if (source->depth_compare == MS_STENCIL_NEVER && !source->depth_write) mg.disable(MA_DEPTH_TEST);
        else {
            mg.enable(MA_DEPTH_TEST);
            mg.depth_func((mg_uint)mg_compare((int)source->depth_compare));
        }
        if (mg.depth_mask) mg.depth_mask(source->depth_write ? 1 : 0);
    }
    if (mg.enable && mg.stencil_func_separate && mg.stencil_op_separate && mg.stencil_mask_separate) {
        int any = source->front_compare != MS_STENCIL_ALWAYS || source->back_compare != MS_STENCIL_ALWAYS ||
                  source->front_fail != MS_STENCIL_KEEP || source->back_fail != MS_STENCIL_KEEP ||
                  source->front_pass != MS_STENCIL_KEEP || source->back_pass != MS_STENCIL_KEEP;
        if (any) {
            mg.enable(MA_STENCIL_TEST);
            mg.stencil_func_separate(0x0404, (mg_uint)mg_compare((int)source->front_compare),
                                     (mg_int)source->front_read_mask, (mg_uint)source->front_read_mask);
            mg.stencil_func_separate(0x0405, (mg_uint)mg_compare((int)source->back_compare),
                                     (mg_int)source->back_read_mask, (mg_uint)source->back_read_mask);
            mg.stencil_op_separate(0x0404, (mg_uint)mg_stencil_op((int)source->front_fail),
                                   (mg_uint)mg_stencil_op((int)source->front_depth_fail),
                                   (mg_uint)mg_stencil_op((int)source->front_pass));
            mg.stencil_op_separate(0x0405, (mg_uint)mg_stencil_op((int)source->back_fail),
                                   (mg_uint)mg_stencil_op((int)source->back_depth_fail),
                                   (mg_uint)mg_stencil_op((int)source->back_pass));
            mg.stencil_mask_separate(0x0404, (mg_uint)source->front_write_mask);
            mg.stencil_mask_separate(0x0405, (mg_uint)source->back_write_mask);
        } else mg.disable(MA_STENCIL_TEST);
    }
}

static void ma_encoder_set_blend_color(void *self, const char *sel, double r, double g, double b, double a)
{
    (void)self;
    (void)sel;
    if (mg.blend_color) mg.blend_color((mg_float)r, (mg_float)g, (mg_float)b, (mg_float)a);
}

static void ma_encoder_set_depth_bias(void *self, const char *sel, double bias, double slope, double clamp)
{
    (void)self;
    (void)sel;
    ms_object *entry = ms_get(self, MS_ENCODER);
    if (!entry) return;
    entry->depth_bias = (float)bias;
    entry->slope_scale = (float)slope;
    entry->clamp = (float)clamp;
    if (mg.polygon_offset && mg.enable) {
        if (bias != 0.0 || slope != 0.0) {
            mg.enable(0x8037);
            mg.polygon_offset((mg_float)bias, (mg_float)slope);
        } else mg.disable(0x8037);
    }
}

static void ma_encoder_draw_indexed(void *self, const char *sel, unsigned long primitive, unsigned long count,
                                    unsigned long type, void *index_buffer, unsigned long offset)
{
    (void)self;
    (void)sel;
    metal_resource *indices = index_buffer ? metal_resource_for(index_buffer, METAL_BUFFER) : NULL;
    if (!indices || !indices->name || !mg.draw_elements) return;
    mg_uint mode = (mg_uint)mg_primitive((int)primitive);
    mg.bind_buffer(MG_ELEMENT_ARRAY_BUFFER, indices->name);
    mg.draw_elements(mode, (mg_int)count,
                     (mg_uint)(type == MS_INDEX_UINT32 ? 0x1405 : 0x1403),
                     (const void *)(uintptr_t)offset);
}

static void ma_encoder_draw_indexed_instanced(void *self, const char *sel, unsigned long primitive, unsigned long count,
                                              unsigned long type, void *index_buffer, unsigned long offset,
                                              unsigned long instances)
{
    (void)self;
    (void)sel;
    metal_resource *indices = index_buffer ? metal_resource_for(index_buffer, METAL_BUFFER) : NULL;
    if (!indices || !indices->name) return;
    mg.bind_buffer(MG_ELEMENT_ARRAY_BUFFER, indices->name);
    if (mg.draw_elements_instanced) {
        mg.draw_elements_instanced((mg_uint)mg_primitive((int)primitive), (mg_int)count,
                                   (mg_uint)(type == MS_INDEX_UINT32 ? 0x1405 : 0x1403),
                                   (const void *)(uintptr_t)offset, (mg_int)instances);
    } else if (mg.draw_elements) {
        mg.draw_elements((mg_uint)mg_primitive((int)primitive), (mg_int)count,
                         (mg_uint)(type == MS_INDEX_UINT32 ? 0x1405 : 0x1403),
                         (const void *)(uintptr_t)offset);
    }
}

static void ma_encoder_draw_instanced(void *self, const char *sel, unsigned long primitive, unsigned long start,
                                      unsigned long count, unsigned long instances)
{
    (void)self;
    (void)sel;
    if (mg.draw_arrays_instanced) {
        mg.draw_arrays_instanced((mg_uint)mg_primitive((int)primitive), (mg_int)start, (mg_int)count, (mg_int)instances);
    } else if (mg.draw_arrays) {
        mg.draw_arrays((mg_uint)mg_primitive((int)primitive), (mg_int)start, (mg_int)count);
    }
}

static void ma_texture_replace_region(void *self, const char *sel, unsigned long level, unsigned long slice,
                                      unsigned long x, unsigned long y, unsigned long z,
                                      unsigned long w, unsigned long h, unsigned long d,
                                      const void *bytes, unsigned long bytes_per_row, unsigned long bytes_per_image)
{
    (void)sel;
    (void)slice;
    (void)z;
    (void)d;
    (void)bytes_per_image;
    ms_object *entry = self ? ms_find(self, MS_TEXTURE) : NULL;
    if (!entry || !entry->name || !bytes) return;
    if (!mg.tex_sub_image_2d || !mg.ready) return;
    mg.bind_texture(MA_TEXTURE_2D, entry->name);
    mg.tex_sub_image_2d(MA_TEXTURE_2D, (mg_int)level, (mg_int)x, (mg_int)y, (mg_int)w, (mg_int)h,
                        ms_upload_format(entry->pixel_format), ms_upload_type(entry->pixel_format), bytes);
    if (bytes_per_row && entry->width && w == (unsigned long)entry->width && h == (unsigned long)entry->height) {
        mg.pixel_storei(MA_UNPACK_ALIGNMENT, 1);
    }
}

static void ma_texture_read_region(void *self, const char *sel, unsigned long level, unsigned long slice,
                                   unsigned long x, unsigned long y, unsigned long z,
                                   unsigned long w, unsigned long h, unsigned long d,
                                   void *bytes, unsigned long bytes_per_row, unsigned long bytes_per_image)
{
    (void)sel;
    (void)slice;
    (void)z;
    (void)d;
    (void)bytes_per_image;
    ms_object *entry = self ? ms_find(self, MS_TEXTURE) : NULL;
    if (!entry || !entry->name || !bytes) return;
    if (!mg.read_pixels || !mg.ready) return;
    if (mg.framebuffer_texture_2d && mg.gen_framebuffers && !entry->extra) {
        mg_uint framebuffer = 0;
        mg.gen_framebuffers(1, &framebuffer);
        entry->extra = framebuffer;
        mg.bind_framebuffer(MG_FRAMEBUFFER, framebuffer);
        mg.framebuffer_texture_2d(MG_FRAMEBUFFER, MG_COLOR_ATTACHMENT0, MA_TEXTURE_2D, entry->name, (mg_int)level);
    } else if (entry->extra) {
        mg.bind_framebuffer(MG_FRAMEBUFFER, entry->extra);
    }
    mg.pixel_storei(MA_PACK_ALIGNMENT, 1);
    mg.read_pixels((mg_int)x, (mg_int)y, (mg_int)w, (mg_int)h,
                   ms_upload_format(entry->pixel_format), ms_upload_type(entry->pixel_format), bytes);
    if (bytes_per_row) (void)bytes_per_row;
}

static void ma_texture_generate_mipmaps(void *self, const char *sel)
{
    (void)sel;
    ms_object *entry = self ? ms_find(self, MS_TEXTURE) : NULL;
    if (!entry || !entry->name || !mg.generate_mipmap) return;
    mg.bind_texture(MA_TEXTURE_2D, entry->name);
    mg.generate_mipmap(MA_TEXTURE_2D);
}

static unsigned long ma_texture_mip_count(void *self, const char *sel)
{
    (void)sel;
    ms_object *entry = self ? ms_find(self, MS_TEXTURE) : NULL;
    return entry ? (unsigned long)entry->mip_count : 1;
}

static unsigned long ma_texture_pixel_format(void *self, const char *sel)
{
    (void)sel;
    ms_object *entry = self ? ms_find(self, MS_TEXTURE) : NULL;
    return entry ? (unsigned long)entry->pixel_format : 0;
}

static unsigned long ma_texture_sample_count(void *self, const char *sel)
{
    (void)sel;
    ms_object *entry = self ? ms_find(self, MS_TEXTURE) : NULL;
    return entry ? (unsigned long)entry->sample_count : 1;
}

static unsigned long ma_texture_depth(void *self, const char *sel)
{
    (void)sel;
    ms_object *entry = self ? ms_find(self, MS_TEXTURE) : NULL;
    return entry ? (unsigned long)entry->depth : 1;
}

static void *ma_device_new_buffer_bytes_nocopy(void *self, const char *sel, void *bytes, unsigned long length,
                                               unsigned long options)
{
    (void)self;
    (void)sel;
    (void)options;
    if (!bytes || !length) return NULL;
    void *object = chm_foundation_alloc_obj("MTLBuffer", 0);
    if (!object) return NULL;
    metal_resource *entry = metal_resource_make(object, METAL_BUFFER);
    if (!entry) return NULL;
    entry->length = length;
    entry->bytes = (unsigned char *)bytes;
    if (mg.ready && mg.gen_buffers) {
        mg.gen_buffers(1, &entry->name);
        mg.bind_buffer(MG_ARRAY_BUFFER, entry->name);
        mg.buffer_data(MG_ARRAY_BUFFER, (long)length, bytes, MG_DYNAMIC_DRAW);
    }
    return object;
}

static unsigned long ma_buffer_gpu_address(void *self, const char *sel)
{
    (void)sel;
    metal_resource *entry = self ? metal_resource_for(self, METAL_BUFFER) : NULL;
    return entry && entry->bytes ? (unsigned long)(uintptr_t)entry->bytes : 0;
}

static void *ma_device_new_heap(void *self, const char *sel, void *descriptor)
{
    (void)self;
    (void)sel;
    if (!descriptor) return NULL;
    void *object = chm_foundation_alloc_obj("MTLHeap", 0);
    if (!object) return NULL;
    ms_object *source = ms_find(descriptor, MS_TEXTUREDESC);
    ms_object *entry = ms_get(object, MS_HEAP);
    if (entry && source) {
        entry->length = (size_t)source->width;
        entry->extra = source->pixel_format;
    }
    return object;
}

static void *ma_heap_new_buffer(void *self, const char *sel, unsigned long length, unsigned long options)
{
    (void)self;
    (void)sel;
    (void)options;
    return metal_buffer_new_length(NULL, NULL, length, 0);
}

static void *ma_heap_new_texture(void *self, const char *sel, void *descriptor)
{
    (void)self;
    (void)sel;
    return metal_texture_new(NULL, NULL, descriptor);
}

static void ma_encoder_use_resource(void *self, const char *sel, void *resource, unsigned long usage)
{
    (void)self;
    (void)sel;
    (void)usage;
    if (!resource) return;
    metal_resource *buffer = metal_resource_for(resource, METAL_BUFFER);
    if (buffer && buffer->name) {
        mg.bind_buffer(MG_ARRAY_BUFFER, buffer->name);
        return;
    }
    metal_resource *texture = metal_resource_for(resource, METAL_TEXTURE);
    if (texture && texture->name) mg.bind_texture(MA_TEXTURE_2D, texture->name);
}

static void ma_command_buffer_wait_until_completed(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    if (mg.finish) mg.finish();
}

static void ma_command_buffer_wait_until_scheduled(void *self, const char *sel)
{
    ma_command_buffer_wait_until_completed(self, sel);
}

static void ma_command_buffer_present_at_time(void *self, const char *sel, void *drawable, double time)
{
    (void)sel;
    (void)time;
    (void)drawable;
    (void)self;
    if (gles.ready && p_swap_buffers) p_swap_buffers(gles.display, gles.surface);
}

static void ma_encoder_use_heap(void *self, const char *sel, void *heap)
{
    (void)self;
    (void)sel;
    (void)heap;
}

static void ma_encoder_memory_barrier(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void ma_stencil_compare_front(void *self, const char *sel, unsigned long value)
{
    ma_stencil_compare(self, sel, value, 0);
}

static void ma_stencil_fail_front(void *self, const char *sel, unsigned long value)
{
    ma_stencil_depth_fail(self, sel, value, 0);
}

static void ma_stencil_depth_fail_front(void *self, const char *sel, unsigned long value)
{
    ma_stencil_fail(self, sel, value, 0);
}

static void ma_stencil_pass_front(void *self, const char *sel, unsigned long value)
{
    ma_stencil_pass(self, sel, value, 0);
}

static void ma_stencil_read_mask_front(void *self, const char *sel, unsigned long value)
{
    ma_stencil_read_mask(self, sel, value, 0);
}

static void ma_stencil_write_mask_front(void *self, const char *sel, unsigned long value)
{
    ma_stencil_write_mask(self, sel, value, 0);
}

static void ma_pipeline_color_format_0(void *self, const char *sel, unsigned long format)
{
    ma_pipeline_color_format(self, sel, 0, format);
}

static void ma_texture_replace_region_simple(void *self, const char *sel, const void *region,
                                             unsigned long level, const void *bytes, unsigned long bytes_per_row)
{
    const unsigned long *rect = (const unsigned long *)region;
    if (!rect) return;
    ma_texture_replace_region(self, sel, level, rect[0], rect[1], rect[2], rect[3],
                              rect[4], rect[5], 1, bytes, bytes_per_row, 0);
}

static void ma_texture_read_region_simple(void *self, const char *sel, void *bytes, unsigned long bytes_per_row,
                                          const void *region, unsigned long level)
{
    const unsigned long *rect = (const unsigned long *)region;
    if (!rect) return;
    ma_texture_read_region(self, sel, level, rect[0], rect[1], rect[2], rect[3],
                           rect[4], rect[5], 1, bytes, bytes_per_row, 0);
}

static void *ma_command_buffer_blit(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    if (!mg.ready) return NULL;
    return chm_foundation_alloc_obj("MTLBlitCommandEncoder", 0);
}

static void *ma_command_buffer_blit_descriptor(void *self, const char *sel, void *descriptor)
{
    (void)descriptor;
    return ma_command_buffer_blit(self, sel);
}

static void *ma_command_buffer_compute(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    if (!mg.ready) return NULL;
    return chm_foundation_alloc_obj("MTLComputeCommandEncoder", 0);
}

static void *ma_command_buffer_compute_descriptor(void *self, const char *sel, void *descriptor)
{
    (void)descriptor;
    return ma_command_buffer_compute(self, sel);
}

static void ma_command_buffer_enqueue(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void ma_command_buffer_add_handler(void *self, const char *sel, void *block)
{
    (void)self;
    (void)sel;
    (void)block;
}

static unsigned long ma_command_buffer_status(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return 4;
}

static void *ma_command_buffer_error(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return NULL;
}

static void ma_blit_copy_buffer(void *self, const char *sel, void *source, unsigned long source_offset,
                                void *destination, unsigned long destination_offset, unsigned long size)
{
    (void)self;
    (void)sel;
    metal_resource *src = source ? metal_resource_for(source, METAL_BUFFER) : NULL;
    metal_resource *dst = destination ? metal_resource_for(destination, METAL_BUFFER) : NULL;
    if (!src || !dst || !src->bytes || !dst->bytes) return;
    if (source_offset >= src->length || destination_offset >= dst->length) return;
    unsigned long available = src->length - source_offset;
    if (size > available) size = available;
    if (size > dst->length - destination_offset) size = dst->length - destination_offset;
    memcpy(dst->bytes + destination_offset, src->bytes + source_offset, size);
    if (dst->name && mg.bind_buffer && mg.buffer_sub_data) {
        mg.bind_buffer(MG_ARRAY_BUFFER, dst->name);
        mg.buffer_sub_data(MG_ARRAY_BUFFER, (long)destination_offset, (long)size, dst->bytes + destination_offset);
    }
}

static void ma_blit_fill_buffer(void *self, const char *sel, void *buffer, unsigned long offset,
                                unsigned long length, unsigned char value)
{
    (void)self;
    (void)sel;
    metal_resource *target = buffer ? metal_resource_for(buffer, METAL_BUFFER) : NULL;
    if (!target || !target->bytes) return;
    if (offset >= target->length) return;
    if (length > target->length - offset) length = target->length - offset;
    memset(target->bytes + offset, value, length);
    if (target->name && mg.bind_buffer && mg.buffer_sub_data) {
        mg.bind_buffer(MG_ARRAY_BUFFER, target->name);
        mg.buffer_sub_data(MG_ARRAY_BUFFER, (long)offset, (long)length, target->bytes + offset);
    }
}

static void ma_blit_generate_mipmaps(void *self, const char *sel, void *texture)
{
    (void)self;
    (void)sel;
    ma_texture_generate_mipmaps(texture, sel);
}

static void ma_blit_copy_buffer_to_texture(void *self, const char *sel, void *source, unsigned long source_offset,
                                           unsigned long bytes_per_row, unsigned long bytes_per_image,
                                           const void *source_size, void *texture, unsigned long slice,
                                           unsigned long level, const void *origin, unsigned long options)
{
    (void)self;
    (void)sel;
    (void)bytes_per_image;
    (void)source_size;
    (void)slice;
    (void)level;
    (void)origin;
    (void)options;
    metal_resource *src = source ? metal_resource_for(source, METAL_BUFFER) : NULL;
    metal_resource *dst = texture ? metal_resource_for(texture, METAL_TEXTURE) : NULL;
    if (!src || !dst || !src->bytes || !dst->name || source_offset >= src->length) return;
    if (!mg.tex_sub_image_2d || !mg.ready) return;
    unsigned long row_bytes = bytes_per_row ? bytes_per_row : (unsigned long)dst->width * 4;
    unsigned long rows = row_bytes ? (src->length - source_offset) / row_bytes : 0;
    if (rows == 0) return;
    if (rows > (unsigned long)dst->height) rows = (unsigned long)dst->height;
    mg.bind_texture(MA_TEXTURE_2D, dst->name);
    mg.tex_sub_image_2d(MA_TEXTURE_2D, 0, 0, 0, (mg_int)dst->width, (mg_int)rows,
                        ms_upload_format(dst->format), ms_upload_type(dst->format), src->bytes + source_offset);
}

static void ma_blit_copy_texture_to_buffer(void *self, const char *sel, void *texture, unsigned long slice,
                                           unsigned long level, const void *origin, const void *size,
                                           void *destination, unsigned long destination_offset,
                                           unsigned long bytes_per_row, unsigned long bytes_per_image)
{
    (void)self;
    (void)sel;
    (void)slice;
    (void)level;
    (void)bytes_per_image;
    metal_resource *src = texture ? metal_resource_for(texture, METAL_TEXTURE) : NULL;
    metal_resource *dst = destination ? metal_resource_for(destination, METAL_BUFFER) : NULL;
    const unsigned long *at = (const unsigned long *)origin;
    const unsigned long *extent = (const unsigned long *)size;
    if (!src || !dst || !dst->bytes || !src->name || !at || !extent) return;
    if (!mg.read_pixels || !mg.ready) return;
    if (destination_offset >= dst->length) return;
    unsigned long width = extent[0], height = extent[1];
    if (!width || !height) return;
    unsigned long row = bytes_per_row ? bytes_per_row : width * 4;
    if (destination_offset + row * height > dst->length) height = (dst->length - destination_offset) / row;
    if (!height) return;
    mg.bind_texture(MA_TEXTURE_2D, src->name);
    mg.read_pixels((mg_int)at[0], (mg_int)at[1], (mg_int)width, (mg_int)height,
                   ms_upload_format(src->format), ms_upload_type(src->format), dst->bytes + destination_offset);
}

static void ma_blit_end(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void *ma_device_new_default_library(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    void *object = chm_foundation_alloc_obj("MTLLibrary", 0);
    if (!object) return NULL;
    metal_resource *entry = metal_resource_make(object, METAL_DESCRIPTOR);
    if (!entry) return NULL;
    entry->bytes = (unsigned char *)strdup("");
    entry->length = 0;
    return object;
}

static void *ma_device_new_library_file(void *self, const char *sel, void *path, void **error)
{
    (void)self;
    (void)sel;
    if (error) *error = NULL;
    if (!path) return NULL;
    const char *text = (const char *)path;
    if (text[0] != '/') return NULL;
    FILE *file = fopen(text, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END)) { fclose(file); return NULL; }
    long size = ftell(file);
    if (size <= 0 || size > (64 << 20)) { fclose(file); return NULL; }
    rewind(file);
    unsigned char *bytes = (unsigned char *)malloc((size_t)size);
    if (!bytes) { fclose(file); return NULL; }
    if (fread(bytes, 1, (size_t)size, file) != (size_t)size) { free(bytes); fclose(file); return NULL; }
    fclose(file);
    void *object = chm_foundation_alloc_obj("MTLLibrary", 0);
    if (!object) { free(bytes); return NULL; }
    metal_resource *entry = metal_resource_make(object, METAL_DESCRIPTOR);
    if (!entry) { free(bytes); return NULL; }
    entry->bytes = bytes;
    entry->length = (size_t)size;
    char *summary = chm_air_probe_library(bytes, (size_t)size);
    if (g_sess)
        chm_session_log(g_sess, "metal: library from file %ld bytes %s", size,
                        summary ? summary : "(air backend unavailable)");
    chm_air_free(summary);
    return object;
}

static void *ma_device_create_system_default(void *cls, const char *sel)
{
    (void)cls;
    (void)sel;
    return metal_device_default();
}

static void *ma_device_copy_all(void *cls, const char *sel)
{
    (void)cls;
    (void)sel;
    return metal_devices_all();
}

static unsigned long ma_device_max_buffer_length(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return 256ul << 20;
}

static unsigned char ma_device_supports_family(void *self, const char *sel, unsigned long family)
{
    (void)self;
    (void)sel;
    return family <= 2 ? 1 : 0;
}

static void *ma_function_new_with_name(void *self, const char *sel, void *name)
{
    return metal_function_new(self, sel, name);
}

static void ma_encoder_end(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void ma_encoder_push_debug(void *self, const char *sel, void *label)
{
    (void)self;
    (void)sel;
    (void)label;
}

static void ma_encoder_pop_debug(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static void *ma_encoder_device(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return metal_device_default();
}

static void *ma_buffer_device(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return metal_device_default();
}

static void *ma_texture_device(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return metal_device_default();
}

static void *ma_queue_device(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return metal_device_default();
}

#endif