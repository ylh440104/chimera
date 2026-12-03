#version 310 es
precision highp float;
precision highp int;


layout(std430, binding = 0) buffer B0_int { int d0_int[]; };

void ob3_index_buffer(int a0, int a1) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        int i0 = int(a1);
        int i1 = int(i0);
        d0_int[i1] = 1;
        return;
    }
    break;
    }
}

