#[path = "emit.rs"]
pub mod emit;
#[path = "types.rs"]
pub mod types;

use crate::emit::Emitter;
use metal2vulkan_air::bitcode;
use metal2vulkan_air::budget::{Budget, Meter};
use metal2vulkan_air::container;
use metal2vulkan_air::ir::{Idx, Type};
use std::ffi::CString;
use std::os::raw::{c_char, c_int};

fn decode(bytes: &[u8]) -> Result<bitcode::Decoded, String> {
    let library = container::parse(bytes).map_err(|e| format!("container: {:?}", e))?;
    let stream = match &library {
        container::Library::Metallib(m) => {
            if m.functions.is_empty() {
                return Err("metallib has no functions".into());
            }
            m.functions[0].bitcode.to_vec()
        }
        container::Library::Module(m) => m.bytes.to_vec(),
    };
    let budget = Budget::default();
    let mut meter = Meter::new(&budget);
    bitcode::decode(&stream, &mut meter).map_err(|e| format!("bitcode: {:?}", e))
}

fn summarize(bytes: &[u8]) -> String {
    match decode(bytes) {
        Err(e) => format!("decode failed: {}", e),
        Ok(decoded) => {
            let m = &decoded.module;
            let v = decoded.abi.air_version;
            let head = match v {
                Some(v) => format!("air {}.{}.{}", v.major, v.minor, v.patch),
                None => "air unknown".to_string(),
            };
            let mut out = format!("{} entries={}", head, decoded.abi.entries.len());
            for entry in decoded.abi.entries.iter() {
                let name = m
                    .func(entry.func)
                    .and_then(|f| m.symbols().as_str(f.name))
                    .unwrap_or("?");
                out.push_str(&format!(" | {:?} {}", entry.stage, name));
            }
            out
        }
    }
}

fn translate(bytes: &[u8], entry: Option<&str>, want: Option<&str>) -> Result<String, String> {
    let decoded = decode(bytes)?;
    let m = &decoded.module;
    let mut e = Emitter::new(m);
    let mut text = e.program();
    let pick = match (want, entry) {
        (Some(w), _) if !w.is_empty() => Some(w.to_string()),
        (_, Some(name)) if !name.is_empty() => Some(name.to_string()),
        _ => None,
    };
    if let Some(w) = pick {
        let mut found = None;
        for id in m.parts().funcs.iter().map(|(id, _)| id) {
            let Some(f) = m.func(id) else { continue };
            let Some(Type::Function { params, .. }) = m.types().get(f.ty) else { continue };
            let name = m.symbols().as_str(f.name).unwrap_or("").to_string();
            if !w.eq_ignore_ascii_case(&name) && !w.eq_ignore_ascii_case(&format!("{:?}", f.name)) {
                continue;
            }
            let mut args = Vec::new();
            for p in params.iter() {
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
            found = Some(format!(
                "\nvoid main() {{ {} ({}); }}\n",
                name.replace(['.', '-'], "_"),
                args.join(", ")
            ));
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