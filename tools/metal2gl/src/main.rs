mod capi;
mod emit;
mod types;

use emit::Emitter;
use metal2vulkan_air::bitcode;
use metal2vulkan_air::budget::{Budget, Meter};
use metal2vulkan_air::container;
use metal2vulkan_air::ir::{Idx, Type};

fn main() {
    let path = std::env::args().nth(1).expect("air file");
    let bytes = std::fs::read(&path).expect("read");
    let library = container::parse(&bytes).expect("parse");
    let stream = match &library {
        container::Library::Metallib(m) => m.functions[0].bitcode.to_vec(),
        container::Library::Module(m) => m.bytes.to_vec(),
    };
    let budget = Budget::default();
    let mut meter = Meter::new(&budget);
    let decoded = bitcode::decode(&stream, &mut meter).expect("decode");
    let m = &decoded.module;
    let mut e = Emitter::new(m);
    let text = e.program();
    print!("{}", text);

    let want = std::env::var("M2G_MAIN").unwrap_or_default();
    if want.is_empty() {
        return;
    }
    for entry in decoded.abi.entries.iter() {
        let stage = format!("{:?}", entry.stage);
        if !stage.starts_with(&want) {
            continue;
        }
        let Some(f) = m.func(entry.func) else { continue };
        let Some(Type::Function { params, .. }) = m.types().get(f.ty) else { continue };
        let name = m
            .symbols()
            .as_str(f.name)
            .unwrap_or("fn")
            .replace(['.', '-'], "_");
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
        println!("void main() {{ {} ({}); }}", name, args.join(", "));
        break;
    }
}
