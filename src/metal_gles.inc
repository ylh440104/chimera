#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int mg_uint;
typedef int mg_int;
typedef float mg_float;
typedef char mg_bool;

#define MG_ARRAY_BUFFER 0x8892
#define MG_SHADER_STORAGE_BUFFER 0x90D2
#define MG_ELEMENT_ARRAY_BUFFER 0x8893
#define MG_STATIC_DRAW 0x88E4
#define MG_DYNAMIC_DRAW 0x88E8
#define MG_FLOAT 0x1406
#define MG_HALF_FLOAT 0x140B
#define MG_UNSIGNED_BYTE 0x1401
#define MG_UNSIGNED_SHORT 0x1403
#define MG_UNSIGNED_INT 0x1405
#define MG_BYTE 0x1400
#define MG_SHORT 0x1402
#define MG_INT 0x1404
#define MG_TRIANGLES 0x0004
#define MG_TRIANGLE_STRIP 0x0005
#define MG_LINES 0x0001
#define MG_LINE_STRIP 0x0003
#define MG_POINTS 0x0000
#define MG_COLOR_BUFFER_BIT 0x4000
#define MG_DEPTH_BUFFER_BIT 0x0100
#define MG_TEXTURE_2D 0x0DE1
#define MG_TEXTURE0 0x84C0
#define MG_RGBA 0x1908
#define MG_RGB 0x1907
#define MG_BGRA 0x80E1
#define MG_RGBA8 0x8058
#define MG_DEPTH_COMPONENT16 0x81A5
#define MG_DEPTH24_STENCIL8 0x88F0
#define MG_FRAMEBUFFER 0x8D40
#define MG_RENDERBUFFER 0x8D41
#define MG_COLOR_ATTACHMENT0 0x8CE0
#define MG_DEPTH_ATTACHMENT 0x8D00
#define MG_FRAMEBUFFER_COMPLETE 0x8CD5
#define MG_VERTEX_SHADER 0x8B31
#define MG_FRAGMENT_SHADER 0x8B30
#define MG_COMPILE_STATUS 0x8B81
#define MG_LINK_STATUS 0x8B82
#define MG_INFO_LOG_LENGTH 0x8B84
#define MG_LINEAR 0x2601
#define MG_NEAREST 0x2600
#define MG_CLAMP_TO_EDGE 0x812F
#define MG_TEXTURE_MIN_FILTER 0x2801
#define MG_TEXTURE_MAG_FILTER 0x2800
#define MG_TEXTURE_WRAP_S 0x2802
#define MG_TEXTURE_WRAP_T 0x2803
#define MG_UNPACK_ALIGNMENT 0x0CF5
#define MG_PACK_ALIGNMENT 0x0D05
#define MG_TEXTURE_2D_MULTISAMPLE 0x9100

