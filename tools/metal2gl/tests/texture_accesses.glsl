#version 310 es
precision highp float;
precision highp int;

struct M17 {
    vec4 f0;
    int f1;
};

uniform sampler2D u_tex;
layout(std430, binding = 4) buffer B4_float { float d4_float[]; };

vec4 texture_accesses_vertex(int a0, int a1) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        float i0 = float(0);
        M17 i1 = M17(texelFetch(u_tex, ivec2(1), 0), 0);
        vec4 i2 = i1.f0;
        int i3 = a0 & 1;
        float i4 = float(i3);
        int i5 = a0 >> 1;
        float i6 = float(i5);
        vec4 i7 = vec4(0.0, 0.0, 0.0, 1.0);
        i7[0] = i4;
        vec4 i8 = i7;
        i8[1] = i6;
        vec4 i9 = vec4(i8[0], i8[1], i2[2], i8[3]);
        return i9;
    }
    break;
    }
    return vec4(0.0, 0.0, 0.0, 0.0);
}

vec4 texture_accesses_fragment(vec4 a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        vec2 i0 = vec2(a0[0], a0[1]);
        ivec2 i1 = ivec2(i0);
        float i2 = float(0);
        M17 i3 = M17(texelFetch(u_tex, ivec2(i1), 0), 0);
        vec4 i4 = i3.f0;
        M17 i5 = M17(vec4(0.0, 0.0, 0.0, 0.0), 0);
        vec4 i6 = i5.f0;
        vec4 i7 = i6 + i4;
        M17 i8 = M17(texture(u_tex, i0), 0);
        vec4 i9 = i8.f0;
        vec4 i10 = i7 + i9;
        float i11 = float(a2);
        float i12 = float(a3);
        float i14 = d4_float[0];
        float i15 = float(i14);
        float i17 = d4_float[1];
        float i18 = float(i17);
        return i10;
    }
    break;
    }
    return vec4(0.0, 0.0, 0.0, 0.0);
}

