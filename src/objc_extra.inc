
/* --- minimal ObjC runtime surface imported by UnityFramework --- */
static const char *class_get_name_impl(void *cls) { return class_name((chm_objc_class *)cls); }
static signed char class_is_meta_impl(void *cls)
{
    chm_class_ro *ro = ro_of((chm_objc_class *)cls);
    return ro && (ro->flags & 1u) ? 1 : 0;
}
static signed char object_is_class_impl(void *object)
{
    return object && class_name((chm_objc_class *)object) ? 1 : 0;
}
static void *object_set_class_impl(void *object, void *cls)
{
    if (object) *(void **)object = cls;
    return cls;
}
static const char *ivar_get_name_impl(void *ivar)
{
    chm_ivar *entry = (chm_ivar *)ivar;
    return entry ? entry->name : NULL;
}
static const char *sel_get_name_impl(void *sel) { return (const char *)sel; }
static const char *protocol_get_name_impl(void *protocol) { (void)protocol; return ""; }
static char *method_copy_return_type_impl(void *method)
{
    const char *types = method_types((objc_method *)method);
    char *out;
    size_t n = 0;
    if (!types) return NULL;
    while (types[n] && !(types[n] >= '0' && types[n] <= '9')) n++;
    if (!n) return NULL;
    out = malloc(n + 1);
    if (!out) return NULL;
    memcpy(out, types, n);
    out[n] = 0;
    return out;
}
static const char *property_get_name_impl(void *property)
{
    return property ? ((const char **)property)[0] : NULL;
}
static const char *property_get_attrs_impl(void *property)
{
    return property ? ((const char **)property)[1] : NULL;
}
static char *property_copy_attr_value_impl(void *property, const char *attribute)
{
    const char *attrs = property_get_attrs_impl(property);
    size_t want;
    if (!attrs || !attribute || !attribute[0]) return NULL;
    want = strlen(attribute);
    while ((attrs = strstr(attrs, attribute)) != NULL) {
        if ((attrs == property_get_attrs_impl(property) || attrs[-1] == ',') &&
            (attrs[want] == 0 || attrs[want] == ','))
            return strdup(attribute);
        attrs += want;
    }
    return NULL;
}
static void **property_copy_attr_list_impl(void *property, unsigned *count)
{
    (void)property;
    if (count) *count = 0;
    return NULL;
}
static void *objc_required_class_impl(const char *name)
{
    void *cls = chm_objc_session_get_class(g_active_session, name);
    return cls ? cls : chm_foundation_lookup_class(name);
}
static void **objc_class_names_for_image_impl(const void *header, unsigned *count)
{
    (void)header;
    if (count) *count = 0;
    return NULL;
}
static void *objc_allocate_pair_impl(const char *name, const char *superclass, size_t extra)
{
    (void)name; (void)superclass; (void)extra;
    return NULL;
}
static signed char objc_register_pair_impl(void *cls) { (void)cls; return 0; }
static signed char objc_initialize_pair_impl(const char *name, const char *superclass, void *cls, void *meta)
{
    (void)name; (void)superclass; (void)cls; (void)meta;
    return 0;
}
static signed char objc_read_pair_impl(void *cls, const void *data) { (void)cls; (void)data; return 0; }

static chm_ivar *ivar_in_class(chm_objc_class *cls, const char *name)
{
    int depth;
    for (depth = 0; cls && depth < 32; depth++, cls = cls->superclass) {
        chm_class_ro *ro = ro_of(cls);
        chm_ivar_list *list = ro ? (chm_ivar_list *)ro->ivars : NULL;
        size_t stride;
        uint32_t i;
        if (!list || list->count == 0 || list->count >= 4096) continue;
        stride = list->entsize & 0xfffcu;
        if (stride < sizeof(chm_ivar)) stride = sizeof(chm_ivar);
        for (i = 0; i < list->count; i++) {
            chm_ivar *ivar = (chm_ivar *)((char *)list + sizeof(*list) + (size_t)i * stride);
            if (ivar->name && name && strcmp(ivar->name, name) == 0) return ivar;
        }
    }
    return NULL;
}

static void *class_ivar_impl(void *cls, const char *name)
{
    return ivar_in_class((chm_objc_class *)cls, name);
}

static ptrdiff_t ivar_offset_impl(void *ivar)
{
    chm_ivar *entry = (chm_ivar *)ivar;
    if (!entry || !entry->offset) return 0;
    return (ptrdiff_t)*entry->offset;
}

static void *object_get_ivar_impl(void *object, void *ivar)
{
    ptrdiff_t offset;
    if (!object || !ivar) return NULL;
    offset = ivar_offset_impl(ivar);
    return *(void **)((char *)object + offset);
}

static void object_set_ivar_impl(void *object, void *ivar, void *value)
{
    ptrdiff_t offset;
    if (!object || !ivar) return;
    offset = ivar_offset_impl(ivar);
    *(void **)((char *)object + offset) = value;
}

static chm_ivar g_added_ivars[64];
static uint32_t g_added_offsets[64];
static char g_added_names[64][96];
static chm_objc_class *g_added_owner[64];
static int g_added_ivar_count;

