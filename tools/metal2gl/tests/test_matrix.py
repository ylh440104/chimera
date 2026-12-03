import os
import subprocess

BIN = "/tmp/m2g2/target/release/metal2gl"
E = "/tmp/m2v/crates/metal2vulkan-validation/fixtures/public/engine"
R = "/tmp/m2v/crates/metal2vulkan-validation/fixtures/public/reflection"
C = "/storage/emulated/0/Download/Apple/pojav-validation/corpus-ci"
OUT = "/tmp/fx"
os.makedirs(OUT, exist_ok=True)

CASES = [
    ("air_2_1_front_end", E + "/air_2_1_front_end.air", "", "vert"),
    ("fbl_fetch_dual", E + "/fbl_fetch_dual.air", "", "vert"),
    ("fbl_fetch_dual:fs", E + "/fbl_fetch_dual.air", "fbd_dual_half", "frag"),
    ("ob3_control_point", E + "/ob3_control_point.air", "", "vert"),
    ("ob3_index_buffer", E + "/ob3_index_buffer.air", "", "vert"),
    ("ob3_stage_input", E + "/ob3_stage_input.air", "", "vert"),
    ("ob3_texture_array", E + "/ob3_texture_array.air", "", "vert"),
    ("ob3_vertex_input", E + "/ob3_vertex_input.air", "", "vert"),
    ("texture_accesses", R + "/texture_accesses.air", "", "vert"),
    ("textured:vs", C + "/textured.metallib", "vs_main", "vert"),
    ("textured:fs", C + "/textured.metallib", "fs_main", "frag"),
    ("compute", C + "/compute.metallib", "", "comp"),
]

def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True)

ok = 0
rows = []
for name, path, entry, stage in CASES:
    dst = os.path.join(OUT, name.replace(":", "_") + ".glsl")
    cmd = [BIN, path, entry] if entry else [BIN, path]
    p = run(cmd)
    open(dst, "w").write(p.stdout)
    if not p.stdout.strip():
        rows.append((name, 0, "EMPTY", p.stderr.strip()[:150]))
        continue
    v = run(["glslangValidator", "-S", stage, dst])
    log = (v.stdout + v.stderr).strip()
    errs = [l for l in log.splitlines() if "ERROR" in l]
    if v.returncode == 0 and not errs:
        ok += 1
        rows.append((name, len(p.stdout), "PASS", ""))
    else:
        first = errs[0] if errs else (log.splitlines()[0] if log else "?")
        rows.append((name, len(p.stdout), "FAIL", first[:150]))

print("%d/%d" % (ok, len(CASES)))
for n, s, st, msg in rows:
    print("%-22s %7d %-5s %s" % (n, s, st, msg))