#include <metal_stdlib>
using namespace metal;

kernel void cs_main(device float4 *out [[buffer(0)]],
                    uint gid [[thread_position_in_grid]]) {
    out[gid] = float4(float(gid), 1.0, 2.0, 3.0);
}