static signed char class_add_ivar_impl(void *cls, const char *name, size_t size, unsigned char alignment,
                                       const char *types)
{
    chm_objc_class *c = (chm_objc_class *)cls;
    size_t base, align, offset;
    int i;
    if (!c || !name || g_added_ivar_count >= 64) return 0;
    if (ivar_in_class(c, name)) return 0;
    base = class_size(c);
    align = alignment ? ((size_t)1 << alignment) : 8;
    if (align < 1 || align > 64) align = 8;
    offset = (base + align - 1) & ~(align - 1);
    for (i = 0; i < g_class_size_count; i++) {
        if (g_class_sizes[i].cls == c) {
            g_class_sizes[i].size = offset + (size ? size : 8);
            break;
        }
    }
    if (i == g_class_size_count && g_class_size_count < (int)(sizeof(g_class_sizes) / sizeof(*g_class_sizes))) {
        g_class_sizes[g_class_size_count].cls = c;
        g_class_sizes[g_class_size_count].size = offset + (size ? size : 8);
        g_class_size_count++;
    }
    snprintf(g_added_names[g_added_ivar_count], sizeof(g_added_names[0]), "%s", name);
    g_added_offsets[g_added_ivar_count] = (uint32_t)offset;
    g_added_ivars[g_added_ivar_count].offset = &g_added_offsets[g_added_ivar_count];
    g_added_ivars[g_added_ivar_count].name = g_added_names[g_added_ivar_count];
    g_added_ivars[g_added_ivar_count].type = types ? types : "q";
    g_added_ivars[g_added_ivar_count].align = alignment;
    g_added_ivars[g_added_ivar_count].size = (uint32_t)(size ? size : 8);
    g_added_owner[g_added_ivar_count] = c;
    g_added_ivar_count++;
    return 1;
}

static void *class_copy_ivars_impl(void *cls, unsigned int *count)
{
    chm_objc_class *c = (chm_objc_class *)cls;
    void **out;
    unsigned total = 0;
    int depth;
    if (count) *count = 0;
    if (!c) return NULL;
    for (depth = 0; c && depth < 32; depth++, c = c->superclass) {
        chm_class_ro *ro = ro_of(c);
        chm_ivar_list *list = ro ? (chm_ivar_list *)ro->ivars : NULL;
        if (list && list->count < 4096) total += list->count;
    }
    for (int i = 0; i < g_added_ivar_count; i++) {
        if (g_added_owner[i] == c) total++;
    }
    out = calloc(total ? total : 1, sizeof(void *));
    if (!out) return NULL;
    total = 0;
    c = (chm_objc_class *)cls;
    for (depth = 0; c && depth < 32; depth++, c = c->superclass) {
        chm_class_ro *ro = ro_of(c);
        chm_ivar_list *list = ro ? (chm_ivar_list *)ro->ivars : NULL;
        size_t stride;
        uint32_t i;
        if (!list || list->count == 0 || list->count >= 4096) continue;
        stride = list->entsize & 0xfffcu;
        if (stride < sizeof(chm_ivar)) stride = sizeof(chm_ivar);
        for (i = 0; i < list->count; i++)
            out[total++] = (char *)list + sizeof(*list) + (size_t)i * stride;
    }
    if (!total) {
        for (int i = 0; i < g_added_ivar_count; i++)
            if (g_added_owner[i] == (chm_objc_class *)cls) out[total++] = &g_added_ivars[i];
    }
    if (count) *count = total;
    return out;
}

static char g_properties[128][96];
static int g_property_count;

static signed char class_add_property_impl(void *cls, const char *name, const void *attributes)
{
    (void)cls;
    (void)attributes;
    if (!name || g_property_count >= 128) return 0;
    snprintf(g_properties[g_property_count], sizeof(g_properties[0]), "%s", name);
    g_property_count++;
    return 1;
}

static void *class_copy_properties_impl(void *cls, unsigned int *count)
{
    (void)cls;
    if (count) *count = 0;
    return NULL;
}

static signed char class_add_protocol_impl(void *cls, void *protocol)
{
    (void)cls;
    return protocol ? 1 : 0;
}

static void *class_replace_method_impl(void *cls, void *selector, void *imp, const char *types)
{
    void *previous = instance_method((chm_objc_class *)cls, (const char *)selector);
    add_method((chm_objc_class *)cls, (const char *)selector, imp, types);
    return previous;
}

static void *method_set_imp_impl(void *method, void *imp)
{
    objc_method *entry = (objc_method *)method;
    void *previous;
    if (!entry) return NULL;
    previous = entry->imp;
    entry->imp = imp;
    return previous;
}

typedef struct {
    void *name;
    const char *types;
} chm_method_description;

static chm_method_description protocol_method_description(void *protocol, void *selector, signed char required,
                                                         signed char instance)
{
    chm_method_description empty;
    (void)protocol;
    (void)selector;
    (void)required;
    (void)instance;
    empty.name = NULL;
    empty.types = NULL;
    return empty;
}

static void *load_weak_impl(void **location)
{
    return location ? *location : NULL;
}

static void set_property_impl(void *self, void *cmd, void *value, unsigned char atomic, const char *copy)
{
    (void)self;
    (void)cmd;
    (void)atomic;
    (void)copy;
    (void)value;
}

static void exception_raise_impl(void *exception, void *klass, void *handler)
{
    (void)exception;
    (void)klass;
    (void)handler;
}

static void objc_terminate_impl(void)
{
}

static void *uncaught_handler_impl(void)
{
    return NULL;
}

static void *imp_from_block_impl(void *block)
{
    (void)block;
    return NULL;
}
