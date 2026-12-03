#[path = "emit.rs"]
pub mod emit;
#[path = "types.rs"]
pub mod types;

use crate::emit::Emitter;
use metal2vulkan_air::abi::Stage;
use metal2vulkan_air::bitcode;
use metal2vulkan_air::budget::{Budget, Meter};
use metal2vulkan_air::container;
use metal2vulkan_air::ir::{Idx, Type};
use std::ffi::CString;
use std::os::raw::{c_char, c_int};

fn decode_all(bytes: &[u8]) -> Result<Vec<bitcode::Decoded>, String> {
    let library = container::parse(bytes).map_err(|e| format!("container: {:?}", e))?;
    let streams: Vec<Vec<u8>> = match &library {
        container::Library::Metallib(m) => m.functions.iter().map(|f| f.bitcode.to_vec()).collect(),
        container::Library::Module(m) => vec![m.bytes.to_vec()],
    };
    if streams.is_empty() {
        return Err("metallib has no functions".into());
    }
    let budget = Budget::default();
    let mut out = Vec::new();
    for stream in streams {
        let mut meter = Meter::new(&budget);
        match bitcode::decode(&stream, &mut meter) {
            Ok(decoded) => out.push(decoded),
            Err(e) => return Err(format!("bitcode: {:?}", e)),
        }
    }
    Ok(out)
}

fn summarize(bytes: &[u8]) -> String {
    match decode_all(bytes) {
        Err(e) => format!("decode failed: {}", e),
        Ok(modules) => {
            let mut out = format!("modules={}", modules.len());
            for decoded in modules.iter() {
                let m = &decoded.module;
                let v = decoded.abi.air_version;
                let head = match v {
                    Some(v) => format!("air {}.{}.{}", v.major, v.minor, v.patch),
                    None => "air unknown".to_string(),
                };
                out.push_str(&format!(" | {} entries={}", head, decoded.abi.entries.len()));
                for entry in decoded.abi.entries.iter() {
                    let name = m
                        .func(entry.func)
                        .and_then(|f| m.symbols().as_str(f.name))
                        .unwrap_or("?");
                    out.push_str(&format!(" {:?} {}", entry.stage, name));
                }
            }
            out
        }
    }
}

fn module_matches(decoded: &bitcode::Decoded, pick: &str) -> bool {
    let m = &decoded.module;
    for entry in decoded.abi.entries.iter() {
        if let Some(f) = m.func(entry.func) {
            if let Some(name) = m.symbols().as_str(f.name) {
                if name.eq_ignore_ascii_case(pick) {
                    return true;
                }
            }
        }
    }
    false
}