typedef void (*mg_fn_clear)(mg_uint);
typedef void (*mg_fn_clear_color)(mg_float, mg_float, mg_float, mg_float);
typedef void (*mg_fn_enable)(mg_uint);
typedef void (*mg_fn_disable)(mg_uint);
typedef void (*mg_fn_gen_buffers)(mg_int, mg_uint *);
typedef void (*mg_fn_bind_buffer)(mg_uint, mg_uint);
typedef void (*mg_fn_buffer_data)(mg_uint, long, const void *, mg_uint);
typedef void (*mg_fn_buffer_sub_data)(mg_uint, long, long, const void *);
typedef void (*mg_fn_vertex_attrib_pointer)(mg_uint, mg_int, mg_uint, mg_bool, mg_int, const void *);
typedef void (*mg_fn_enable_vertex_attrib_array)(mg_uint);
typedef void (*mg_fn_draw_arrays)(mg_uint, mg_int, mg_int);
typedef void (*mg_fn_viewport)(mg_int, mg_int, mg_int, mg_int);
typedef void (*mg_fn_gen_textures)(mg_int, mg_uint *);
typedef void (*mg_fn_bind_texture)(mg_uint, mg_uint);
typedef void (*mg_fn_tex_image_2d)(mg_uint, mg_int, mg_int, mg_int, mg_int, mg_int, mg_uint, mg_uint, const void *);
typedef void (*mg_fn_tex_parameteri)(mg_uint, mg_uint, mg_int);
typedef void (*mg_fn_gen_framebuffers)(mg_int, mg_uint *);
typedef void (*mg_fn_bind_framebuffer)(mg_uint, mg_uint);
typedef void (*mg_fn_framebuffer_texture_2d)(mg_uint, mg_uint, mg_uint, mg_uint, mg_int);
typedef void (*mg_fn_draw_elements)(mg_uint, mg_int, mg_uint, const void *);
typedef void (*mg_fn_draw_arrays_instanced)(mg_uint, mg_int, mg_int, mg_int);
typedef void (*mg_fn_draw_elements_instanced)(mg_uint, mg_int, mg_uint, const void *, mg_int);
typedef void (*mg_fn_vertex_attrib_divisor)(mg_uint, mg_uint);
typedef void (*mg_fn_gen_vertex_arrays)(mg_int, mg_uint *);
typedef void (*mg_fn_bind_vertex_array)(mg_uint);
typedef void (*mg_fn_delete_vertex_arrays)(mg_int, const mg_uint *);
typedef void (*mg_fn_tex_sub_image_2d)(mg_uint, mg_int, mg_int, mg_int, mg_int, mg_int, mg_uint, mg_uint, const void *);
typedef void (*mg_fn_read_pixels)(mg_int, mg_int, mg_int, mg_int, mg_uint, mg_uint, void *);
typedef void (*mg_fn_blend_func_separate)(mg_uint, mg_uint, mg_uint, mg_uint);
typedef void (*mg_fn_blend_equation_separate)(mg_uint, mg_uint);
typedef void (*mg_fn_color_mask)(mg_bool, mg_bool, mg_bool, mg_bool);
typedef void (*mg_fn_depth_func)(mg_uint);
typedef void (*mg_fn_depth_mask)(mg_bool);
typedef void (*mg_fn_depth_range)(mg_float, mg_float);
typedef void (*mg_fn_cull_face)(mg_uint);
typedef void (*mg_fn_front_face)(mg_uint);
typedef void (*mg_fn_scissor)(mg_int, mg_int, mg_int, mg_int);
typedef void (*mg_fn_polygon_offset)(mg_float, mg_float);
typedef void (*mg_fn_stencil_func_separate)(mg_uint, mg_uint, mg_int, mg_uint);
typedef void (*mg_fn_stencil_mask_separate)(mg_uint, mg_uint);
typedef void (*mg_fn_stencil_op_separate)(mg_uint, mg_uint, mg_uint, mg_uint);
typedef void (*mg_fn_clear_depthf)(mg_float);
typedef void (*mg_fn_clear_stencil)(mg_int);
typedef void (*mg_fn_finish)(void);
typedef void (*mg_fn_flush)(void);
typedef mg_uint (*mg_fn_get_error)(void);
typedef void (*mg_fn_disable_vertex_attrib_array)(mg_uint);
typedef mg_uint (*mg_fn_check_framebuffer_status)(mg_uint);
typedef void (*mg_fn_gen_samplers)(mg_int, mg_uint *);
typedef void (*mg_fn_bind_sampler)(mg_uint, mg_uint);
typedef void (*mg_fn_sampler_parameteri)(mg_uint, mg_uint, mg_int);
typedef void (*mg_fn_delete_samplers)(mg_int, const mg_uint *);
typedef void (*mg_fn_generate_mipmap)(mg_uint);
typedef void (*mg_fn_copy_tex_sub_image_2d)(mg_uint, mg_int, mg_int, mg_int, mg_int, mg_int, mg_int, mg_int);
typedef void (*mg_fn_copy_tex_sub_image_3d)(mg_uint, mg_int, mg_int, mg_int, mg_int, mg_int, mg_int, mg_int, mg_int);
typedef void (*mg_fn_tex_image_3d)(mg_uint, mg_int, mg_int, mg_int, mg_int, mg_int, mg_int, mg_uint, mg_uint, const void *);
typedef void (*mg_fn_uniform_1i)(mg_int, mg_int);
typedef void (*mg_fn_blend_color)(mg_float, mg_float, mg_float, mg_float);
typedef void (*mg_fn_tex_storage_2d)(mg_uint, mg_int, mg_uint, mg_int, mg_int);
typedef void (*mg_fn_gen_renderbuffers)(mg_int, mg_uint *);
typedef void (*mg_fn_bind_renderbuffer)(mg_uint, mg_uint);
typedef void (*mg_fn_renderbuffer_storage)(mg_uint, mg_uint, mg_int, mg_int);
typedef mg_uint (*mg_fn_create_shader)(mg_uint);
typedef void (*mg_fn_shader_source)(mg_uint, mg_int, const char *const *, const mg_int *);
typedef void (*mg_fn_compile_shader)(mg_uint);
typedef void (*mg_fn_get_shader_iv)(mg_uint, mg_uint, mg_int *);
typedef void (*mg_fn_get_shader_info_log)(mg_uint, mg_int, mg_int *, char *);
typedef void (*mg_fn_delete_shader)(mg_uint);
typedef mg_uint (*mg_fn_create_program)(void);
typedef void (*mg_fn_attach_shader)(mg_uint, mg_uint);
typedef void (*mg_fn_link_program)(mg_uint);
typedef void (*mg_fn_get_program_iv)(mg_uint, mg_uint, mg_int *);
typedef void (*mg_fn_get_program_info_log)(mg_uint, mg_int, mg_int *, char *);
typedef void (*mg_fn_use_program)(mg_uint);
typedef mg_int (*mg_fn_get_attrib_location)(mg_uint, const char *);
typedef void (*mg_fn_pixel_storei)(mg_uint, mg_int);
typedef void (*mg_fn_framebuffer_renderbuffer)(mg_uint, mg_uint, mg_uint, mg_uint);
typedef void (*mg_fn_delete_buffers)(mg_int, const mg_uint *);
typedef void (*mg_fn_delete_textures)(mg_int, const mg_uint *);
typedef void (*mg_fn_delete_program)(mg_uint);
typedef void (*mg_fn_delete_framebuffers)(mg_int, const mg_uint *);
typedef void (*mg_fn_delete_renderbuffers)(mg_int, const mg_uint *);
typedef void (*mg_fn_active_texture)(mg_uint);
typedef void (*mg_fn_bind_buffer_base)(mg_uint, mg_uint, mg_uint);

