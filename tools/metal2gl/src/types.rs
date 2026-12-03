use metal2vulkan_air::ir::{Type, TypeId, TypeTable};
use std::collections::HashMap;
use std::fmt::Write;

pub struct TypeMap {
    pub structs: HashMap<u32, String>,
    pub decls: String,
}

impl TypeMap {
    pub fn new() -> Self {
        TypeMap { structs: HashMap::new(), decls: String::new() }
    }

    fn scalar(&self, t: &Type) -> Option<&'static str> {
        Some(match t {
            Type::Int(1) => "bool",
            Type::Int(8) | Type::Int(16) | Type::Int(32) => "int",
            Type::Int(64) => "int",
            Type::Half => "float",
            Type::Float => "float",
            Type::Double => "double",
            _ => return None,
        })
    }

    pub fn glsl(&mut self, t: &TypeTable, id: TypeId) -> Option<String> {
        if let Some(name) = self.structs.get(&id.raw()) {
            return Some(name.clone());
        }
        let ty = t.get(id)?.clone();
        if let Some(s) = self.scalar(&ty) {
            return Some(s.to_string());
        }
        match ty {
            Type::Vector { elem, len } => {
                let base = self.glsl(t, elem)?;
                if len == 1 {
                    return Some(base);
                }
                let prefix = match base.as_str() {
                    "bool" => "bvec",
                    "int" => "ivec",
                    "float" => "vec",
                    "float16_t" => "vec",
                    "double" => "dvec",
                    _ => return None,
                };
                Some(format!("{}{}", prefix, len))
            }
            Type::Struct { fields, .. } => {
                let label = format!("M{}", id.raw());
                self.structs.insert(id.raw(), label.clone());
                let mut body = String::new();
                for (n, f) in fields.iter().enumerate() {
                    let fty = self.glsl(t, *f).unwrap_or_else(|| "float".into());
                    let _ = writeln!(body, "    {} f{};", fty, n);
                }
                let _ = writeln!(self.decls, "struct {} {{\n{}}};", label, body);
                Some(label)
            }
            Type::Array { elem, len } => {
                let base = self.glsl(t, elem)?;
                let label = format!("A{}", id.raw());
                if !self.structs.contains_key(&id.raw()) {
                    self.structs.insert(id.raw(), label.clone());
                    let _ = writeln!(
                        self.decls,
                        "struct {} {{\n    {} a[{}];\n}};",
                        label, base, len
                    );
                }
                Some(label)
            }
            _ => None,
        }
    }
}
