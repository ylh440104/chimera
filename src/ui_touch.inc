typedef struct {
    void *isa;
    double x, y, px, py, timestamp;
    void *view;
    long phase;
    long tap;
    long ident;
} ui_touch_object;

typedef struct {
    void *isa;
    double timestamp;
    void *touches;
} ui_event_object;

static double ui_touch_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static ui_touch_object *ui_touch_new(double x, double y, double px, double py, void *view, long phase)
{
    ui_touch_object *t = chm_foundation_alloc_obj("UITouch", 0);
    if (!t) return NULL;
    t->x = x;
    t->y = y;
    t->px = px;
    t->py = py;
    t->timestamp = ui_touch_now();
    t->view = view;
    t->phase = phase;
    t->tap = 1;
    t->ident = 0;
    return t;
}

static ui_event_object *ui_event_new(void *touches)
{
    ui_event_object *e = chm_foundation_alloc_obj("UIEvent", 0);
    if (!e) return NULL;
    e->timestamp = ui_touch_now();
    e->touches = touches;
    return e;
}

static ui_point touch_location(void *self, const char *sel, void *view)
{
    ui_touch_object *t = self;
    (void)sel;
    (void)view;
    return (ui_point){t->x, t->y};
}

static ui_point touch_previous_location(void *self, const char *sel, void *view)
{
    ui_touch_object *t = self;
    (void)sel;
    (void)view;
    return (ui_point){t->px, t->py};
}

static void *touch_view(void *self, const char *sel)
{
    (void)sel;
    return ((ui_touch_object *)self)->view;
}

static double touch_timestamp(void *self, const char *sel)
{
    (void)sel;
    return ((ui_touch_object *)self)->timestamp;
}

static long touch_phase(void *self, const char *sel)
{
    (void)sel;
    return ((ui_touch_object *)self)->phase;
}

static long touch_tap_count(void *self, const char *sel)
{
    (void)sel;
    return ((ui_touch_object *)self)->tap;
}

static void *event_all_touches(void *self, const char *sel)
{
    (void)sel;
    return ((ui_event_object *)self)->touches;
}

static double event_timestamp(void *self, const char *sel)
{
    (void)sel;
    return ((ui_event_object *)self)->timestamp;
}

static void *event_touches_for_view(void *self, const char *sel, void *view)
{
    ui_event_object *e = self;
    void *set = e->touches;
    (void)sel;
    (void)view;
    return set;
}

static void *ui_touch_call0(void *self, const char *sel)
{
    void *imp = chm_objc_find_imp(self, sel);
    if (!imp) return NULL;
    return ((void *(*)(void *, const char *))imp)(self, sel);
}

static void ui_touch_forward(void *self, const char *sel, void *set, void *event)
{
    void *next = ui_touch_call0(self, "nextResponder");
    void *imp;
    if (!next) next = ui_touch_call0(self, "superview");
    if (!next) return;
    imp = chm_objc_find_imp(next, sel);
    if (!imp) {
        ui_touch_forward(next, sel, set, event);
        return;
    }
    ((void (*)(void *, const char *, void *, void *))imp)(next, sel, set, event);
}

static void touch_began(void *self, const char *sel, void *set, void *event)
{
    ui_touch_forward(self, sel, set, event);
}

static void touch_moved(void *self, const char *sel, void *set, void *event)
{
    ui_touch_forward(self, sel, set, event);
}

static void touch_ended(void *self, const char *sel, void *set, void *event)
{
    ui_touch_forward(self, sel, set, event);
}

static void touch_cancelled(void *self, const char *sel, void *set, void *event)
{
    ui_touch_forward(self, sel, set, event);
}

static void ui_touch_dispatch(ui_view *v, const char *sel, double x, double y, double px, double py, long phase)
{
    ui_touch_object *t;
    ui_event_object *e;
    void *array, *set, *imp;
    if (!v || !v->object || !sel) return;
    t = ui_touch_new(x, y, px, py, v->object, phase);
    if (!t) return;
    array = chm_objc_send0(chm_objc_get_class("NSMutableArray"), "array");
    if (array) chm_objc_send1(array, "addObject:", t);
    set = array ? chm_objc_send1(chm_objc_get_class("NSSet"), "setWithArray:", array) : NULL;
    e = ui_event_new(set);
    if (!e) return;
    imp = chm_objc_find_imp(v->object, sel);
    if (imp) {
        ((void (*)(void *, const char *, void *, void *))imp)(v->object, sel, set, e);
        return;
    }
    ui_touch_forward(v->object, sel, set, e);
}
