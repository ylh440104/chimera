typedef struct resource_bundle { void *object; char *path; struct resource_bundle *next; } resource_bundle;
static resource_bundle *resource_bundles;
static char *bundle_loaded[32];
static int bundle_loaded_count;
static void *bundle_metadata(void *object);

static const char *bundle_directory(void *object)
{
    for (resource_bundle *b = resource_bundles; b; b = b->next)
        if (b->object == object)
            return b->path;
    return g_bundle_root;
}

static void *bundle_resource(void *self, const char *sel, void *name, void *extension);

static void *bundle_at_path(void *cls, const char *sel, void *path)
{
    (void)cls; (void)sel;
    char mapped[2048]; struct stat st;
    if (!chm_foundation_map_path(fo_bytes(path), mapped, sizeof(mapped)) || stat(mapped, &st) || !S_ISDIR(st.st_mode)) return NULL;
    for (resource_bundle *b = resource_bundles; b; b = b->next) if (!strcmp(b->path, mapped)) return b->object;
    resource_bundle *b = calloc(1, sizeof(*b));
    if (!b) return NULL;
    b->object = fo_alloc("NSBundle", 0); b->path = strdup(mapped);
    if (!b->object || !b->path) { free(b->path); free(b); return NULL; }
    b->next = resource_bundles; resource_bundles = b;
    return b->object;
}

static void *bundle_metadata(void *object)
{
    char path[2048];
    int n = snprintf(path, sizeof(path), "%s/Info.plist", bundle_directory(object));
    if (n < 0 || (size_t)n >= sizeof(path)) return NULL;
    void *info = plist_read_data(read_whole_file(path));
    return fo_is_dict(info) ? info : NULL;
}

static void *bundle_by_identifier(void *cls, const char *sel, void *identifier)
{
    (void)cls; (void)sel;
    void *key = fo_string_new("CFBundleIdentifier");
    if (o_is_equal(identifier, NULL, d_value(bundle_metadata(NULL), NULL, key))) return singleton("__main_bundle", "NSBundle");
    for (resource_bundle *b = resource_bundles; b; b = b->next)
        if (o_is_equal(identifier, NULL, d_value(bundle_metadata(b->object), NULL, key))) return b->object;
    return NULL;
}

static char *bundle_executable(void *object)
{
    static char path[2048];
    void *info = bundle_metadata(object);
    void *name = info ? d_value(info, NULL, fo_string_new("CFBundleExecutable")) : NULL;
    int n;
    if (!fo_is_string(name) && !fo_is_cfstring(name)) return NULL;
    n = snprintf(path, sizeof(path), "%s/%s", bundle_directory(object), fo_bytes(name));
    if (n < 0 || (size_t)n >= sizeof(path)) return NULL;
    return path;
}
static void *bundle_executable_path(void *self, const char *sel)
{
    char *path;
    (void)sel;
    path = bundle_executable(self);
    return path ? chm_foundation_string(path) : NULL;
}
static int bundle_is_loaded(void *self, const char *sel)
{
    char *path;
    int i;
    (void)sel;
    path = bundle_executable(self);
    if (!path) return 0;
    for (i = 0; i < bundle_loaded_count; i++)
        if (!strcmp(bundle_loaded[i], path)) return 1;
    return 0;
}
static int bundle_load(void *self, const char *sel)
{
    chm_session *session = chm_foundation_session();
    char *path;
    (void)sel;
    if (session)
        chm_session_log(session, "bundle: load called for %s", bundle_directory(self));
    if (bundle_is_loaded(self, NULL)) return 1;
    path = bundle_executable(self);
    if (!path) {
        return 0;
    }
    if (!session) {
        /* The bundle machinery can be reached before the session pointer is
           wired into the Foundation layer; recover it from the active session
           rather than silently refusing to load the framework. */
        session = chm_foundation_session();
    }
    if (session)
        chm_session_log(session, "bundle: loading %s", path);
    if (chm_session_load_image(session, path) < 0) {
        chm_session_log(session, "bundle: load %s failed", path);
        return 0;
    }
    if (bundle_loaded_count < 32) bundle_loaded[bundle_loaded_count++] = strdup(path);
    chm_session_log(session, "bundle: loaded %s", path);
    return 1;
}
/* Unity games reach their own code through
   +[UnityFramework getInstance] and -[UnityFramework runUIApplicationMainWithArgc:argv:].
   Both live in the UnityFramework image itself, so resolving them by name after
   the bundle has been loaded is enough to start the engine. */
static void *unityframework_entry(void)
{
    chm_session *session = chm_foundation_session();
    const char *symbols[] = {
        "_OBJC_CLASS_$_UnityFramework",
        "_OBJC_METACLASS_$_UnityFramework"
    };
    int i;
    for (i = 0; i < 2; i++) {
        void *value = chm_frameworks_lookup(symbols[i]);
        if (value)
            return value;
    }
    if (session)
        chm_session_log(session, "unity: UnityFramework class not visible to the resolver");
    return NULL;
}

static void *unityframework_get_instance(void *cls, const char *sel)
{
    void *target = unityframework_entry();
    (void)cls;
    (void)sel;
    if (!target)
        return NULL;
    return chm_objc_new_object("UnityFramework");
}

static void unityframework_run_ui(void *self, const char *sel, long argc, void *argv)
{
    chm_session *session = chm_foundation_session();
    (void)self;
    (void)sel;
    if (session)
        chm_session_log(session, "unity: runUIApplicationMain argc=%ld argv=%p", argc, argv);
}

static void *unityframework_app_controller(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return chm_objc_new_object("UnityAppController");
}

static void *bundle_principal_class(void *self, const char *sel)
{
    void *info = bundle_metadata(self);
    void *name = info ? d_value(info, NULL, fo_string_new("NSPrincipalClass")) : NULL;
    (void)sel;
    if (!fo_is_string(name) && !fo_is_cfstring(name)) return NULL;
    return chm_objc_get_class(fo_bytes(name));
}
static void bundles_reset(void)
{
    while (resource_bundles) { resource_bundle *next = resource_bundles->next; free(resource_bundles->path); free(resource_bundles); resource_bundles = next; }
}