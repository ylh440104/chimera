#version 310 es
precision highp float;
precision highp int;

struct M18 {
    float f0;
};
struct M12 {
    ivec4 f0;
    int f1;
};

uniform sampler2D u_tex;
layout(std430, binding = 2) buffer B2_int { int d2_int[]; };
layout(std430, binding = 0) buffer B0_M18 { M18 d0_M18[]; };
layout(std430, binding = 3) buffer B3_int { int d3_int[]; };
layout(std430, binding = 1) buffer B1_M18 { M18 d1_M18[]; };

void ob3_texture_array(int a0, int a1, int a2, int a3, int a4) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        int i0 = int(a4);
        int i2 = d2_int[i0];
        int i3 = int(i2);
        float i4 = float(a0);
        float i6 = d0_M18[i3].f0;
        float i7 = float(0);
        M12 i8 = M12(ivec4(texelFetch(u_tex, ivec2(1), 0)), 0);
        ivec4 i9 = i8.f0;
        int i10 = i9[0];
        d3_int[i0] = i10;
        int i13 = a4 & 1;
        int i14 = int(i13);
        float i15 = float(a1);
        float i17 = d1_M18[i14].f0;
        M12 i18 = M12(ivec4(texelFetch(u_tex, ivec2(1), 0)), 0);
        ivec4 i19 = i18.f0;
        int i20 = i19[0];
        int i21 = a4 + 8;
        int i22 = int(i21);
        d3_int[i22] = i20;
        return;
    }
    break;
    }
}

