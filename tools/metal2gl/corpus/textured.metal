#include <metal_stdlib>
using namespace metal;

struct VIn {
    float3 position [[attribute(0)]];
    float2 uv       [[attribute(1)]];
};

struct VOut {
    float4 position [[position]];
    float2 uv;
};

vertex VOut vs_main(VIn in [[stage_in]]) {
    VOut out;
    out.position = float4(in.position, 1.0);
    out.uv = in.uv;
    return out;
}

fragment float4 fs_main(VOut in [[stage_in]],
                        texture2d<float> color [[texture(0)]],
                        sampler samp [[sampler(0)]]) {
    float4 texel = color.sample(samp, in.uv);
    return float4(texel.rgb, 1.0);
}