typedef struct {
    mg_fn_clear clear;
    mg_fn_clear_color clear_color;
    mg_fn_enable enable;
    mg_fn_disable disable;
    mg_fn_gen_buffers gen_buffers;
    mg_fn_bind_buffer bind_buffer;
    mg_fn_bind_buffer_base bind_buffer_base;
    mg_fn_buffer_data buffer_data;
    mg_fn_buffer_sub_data buffer_sub_data;
    mg_fn_vertex_attrib_pointer vertex_attrib_pointer;
    mg_fn_enable_vertex_attrib_array enable_vertex_attrib_array;
    mg_fn_draw_arrays draw_arrays;
    mg_fn_viewport viewport;
    mg_fn_gen_textures gen_textures;
    mg_fn_bind_texture bind_texture;
    mg_fn_tex_image_2d tex_image_2d;
    mg_fn_tex_parameteri tex_parameteri;
    mg_fn_gen_framebuffers gen_framebuffers;
    mg_fn_bind_framebuffer bind_framebuffer;
    mg_fn_framebuffer_texture_2d framebuffer_texture_2d;
    mg_fn_check_framebuffer_status check_framebuffer_status;
    mg_fn_gen_renderbuffers gen_renderbuffers;
    mg_fn_bind_renderbuffer bind_renderbuffer;
    mg_fn_renderbuffer_storage renderbuffer_storage;
    mg_fn_create_shader create_shader;
    mg_fn_shader_source shader_source;
    mg_fn_compile_shader compile_shader;
    mg_fn_get_shader_iv get_shader_iv;
    mg_fn_get_shader_info_log get_shader_info_log;
    mg_fn_delete_shader delete_shader;
    mg_fn_create_program create_program;
    mg_fn_attach_shader attach_shader;
    mg_fn_link_program link_program;
    mg_fn_get_program_iv get_program_iv;
    mg_fn_get_program_info_log get_program_info_log;
    mg_fn_use_program use_program;
    mg_fn_get_attrib_location get_attrib_location;
    mg_fn_pixel_storei pixel_storei;
    mg_fn_active_texture active_texture;
    mg_fn_framebuffer_renderbuffer framebuffer_renderbuffer;
    mg_fn_delete_buffers delete_buffers;
    mg_fn_delete_textures delete_textures;
    mg_fn_delete_program delete_program;
    mg_fn_delete_framebuffers delete_framebuffers;
    mg_fn_delete_renderbuffers delete_renderbuffers;
    mg_fn_draw_elements draw_elements;
    mg_fn_draw_arrays_instanced draw_arrays_instanced;
    mg_fn_draw_elements_instanced draw_elements_instanced;
    mg_fn_vertex_attrib_divisor vertex_attrib_divisor;
    mg_fn_gen_vertex_arrays gen_vertex_arrays;
    mg_fn_bind_vertex_array bind_vertex_array;
    mg_fn_delete_vertex_arrays delete_vertex_arrays;
    mg_fn_tex_sub_image_2d tex_sub_image_2d;
    mg_fn_read_pixels read_pixels;
    mg_fn_blend_func_separate blend_func_separate;
    mg_fn_blend_equation_separate blend_equation_separate;
    mg_fn_color_mask color_mask;
    mg_fn_depth_func depth_func;
    mg_fn_depth_mask depth_mask;
    mg_fn_depth_range depth_range;
    mg_fn_cull_face cull_face;
    mg_fn_front_face front_face;
    mg_fn_scissor scissor;
    mg_fn_polygon_offset polygon_offset;
    mg_fn_stencil_func_separate stencil_func_separate;
    mg_fn_stencil_mask_separate stencil_mask_separate;
    mg_fn_stencil_op_separate stencil_op_separate;
    mg_fn_clear_depthf clear_depthf;
    mg_fn_clear_stencil clear_stencil;
    mg_fn_finish finish;
    mg_fn_flush flush;
    mg_fn_get_error get_error;
    mg_fn_disable_vertex_attrib_array disable_vertex_attrib_array;
    mg_fn_gen_samplers gen_samplers;
    mg_fn_bind_sampler bind_sampler;
    mg_fn_sampler_parameteri sampler_parameteri;
    mg_fn_delete_samplers delete_samplers;
    mg_fn_generate_mipmap generate_mipmap;
    mg_fn_copy_tex_sub_image_2d copy_tex_sub_image_2d;
    mg_fn_uniform_1i uniform_1i;
    mg_fn_blend_color blend_color;
    int ready;
} mg_gl;

