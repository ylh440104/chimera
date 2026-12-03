#version 310 es
precision highp float;
precision highp int;


layout(std430, binding = 1) buffer B1_int { int d1_int[]; };

void ob3_vertex_input(int a0, int a1, int a2) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        int i0 = int(a2);
        d1_int[i0] = a0;
        return;
    }
    break;
    }
}

