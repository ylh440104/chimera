#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chm.h"

typedef struct msl_buffer {
    char *text;
    size_t length;
    size_t capacity;
} msl_buffer;

static void msl_append(msl_buffer *buffer, const char *text, size_t length)
{
    if (buffer->length + length + 1 > buffer->capacity) {
        size_t capacity = buffer->capacity ? buffer->capacity * 2 : 4096;
        while (capacity < buffer->length + length + 1) capacity *= 2;
        char *grown = realloc(buffer->text, capacity);
        if (!grown) return;
        buffer->text = grown;
        buffer->capacity = capacity;
    }
    memcpy(buffer->text + buffer->length, text, length);
    buffer->length += length;
    buffer->text[buffer->length] = 0;
}

static void msl_puts(msl_buffer *buffer, const char *text)
{
    msl_append(buffer, text, strlen(text));
}

static void msl_printf(msl_buffer *buffer, const char *format, ...)
{
    char scratch[1024];
    va_list args;
    int written;
    va_start(args, format);
    written = vsnprintf(scratch, sizeof(scratch), format, args);
    va_end(args);
    if (written > 0) msl_append(buffer, scratch, (size_t)written < sizeof(scratch) ? (size_t)written : sizeof(scratch) - 1);
}

static int msl_identifier(unsigned char c)
{
    return isalnum(c) || c == '_';
}

static char *msl_strip_comments(const char *source, size_t length)
{
    char *output = malloc(length + 1);
    size_t out = 0;
    size_t i = 0;
    if (!output) return NULL;
    while (i < length) {
        if (source[i] == '/' && i + 1 < length && source[i + 1] == '/') {
            while (i < length && source[i] != '\n') i++;
            continue;
        }
        if (source[i] == '/' && i + 1 < length && source[i + 1] == '*') {
            i += 2;
            while (i + 1 < length && !(source[i] == '*' && source[i + 1] == '/')) i++;
            i += 2;
            continue;
        }
        output[out++] = source[i++];
    }
    output[out] = 0;
    return output;
}

static const char *msl_type_name(const char *name, char *scratch, size_t capacity)
{
    static const struct { const char *metal; const char *glsl; } types[] = {
        {"float2x2", "mat2"}, {"float3x3", "mat3"}, {"float4x4", "mat4"},
        {"half2x2", "mat2"}, {"half3x3", "mat3"}, {"half4x4", "mat4"},
        {"float2", "vec2"}, {"float3", "vec3"}, {"float4", "vec4"},
        {"half2", "vec2"}, {"half3", "vec3"}, {"half4", "vec4"},
        {"int2", "ivec2"}, {"int3", "ivec3"}, {"int4", "ivec4"},
        {"uint2", "uvec2"}, {"uint3", "uvec3"}, {"uint4", "uvec4"},
        {"half", "float"}, {"float", "float"},
        {"int", "int"}, {"uint", "uint"}, {"short", "int"}, {"ushort", "uint"},
        {"char", "int"}, {"uchar", "uint"}, {"bool", "bool"},
        {"texture2d<float>", "sampler2D"}, {"depth2d<float>", "sampler2DShadow"},
        {"sampler", "sampler"}, {"size_t", "uint"}, {"ptrdiff_t", "int"},
        {NULL, NULL}
    };
    for (int i = 0; types[i].metal; i++) {
        if (strcmp(types[i].metal, name)) continue;
        snprintf(scratch, capacity, "%s", types[i].glsl);
        return scratch;
    }
    snprintf(scratch, capacity, "%s", name);
    return scratch;
}

static int msl_keyword_translate(const char *word, char *out, size_t capacity)
{
    static const struct { const char *metal; const char *glsl; } keywords[] = {
        {"texture2d", "sampler2D"}, {"constexpr", "const"}, {"thread", ""},
        {"device", ""}, {"constant", ""}, {"threadgroup", "shared"},
        {"metal", ""}, {"namespace", ""}, {"using", ""},
        {NULL, NULL}
    };
    for (int i = 0; keywords[i].metal; i++) {
        if (strcmp(keywords[i].metal, word)) continue;
        snprintf(out, capacity, "%s", keywords[i].glsl);
        return 1;
    }
    return 0;
}

