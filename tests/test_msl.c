#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/msl.c"

static int failures;

static void expect(const char *glsl, const char *needle, const char *label)
{
    if (!glsl) {
        printf("fail %s: no output\n", label);
        failures++;
        return;
    }
    if (!strstr(glsl, needle)) {
        printf("fail %s: missing <%s>\n", label, needle);
        failures++;
        return;
    }
    printf("ok %s\n", label);
}

int main(void)
{
    const char *vertex_source =
        "#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "struct VIn { float4 position [[attribute(0)]]; float2 uv [[attribute(1)]]; };\n"
        "vertex float4 vs_main(VIn in [[stage_in]])\n"
        "{\n"
        "    return float4(in.uv, 0.0, 1.0);\n"
        "}\n";
    char *error = NULL;
    char *glsl = msl_translate(vertex_source, strlen(vertex_source), "vs_main", &error);
    expect(glsl, "#version 310 es", "vertex version");
    expect(glsl, "layout(location = 0) in vec4 chm_in_0;", "vertex attribute 0");
    expect(glsl, "layout(location = 1) in vec2 chm_in_1;", "vertex attribute 1");
    expect(glsl, "return vec4(in.uv, 0.0, 1.0);", "vertex body types");
    free(glsl);
    free(error);

    error = NULL;
    const char *uniform_source =
        "#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "struct U { float4x4 mvp; };\n"
        "vertex float4 vs_uniform(uint vid [[vertex_id]], constant U &u [[buffer(0)]])\n"
        "{\n"
        "    return u.mvp[vid];\n"
        "}\n";
    glsl = msl_translate(uniform_source, strlen(uniform_source), "vs_uniform", &error);
    expect(glsl, "layout(std140) uniform chm_buffer_0 { U u; };", "buffer uniform");
    expect(glsl, "u.mvp", "buffer usage");
    free(glsl);
    free(error);

    error = NULL;
    const char *fragment_source =
        "#include <metal_stdlib>\n"
        "using namespace metal;\n"
        "fragment float4 fs_main()\n"
        "{\n"
        "    return float4(0.25, 0.5, 0.75, 1.0);\n"
        "}\n";
    glsl = msl_translate(fragment_source, strlen(fragment_source), "fs_main", &error);
    expect(glsl, "return vec4(0.25, 0.5, 0.75, 1.0);", "fragment body");
    free(glsl);
    free(error);

    error = NULL;
    glsl = msl_translate("not a shader", 12, "main", &error);
    if (glsl || !error) {
        printf("fail rejection\n");
        failures++;
    } else {
        printf("ok rejection\n");
    }
    free(glsl);
    free(error);

    if (failures) {
        printf("%d msl checks failed\n", failures);
        return 1;
    }
    printf("msl translation checks passed\n");
    return 0;
}