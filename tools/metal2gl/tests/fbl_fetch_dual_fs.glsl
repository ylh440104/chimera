#version 310 es
precision highp float;
precision highp int;

layout(location = 0) out vec4 chm_frag_color;
struct M2 {
    vec4 f0;
};
struct M9 {
    vec4 f0;
    vec4 f1;
};
struct M13 {
    vec4 f0;
    vec4 f1;
};

layout(std430, binding = 2) buffer B2_vec4 { vec4 d2_vec4[]; };
layout(std430, binding = 3) buffer B3_vec4 { vec4 d3_vec4[]; };

M2 fbd_vertex(int a0) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        int i0 = a0 << 1;
        int i1 = i0 & 2;
        float i2 = float(i1);
        vec2 i3 = vec2(0.0, 0.0);
        i3[0] = i2;
        int i4 = a0 & 2;
        float i5 = float(i4);
        vec2 i6 = i3;
        i6[1] = i5;
        vec2 i7 = i6 * vec2(2.0, 2.0);
        vec2 i8 = i7 + vec2(-1.0, -1.0);
        vec4 i9 = vec4(i8[0], i8[1], 0.0, 0.0);
        vec4 i10 = vec4(i9[0], i9[1], vec4(0.0, 0.0, 0.0, 1.0)[2], vec4(0.0, 0.0, 0.0, 1.0)[3]);
        M2 i11 = M2(vec4(0.0, 0.0, 0.0, 0.0));
        i11.f0 = i10;
        return i11;
    }
    break;
    }
    return M2(vec4(0.0, 0.0, 0.0, 0.0));
}

M9 fbd_dual_half(vec4 a0, vec4 a1, int a2, int a3) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        float i0 = a0[1];
        int i1 = int(i0);
        int i2 = i1 << 6;
        float i3 = a0[0];
        int i4 = int(i3);
        int i5 = i2 + i4;
        float i6 = a1[3];
        bool i7 = i6 == 0.0;
        int i8 = i5 + 4096;
        int i9 = (i7) ? (i8) : (i5);
        int i10 = int(i9);
        vec4 i12 = d2_vec4[i10];
        vec4 i14 = d3_vec4[i10];
        M9 i15 = M9(vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0));
        i15.f0 = i12;
        M9 i16 = i15;
        i16.f1 = i14;
        return i16;
    }
    break;
    }
    return M9(vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0));
}

M13 fbd_dual_float(vec4 a0, vec4 a1, int a2, int a3) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        float i0 = a0[1];
        int i1 = int(i0);
        int i2 = i1 << 6;
        float i3 = a0[0];
        int i4 = int(i3);
        int i5 = i2 + i4;
        float i6 = a1[3];
        bool i7 = i6 == 0.0;
        int i8 = i5 + 4096;
        int i9 = (i7) ? (i8) : (i5);
        int i10 = int(i9);
        vec4 i12 = d2_vec4[i10];
        vec4 i14 = d3_vec4[i10];
        M13 i15 = M13(vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0));
        i15.f0 = i12;
        M13 i16 = i15;
        i16.f1 = i14;
        return i16;
    }
    break;
    }
    return M13(vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0));
}


void main() { fbd_dual_half (vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0), 0, 0); }