static void msl_translate_expression(msl_buffer *out, const char *text, size_t length)
{
    char word[128];
    size_t used = 0;
    size_t i = 0;
    while (i < length) {
        unsigned char c = (unsigned char)text[i];
        if (msl_identifier(c)) {
            used = 0;
            while (i < length && msl_identifier((unsigned char)text[i])) {
                if (used + 1 < sizeof(word)) word[used++] = text[i];
                i++;
            }
            word[used] = 0;
            char replacement[128];
            if (msl_keyword_translate(word, replacement, sizeof(replacement))) {
                if (replacement[0]) msl_puts(out, replacement);
                continue;
            }
            char type[128];
            msl_puts(out, msl_type_name(word, type, sizeof(type)));
            continue;
        }
        msl_append(out, text + i, 1);
        i++;
    }
}

static const char *msl_find_entry(const char *source, const char *name, int *is_vertex)
{
    size_t name_length = strlen(name);
    const char *cursor = source;
    while ((cursor = strstr(cursor, name)) != NULL) {
        const char *line_start = cursor;
        while (line_start > source && line_start[-1] != '\n') line_start--;
        const char *scan = line_start;
        const char *paren = strchr(cursor, '(');
        if (!paren) return NULL;
        int vertex = 0;
        int fragment = 0;
        for (const char *p = scan; p < cursor; p++) {
            if (!strncmp(p, "vertex", 6)) vertex = 1;
            if (!strncmp(p, "fragment", 8)) fragment = 1;
        }
        if ((vertex || fragment) && paren) {
            *is_vertex = vertex;
            return scan;
        }
        cursor += name_length;
    }
    return NULL;
}

static void msl_collect_stage_fields(msl_buffer *out, const char *source, const char *struct_name)
{
    const char *cursor = source;
    char header[256];
    snprintf(header, sizeof(header), "struct %s", struct_name);
    const char *body = strstr(cursor, header);
    if (!body) return;
    body = strchr(body, '{');
    if (!body) return;
    const char *end = strchr(body, '}');
    if (!end) return;
    const char *line = body + 1;
    while (line < end) {
        const char *line_end = strchr(line, ';');
        if (!line_end || line_end > end) break;
        char declaration[256];
        size_t length = (size_t)(line_end - line);
        if (length >= sizeof(declaration)) length = sizeof(declaration) - 1;
        memcpy(declaration, line, length);
        declaration[length] = 0;
        char *attribute = strstr(declaration, "[[attribute(");
        char *position = strstr(declaration, "[[position]]");
        char *type_end = declaration;
        while (*type_end && isspace((unsigned char)*type_end)) type_end++;
        const char *type_start = type_end;
        while (*type_end && (isalnum((unsigned char)*type_end) || *type_end == '_')) type_end++;
        char type[64];
        size_t type_length = (size_t)(type_end - type_start);
        if (type_length >= sizeof(type)) type_length = sizeof(type) - 1;
        memcpy(type, type_start, type_length);
        type[type_length] = 0;
        if (position) {
            msl_puts(out, "layout(location = 0) out vec4 chm_position;\n");
        } else if (attribute) {
            int location = atoi(attribute + strlen("[[attribute("));
            char glsl_type[64];
            msl_printf(out, "layout(location = %d) in %s chm_in_%d;\n", location,
                       msl_type_name(type, glsl_type, sizeof(glsl_type)), location);
        }
        line = line_end + 1;
    }
}

static void msl_emit_buffer(msl_buffer *out, const char *argument)
{
    char space[64] = {0};
    char type[128] = {0};
    char name[128] = {0};
    const char *scan = argument;
    while (*scan && isspace((unsigned char)*scan)) scan++;
    size_t i = 0;
    while (*scan && !isspace((unsigned char)*scan) && i + 1 < sizeof(space)) space[i++] = *scan++;
    space[i] = 0;
    while (*scan && isspace((unsigned char)*scan)) scan++;
    int address_space = !strcmp(space, "constant") || !strcmp(space, "device") ||
                        !strcmp(space, "thread") || !strcmp(space, "threadgroup");
    if (address_space) {
        i = 0;
        while (*scan && !isspace((unsigned char)*scan) && i + 1 < sizeof(type)) type[i++] = *scan++;
        type[i] = 0;
    } else {
        snprintf(type, sizeof(type), "%s", space);
    }
    while (*scan && (isspace((unsigned char)*scan) || *scan == '&' || *scan == '*')) scan++;
    i = 0;
    while (*scan && (isalnum((unsigned char)*scan) || *scan == '_') && i + 1 < sizeof(name)) name[i++] = *scan++;
    name[i] = 0;
    if (!type[0] || !name[0]) return;
    char glsl_type[64];
    msl_printf(out, "layout(std140) uniform chm_buffer { %s %s; };\n",
               msl_type_name(type, glsl_type, sizeof(glsl_type)), name);
}

