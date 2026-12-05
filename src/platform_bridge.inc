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

extern int chm_plcrash_cfa_state_eval32(void) __asm__(
    "__ZN7plcrash5async15dwarf_cfa_stateIjiE12eval_programEP21plcrash_async_mobjectjjPNS0_28plcrash_async_dwarf_cie_infoEPNS0_16gnu_ehptr_readerIjEEPK23plcrash_async_byteordermlm");
extern int chm_plcrash_cfa_state_eval64(void) __asm__(
    "__ZN7plcrash5async15dwarf_cfa_stateIyxE12eval_programEP21plcrash_async_mobjectyyPNS0_28plcrash_async_dwarf_cie_infoEPNS0_16gnu_ehptr_readerIyEEPK23plcrash_async_byteordermlm");
extern int chm_plcrash_cie_init32(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_cie_info_initIjEE15plcrash_error_tPNS0_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS0_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_cie_init64(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_cie_info_initIyEE15plcrash_error_tPNS0_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS0_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_fde_init32(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIjEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK23plcrash_async_byteordermb");
extern int chm_plcrash_fde_init64(void) __asm__(
    "__ZN7plcrash5async33plcrash_async_dwarf_fde_info_initIyEE15plcrash_error_tPNS0_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK23plcrash_async_byteordermb");
extern int chm_plcrash_flurry_cfa_apply32(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIjiE11apply_stateEjPNS1_28plcrash_async_dwarf_cie_infoEPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteorderPS6_");
extern int chm_plcrash_flurry_cfa_apply64(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIyxE11apply_stateEjPNS1_28plcrash_async_dwarf_cie_infoEPK26plcrash_async_thread_statePK29Flurryplcrash_async_byteorderPS6_");
extern int chm_plcrash_flurry_cfa_eval32(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIjiE12eval_programEP21plcrash_async_mobjectjjPNS1_28plcrash_async_dwarf_cie_infoEPNS1_16gnu_ehptr_readerIjEEPK29Flurryplcrash_async_byteordermlm");
extern int chm_plcrash_flurry_cfa_eval64(void) __asm__(
    "__ZN7plcrash6Flurry5async15dwarf_cfa_stateIyxE12eval_programEP21plcrash_async_mobjectyyPNS1_28plcrash_async_dwarf_cie_infoEPNS1_16gnu_ehptr_readerIyEEPK29Flurryplcrash_async_byteordermlm");
extern int chm_plcrash_flurry_cie_init32(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_cie_info_initIjEE15plcrash_error_tPNS1_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS1_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_flurry_cie_init64(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_cie_info_initIyEE15plcrash_error_tPNS1_28plcrash_async_dwarf_cie_infoEP21plcrash_async_mobjectPK23plcrash_async_byteorderPNS1_16gnu_ehptr_readerIT_EEm");
extern int chm_plcrash_flurry_fde_init32(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_fde_info_initIjEE15plcrash_error_tPNS1_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK23plcrash_async_byteordermb");
extern int chm_plcrash_flurry_fde_init64(void) __asm__(
    "__ZN7plcrash6Flurry5async33plcrash_async_dwarf_fde_info_initIyEE15plcrash_error_tPNS1_28plcrash_async_dwarf_fde_infoEP21plcrash_async_mobjectPK23plcrash_async_byteordermb");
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