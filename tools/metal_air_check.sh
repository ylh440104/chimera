#!/bin/sh
set -eu
repo=${1:?usage: metal_air_check.sh <metal2vulkan-dir> <out-dir>}
out=${2:?usage: metal_air_check.sh <metal2vulkan-dir> <out-dir>}
cli="$repo/target/release/metal2vulkan"
profile="$repo/crates/metal2vulkan-validation/profiles/moltenvk-m3.json"
engine="$repo/crates/metal2vulkan-validation/fixtures/public/engine"
mkdir -p "$out"
test -x "$cli"
test -f "$profile"
run_case() {
    name=$1
    input=$2
    shift 2
    "$cli" "$input" "$out/$name.spv" --profile "$profile" "$@" >"$out/$name.log" 2>&1
    grep -F 'verified: PASS' "$out/$name.log" >/dev/null
}
run_case fbl_fetch_dual "$engine/fbl_fetch_dual.air"
run_case ob3_index_buffer "$engine/ob3_index_buffer.air"
run_case ob3_texture_array "$engine/ob3_texture_array.air"
run_case a21_mip "$engine/air_2_1_front_end.air" --function a21_mip
run_case a21_blit "$engine/air_2_1_front_end.air" --function a21_blit_vs --fragment a21_blit_fs
count=0
for spv in "$out"/*.spv; do
    test -s "$spv"
    spirv-val --target-env vulkan1.2 "$spv"
    count=$((count + 1))
done
test "$count" -ge 6
printf 'metal air check: %d spirv modules passed\n' "$count"
