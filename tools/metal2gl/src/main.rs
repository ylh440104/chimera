mod capi;
mod emit;
mod types;

use capi::translate;

fn main() {
    let path = std::env::args().nth(1).expect("air file");
    let entry = std::env::args().nth(2);
    let bytes = std::fs::read(&path).expect("read");
    match translate(&bytes, entry.as_deref(), None) {
        Ok(text) => print!("{}", text),
        Err(e) => {
            eprintln!("error: {}", e);
            std::process::exit(1);
        }
    }
}