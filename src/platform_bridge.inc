typedef void (*chm_apollo_void_callback)(void);
typedef void (*chm_apollo_message_callback)(const char *, void *);
typedef void (*chm_apollo_result_callback)(void *, void *);
typedef void (*chm_apollo_struct_callback)(void *, const void *, void *);

typedef struct {
    chm_apollo_message_callback message;
    chm_apollo_void_callback command;
    chm_apollo_result_callback result;
    chm_apollo_struct_callback buffer;
    chm_apollo_struct_callback struct_result;
    chm_apollo_struct_callback struct_buffer;
    chm_apollo_void_callback void_result;
} chm_apollo_bridge;

static chm_apollo_bridge g_apollo;
static void *g_apollo_platform_objects[32];
static int g_apollo_platform_count;

static void chm_lbase_set_message_callback(void *callback)
{
    g_apollo.message = (chm_apollo_message_callback)callback;
}

static void chm_lbase_set_command_callback(void *callback)
{
    g_apollo.command = (chm_apollo_void_callback)callback;
}

static void chm_lbase_set_result_callback(void *callback)
{
    g_apollo.result = (chm_apollo_result_callback)callback;
}

static void chm_lbase_set_struct_callback(void *callback)
{
    g_apollo.struct_result = (chm_apollo_struct_callback)callback;
}

static void chm_lbase_set_struct_buffer_callback(void *callback)
{
    g_apollo.struct_buffer = (chm_apollo_struct_callback)callback;
}

static void chm_lbase_set_result_struct_callback(void *callback)
{
    g_apollo.buffer = (chm_apollo_struct_callback)callback;
}

static void chm_lbase_set_result_struct_buffer_callback(void *callback)
{
    g_apollo.buffer = (chm_apollo_struct_callback)callback;
}

static void chm_lbase_set_void_callback(void *callback)
{
    g_apollo.void_result = (chm_apollo_void_callback)callback;
}

static int chm_lbase_add_platform_object(void *object)
{
    if (!object) return -1;
    if (g_apollo_platform_count >= 32) return -1;
    g_apollo_platform_objects[g_apollo_platform_count++] = object;
    return 0;
}

static int chm_lbase_remove_platform_object(void *object)
{
    for (int i = 0; i < g_apollo_platform_count; i++) {
        if (g_apollo_platform_objects[i] != object) continue;
        g_apollo_platform_objects[i] = g_apollo_platform_objects[--g_apollo_platform_count];
        return 0;
    }
    return -1;
}

static int chm_leap_unavailable(void)
{
    return -1;
}

static int chm_leap_initialize(void *configuration)
{
    (void)configuration;
    return -1;
}

static int chm_leap_set_login_result(void *callback)
{
    (void)callback;
    return -1;
}

static int chm_plcrash_unsupported(void)
{
    return 1;
}

typedef struct chm_hash_entry {
    char *key;
    void *value;
    struct chm_hash_entry *next;
} chm_hash_entry;

typedef struct {
    unsigned buckets;
    chm_hash_entry **table;
} chm_hash_table;

static unsigned chm_hash_slot(const char *key, unsigned buckets)
{
    unsigned hash = 2166136261u;
    while (key && *key) {
        hash ^= (unsigned char)*key++;
        hash *= 16777619u;
    }
    return hash % buckets;
}

static chm_hash_table *chm_hash_create(unsigned buckets)
{
    chm_hash_table *table;
    if (!buckets) buckets = 64;
    if (buckets > (1u << 20)) buckets = 1u << 20;
    table = calloc(1, sizeof(*table));
    if (!table) return NULL;
    table->buckets = buckets;
    table->table = calloc(buckets, sizeof(*table->table));
    if (!table->table) {
        free(table);
        return NULL;
    }
    return table;
}

