#version 310 es
precision highp float;
precision highp int;


layout(std430, binding = 0) buffer B0_vec4 { vec4 d0_vec4[]; };

void cs_main(int a0, int a1) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        float i0 = float(a1);
        vec4 i1 = vec4(0.0, 1.0, 2.0, 3.0);
        i1[0] = i0;
        int i2 = int(a1);
        d0_vec4[i2] = i1;
        return;
    }
    break;
    }
}

