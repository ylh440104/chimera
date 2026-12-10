typedef struct {
    const char *symbol;
    const char *value;
    fo_string *object;
} foundation_constant;

static foundation_constant foundation_constants[] = {
    {"_NSFileModificationDate", "NSFileModificationDate", NULL},
    {"_NSFilePosixPermissions", "NSFilePosixPermissions", NULL},
    {"_NSFileSize", "NSFileSize", NULL},
    {"_NSFileType", "NSFileType", NULL},
    {"_NSCalendarIdentifierGregorian", "gregorian", NULL},
    {"_NSLocalizedDescriptionKey", "NSLocalizedDescription", NULL},
    {"_NSLocalizedFailureReasonErrorKey", "NSLocalizedFailureReason", NULL},
    {"_NSLocalizedRecoverySuggestionErrorKey", "NSLocalizedRecoverySuggestion", NULL},
    {"_NSUnderlyingErrorKey", "NSUnderlyingError", NULL},
    {"_NSURLErrorKey", "NSURL", NULL},
    {"_NSURLErrorDomain", "NSURLErrorDomain", NULL},
    {"_NSURLErrorFailingURLErrorKey", "NSErrorFailingURLKey", NULL},
    {"_NSURLErrorFailingURLStringErrorKey", "NSErrorFailingURLStringKey", NULL},
    {"_NSURLErrorFailingURLPeerTrustErrorKey", "NSURLErrorFailingURLPeerTrustErrorKey", NULL},
    {"_NSURLAuthenticationMethodServerTrust", "NSURLAuthenticationMethodServerTrust", NULL},
    {"_NSURLVolumeNameKey", "NSURLVolumeNameKey", NULL},
    {"_NSURLFileAllocatedSizeKey", "NSURLFileAllocatedSizeKey", NULL},
    {"_NSURLTotalFileAllocatedSizeKey", "NSURLTotalFileAllocatedSizeKey", NULL},
    {"_NSURLIsRegularFileKey", "NSURLIsRegularFileKey", NULL},
    {"_NSURLIsDirectoryKey", "NSURLIsDirectoryKey", NULL},
    {"_NSURLFileSizeKey", "NSURLFileSizeKey", NULL},
    {"_NSURLContentModificationDateKey", "NSURLContentModificationDateKey", NULL},
    {"_NSKeyValueChangeNewKey", "new", NULL},
    {"_NSGenericException", "NSGenericException", NULL},
    {"_NSInternalInconsistencyException", "NSInternalInconsistencyException", NULL},
    {"_NSPOSIXErrorDomain", "NSPOSIXErrorDomain", NULL},
    {"_NSXMLParserErrorDomain", "NSXMLParserErrorDomain", NULL},
    {"_NSStreamFileCurrentOffsetKey", "NSStreamFileCurrentOffsetKey", NULL},
    {"_NSStreamDataWrittenToMemoryStreamKey", "NSStreamDataWrittenToMemoryStreamKey", NULL},
    {"_NSDefaultRunLoopMode", "kCFRunLoopDefaultMode", NULL},
    {"_NSRunLoopCommonModes", "kCFRunLoopCommonModes", NULL},
    {"_kCFBundleExecutableKey", "CFBundleExecutable", NULL},
    {"_kCFBundleIdentifierKey", "CFBundleIdentifier", NULL},
    {"_kCFBundleVersionKey", "CFBundleVersion", NULL},
    {"_kUTTagClassMIMEType", "public.mime-type", NULL},
    {"_kUTTagClassFilenameExtension", "public.filename-extension", NULL},
    {"_UIApplicationDidReceiveMemoryWarningNotification", "UIApplicationDidReceiveMemoryWarningNotification", NULL},
    {"_UIApplicationDidEnterBackgroundNotification", "UIApplicationDidEnterBackgroundNotification", NULL},
    {"_UIApplicationWillEnterForegroundNotification", "UIApplicationWillEnterForegroundNotification", NULL},
    {"_NSProgressFileURLKey", "NSProgressFileURLKey", NULL},
    {"_NSProgressFileCompletedCountKey", "NSProgressFileCompletedCountKey", NULL},
    {"_NSProgressFileTotalCountKey", "NSProgressFileTotalCountKey", NULL},
    {"_NSProgressKindFile", "NSProgressKindFile", NULL},
    {"_NSProgressFileOperationKindKey", "NSProgressFileOperationKindKey", NULL},
    {"_NSProgressFileOperationKindDownloading", "NSProgressFileOperationKindDownloading", NULL},
    {"_NSFontAttributeName", "NSFont", NULL},
    {"_NSParagraphStyleAttributeName", "NSParagraphStyle", NULL},
    {"_UIFontTextStyleBody", "UICTFontTextStyleBody", NULL},
    {"_UIFontTextStyleFootnote", "UICTFontTextStyleFootnote", NULL}
};

typedef struct {
    foundation_constant entry;
    char symbol_text[96];
    char value_text[96];
} dynamic_constant;

