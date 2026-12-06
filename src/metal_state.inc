#ifndef CHM_METAL_STATE_INC
#define CHM_METAL_STATE_INC
#include <stdlib.h>
#include <string.h>

#define MS_BUFFER 21
#define MS_TEXTURE 22
#define MS_SAMPLER 23
#define MS_DEPTH 24
#define MS_PIPELINE 25
#define MS_LIBRARY 26
#define MS_FUNCTION 27
#define MS_RENDERPASS 28
#define MS_TEXTUREDESC 29
#define MS_SAMPLERDESC 30
#define MS_DEPTHDESC 31
#define MS_PIPELINEDESC 32
#define MS_VERTEXDESC 33
#define MS_VERTEXATTR 34
#define MS_VERTEXLAYOUT 35
#define MS_COMMANDQUEUE 36
#define MS_COMMANDBUFFER 37
#define MS_ENCODER 38
#define MS_HEAP 39
#define MS_COMPILEOPTS 40

#define MS_FILTER_NEAREST 0
#define MS_FILTER_LINEAR 1
#define MS_MIP_NEAREST 0
#define MS_MIP_LINEAR 1
#define MS_WRAP_CLAMP 0
#define MS_WRAP_REPEAT 1
#define MS_WRAP_MIRROR 2
#define MS_WRAP_CLAMP_ZERO 3
#define MS_CULL_NONE 0
#define MS_CULL_FRONT 1
#define MS_CULL_BACK 2
#define MS_WINDING_CW 0
#define MS_WINDING_CCW 1
#define MS_BLEND_ZERO 0
#define MS_BLEND_ONE 1
#define MS_BLEND_SRC_ALPHA 2
#define MS_BLEND_ONE_MINUS_SRC_ALPHA 3
#define MS_BLEND_DST_ALPHA 4
#define MS_BLEND_ONE_MINUS_DST_ALPHA 5
#define MS_BLEND_SRC_COLOR 6
#define MS_BLEND_ONE_MINUS_SRC_COLOR 7
#define MS_BLEND_OP_ADD 0
#define MS_BLEND_OP_SUB 1
#define MS_BLEND_OP_REV_SUB 2
#define MS_BLEND_OP_MIN 3
#define MS_BLEND_OP_MAX 4
#define MS_STENCIL_NEVER 0
#define MS_STENCIL_LESS 1
#define MS_STENCIL_EQUAL 2
#define MS_STENCIL_LEQUAL 3
#define MS_STENCIL_GREATER 4
#define MS_STENCIL_NOTEQUAL 5
#define MS_STENCIL_GEQUAL 6
#define MS_STENCIL_ALWAYS 7
#define MS_STENCIL_KEEP 0
#define MS_STENCIL_ZERO 1
#define MS_STENCIL_REPLACE 2
#define MS_STENCIL_INCR 3
#define MS_STENCIL_DECR 4
#define MS_STENCIL_INVERT 5
#define MS_STENCIL_INCR_WRAP 6
#define MS_STENCIL_DECR_WRAP 7
#define MS_PRIM_POINT 0
#define MS_PRIM_LINE 1
#define MS_PRIM_LINE_STRIP 2
#define MS_PRIM_TRIANGLE 3
#define MS_PRIM_TRIANGLE_STRIP 4
#define MS_INDEX_UINT16 0
#define MS_INDEX_UINT32 1