static void msl_translate_buffer_arguments(msl_buffer *out, const char *signature)
{
    const char *open = strchr(signature, '(');
    const char *close = open ? strchr(open, ')') : NULL;
    if (!open || !close) return;
    const char *argument = open + 1;
    while (argument < close) {
        const char *comma = argument;
        while (comma < close && *comma != ',') comma++;
        char text[512];
        size_t length = (size_t)(comma - argument);
        if (length >= sizeof(text)) length = sizeof(text) - 1;
        memcpy(text, argument, length);
        text[length] = 0;
        if (strstr(text, "[[buffer(")) {
            char *attribute = strstr(text, "[[");
            if (attribute) *attribute = 0;
            msl_emit_buffer(out, text);
        }
        argument = comma + 1;
    }
}

static void msl_emit_stage_in(msl_buffer *out, const char *document, const char *signature)
{
    const char *attribute = strstr(signature, "[[stage_in]]");
    if (!attribute) return;
    const char *start = attribute;
    while (start > signature && start[-1] != '(' && start[-1] != ',') start--;
    while (start < attribute && isspace((unsigned char)*start)) start++;
    char type[128];
    size_t i = 0;
    while (start < attribute && *start && !isspace((unsigned char)*start) && i + 1 < sizeof(type)) type[i++] = *start++;
    type[i] = 0;
    if (!type[0]) return;
    msl_collect_stage_fields(out, document, type);
}

char *msl_translate(const char *source, size_t length, const char *entry, char **error)
{
    int is_vertex = 0;
    if (error) *error = NULL;
    if (!source || !length || !entry) {
        if (error) *error = strdup("invalid msl input");
        return NULL;
    }
    char *clean = msl_strip_comments(source, length);
    if (!clean) {
        if (error) *error = strdup("out of memory");
        return NULL;
    }
    if (!strstr(clean, "metal_stdlib") && !strstr(clean, "vertex ") && !strstr(clean, "fragment ")) {
        free(clean);
        if (error) *error = strdup("source does not look like metal shading language");
        return NULL;
    }
    const char *entry_line = msl_find_entry(clean, entry, &is_vertex);
    if (!entry_line) {
        free(clean);
        if (error) *error = strdup("entry function not found");
        return NULL;
    }
    const char *signature_end = strchr(entry_line, ')');
    if (!signature_end) {
        free(clean);
        if (error) *error = strdup("entry signature is malformed");
        return NULL;
    }
    signature_end++;
    msl_buffer out;
    memset(&out, 0, sizeof(out));
    msl_puts(&out, "#version 310 es\nprecision highp float;\nprecision highp int;\n");
    msl_translate_buffer_arguments(&out, entry_line);
    msl_emit_stage_in(&out, clean, entry_line);
    msl_puts(&out, "void main()\n{\n");
    const char *body = strchr(signature_end, '{');
    const char *body_end = body ? strrchr(body, '}') : NULL;
    if (!body || !body_end) {
        free(out.text);
        free(clean);
        if (error) *error = strdup("entry body not found");
        return NULL;
    }
    {
        msl_buffer translated;
        memset(&translated, 0, sizeof(translated));
        msl_translate_expression(&translated, body + 1, (size_t)(body_end - body - 1));
        if (translated.text) {
            msl_puts(&out, translated.text);
            free(translated.text);
        }
    }
    msl_puts(&out, "\n}\n");
    free(clean);
    if (!out.text) {
        if (error) *error = strdup("out of memory");
        return NULL;
    }
    return out.text;
}