static void *chm_hash_search(chm_hash_table *table, const char *key, int action)
{
    unsigned slot;
    chm_hash_entry *entry;
    if (!table || !key) return NULL;
    slot = chm_hash_slot(key, table->buckets);
    for (entry = table->table[slot]; entry; entry = entry->next)
        if (!strcmp(entry->key, key)) return action == 0 ? entry->value : entry;
    if (action == 0) return NULL;
    entry = calloc(1, sizeof(*entry));
    if (!entry) return NULL;
    entry->key = strdup(key);
    if (!entry->key) {
        free(entry);
        return NULL;
    }
    entry->next = table->table[slot];
    table->table[slot] = entry;
    return entry;
}

static void chm_dyld_register_remove_image(void *callback)
{
    (void)callback;
}

static int chm_match_any_but_newline(void)
{
    return -1;
}

static int chm_codecvt_char_id;

extern int chm_plcrash_cfa_state_eval32(void) __asm__(
    "__ZN7plcrash5async15dwarf_cfa_stateIjiE12eval_programEP21plcrash_async_mobjectjjPNS0_28plcrash_async_dwarf_cie_infoEPNS0_16gnu_ehptr_readerIjEEPK23plcrash_async_byteordermlm");
extern int chm_plcrash_cfa_state_eval64(void) __asm__(
    "__ZN7plcrash5async15dwarf_cfa_stateIyxE12eval_programEP21plcrash_async_mobjectyyPNS0_28plcrash_async_dwarf_cie_infoEPNS0_16gnu_ehptr_readerIyEEPK23plcrash_async_byteordermlm");
extern int chm_plcrash_cie_init32(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_cie_info_initIjEE15plcrash_error_tPNS0_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS0_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_cie_init64(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_cie_info_initIyEE15plcrash_error_tPNS0_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS0_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_fde_init32(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIjEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb");
extern int chm_plcrash_fde_init64(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIyEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb");
extern int chm_plcrash_flurry_cfa_apply32(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIjiE11apply_stateEjPNS1_28plcrash_async_dwarf_cie_infoEPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteorderPS6_");
extern int chm_plcrash_flurry_cfa_apply64(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIyxE11apply_stateEjPNS1_28plcrash_async_dwarf_cie_infoEPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteorderPS6_");
extern int chm_plcrash_flurry_cfa_eval32(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIjiE12eval_programEP21plcrash_async_mobjectjjPNS1_28plcrash_async_dwarf_cie_infoEPNS1_16gnu_ehptr_readerIjEEPK29Flurryplcrash_async_byteordermlm");
extern int chm_plcrash_flurry_cfa_eval64(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIyxE12eval_programEP21plcrash_async_mobjectyyPNS1_28plcrash_async_dwarf_cie_infoEPNS1_16gnu_ehptr_readerIyEEPK29Flurryplcrash_async_byteordermlm");
extern int chm_plcrash_flurry_cie_init32(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_cie_info_initIjEE15plcrash_error_tPNS1_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteorderPNS1_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_flurry_cie_init64(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_cie_info_initIyEE15plcrash_error_tPNS1_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteorderPNS1_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_flurry_fde_init32(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_fde_info_initIjEE15plcrash_error_tPNS1_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb");
extern int chm_plcrash_flurry_fde_init64(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_fde_info_initIyEE15plcrash_error_tPNS1_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK29Flurryplcrash_async_byteordermb");
extern int chm_plcrash_flurry_expression_eval32(void) __asm__(
    "__ZN7plcrash6Flurry5async35plcrash_async_dwarf_expression_evalIjiEE15plcrash_error_tP21plcrash_async_mobjectjPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteordermlmPT_mSD_");
extern int chm_plcrash_flurry_expression_eval64(void) __asm__(
    "__ZN7plcrash6Flurry5async35plcrash_async_dwarf_expression_evalIyxEE15plcrash_error_tP21plcrash_async_mobjectjPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteordermlmPT_mSD_");

int chm_plcrash_cfa_state_eval32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_cfa_state_eval64(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_cie_init32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_cie_init64(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_fde_init32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_fde_init64(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_cfa_apply32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_cfa_apply64(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_cfa_eval32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_cfa_eval64(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_cie_init32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_cie_init64(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_fde_init32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_fde_init64(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_expression_eval32(void) { return chm_plcrash_unsupported(); }
int chm_plcrash_flurry_expression_eval64(void) { return chm_plcrash_unsupported(); }