typedef struct ms_object {
    void *object;
    int kind;
    int alive;
    unsigned int name;
    unsigned int pixel_format;
    unsigned int texture_type;
    unsigned int resource_options;
    unsigned int storage_mode;
    unsigned int usage;
    int width, height, depth;
    int mip_count;
    int sample_count;
    int array_length;
    unsigned int extra;
    float lod_min, lod_max;
    float max_anisotropy;
    unsigned int min_filter, mag_filter, mip_filter;
    unsigned int wrap_s, wrap_t, wrap_r;
    unsigned int compare;
    unsigned int load_action, store_action;
    float clear_red, clear_green, clear_blue, clear_alpha;
    float clear_depth;
    unsigned int clear_stencil;
    unsigned int depth_compare, depth_write;
    unsigned int front_write_mask, back_write_mask, front_read_mask, back_read_mask;
    unsigned int front_compare, back_compare;
    unsigned int front_fail, back_fail;
    unsigned int front_depth_fail, back_depth_fail;
    unsigned int front_pass, back_pass;
    unsigned int blend_enabled;
    unsigned int src_rgb, dst_rgb, src_alpha, dst_alpha;
    unsigned int rgb_op, alpha_op;
    unsigned int write_mask;
    unsigned int cull_mode;
    unsigned int winding;
    int scissor_x, scissor_y, scissor_w, scissor_h;
    float viewport[6];
    float depth_bias, slope_scale, clamp;
    float stencil_front_ref, stencil_back_ref;
    unsigned int topology;
    unsigned int stages;
    unsigned int vertex_function;
    unsigned int fragment_function;
    unsigned int vertex_descriptor;
    int color_attachment_count;
    unsigned int color_format[8];
    unsigned int depth_format;
    unsigned int stencil_format;
    size_t length;
    unsigned char *bytes;
    void *first;
    void *second;
    void *third;
    struct ms_object *next;
} ms_object;

static ms_object *ms_objects;

static ms_object *ms_find(void *object, int kind)
{
    for (ms_object *entry = ms_objects; entry; entry = entry->next)
        if (entry->object == object && entry->kind == kind) return entry;
    return NULL;
}

static ms_object *ms_get(void *object, int kind)
{
    ms_object *entry = ms_find(object, kind);
    if (entry) return entry;
    if (!object) return NULL;
    entry = (ms_object *)calloc(1, sizeof(*entry));
    if (!entry) return NULL;
    entry->object = object;
    entry->kind = kind;
    entry->alive = 1;
    entry->pixel_format = 1;
    entry->texture_type = 2;
    entry->mip_count = 1;
    entry->sample_count = 1;
    entry->array_length = 1;
    entry->lod_max = 1000.0f;
    entry->min_filter = MS_FILTER_NEAREST;
    entry->mag_filter = MS_FILTER_NEAREST;
    entry->mip_filter = MS_MIP_NEAREST;
    entry->wrap_s = MS_WRAP_CLAMP;
    entry->wrap_t = MS_WRAP_CLAMP;
    entry->wrap_r = MS_WRAP_CLAMP;
    entry->compare = MS_STENCIL_NEVER;
    entry->load_action = 2;
    entry->store_action = 1;
    entry->depth_compare = MS_STENCIL_LEQUAL;
    entry->depth_write = 1;
    entry->front_write_mask = 0xff;
    entry->back_write_mask = 0xff;
    entry->front_read_mask = 0xff;
    entry->back_read_mask = 0xff;
    entry->front_compare = MS_STENCIL_ALWAYS;
    entry->back_compare = MS_STENCIL_ALWAYS;
    entry->front_fail = MS_STENCIL_KEEP;
    entry->back_fail = MS_STENCIL_KEEP;
    entry->front_depth_fail = MS_STENCIL_KEEP;
    entry->back_depth_fail = MS_STENCIL_KEEP;
    entry->front_pass = MS_STENCIL_KEEP;
    entry->back_pass = MS_STENCIL_KEEP;
    entry->src_rgb = MS_BLEND_ONE;
    entry->dst_rgb = MS_BLEND_ZERO;
    entry->src_alpha = MS_BLEND_ONE;
    entry->dst_alpha = MS_BLEND_ZERO;
    entry->rgb_op = MS_BLEND_OP_ADD;
    entry->alpha_op = MS_BLEND_OP_ADD;
    entry->write_mask = 0x1111;
    entry->cull_mode = MS_CULL_NONE;
    entry->winding = MS_WINDING_CCW;
    entry->topology = MS_PRIM_TRIANGLE;
    entry->depth_format = 0;
    entry->stencil_format = 0;
    entry->next = ms_objects;
    ms_objects = entry;
    return entry;
}

