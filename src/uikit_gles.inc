#include <dlfcn.h>

typedef struct {
    void *display, *config, *context, *surface;
    void *window;
    int width, height;
    int ready;
} gles_state;

static gles_state gles;

typedef void *(*fn_eglGetDisplay)(void *);
typedef int (*fn_eglInitialize)(void *, int *, int *);
typedef int (*fn_eglChooseConfig)(void *, const int *, void **, int, int *);
typedef void *(*fn_eglCreateWindowSurface)(void *, void *, void *, const int *);
typedef void *(*fn_eglCreateContext)(void *, void *, void *, const int *);
typedef int (*fn_eglMakeCurrent)(void *, void *, void *, void *);
typedef int (*fn_eglSwapBuffers)(void *, void *);
typedef int (*fn_eglDestroySurface)(void *, void *);
typedef int (*fn_eglDestroyContext)(void *, void *);
typedef int (*fn_eglGetError)(void);

static fn_eglGetDisplay p_get_display;
static fn_eglInitialize p_initialize;
static fn_eglChooseConfig p_choose_config;
static fn_eglCreateWindowSurface p_create_window_surface;
static fn_eglCreateContext p_create_context;
static fn_eglMakeCurrent p_make_current;
static fn_eglSwapBuffers p_swap_buffers;
static fn_eglDestroySurface p_destroy_surface;
static fn_eglDestroyContext p_destroy_context;
static fn_eglGetError p_get_error;

static int gles_symbols(void)
{
    if (p_get_display) return 1;
    void *library = dlopen("libEGL.so", RTLD_NOW | RTLD_GLOBAL);
    if (!library) return 0;
    p_get_display = (fn_eglGetDisplay)dlsym(library, "eglGetDisplay");
    p_initialize = (fn_eglInitialize)dlsym(library, "eglInitialize");
    p_choose_config = (fn_eglChooseConfig)dlsym(library, "eglChooseConfig");
    p_create_window_surface = (fn_eglCreateWindowSurface)dlsym(library, "eglCreateWindowSurface");
    p_create_context = (fn_eglCreateContext)dlsym(library, "eglCreateContext");
    p_make_current = (fn_eglMakeCurrent)dlsym(library, "eglMakeCurrent");
    p_swap_buffers = (fn_eglSwapBuffers)dlsym(library, "eglSwapBuffers");
    p_destroy_surface = (fn_eglDestroySurface)dlsym(library, "eglDestroySurface");
    p_destroy_context = (fn_eglDestroyContext)dlsym(library, "eglDestroyContext");
    p_get_error = (fn_eglGetError)dlsym(library, "eglGetError");
    return p_get_display && p_initialize && p_choose_config && p_create_window_surface &&
           p_create_context && p_make_current && p_swap_buffers;
}

void chm_gles_set_surface(void *window, int width, int height)
{
    gles.window = window;
    gles.width = width;
    gles.height = height;
    gles.ready = 0;
    gles.config = NULL;
    if (gles.window && gles.display) {
        const int attributes[] = {
            0x3040, 0x0004,
            0x3024, 8,
            0x3023, 8,
            0x3022, 8,
            0x3025, 8,
            0x3038
        };
        int count = 0;
        if (p_choose_config(gles.display, attributes, &gles.config, 1, &count) && count > 0 && gles.config) {
            const int context_attributes[] = {0x3098, 2, 0x3038};
            gles.context = p_create_context(gles.display, gles.config, NULL, context_attributes);
            if (gles.context)
                gles.surface = p_create_window_surface(gles.display, gles.config, gles.window, NULL);
            gles.ready = gles.context && gles.surface;
        }
        if (g_sess)
            chm_session_log(g_sess, "gles: surface %dx%d ready=%d", width, height, gles.ready);
    }
}

static void *gles_initialize_display(void)
{
    if (!gles_symbols()) return NULL;
    if (gles.display) return gles.display;
    gles.display = p_get_display((void *)0);
    if (!gles.display) return NULL;
    int major = 0, minor = 0;
    if (!p_initialize(gles.display, &major, &minor)) {
        gles.display = NULL;
        return NULL;
    }
    return gles.display;
}

static void *eagl_context_new(void *self, const char *sel, long api)
{
    (void)sel;
    (void)api;
    gles_initialize_display();
    launch_object *value = launch_record(self);
    if (value) value->integers[0] = 1;
    return self;
}

