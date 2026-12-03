#version 310 es
precision highp float;
precision highp int;

layout(location = 0) out vec4 chm_frag_color;
struct M10 {
    vec4 f0;
    int f1;
};

uniform sampler2D u_tex;

vec4 fs_main(vec4 a0, vec2 a1, int a2, int a3) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        M10 i0 = M10(texture(u_tex, a1), 0);
        vec4 i1 = i0.f0;
        vec4 i2 = i1;
        i2[3] = 1.0;
        return i2;
    }
    break;
    }
    return vec4(0.0, 0.0, 0.0, 0.0);
}


void main() { chm_frag_color = fs_main (vec4(0.0, 0.0, 0.0, 0.0), vec2(0.0, 0.0), 0, 0); }
