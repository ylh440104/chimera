#include <metal_stdlib>
using namespace metal;

struct tri_out {
    float4 pos [[position]];
    float4 color;
};

vertex tri_out tri_vertex(uint vid [[vertex_id]], constant float2 *pts [[buffer(0)]])
{
    tri_out o;
    o.pos = float4(pts[vid], 0.0, 1.0);
    o.color = float4(1.0, 0.5, 0.2, 1.0);
    return o;
}

fragment float4 tri_fragment()
{
    return float4(0.2, 0.8, 0.4, 1.0);
}