static void *eagl_current(void *cls, const char *sel)
{
    (void)cls;
    (void)sel;
    launch_object *value = launch_find(cls);
    (void)value;
    return chm_foundation_alloc_obj("EAGLContext", 0);
}

static signed char eagl_set_current(void *cls, const char *sel, void *context)
{
    (void)cls;
    (void)sel;
    if (!context || !gles.ready) return 0;
    if (!p_make_current(gles.display, gles.surface, gles.surface, gles.context)) {
        if (g_sess) chm_session_log(g_sess, "gles: make current failed %d", p_get_error ? p_get_error() : -1);
        return 0;
    }
    return 1;
}

static void *eagl_renderbuffer(void *self, const char *sel, unsigned long target, void *drawable)
{
    (void)self;
    (void)sel;
    (void)target;
    (void)drawable;
    if (!gles.width || !gles.height) return NULL;
    if (!chm_metal_drawable_ensure(gles.width, gles.height)) return NULL;
    chm_metal_drawable_bind();
    return (void *)self;
}

static signed char eagl_present(void *self, const char *sel, void *renderbuffer)
{
    (void)self;
    (void)sel;
    (void)renderbuffer;
    if (!gles.ready) return 0;
    p_swap_buffers(gles.display, gles.surface);
    return 1;
}

static void ca_eagl_drawable(void *self, const char *sel, void *properties)
{
    (void)self;
    (void)sel;
    (void)properties;
}

static void *glk_view_new(void *self, const char *sel, ui_rect frame, void *context)
{
    (void)sel;
    ui_view *view = as_view(self);
    if (!view) return NULL;
    view->x = frame.x;
    view->y = frame.y;
    view->w = frame.w;
    view->h = frame.h;
    launch_object *value = launch_record(self);
    if (value) value->first = context;
    layout_dirty = 1;
    return self;
}

static void glk_view_display(void *self, const char *sel)
{
    (void)sel;
    launch_object *value = launch_find(self);
    void *delegate = value ? value->second : NULL;
    if (!delegate) return;
    ui_view *view = as_view(self);
    if (!view) return;
    void *draw = chm_objc_find_imp(delegate, "glkView:drawInRect:");
    if (!draw) return;
    void (*call)(void *, const char *, void *, ui_rect) = (void (*)(void *, const char *, void *, ui_rect))draw;
    call(delegate, "glkView:drawInRect:", self, (ui_rect){view->x, view->y, view->w, view->h});
}

static void glk_set_delegate(void *self, const char *sel, void *delegate)
{
    (void)sel;
    launch_object *value = launch_record(self);
    if (value) value->second = delegate;
}

static void *glk_delegate(void *self, const char *sel)
{
    (void)sel;
    launch_object *value = launch_find(self);
    return value ? value->second : NULL;
}

static void glk_set_enable_set_needs_display(void *self, const char *sel, signed char flag)
{
    (void)sel;
    launch_object *value = launch_record(self);
    if (value) value->integers[0] = flag ? 1 : 0;
}

static void glk_bind_drawable(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

static const chm_host_method gles_methods[] = {
    {"EAGLContext", "initWithAPI:", "@@:Q", eagl_context_new, 0},
    {"EAGLContext", "currentContext", "@@:", eagl_current, 1},
    {"EAGLContext", "setCurrentContext:", "c@:@", eagl_set_current, 1},
    {"EAGLContext", "renderbufferStorage:fromDrawable:", "@@:Q@", eagl_renderbuffer, 0},
    {"EAGLContext", "presentRenderbuffer:", "c@:Q", eagl_present, 0},
    {"CAEAGLLayer", "setDrawableProperties:", "v@:@", ca_eagl_drawable, 0},
    {"GLKView", "initWithFrame:context:", "@@:{CGRect={CGPoint=dd}{CGSize=dd}}@", glk_view_new, 0},
    {"GLKView", "display", "v@:", glk_view_display, 0},
    {"GLKView", "setDelegate:", "v@:@", glk_set_delegate, 0},
    {"GLKView", "delegate", "@@:", glk_delegate, 0},
    {"GLKView", "setEnableSetNeedsDisplay:", "v@:c", glk_set_enable_set_needs_display, 0},
    {"GLKView", "bindDrawable", "v@:", glk_bind_drawable, 0}
};