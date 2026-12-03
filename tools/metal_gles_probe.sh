#!/bin/sh
set -eu
repo=${1:?usage: metal_gles_probe.sh <metal2vulkan-dir> <output-dir>}
out=${2:?usage: metal_gles_probe.sh <metal2vulkan-dir> <output-dir>}
cli="$repo/target/release/metal2vulkan"
profile="$repo/crates/metal2vulkan-validation/profiles/moltenvk-m3.json"
engine="$repo/crates/metal2vulkan-validation/fixtures/public/engine"
mkdir -p "$out"
run_air() {
    input=$1
    output=$2
    shift 2
    "$cli" "$input" "$out/$output.spv" --profile "$profile" "$@" >"$out/$output.compile.log" 2>&1
}
run_air "$engine/air_2_1_front_end.air" a21_blit --function a21_blit_vs --fragment a21_blit_fs
run_air "$engine/fbl_fetch_dual.air" fbl_fetch_dual
run_air "$engine/ob3_index_buffer.air" ob3_index_buffer
for stage in a21_blit.vert fbl_fetch_dual.vert ob3_index_buffer.vert; do
    spirv-cross "$out/$stage.spv" --es --version 300 >"$out/$stage.glsl" 2>"$out/$stage.cross.log" || :
done
glsl_count=0
for shader in "$out"/*.glsl; do
    test -s "$shader" || continue
    glslangValidator -S vert "$shader" >"$shader.validate.log" 2>&1 || {
        cat "$shader.validate.log"
        exit 1
    }
    glsl_count=$((glsl_count + 1))
done
test "$glsl_count" -ge 1
printf 'Metal AIR to GLES shader spike: %s GLSL ES vertex shaders validated\n' "$glsl_count"
