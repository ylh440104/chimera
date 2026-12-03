#[path = "../emit.rs"]
pub mod emit;
#[path = "../types.rs"]
pub mod types;

use metal2vulkan_air::bitcode;
use metal2vulkan_air::budget::{Budget, Meter};
use metal2vulkan_air::container;
use metal2vulkan_air::ir::Idx;

fn main() {
    let path = std::env::args().nth(1).expect("metallib");
    let want = std::env::args().nth(2).expect("entry");
    let bytes = std::fs::read(&path).expect("read");
    let library = container::parse(&bytes).expect("parse");
    let streams: Vec<Vec<u8>> = match &library {
        container::Library::Metallib(m) => m.functions.iter().map(|f| f.bitcode.to_vec()).collect(),
        container::Library::Module(m) => vec![m.bytes.to_vec()],
    };
    let budget = Budget::default();
    for stream in streams {
        let mut meter = Meter::new(&budget);
        let decoded = bitcode::decode(&stream, &mut meter).expect("decode");
        let m = &decoded.module;
        let mut hit = false;
        for entry in decoded.abi.entries.iter() {
            if let Some(f) = m.func(entry.func) {
                if let Some(n) = m.symbols().as_str(f.name) {
                    if n.eq_ignore_ascii_case(&want) { hit = true; }
                }
            }
        }
        if !hit { continue; }
        for (bid, _) in m.parts().funcs.iter() { let _ = bid; }
        for id in m.parts().funcs.iter().map(|(id, _)| id) {
            let Some(f) = m.func(id) else { continue };
            let Some(body) = &f.body else { continue };
            let name = m.symbols().as_str(f.name).unwrap_or("?").to_string();
            if !name.eq_ignore_ascii_case(&want) { continue; }
            println!("FUNC {} params:", name);
            for (blk, _) in body.blocks.iter() {
                for (iid, inst) in body.block_insts(blk) {
                    let text = format!("{:?}", inst.kind);
                    let cut: String = text.chars().take(220).collect();
                    println!("  i{} ty={} {}", iid.raw(), inst.ty.raw(), cut);
                }
            }
        }
        return;
    }
    println!("entry not found");
}