#define CHM_MAX_DYNAMIC_CONSTANTS 2048
static dynamic_constant dynamic_constants[CHM_MAX_DYNAMIC_CONSTANTS];
static size_t dynamic_constant_count;

static int constant_symbol_candidate(const char *name)
{
    static const char *markers[] = {
        "Key", "Domain", "Notification", "Mode", "Type", "Name", "Style", "Attribute",
        "Extension", "Identifier", "Mime", "Trait", "Option", "Status", "State", "Format",
        "Source", "Level", "Control", "Category", "Action", "Event", "Class", "Error",
        "Value", "Default", "Const", "String", "Number", "Date", "URL", "Path", "Version"
    };
    static const char *prefixes[] = {
        "AV", "CT", "AS", "GC", "MK", "CL", "PH", "SF", "HK", "NE", "CN", "MP", "SC", "SK", "WK", "CM", "CV", "MT", "AU", "CA",
        "NS", "CF", "kCF", "UI", "CI", "GL", "EA", "CB", "AC", "AB", "MC", "NW", "PK", "QL", "SL"
    };
    /* Apple constants are capitalised after the leading underscore
       (_NSFoo, _kCFFoo, _AVFoo).  Functions such as _class_getName,
       _ivar_getName or _objc_allocateClassPair must never be turned into
       pseudo string constants: guests call them as code. */
    if (name[0] == 'k' && (name[1] == '_' || (name[1] >= 'A' && name[1] <= 'Z'))) return 1;
    {
        static const char *const verbs[] = {
            "Create", "Copy", "Get", "Set", "Make", "Release", "Retain", "Open",
            "Close", "Read", "Write", "Add", "Remove", "Equal", "Hash", "Compare",
            "Append", "Insert", "Replace", "Invalidate", "Schedule", "Cancel",
            "Perform", "Start", "Stop", "Run", "Call", "Load", "Save", "Send",
            NULL
        };
        int vi;
        for (vi = 0; verbs[vi]; vi++)
            if (strstr(name, verbs[vi]))
                return 0;
    }
    if (name[0] >= 'a' && name[0] <= 'z')
        return 0;
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(*prefixes); i++) {
        size_t length = strlen(prefixes[i]);
        if (strncmp(name, prefixes[i], length)) continue;
        if (name[length] >= 'A' && name[length] <= 'Z') return 1;
    }
    for (size_t i = 0; i < sizeof(markers) / sizeof(*markers); i++)
        if (strstr(name, markers[i])) return 1;
    return 0;
}

static foundation_constant *constant_slot(const char *symbol)
{
    size_t i;
    size_t len;
    foundation_constant *out;
    if (!symbol || symbol[0] != '_' || !symbol[1]) return NULL;
    for (i = 0; i < dynamic_constant_count; i++)
        if (!strcmp(dynamic_constants[i].entry.symbol, symbol)) return &dynamic_constants[i].entry;
    if (dynamic_constant_count >= CHM_MAX_DYNAMIC_CONSTANTS) return NULL;
    if (!constant_symbol_candidate(symbol + 1)) return NULL;
    len = strlen(symbol);
    if (len >= sizeof(dynamic_constants[0].symbol_text)) return NULL;
    dynamic_constant *slot = &dynamic_constants[dynamic_constant_count];
    memset(slot, 0, sizeof(*slot));
    snprintf(slot->symbol_text, sizeof(slot->symbol_text), "%s", symbol);
    snprintf(slot->value_text, sizeof(slot->value_text), "%s", symbol + 1);
    slot->entry.symbol = slot->symbol_text;
    slot->entry.value = slot->value_text;
    slot->entry.object = NULL;
    dynamic_constant_count++;
    out = &slot->entry;
    return out;
}

void *chm_foundation_constant(const char *symbol)
{
    static const int64_t unknown_transfer_size = -1;
    if (!strcmp(symbol, "_NSURLSessionTransferSizeUnknown")) return (void *)&unknown_transfer_size;
    if (!strcmp(symbol, "_kCFRunLoopCommonModes")) symbol = "_NSRunLoopCommonModes";
    for (size_t i = 0; i < sizeof(foundation_constants) / sizeof(*foundation_constants); i++) {
        foundation_constant *c = &foundation_constants[i];
        if (strcmp(symbol, c->symbol)) continue;
        if (!c->object) c->object = fo_string_new(c->value);
        return c->object ? &c->object : NULL;
    }
    {
        foundation_constant *slot = constant_slot(symbol);
        if (!slot) return NULL;
        if (!slot->object) slot->object = fo_string_new(slot->value);
        return slot->object ? &slot->object : NULL;
    }
}

static void constants_reset(void)
{
    for (size_t i = 0; i < sizeof(foundation_constants) / sizeof(*foundation_constants); i++) {
        fo_string *s = foundation_constants[i].object;
        if (!s) continue;
        free(s->bytes);
        free(s);
        foundation_constants[i].object = NULL;
    }
}
