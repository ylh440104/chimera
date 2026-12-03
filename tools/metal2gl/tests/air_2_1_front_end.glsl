#version 310 es
precision highp float;
precision highp int;

struct M11 {
    vec4 f0;
    vec2 f1;
    float f2;
};

uniform sampler2D u_tex;
layout(std430, binding = 0) buffer B0_int { int d0_int[]; };
layout(std430, binding = 2) buffer B2_int { int d2_int[]; };

M11 a21_blit_vs(int a0) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        int i0 = a0 & 1;
        float i1 = float(i0);
        vec2 i2 = vec2(0.0, 0.0);
        i2[0] = i1;
        int i3 = a0 >> 1;
        int i4 = i3 & 1;
        float i5 = float(i4);
        vec2 i6 = i2;
        i6[1] = i5;
        int i7 = d0_int[0];
        bool i8 = i7 != 0;
        int i9 = d0_int[0];
        int i10 = i9 & 1;
        bool i11 = i10 != 0;
        bool i12 = (i8) ? (i11) : (false);
        float i13 = 1.0 - i5;
        vec2 i14 = i2;
        i14[1] = i13;
        vec2 i15 = (i12) ? (i14) : (i6);
        vec2 i16 = i6 * vec2(2.0, 2.0);
        vec2 i17 = i16 + vec2(-1.0, -1.0);
        vec4 i18 = vec4(i17[0], i17[1], 0.0, 0.0);
        vec4 i19 = vec4(i18[0], i18[1], vec4(0.0, 0.0, 0.0, 1.0)[2], vec4(0.0, 0.0, 0.0, 1.0)[3]);
        float i20 = float(a0);
        M11 i21 = M11(vec4(0.0, 0.0, 0.0, 0.0), vec2(0.0, 0.0), 0.0);
        i21.f0 = i19;
        M11 i22 = i21;
        i22.f1 = i15;
        M11 i23 = i22;
        i23.f2 = i20;
        return i23;
    }
    break;
    }
    return M11(vec4(0.0, 0.0, 0.0, 0.0), vec2(0.0, 0.0), 0.0);
}

vec4 a21_blit_fs(vec4 a0, vec2 a1, float a2, int a3, int a4, int a5) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        vec4 i0 = texture(u_tex, a1);
        vec4 i1 = texture(u_tex, a1);
        vec4 i2 = i1 + i0;
        vec4 i3 = texture(u_tex, a1);
        vec4 i4 = i2 + i3;
        vec2 i5 = vec2(a0[0], a0[1]);
        ivec2 i6 = ivec2(i5);
        vec4 i7 = texelFetch(u_tex, ivec2(i6), 0);
        vec4 i8 = vec4(i7[0], i7[0], i7[0], i7[0]);
        vec4 i9 = i4 + i8;
        int i10 = d0_int[0];
        bool i11 = i10 != 0;
        int i12 = d0_int[0];
        int i13 = i12 & 1;
        bool i14 = i13 != 0;
        bool i15 = (i11) ? (i14) : (false);
        vec4 i16 = vec4(0.0, 0.0, 0.0, 0.0);
        i16[0] = a2;
        vec4 i17 = vec4(i16[0], i16[0], i16[0], i16[0]);
        vec4 i18 = (i15) ? (vec4(1.0, 1.0, 1.0, 1.0)) : (i17);
        vec4 i19 = i18 * i9;
        return i19;
    }
    break;
    }
    return vec4(0.0, 0.0, 0.0, 0.0);
}

vec4 a21_alpha_fs(vec4 a0, vec2 a1, float a2, int a3, int a4, int a5) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        vec4 i0 = texture(u_tex, a1);
        vec4 i1 = texture(u_tex, a1);
        vec4 i2 = i1 + i0;
        vec2 i3 = vec2(a0[0], a0[1]);
        ivec2 i4 = ivec2(i3);
        vec4 i5 = texelFetch(u_tex, ivec2(i4), 0);
        vec4 i6 = i2 + i5;
        int i7 = d0_int[0];
        bool i8 = i7 != 0;
        int i9 = d0_int[0];
        int i10 = i9 & 1;
        bool i11 = i10 != 0;
        bool i12 = (i8) ? (i11) : (false);
        vec4 i13 = vec4(0.0, 0.0, 0.0, 0.0);
        i13[0] = a2;
        vec4 i14 = vec4(i13[0], i13[0], i13[0], i13[0]);
        vec4 i15 = (i12) ? (vec4(1.0, 1.0, 1.0, 1.0)) : (i14);
        vec4 i16 = i15 * i6;
        return i16;
    }
    break;
    }
    return vec4(0.0, 0.0, 0.0, 0.0);
}

void a21_mip(int a0, int a1, int a2, ivec2 a3) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        int i0 = int(a0);
        d2_int[0] = i0;
        int i2 = int(a0);
        d2_int[1] = i2;
        int i5 = int(a0);
        d2_int[2] = i5;
        ivec2 i8 = a3 << ivec2(1, 1);
        vec4 i9 = texelFetch(u_tex, ivec2(i8), 0);
        ivec2 i10 = i8 | ivec2(1, 0);
        vec4 i11 = texelFetch(u_tex, ivec2(i10), 0);
        vec4 i12 = i11 + i9;
        ivec2 i13 = i8 | ivec2(0, 1);
        vec4 i14 = texelFetch(u_tex, ivec2(i13), 0);
        vec4 i15 = i12 + i14;
        ivec2 i16 = i8 | ivec2(1, 1);
        vec4 i17 = texelFetch(u_tex, ivec2(i16), 0);
        vec4 i18 = i15 + i17;
        int i19 = d0_int[0];
        bool i20 = i19 != 0;
        int i21 = d0_int[0];
        int i22 = i21 & 1;
        bool i23 = i22 != 0;
        bool i24 = (i20) ? (i23) : (false);
        vec4 i25 = i18 * vec4(0.25, 0.25, 0.25, 0.25);
        vec4 i26 = (i24) ? (i25) : (i18);
        float i27 = float(a1);
        return;
    }
    break;
    }
}

void _GLOBAL__sub_I__() {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        int i0 = d0_int[0];
        d0_int[0] = i0;
        bool i2 = (0 != 0);
        int i3 = int(i2);
        d0_int[0] = i3;
        return;
    }
    break;
    }
}