static __attribute__((unused)) void ms_release_all(void)
{
    while (ms_objects) {
        ms_object *next = ms_objects->next;
        free(ms_objects->bytes);
        free(ms_objects);
        ms_objects = next;
    }
}

static __attribute__((unused)) void ms_set_u32(void *self, int kind, unsigned int *field, unsigned int value)
{
    ms_object *entry = ms_get(self, kind);
    if (entry) *field = value;
}

static __attribute__((unused)) void ms_set_float(void *self, int kind, float *field, float value)
{
    ms_object *entry = ms_get(self, kind);
    if (entry) *field = value;
}

static __attribute__((unused)) void ms_set_object(void *self, int kind, void **field, void *value)
{
    ms_object *entry = ms_get(self, kind);
    if (entry) *field = value;
}

static __attribute__((unused)) unsigned int ms_get_u32(void *self, int kind, unsigned int field)
{
    ms_object *entry = ms_find(self, kind);
    return entry ? (unsigned int)entry->depth : field;
}

static __attribute__((unused)) unsigned int mg_filter(int metal_filter, int linear, int nearest)
{
    return (metal_filter == 0) ? nearest : linear;
}

static unsigned int mg_wrap(int metal_wrap, unsigned int clamp, unsigned int repeat,
                            unsigned int mirror, unsigned int clamp_zero)
{
    switch (metal_wrap) {
    case 0: return clamp;
    case 1: return repeat;
    case 2: return mirror;
    case 3: return clamp_zero;
    default: return clamp;
    }
}

static unsigned int mg_compare(int metal_compare)
{
    switch (metal_compare) {
    case 0: return 0x0200;
    case 1: return 0x0201;
    case 2: return 0x0202;
    case 3: return 0x0203;
    case 4: return 0x0204;
    case 5: return 0x0205;
    case 6: return 0x0206;
    default: return 0x0207;
    }
}

static unsigned int mg_stencil_op(int metal_op)
{
    switch (metal_op) {
    case 0: return 0x1E00;
    case 1: return 0;
    case 2: return 0x1E01;
    case 3: return 0x1E02;
    case 4: return 0x1E03;
    case 5: return 0x150A;
    case 6: return 0x8507;
    case 7: return 0x8508;
    default: return 0x1E00;
    }
}

static __attribute__((unused)) unsigned int mg_blend_factor(int metal_factor)
{
    switch (metal_factor) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0x0302;
    case 3: return 0x0303;
    case 4: return 0x0304;
    case 5: return 0x0305;
    case 6: return 0x0300;
    case 7: return 0x0301;
    default: return 1;
    }
}

static __attribute__((unused)) unsigned int mg_blend_op(int metal_op)
{
    switch (metal_op) {
    case 0: return 0x8006;
    case 1: return 0x800A;
    case 2: return 0x800B;
    case 3: return 0x8007;
    case 4: return 0x8008;
    default: return 0x8006;
    }
}

static unsigned int mg_primitive(int metal_primitive)
{
    switch (metal_primitive) {
    case 0: return 0x0000;
    case 1: return 0x0001;
    case 2: return 0x0003;
    case 3: return 0x0004;
    case 4: return 0x0005;
    default: return 0x0004;
    }
}

static __attribute__((unused)) unsigned int ms_internal_format(unsigned int pixel_format)
{
    switch (pixel_format) {
    case 70: return 0x881A;
    case 125: return 0x8814;
    case 253: return 0x8C43;
    case 10: return 0x8229;
    case 30: return 0x8058;
    default: return 0x8058;
    }
}

static unsigned int ms_upload_format(unsigned int pixel_format)
{
    if (pixel_format == 10) return 0x1903;
    return 0x1908;
}

static unsigned int ms_upload_type(unsigned int pixel_format)
{
    if (pixel_format == 70) return 0x140B;
    if (pixel_format == 125) return 0x1406;
    return 0x1401;
}

#endif