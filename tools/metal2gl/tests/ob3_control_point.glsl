#version 310 es
precision highp float;
precision highp int;

struct M8 {
    int f0;
};

layout(std430, binding = 4) buffer B4_int { int d4_int[]; };

void ob3_control_point(int a0, int a1, vec3 a2, int a3, int a4) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        M8 i0 = M8(0);
        int i1 = i0.f0;
        int i2 = a3 << 2;
        int i3 = int(i2);
        d4_int[i3] = i1;
        M8 i6 = M8(1);
        int i7 = i6.f0;
        int i8 = i2 | 1;
        int i9 = int(i8);
        d4_int[i9] = i7;
        M8 i12 = M8(2);
        int i13 = i12.f0;
        int i14 = i2 | 2;
        int i15 = int(i14);
        d4_int[i15] = i13;
        int i18 = i2 | 3;
        int i19 = int(i18);
        d4_int[i19] = a1;
        return;
    }
    break;
    }
}

