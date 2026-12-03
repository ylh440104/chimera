#version 310 es
precision highp float;
precision highp int;

struct M3 {
    vec4 f0;
    vec2 f1;
};


M3 vs_main(vec3 a0, vec2 a1) {
    int st = 0;
    int prev = 0;
    for (int guard = 0; guard < 4096; guard++) {
    if (st == 0) {
        vec4 i0 = vec4(a0[0], a0[1], a0[2], 0.0);
        vec4 i1 = i0;
        i1[3] = 1.0;
        M3 i2 = M3(vec4(0.0, 0.0, 0.0, 0.0), vec2(0.0, 0.0));
        i2.f0 = i1;
        M3 i3 = i2;
        i3.f1 = a1;
        return i3;
    }
    break;
    }
    return M3(vec4(0.0, 0.0, 0.0, 0.0), vec2(0.0, 0.0));
}


void main() { vs_main (vec3(0.0, 0.0, 0.0), vec2(0.0, 0.0)); }