pub fn translate(bytes: &[u8], entry: Option<&str>, want: Option<&str>) -> Result<String, String> {
    let modules = decode_all(bytes)?;
    let pick = match (want, entry) {
        (Some(w), _) if !w.is_empty() => Some(w.to_string()),
        (_, Some(name)) if !name.is_empty() => Some(name.to_string()),
        _ => None,
    };
    let index = match &pick {
        Some(p) => modules
            .iter()
            .position(|d| module_matches(d, p))
            .ok_or_else(|| format!("no module exports entry {}", p))?,
        None => 0,
    };
    let decoded = &modules[index];
    let m = &decoded.module;
    let frag = match &pick {
        Some(p) => decoded.abi.entries.iter().any(|e| {
            let n = m
                .func(e.func)
                .and_then(|f| m.symbols().as_str(f.name))
                .unwrap_or("");
            n.eq_ignore_ascii_case(p) && matches!(e.stage, Stage::Fragment { .. })
        }),
        None => false,
    };
    let vert = match &pick {
        Some(p) => decoded.abi.entries.iter().any(|en| {
            let n = m
                .func(en.func)
                .and_then(|f| m.symbols().as_str(f.name))
                .unwrap_or("");
            n.eq_ignore_ascii_case(p) && matches!(en.stage, Stage::Vertex { .. })
        }),
        None => false,
    };
    let mut e = Emitter::new(m);
    e.frag = frag;
    e.vert = vert;
    e.entry = pick.clone().unwrap_or_default();
    let mut text = e.program();
    if let Some(w) = pick {
        let mut found = None;
        for id in m.parts().funcs.iter().map(|(id, _)| id) {
            let Some(f) = m.func(id) else { continue };
            let Some(Type::Function { params, ret, .. }) = m.types().get(f.ty) else { continue };
            let vec4_ret = matches!(m.types().get(*ret), Some(Type::Vector { len: 4, .. }));
            let name = m.symbols().as_str(f.name).unwrap_or("").to_string();
            if !w.eq_ignore_ascii_case(&name) && !w.eq_ignore_ascii_case(&format!("{:?}", f.name)) {
                continue;
            }
            let mut args = Vec::new();
            for p in params.iter() {
                let is_ptr = matches!(m.types().get(*p), Some(Type::Ptr { .. }));
                if (vert || frag) && !is_ptr {
                    continue;
                }
                match m.types().get(*p) {
                    Some(Type::Ptr { .. }) => args.push("0".to_string()),
                    Some(Type::Vector { len, .. }) => {
                        let parts: Vec<&str> = std::iter::repeat("0.0").take(*len as usize).collect();
                        args.push(format!("vec{}({})", len, parts.join(", ")));
                    }
                    Some(Type::Int(_)) => args.push("0".to_string()),
                    _ => args.push("0.0".to_string()),
                }
            }
            let call = format!("{} ({})", name.replace(['.', '-'], "_"), args.join(", "));
            if vert {
                let mut prelude = String::new();
                let mut main_body = String::new();
                match m.types().get(*ret) {
                    Some(Type::Struct { fields, .. }) => {
                        let fs = fields.to_vec();
                        let mut v = 0usize;
                        for (i, f) in fs.iter().enumerate() {
                            if !matches!(m.types().get(*f), Some(Type::Vector { .. })) {
                                continue;
                            }
                            let t = e.ty(*f);
                            prelude.push_str(&format!("out {} chm_v{};\n", t, v));
                            if i == 0 {
                                main_body.push_str(&format!("    gl_Position = o.f{};\n", i));
                            } else {
                                main_body.push_str(&format!("    chm_v{} = o.f{};\n", v, i));
                            }
                            v += 1;
                        }
                        main_body = format!("    M{} o = {};\n{}", ret.raw(), call, main_body);
                    }
                    _ => {
                        main_body = format!("    gl_Position = {};\n", call);
                    }
                }
                text.push_str(&prelude);
                text.push_str("\nvoid main() {\n");
                text.push_str(&main_body);
                text.push_str("}\n");
                found = Some(String::new());
            } else if frag {
                let stmt = if vec4_ret {
                    format!("chm_frag_color = {};", call)
                } else {
                    format!("{};", call)
                };
                found = Some(format!("\nvoid main() {{ {} }}\n", stmt));
            } else {
                found = Some(format!("\nvoid main() {{ {}; }}\n", call));
            }
            break;
        }
        if let Some(main) = found {
            text.push_str(&main);
        }
    }
    Ok(text)
}

unsafe fn emit(out: *mut *mut c_char, value: String) {
    if out.is_null() {
        return;
    }
    let text = CString::new(value.replace('\0', " ")).unwrap_or_else(|_| CString::new("").unwrap());
    *out = text.into_raw();
}

#[no_mangle]
pub unsafe extern "C" fn m2g_free(p: *mut c_char) {
    if !p.is_null() {
        drop(CString::from_raw(p));
    }
}

#[no_mangle]
pub unsafe extern "C" fn m2g_probe(bytes: *const u8, len: usize, out: *mut *mut c_char) -> c_int {
    if bytes.is_null() || len == 0 {
        emit(out, "empty metallib".into());
        return -1;
    }
    let slice = std::slice::from_raw_parts(bytes, len);
    emit(out, summarize(slice));
    0
}

#[no_mangle]
pub unsafe extern "C" fn m2g_translate(
    bytes: *const u8,
    len: usize,
    entry: *const c_char,
    want: *const c_char,
    out_glsl: *mut *mut c_char,
    out_err: *mut *mut c_char,
) -> c_int {
    if bytes.is_null() || len == 0 {
        emit(out_err, "empty metallib".into());
        return -1;
    }
    let slice = std::slice::from_raw_parts(bytes, len);
    let entry = if entry.is_null() {
        None
    } else {
        std::ffi::CStr::from_ptr(entry).to_str().ok()
    };
    let want = if want.is_null() {
        None
    } else {
        std::ffi::CStr::from_ptr(want).to_str().ok()
    };
    match translate(slice, entry, want) {
        Ok(glsl) => {
            emit(out_glsl, glsl);
            0
        }
        Err(e) => {
            emit(out_err, e);
            -2
        }
    }
}

#[no_mangle]
pub extern "C" fn m2g_version() -> c_int {
    1
}