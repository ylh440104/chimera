#include <regex.h>

typedef struct foundation_condition {
    void *object;
    pthread_mutex_t mutex;
    pthread_cond_t signal;
    struct foundation_condition *next;
} foundation_condition;

static foundation_condition *foundation_conditions;

static foundation_condition *condition_for(void *object, int create)
{
    for (foundation_condition *c = foundation_conditions; c; c = c->next) if (c->object == object) return c;
    if (!create) return NULL;
    foundation_condition *c = calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->object = object;
    pthread_mutex_init(&c->mutex, NULL);
    pthread_cond_init(&c->signal, NULL);
    c->next = foundation_conditions;
    foundation_conditions = c;
    return c;
}

static void condition_lock(void *self, const char *sel)
{
    foundation_condition *c = condition_for(self, 1);
    (void)sel;
    if (c) pthread_mutex_lock(&c->mutex);
}

static void condition_unlock(void *self, const char *sel)
{
    foundation_condition *c = condition_for(self, 0);
    (void)sel;
    if (c) pthread_mutex_unlock(&c->mutex);
}

static void condition_wait(void *self, const char *sel)
{
    foundation_condition *c = condition_for(self, 0);
    (void)sel;
    if (c) pthread_cond_wait(&c->signal, &c->mutex);
}

static void condition_broadcast(void *self, const char *sel)
{
    foundation_condition *c = condition_for(self, 0);
    (void)sel;
    if (c) pthread_cond_broadcast(&c->signal);
}

static void condition_signal(void *self, const char *sel)
{
    foundation_condition *c = condition_for(self, 0);
    (void)sel;
    if (c) pthread_cond_signal(&c->signal);
}

static void pool_drain(void *self, const char *sel)
{
    (void)self;
    (void)sel;
}

typedef struct foundation_operation {
    void *object;
    void *block;
    struct foundation_operation *next;
} foundation_operation;

static foundation_operation *foundation_operations;

static foundation_operation *operation_for(void *object, int create)
{
    for (foundation_operation *o = foundation_operations; o; o = o->next) if (o->object == object) return o;
    if (!create) return NULL;
    foundation_operation *o = calloc(1, sizeof(*o));
    if (!o) return NULL;
    o->object = object;
    o->next = foundation_operations;
    foundation_operations = o;
    return o;
}

static void *operation_init_with_block(void *self, const char *sel, void *block)
{
    foundation_operation *o;
    (void)sel;
    o = operation_for(self, 1);
    if (!o) return NULL;
    o->block = block;
    return self;
}

static void operation_main(void *self, const char *sel)
{
    foundation_operation *o = operation_for(self, 0);
    (void)sel;
    if (!o || !o->block) return;
    struct { void *isa; int flags, reserved; void (*invoke)(void *); } *b = o->block;
    if (b->invoke) b->invoke(o->block);
}

typedef struct foundation_regex {
    void *object;
    regex_t compiled;
    int valid;
    struct foundation_regex *next;
} foundation_regex;

typedef struct foundation_range {
    unsigned long location;
    unsigned long length;
} foundation_range;

static foundation_regex *foundation_regexes;

static foundation_regex *regex_for(void *object, int create)
{
    for (foundation_regex *r = foundation_regexes; r; r = r->next) if (r->object == object) return r;
    if (!create) return NULL;
    foundation_regex *r = calloc(1, sizeof(*r));
    if (!r) return NULL;
    r->object = object;
    r->next = foundation_regexes;
    foundation_regexes = r;
    return r;
}

static void *regular_expression_init(void *self, const char *sel, void *pattern, unsigned long options, void *error)
{
    foundation_regex *r = regex_for(self, 1);
    const char *text;
    (void)sel;
    (void)options;
    (void)error;
    if (!r || !pattern) return NULL;
    text = fo_bytes(pattern);
    if (!text) return NULL;
    r->valid = regcomp(&r->compiled, text, REG_EXTENDED) == 0;
    return self;
}

static unsigned long regular_expression_matches(void *self, const char *sel, void *string,
                                                unsigned long options, foundation_range range)
{
    foundation_regex *r = regex_for(self, 0);
    const char *text;
    size_t length;
    unsigned long count = 0;
    (void)sel;
    (void)options;
    if (!r || !r->valid || !string) return 0;
    text = fo_bytes(string);
    if (!text) return 0;
    length = strlen(text);
    if (range.location > length) return 0;
    if (range.length && range.location + range.length > length) length = range.location + range.length;
    const char *cursor = text + range.location;
    const char *limit = range.length ? text + range.location + range.length : text + length;
    while (cursor < limit) {
        regmatch_t match;
        if (regexec(&r->compiled, cursor, 1, &match, 0) != 0) break;
        count++;
        if (match.rm_eo <= match.rm_so) {
            cursor += 1;
            continue;
        }
        cursor += match.rm_eo;
    }
    return count;
}

static void *regular_expression_replace(void *self, const char *sel, void *string, unsigned long options,
                                        foundation_range range, void *template_string)
{
    foundation_regex *r = regex_for(self, 0);
    const char *text;
    const char *replacement;
    size_t capacity;
    char *output;
    size_t used = 0;
    const char *cursor;
    (void)sel;
    (void)options;
    if (!r || !r->valid || !string || !template_string) return NULL;
    text = fo_bytes(string);
    replacement = fo_bytes(template_string);
    if (!text || !replacement) return NULL;
    capacity = strlen(text) + strlen(replacement) + 64;
    output = malloc(capacity);
    if (!output) return NULL;
    for (size_t i = 0; i < range.location && text[i]; i++) output[used++] = text[i];
    cursor = text + range.location;
    const char *limit = range.length ? text + range.location + range.length : NULL;
    while ((!limit || cursor < limit) && *cursor) {
        regmatch_t match;
        if (regexec(&r->compiled, cursor, 1, &match, 0) != 0) break;
        if (match.rm_eo <= match.rm_so) {
            output[used++] = *cursor++;
            continue;
        }
        for (size_t i = 0; i < (size_t)match.rm_so; i++) output[used++] = cursor[i];
        size_t addition = strlen(replacement);
        if (used + addition + 2 > capacity) {
            capacity = (used + addition + 2) * 2;
            char *grown = realloc(output, capacity);
            if (!grown) {
                free(output);
                return NULL;
            }
            output = grown;
        }
        memcpy(output + used, replacement, addition);
        used += addition;
        cursor += match.rm_eo;
    }
    while (*cursor) output[used++] = *cursor++;
    output[used] = 0;
    void *result = fo_string_new(output);
    free(output);
    return result;
}

static void *cookie_storage_shared(void *cls, const char *sel)
{
    (void)cls;
    (void)sel;
    return singleton("__http_cookie_storage", "NSHTTPCookieStorage");
}

static void *cookie_storage_cookies(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return fo_array_new();
}

static void cookie_storage_set(void *self, const char *sel, void *cookie)
{
    (void)self;
    (void)sel;
    (void)cookie;
}

static void *metadata_query_results(void *self, const char *sel)
{
    (void)self;
    (void)sel;
    return fo_array_new();
}