static mg_gl mg;

static void *mg_library = NULL;

static void *mg_symbol(const char *name)
{
    void *symbol = mg_library ? dlsym(mg_library, name) : NULL;
    return symbol ? symbol : dlsym(RTLD_DEFAULT, name);
}

static int mg_gl_load(void)
{
    if (mg.ready) return 1;
    void *library = dlopen("libGLESv2.so", RTLD_NOW | RTLD_GLOBAL);
    if (!library) library = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_GLOBAL);
    if (!library) library = dlopen("libGLESv3.so", RTLD_NOW | RTLD_GLOBAL);
    if (!library) {
        if (g_sess) chm_session_log(g_sess, "metal: libGLESv2 unavailable, no GLES backend");
        return 0;
    }
    mg_library = library;
    mg.clear = (mg_fn_clear)mg_symbol("glClear");
    mg.clear_color = (mg_fn_clear_color)mg_symbol("glClearColor");
    mg.enable = (mg_fn_enable)mg_symbol("glEnable");
    mg.disable = (mg_fn_disable)mg_symbol("glDisable");
    mg.gen_buffers = (mg_fn_gen_buffers)mg_symbol("glGenBuffers");
    mg.bind_buffer = (mg_fn_bind_buffer)mg_symbol("glBindBuffer");
    mg.bind_buffer_base = (mg_fn_bind_buffer_base)mg_symbol("glBindBufferBase");
    mg.buffer_data = (mg_fn_buffer_data)mg_symbol("glBufferData");
    mg.buffer_sub_data = (mg_fn_buffer_sub_data)mg_symbol("glBufferSubData");
    mg.vertex_attrib_pointer = (mg_fn_vertex_attrib_pointer)mg_symbol("glVertexAttribPointer");
    mg.enable_vertex_attrib_array = (mg_fn_enable_vertex_attrib_array)mg_symbol("glEnableVertexAttribArray");
    mg.draw_arrays = (mg_fn_draw_arrays)mg_symbol("glDrawArrays");
    mg.viewport = (mg_fn_viewport)mg_symbol("glViewport");
    mg.gen_textures = (mg_fn_gen_textures)mg_symbol("glGenTextures");
    mg.bind_texture = (mg_fn_bind_texture)mg_symbol("glBindTexture");
    mg.tex_image_2d = (mg_fn_tex_image_2d)mg_symbol("glTexImage2D");
    mg.tex_parameteri = (mg_fn_tex_parameteri)mg_symbol("glTexParameteri");
    mg.gen_framebuffers = (mg_fn_gen_framebuffers)mg_symbol("glGenFramebuffers");
    mg.bind_framebuffer = (mg_fn_bind_framebuffer)mg_symbol("glBindFramebuffer");
    mg.framebuffer_texture_2d = (mg_fn_framebuffer_texture_2d)mg_symbol("glFramebufferTexture2D");
    mg.check_framebuffer_status = (mg_fn_check_framebuffer_status)mg_symbol("glCheckFramebufferStatus");
    mg.gen_renderbuffers = (mg_fn_gen_renderbuffers)mg_symbol("glGenRenderbuffers");
    mg.bind_renderbuffer = (mg_fn_bind_renderbuffer)mg_symbol("glBindRenderbuffer");
    mg.renderbuffer_storage = (mg_fn_renderbuffer_storage)mg_symbol("glRenderbufferStorage");
    mg.create_shader = (mg_fn_create_shader)mg_symbol("glCreateShader");
    mg.shader_source = (mg_fn_shader_source)mg_symbol("glShaderSource");
    mg.compile_shader = (mg_fn_compile_shader)mg_symbol("glCompileShader");
    mg.get_shader_iv = (mg_fn_get_shader_iv)mg_symbol("glGetShaderiv");
    mg.get_shader_info_log = (mg_fn_get_shader_info_log)mg_symbol("glGetShaderInfoLog");
    mg.delete_shader = (mg_fn_delete_shader)mg_symbol("glDeleteShader");
    mg.create_program = (mg_fn_create_program)mg_symbol("glCreateProgram");
    mg.attach_shader = (mg_fn_attach_shader)mg_symbol("glAttachShader");
    mg.link_program = (mg_fn_link_program)mg_symbol("glLinkProgram");
    mg.get_program_iv = (mg_fn_get_program_iv)mg_symbol("glGetProgramiv");
    mg.get_program_info_log = (mg_fn_get_program_info_log)mg_symbol("glGetProgramInfoLog");
    mg.use_program = (mg_fn_use_program)mg_symbol("glUseProgram");
    mg.get_attrib_location = (mg_fn_get_attrib_location)mg_symbol("glGetAttribLocation");
    mg.pixel_storei = (mg_fn_pixel_storei)mg_symbol("glPixelStorei");
    mg.active_texture = (mg_fn_active_texture)mg_symbol("glActiveTexture");
    mg.framebuffer_renderbuffer = (mg_fn_framebuffer_renderbuffer)mg_symbol("glFramebufferRenderbuffer");
    mg.delete_buffers = (mg_fn_delete_buffers)mg_symbol("glDeleteBuffers");
    mg.delete_textures = (mg_fn_delete_textures)mg_symbol("glDeleteTextures");
    mg.delete_program = (mg_fn_delete_program)mg_symbol("glDeleteProgram");
    mg.delete_framebuffers = (mg_fn_delete_framebuffers)mg_symbol("glDeleteFramebuffers");
    mg.delete_renderbuffers = (mg_fn_delete_renderbuffers)mg_symbol("glDeleteRenderbuffers");
    mg.draw_elements = (mg_fn_draw_elements)mg_symbol("glDrawElements");
    mg.draw_arrays_instanced = (mg_fn_draw_arrays_instanced)mg_symbol("glDrawArraysInstanced");
    mg.draw_elements_instanced = (mg_fn_draw_elements_instanced)mg_symbol("glDrawElementsInstanced");
    mg.vertex_attrib_divisor = (mg_fn_vertex_attrib_divisor)mg_symbol("glVertexAttribDivisor");
    mg.gen_vertex_arrays = (mg_fn_gen_vertex_arrays)mg_symbol("glGenVertexArrays");
    mg.bind_vertex_array = (mg_fn_bind_vertex_array)mg_symbol("glBindVertexArray");
    mg.delete_vertex_arrays = (mg_fn_delete_vertex_arrays)mg_symbol("glDeleteVertexArrays");
    mg.tex_sub_image_2d = (mg_fn_tex_sub_image_2d)mg_symbol("glTexSubImage2D");
    mg.read_pixels = (mg_fn_read_pixels)mg_symbol("glReadPixels");
    mg.blend_func_separate = (mg_fn_blend_func_separate)mg_symbol("glBlendFuncSeparate");
    mg.blend_equation_separate = (mg_fn_blend_equation_separate)mg_symbol("glBlendEquationSeparate");
    mg.color_mask = (mg_fn_color_mask)mg_symbol("glColorMask");
    mg.depth_func = (mg_fn_depth_func)mg_symbol("glDepthFunc");
    mg.depth_mask = (mg_fn_depth_mask)mg_symbol("glDepthMask");
    mg.depth_range = (mg_fn_depth_range)mg_symbol("glDepthRangef");
    mg.cull_face = (mg_fn_cull_face)mg_symbol("glCullFace");
    mg.front_face = (mg_fn_front_face)mg_symbol("glFrontFace");
    mg.scissor = (mg_fn_scissor)mg_symbol("glScissor");
    mg.polygon_offset = (mg_fn_polygon_offset)mg_symbol("glPolygonOffset");
    mg.stencil_func_separate = (mg_fn_stencil_func_separate)mg_symbol("glStencilFuncSeparate");
    mg.stencil_mask_separate = (mg_fn_stencil_mask_separate)mg_symbol("glStencilMaskSeparate");
    mg.stencil_op_separate = (mg_fn_stencil_op_separate)mg_symbol("glStencilOpSeparate");
    mg.clear_depthf = (mg_fn_clear_depthf)mg_symbol("glClearDepthf");
    mg.clear_stencil = (mg_fn_clear_stencil)mg_symbol("glClearStencil");
    mg.finish = (mg_fn_finish)mg_symbol("glFinish");
    mg.flush = (mg_fn_flush)mg_symbol("glFlush");
    mg.get_error = (mg_fn_get_error)mg_symbol("glGetError");
    mg.disable_vertex_attrib_array = (mg_fn_disable_vertex_attrib_array)mg_symbol("glDisableVertexAttribArray");
    mg.gen_samplers = (mg_fn_gen_samplers)mg_symbol("glGenSamplers");
    mg.bind_sampler = (mg_fn_bind_sampler)mg_symbol("glBindSampler");
    mg.sampler_parameteri = (mg_fn_sampler_parameteri)mg_symbol("glSamplerParameteri");
    mg.delete_samplers = (mg_fn_delete_samplers)mg_symbol("glDeleteSamplers");
    mg.generate_mipmap = (mg_fn_generate_mipmap)mg_symbol("glGenerateMipmap");
    mg.copy_tex_sub_image_2d = (mg_fn_copy_tex_sub_image_2d)mg_symbol("glCopyTexSubImage2D");
    mg.uniform_1i = (mg_fn_uniform_1i)mg_symbol("glUniform1i");
    mg.blend_color = (mg_fn_blend_color)mg_symbol("glBlendColor");
    mg.ready = mg.clear && mg.clear_color && mg.gen_buffers && mg.bind_buffer &&
               mg.buffer_data && mg.vertex_attrib_pointer && mg.draw_arrays &&
               mg.gen_textures && mg.viewport && mg.create_shader && mg.create_program;
    if (!mg.ready) {
        if (g_sess) {
            chm_session_log(g_sess, "metal: GLES entry points incomplete clear=%d clear_color=%d gen_buffers=%d bind_buffer=%d buffer_data=%d attrib=%d draw_arrays=%d gen_textures=%d viewport=%d create_shader=%d create_program=%d",
                            mg.clear != 0, mg.clear_color != 0, mg.gen_buffers != 0, mg.bind_buffer != 0,
                            mg.buffer_data != 0, mg.vertex_attrib_pointer != 0, mg.draw_arrays != 0,
                            mg.gen_textures != 0, mg.viewport != 0, mg.create_shader != 0, mg.create_program != 0);
        }
        return 0;
    }
    if (g_sess) chm_session_log(g_sess, "metal: GLES backend loaded");
    return 1;
}
