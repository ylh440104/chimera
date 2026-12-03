# metal2gl

Metal AIR -> GLSL ES 310. Container, bitcode, IR and ABI come from the reused
`metal2vulkan-air` front end. The GLSL emitter, the binding model and the C ABI
are written here.

## Verified

`python3 test_matrix.py` runs the whole battery: it requires a non-empty output
file and a clean `glslangValidator` run, so an empty shader cannot pass.

| corpus | entry | stage | GLSL bytes | validator |
|---|---|---|---|---|
| air_2_1_front_end | all | vert | 4813 | 0 errors |
| fbl_fetch_dual | vertex | vert | 2599 | 0 errors |
| fbl_fetch_dual | fbd_dual_half | frag | 2736 | 0 errors |
| ob3_control_point | all | vert | 819 | 0 errors |
| ob3_index_buffer | all | vert | 384 | 0 errors |
| ob3_stage_input | all | vert | 366 | 0 errors |
| ob3_texture_array | all | vert | 1249 | 0 errors |
| ob3_vertex_input | all | vert | 367 | 0 errors |
| texture_accesses | all | vert | 1663 | 0 errors |
| textured.metallib | vs_main | vert | 618 | 0 errors |
| textured.metallib | fs_main | frag | 613 | 0 errors |
| compute.metallib | kernel | comp | 448 | 0 errors |

`textured.metallib` and `compute.metallib` are compiled by `xcrun metal` on a
macOS runner (`.github/workflows/probe.yml`, job `metal2gl-corpus`), so the
sample path is checked against real Apple output, not only against synthetic
fixtures.

## What the emitter does

- One SSBO per AIR buffer argument, bound by argument index.
- Struct and array types are emitted as named structs (`M<type>`, `A<type>`).
- Buffer element type is chosen per buffer as the widest pointee seen, then the
  access chain is rebuilt from that element type. Provenance is resolved through
  `bitcast`/`getelementptr` chains instead of assuming the base is a parameter.
- Array pointees are collapsed to their element type and the array dimension is
  re-expressed as the declared unsized array, so `gep [0, i, 4]` becomes
  `d0_M18[i].f4`.
- Control flow becomes `st`/`prev` guarded blocks inside a bounded loop, so
  arbitrary CFG shapes are representable without recursion.
- Texture `sample`/`read` calls (`Callee::Air`) become `texture()`/`texelFetch()`
  with a generated `uniform sampler2D`, and the packed result struct is rebuilt
  with the correct component type.
- Fragment entries emit `layout(location = 0) out vec4 chm_frag_color;` and the
  generated `main` assigns the entry return value to it.

## Known limits

- `air.sample_texture_2d_array` layer argument is taken from argument order; no
  real corpus exercises it yet.
- `depth2d` sampling and `texture.write` are not emitted.
- `setVertexDescriptor:` in Chimera is still a no-op, so stage inputs are not
  bound from the descriptor yet.

## C ABI

```c
int  m2g_probe(const unsigned char *bytes, size_t len, char **summary);
int  m2g_translate(const unsigned char *bytes, size_t len,
                   const char *entry, const char *want,
                   char **glsl, char **error);
void m2g_free(char *text);
int  m2g_version(void);
```

`entry` selects the module by exported function name; `want` overrides it.
Modules are enumerated, so a metallib with separate vertex and fragment modules
yields the right one.
