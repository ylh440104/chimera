use crate::types::TypeMap;
use metal2vulkan_air::ir::{
    BinOp, BlockId, Body, Callee, CastOp, Const, ConstId, FloatPredicate, Idx, InstId, InstKind,
    IntPredicate, Module, Type, TypeId, Value,
};
use std::collections::{BTreeSet, HashMap};
use std::fmt::Write;

pub struct Emitter<'a> {
    pub m: &'a Module,
    pub types: TypeMap,
    pub buffers: HashMap<u32, u32>,
    pub used: Vec<(u32, String)>,
    pub elem_of: HashMap<u32, TypeId>,
    pub samplers: bool,
    pub types_of: HashMap<u32, TypeId>,
    pub arg_types: Vec<TypeId>,
    pub places: HashMap<u32, (String, String, TypeId)>,
    pub buffer_types: HashMap<(u32, u32), String>,
    pub block_ids: HashMap<u32, u32>,
}

impl<'a> Emitter<'a> {
    pub fn new(m: &'a Module) -> Self {
        Emitter {
            m,
            types: TypeMap::new(),
            buffers: HashMap::new(),
            used: Vec::new(),
            elem_of: HashMap::new(),
            samplers: false,
            types_of: HashMap::new(),
            arg_types: Vec::new(),
            places: HashMap::new(),
            buffer_types: HashMap::new(),
            block_ids: HashMap::new(),
        }
    }

    fn ty(&mut self, id: TypeId) -> String {
        self.types.glsl(self.m.types(), id).unwrap_or_else(|| "float".into())
    }

    fn const_text(&self, id: ConstId) -> String {
        let Some(c) = self.m.consts().get(id) else { return "0".into() };
        match (&c.value, self.m.types().get(c.ty)) {
            (Const::Int(v), Some(Type::Int(w))) => {
                if *w == 1 {
                    return if *v != 0 { "true".into() } else { "false".into() };
                }
                format!("{}", *v as i64)
            }
            (Const::Float(v), Some(Type::Float)) | (Const::Float(v), Some(Type::Half)) => {
                float32(*v)
            }
            (Const::Float(v), Some(Type::Double)) => {
                let f = f64::from_bits(*v);
                if f.is_finite() { format!("{:?}", f) } else { "0.0".into() }
            }
            (Const::Aggregate(items), Some(Type::Vector { elem, len })) => {
                let parts: Vec<String> = items.iter().map(|c| self.const_text(*c)).collect();
                if parts.len() == 1 {
                    return parts[0].clone();
                }
                let ctor = match self.m.types().get(*elem) {
                    Some(Type::Int(1)) => "bvec",
                    Some(Type::Int(_)) => "ivec",
                    _ => "vec",
                };
                format!("{}{}({})", ctor, len, parts.join(", "))
            }
            (Const::Null, _) | (Const::Undef, _) | (Const::Poison, _) => {
                self.zero_value(c.ty)
            }
            _ => "0".into(),
        }
    }

    fn zero_value(&self, ty: TypeId) -> String {
        match self.m.types().get(ty) {
            Some(Type::Vector { elem, len }) => {
                let unit = match self.m.types().get(*elem) {
                    Some(Type::Int(_)) => "0",
                    _ => "0.0",
                };
                let parts: Vec<&str> = std::iter::repeat(unit).take(*len as usize).collect();
                format!("vec{}({})", len, parts.join(", "))
            }
            Some(Type::Struct { fields, .. }) => {
                let args: Vec<String> = fields.iter().map(|f| self.zero_value(*f)).collect();
                format!("M{}({})", ty.raw(), args.join(", "))
            }
            Some(Type::Int(_)) => "0".into(),
            _ => "0.0".into(),
        }
    }

    fn value(&self, v: &Value) -> String {
        match v {
            Value::Arg(i) => format!("a{}", i.raw()),
            Value::Inst(i) => format!("i{}", i.raw()),
            Value::Const(c) => self.const_text(*c),
        }
    }

    fn place_of(&self, v: &Value) -> (String, String, TypeId) {
        match v {
            Value::Arg(a) => {
                let buf = self.buffers.get(&a.raw()).copied().unwrap_or(0);
                (format!("d{}", buf), String::new(), TypeId::new(0))
            }
            Value::Inst(i) => self
                .places
                .get(&i.raw())
                .cloned()
                .unwrap_or((format!("d0"), String::new(), TypeId::new(0))),
            Value::Const(_) => (format!("d0"), String::new(), TypeId::new(0)),
        }
    }

    fn buffer_name(buf: u32, ty_text: &str) -> String {
        let clean: String = ty_text
            .chars()
            .map(|c| if c.is_ascii_alphanumeric() || c == '_' { c } else { '_' })
            .collect();
        format!("d{}_{}", buf, clean)
    }

    fn buf_of(name: &str) -> u32 {
        name.trim_start_matches('d')
            .split('_')
            .next()
            .unwrap_or("0")
            .parse::<u32>()
            .unwrap_or(0)
    }

    pub fn program(&mut self) -> String {
        let parts = self.m.parts();
        let mut body = String::new();
        let ids: Vec<_> = parts.funcs.iter().map(|(id, _)| id).collect();
        for id in ids {
            let Some(f) = self.m.func(id) else { continue };
            let Some(func_body) = &f.body else { continue };
            let Some(Type::Function { ret, params, .. }) = self.m.types().get(f.ty) else { continue };
            let ret_id = *ret;
            let param_ids: Vec<TypeId> = params.to_vec();
            let name = self
                .m
                .symbols()
                .as_str(f.name)
                .unwrap_or("fn")
                .replace(['.', '-'], "_");
            self.function(&name, &param_ids, func_body, ret_id, &mut body);
            body.push('\n');
        }
        let mut out = String::from("#version 310 es\nprecision highp float;\nprecision highp int;\n\n");
        out.push_str(&self.types.decls);
        out.push('\n');
        if self.samplers {
            out.push_str("uniform sampler2D u_tex;\n");
        }
        let mut declared: BTreeSet<(u32, String)> = BTreeSet::new();
        for (buf, ty_text) in self.used.clone() {
            if !declared.insert((buf, ty_text.clone())) {
                continue;
            }
            let name = Self::buffer_name(buf, &ty_text);
            let _ = writeln!(
                out,
                "layout(std430, binding = {}) buffer B{}_{} {{ {} {}[]; }};",
                buf, buf, ty_text, ty_text, name
            );
        }
        out.push('\n');
        out.push_str(&body);
        out
    }

    fn function(&mut self, name: &str, params: &[TypeId], body: &Body, ret: TypeId, out: &mut String) {
        let ret_ty = match self.m.types().get(ret) {
            Some(Type::Void) | None => "void".to_string(),
            _ => self.ty(ret),
        };
        self.buffers.clear();
        self.places.clear();
        self.block_ids.clear();
        self.types_of.clear();
        self.arg_types = params.to_vec();
        let mut sig = Vec::new();
        for (n, p) in params.iter().enumerate() {
            if matches!(self.m.types().get(*p), Some(Type::Ptr { .. })) {
                self.buffers.insert(n as u32, n as u32);
                sig.push(format!("int a{}", n));
            } else {
                let t = self.ty(*p);
                sig.push(format!("{} a{}", t, n));
            }
        }
        let blocks: Vec<BlockId> = body.blocks.iter().map(|(id, _)| id).collect();
        for (n, b) in blocks.iter().enumerate() {
            self.block_ids.insert(b.raw(), n as u32);
        }
        let _ = writeln!(out, "{} {}({}) {{", ret_ty, name, sig.join(", "));
        let mut phis = Vec::new();
        for b in &blocks {
            for (iid, inst) in body.block_insts(*b) {
                if matches!(inst.kind, InstKind::Phi { .. }) {
                    phis.push((iid.raw(), inst.ty));
                }
            }
        }
        for (iid, ty) in &phis {
            let t = self.ty(*ty);
            let _ = writeln!(out, "    {} i{} = {};", t, iid, self.zero_value_for(&t));
        }
        let _ = writeln!(out, "    int st = 0;");
        let _ = writeln!(out, "    int prev = 0;");
        let _ = writeln!(out, "    for (int guard = 0; guard < 4096; guard++) {{");
        for (n, b) in blocks.iter().enumerate() {
            let _ = writeln!(out, "    if (st == {}) {{", n);
            self.block(out, *b, body);
            let _ = writeln!(out, "    }}");
        }
        let _ = writeln!(out, "    break;");
        let _ = writeln!(out, "    }}");
        if ret_ty != "void" {
            let zero = self.zero_value(ret);
            let _ = writeln!(out, "    return {};", zero);
        }
        let _ = writeln!(out, "}}");
    }

    fn zero_value_for(&self, ty: &str) -> String {
        if ty.starts_with("vec") || ty == "float" || ty == "double" {
            if ty.starts_with("vec") {
                let n: usize = ty[3..].parse().unwrap_or(4);
                let parts: Vec<&str> = std::iter::repeat("0.0").take(n).collect();
                return format!("{}({})", ty, parts.join(", "));
            }
            "0.0".into()
        } else if ty.starts_with("ivec") {
            let n: usize = ty[4..].parse().unwrap_or(4);
            let parts: Vec<&str> = std::iter::repeat("0").take(n).collect();
            format!("{}({})", ty, parts.join(", "))
        } else if ty.starts_with('M') {
            format!("{}(0.0)", ty)
        } else {
            "0".into()
        }
    }

    fn block(&mut self, out: &mut String, bid: BlockId, body: &Body) {
        for (iid, inst) in body.block_insts(bid).collect::<Vec<_>>() {
            self.types_of.insert(iid.raw(), inst.ty);
            self.instruction(out, bid, iid, &inst.kind.clone(), inst.ty);
        }
    }

    fn jump(&self, out: &mut String, bid: BlockId, dest: BlockId) {
        let from = self.block_ids.get(&bid.raw()).copied().unwrap_or(0);
        let to = self.block_ids.get(&dest.raw()).copied().unwrap_or(0);
        let _ = writeln!(out, "        prev = {}; st = {}; continue;", from, to);
    }

    fn instruction(&mut self, out: &mut String, bid: BlockId, iid: InstId, kind: &InstKind, ity: TypeId) {
        let dst = format!("i{}", iid.raw());
        match kind {
            InstKind::BinOp { op, a, b, .. } => {
                let sym = match op {
                    BinOp::Add | BinOp::FAdd => Some("+"),
                    BinOp::Sub | BinOp::FSub => Some("-"),
                    BinOp::Mul | BinOp::FMul => Some("*"),
                    BinOp::UDiv | BinOp::SDiv | BinOp::FDiv => Some("/"),
                    BinOp::URem | BinOp::SRem | BinOp::FRem => Some("%"),
                    BinOp::Shl => Some("<<"),
                    BinOp::LShr | BinOp::AShr => Some(">>"),
                    BinOp::And => Some("&"),
                    BinOp::Or => Some("|"),
                    BinOp::Xor => Some("^"),
                    _ => None,
                };
                if let Some(sym) = sym {
                    let t = self.ty(ity);
                    let (l, r) = (self.value(a), self.value(b));
                    let _ = writeln!(out, "        {} {} = {} {} {};", t, dst, l, sym, r);
                }
            }
            InstKind::FNeg { v, .. } => {
                let t = self.ty(ity);
                let src = self.value(v);
                let _ = writeln!(out, "        {} {} = -{};", t, dst, src);
            }
            InstKind::Cast { op, v } => {
                let t = self.ty(ity);
                let src = self.value(v);
                let expr = match op {
                    CastOp::UIToFP | CastOp::SIToFP | CastOp::FPTrunc | CastOp::FPExt => {
                        format!("float({})", src)
                    }
                    CastOp::FPToUI | CastOp::FPToSI => format!("int({})", src),
                    CastOp::Trunc | CastOp::SExt | CastOp::ZExt => format!("int({})", src),
                    _ => format!("{}({})", t, src),
                };
                let _ = writeln!(out, "        {} {} = {};", t, dst, expr);
            }
            InstKind::ICmp { pred, a, b, .. } => {
                let sym = int_symbol(*pred);
                let (l, r) = (self.value(a), self.value(b));
                let _ = writeln!(out, "        bool {} = {} {} {};", dst, l, sym, r);
            }
            InstKind::FCmp { pred, a, b, .. } => {
                let sym = float_symbol(*pred);
                let (l, r) = (self.value(a), self.value(b));
                let _ = writeln!(out, "        bool {} = {} {} {};", dst, l, sym, r);
            }
            InstKind::Select { c, t, f, .. } => {
                let ty = self.ty(ity);
                let (cc, tt, ff) = (self.value(c), self.value(t), self.value(f));
                let _ = writeln!(out, "        {} {} = ({}) ? ({}) : ({});", ty, dst, cc, tt, ff);
            }
            InstKind::ExtractElement { vec, idx } => {
                let ty = self.ty(ity);
                let (v, i) = (self.value(vec), self.value(idx));
                let _ = writeln!(out, "        {} {} = {}[{}];", ty, dst, v, i);
            }
            InstKind::InsertElement { vec, elt, idx } => {
                let ty = self.ty(ity);
                let (v, e, i) = (self.value(vec), self.value(elt), self.value(idx));
                let _ = writeln!(out, "        {} {} = {};", ty, dst, v);
                let _ = writeln!(out, "        {}[{}] = {};", dst, i, e);
            }
            InstKind::ShuffleVector { a, b, mask } => {
                let ty = self.ty(ity);
                let (va, vb) = (self.value(a), self.value(b));
                let lanes: Vec<String> = mask
                    .iter()
                    .map(|slot| match slot {
                        Some(k) => {
                            if *k < 4 {
                                format!("{}[{}]", va, k)
                            } else {
                                format!("{}[{}]", vb, k - 4)
                            }
                        }
                        None => "0.0".to_string(),
                    })
                    .collect();
                let _ = writeln!(out, "        {} {} = {}({});", ty, dst, ty, lanes.join(", "));
            }
            InstKind::ExtractValue { agg, indices } => {
                let ty = self.ty(ity);
                let mut expr = self.value(agg);
                for i in indices.iter() {
                    expr = format!("{}.f{}", expr, i);
                }
                let _ = writeln!(out, "        {} {} = {};", ty, dst, expr);
            }
            InstKind::InsertValue { agg, val, indices } => {
                let ty = self.ty(ity);
                let (base, v) = (self.value(agg), self.value(val));
                let _ = writeln!(out, "        {} {} = {};", ty, dst, base);
                let mut expr = dst.clone();
                for i in indices.iter() {
                    expr = format!("{}.f{}", expr, i);
                }
                let _ = writeln!(out, "        {} = {};", expr, v);
            }
            InstKind::Gep { src_ty, base, indices, .. } => {
                let (base_name, base_suffix, _) = self.place_of(base);
                let first = matches!(base, Value::Arg(_));
                let mut name = if first {
                    let buf = Self::buf_of(&base_name);
                    let elem = *self.elem_of.entry(buf).or_insert(*src_ty);
                    let ty_text = self.ty(elem);
                    let nm = Self::buffer_name(buf, &ty_text);
                    self.used.push((buf, ty_text.clone()));
                    nm
                } else {
                    base_name
                };
                let mut suffix = base_suffix;
                let mut cur = *src_ty;
                for (k, extra) in indices.iter().enumerate() {
                    let e = self.value(extra);
                    if k == 0 {
                        suffix.push_str(&format!("[{}]", e));
                        continue;
                    }
                    match self.m.types().get(cur) {
                        Some(Type::Struct { fields, .. }) => {
                            let n: usize = e.parse().unwrap_or(0);
                            suffix.push_str(&format!(".f{}", n));
                            if let Some(f) = fields.get(n) {
                                cur = *f;
                            }
                        }
                        Some(Type::Array { elem, .. }) => {
                            suffix.push_str(&format!(".a[{}]", e));
                            cur = *elem;
                        }
                        Some(Type::Vector { elem, .. }) => {
                            suffix.push_str(&format!("[{}]", e));
                            cur = *elem;
                        }
                        _ => suffix.push_str(&format!("[{}]", e)),
                    }
                }
                let _ = name;
                self.places.insert(iid.raw(), (name.clone(), suffix, cur));
            }
            InstKind::Load { ptr, .. } => {
                let (base_name, suffix, _) = self.place_of(ptr);
                let ty = self.ty(ity);
                let suffix = if suffix.is_empty() { "[0]".to_string() } else { suffix };
                let name = if base_name.contains('_') {
                    base_name
                } else {
                    let buf = Self::buf_of(&base_name);
                    let elem = self.elem_of.get(&buf).copied();
                    let ty_text = match elem {
                        Some(t) => self.ty(t),
                        None => self.ty(ity),
                    };
                    self.used.push((buf, ty_text.clone()));
                    Self::buffer_name(buf, &ty_text)
                };
                let _ = writeln!(out, "        {} {} = {}{};", ty, dst, name, suffix);
            }
            InstKind::Store { val, ptr, .. } => {
                let (base_name, suffix, cur) = self.place_of(ptr);
                let suffix = if suffix.is_empty() { "[0]".to_string() } else { suffix };
                let name = if base_name.contains('_') {
                    base_name
                } else {
                    let buf = Self::buf_of(&base_name);
                    let elem = self.elem_of.get(&buf).copied().unwrap_or(cur);
                    let ty_text = self.ty(elem);
                    self.used.push((buf, ty_text.clone()));
                    Self::buffer_name(buf, &ty_text)
                };
                let v = self.value(val);
                let _ = writeln!(out, "        {}{} = {};", name, suffix, v);
            }
            InstKind::Call(call) => {
                let name = match &call.callee {
                    Callee::Direct(id) => self
                        .m
                        .func(*id)
                        .and_then(|f| self.m.symbols().as_str(f.name))
                        .unwrap_or("call")
                        .to_string(),
                    _ => "call".to_string(),
                };
                let arg = call.args.first().map(|v| self.value(v)).unwrap_or_else(|| "0".into());
                let ty = self.ty(ity);
                let air = match &call.callee {
                    Callee::Air { op, .. } => Some(format!("{:?}", op)),
                    _ => None,
                };
                let mut rendered: Vec<String> = Vec::new();
                let mut coord = String::new();
                for v in call.args.iter() {
                    let text = self.value(v);
                    rendered.push(text.clone());
                    let ty = match v {
                        Value::Inst(i) => self.types_of.get(&i.raw()).copied(),
                        Value::Arg(a) => self.arg_types.get(a.raw() as usize).copied(),
                        _ => None,
                    };
                    if let Some(t) = ty {
                        if coord.is_empty() {
                            if let Some(Type::Vector { len: 2, .. }) = self.m.types().get(t) {
                                coord = text;
                            }
                        }
                    }
                }
                if coord.is_empty() {
                    coord = rendered.last().cloned().unwrap_or_default();
                }
                let intrinsic = air
                    .as_deref()
                    .and_then(|tag| air_from_op(tag, &coord, &rendered))
                    .or_else(|| air_intrinsic(&name, &call.args, |v| self.value(v), &ty));
                if intrinsic.is_some() {
                    self.samplers = true;
                }
                let expr = if let Some(e) = intrinsic {
                    let fields = match self.m.types().get(ity) {
                        Some(Type::Struct { fields, .. }) => Some(fields.to_vec()),
                        _ => None,
                    };
                    match fields {
                        Some(fs) if fs.len() > 1 => {
                            let mut parts = vec![e];
                            for f in fs.iter().skip(1) {
                                parts.push(self.zero_value(*f));
                            }
                            format!("M{}({})", ity.raw(), parts.join(", "))
                        }
                        _ => e,
                    }
                } else if ty.starts_with("int") {
                    format!("int({})", arg)
                } else if ty == "bool" {
                    format!("({} != 0)", arg)
                } else {
                    let fields = match self.m.types().get(ity) {
                        Some(Type::Struct { fields, .. }) => Some(fields.to_vec()),
                        _ => None,
                    };
                    match fields {
                        Some(fs) if fs.len() > 1 => {
                            let arg_ty = match call.args.first() {
                        Some(Value::Inst(i)) => self.types_of.get(&i.raw()).copied(),
                        Some(Value::Arg(a)) => self.arg_types.get(a.raw() as usize).copied(),
                        _ => None,
                    };
                    let head = match arg_ty {
                        Some(t) if Some(t) == fs.first().copied() => arg.clone(),
                        _ => self.zero_value(fs[0]),
                    };
                    let mut parts = vec![head];
                    for f in fs.iter().skip(1) {
                        parts.push(self.zero_value(*f));
                    }
                    format!("M{}({})", ity.raw(), parts.join(", "))
                        }
                        _ => format!("{}({})", ty, arg),
                    }
                };
                let _ = writeln!(out, "        {} {} = {};", ty, dst, expr);
            }
            InstKind::Phi { incoming, .. } => {
                for (v, pred) in incoming.iter() {
                    let p = self.block_ids.get(&pred.raw()).copied().unwrap_or(0);
                    let val = self.value(v);
                    let _ = writeln!(out, "        if (prev == {}) i{} = {};", p, iid.raw(), val);
                }
            }
            InstKind::Br { dest, .. } => self.jump(out, bid, *dest),
            InstKind::CondBr { c, t, f, .. } => {
                let cond = self.value(c);
                let (tb, fb) = (
                    self.block_ids.get(&t.raw()).copied().unwrap_or(0),
                    self.block_ids.get(&f.raw()).copied().unwrap_or(0),
                );
                let from = self.block_ids.get(&bid.raw()).copied().unwrap_or(0);
                let _ = writeln!(out, "        if ({}) {{ prev = {}; st = {}; }} else {{ prev = {}; st = {}; }}", cond, from, tb, from, fb);
                let _ = writeln!(out, "        continue;");
            }
            InstKind::Switch { v, default, cases, .. } => {
                let sel = self.value(v);
                let from = self.block_ids.get(&bid.raw()).copied().unwrap_or(0);
                let db = self.block_ids.get(&default.raw()).copied().unwrap_or(0);
                let _ = writeln!(out, "        prev = {};", from);
                let _ = writeln!(out, "        st = {};", db);
                for (value, target) in cases.iter() {
                    let tb = self.block_ids.get(&target.raw()).copied().unwrap_or(0);
                    let _ = writeln!(out, "        if ({} == {}) st = {};", sel, *value as i64, tb);
                }
                let _ = writeln!(out, "        continue;");
            }
            InstKind::Ret(v) => match v {
                Some(v) => {
                    let val = self.value(v);
                    let _ = writeln!(out, "        return {};", val);
                }
                None => {
                    let _ = writeln!(out, "        return;");
                }
            },
            InstKind::Unreachable => {
                let _ = writeln!(out, "        return;");
            }
            _ => {}
        }
    }
}

fn air_from_op(tag: &str, coord: &str, args: &[String]) -> Option<String> {
    if coord.is_empty() {
        return None;
    }
    let dim3 = tag.contains("array: true");
    if tag.contains("Sample") {
        if dim3 {
            let layer = args.len().checked_sub(2).and_then(|n| args.get(n)).cloned()?;
            return Some(format!("texture(u_tex, vec3({}, {}))", coord, layer));
        }
        return Some(format!("texture(u_tex, {})", coord));
    }
    if tag.contains("Read") && !tag.contains("ReadWrite") {
        return Some(format!("texelFetch(u_tex, ivec2({}), 0)", coord));
    }
    None
}

fn air_intrinsic<F>(name: &str, args: &[Value], val: F, ty: &str) -> Option<String>
where
    F: Fn(&Value) -> String,
{
    let a = |n: usize| args.get(n).map(&val);
    if name.starts_with("air.sample_texture_2d_array") {
        let coord = a(2).or_else(|| args.last().map(&val))?;
        let layer = a(3).or_else(|| args.last().map(&val))?;
        return Some(format!("texture(u_tex, vec3({}, {}))", coord, layer));
    }
    if name.starts_with("air.sample_texture_2d") {
        let coord = a(2).or_else(|| args.last().map(&val))?;
        return Some(format!("texture(u_tex, {})", coord));
    }
    if name.starts_with("air.sample_texture_cube") || name.starts_with("air.sample_texture_3d")
        || name.starts_with("air.sample_texture_1d")
    {
        let coord = a(2).or_else(|| args.last().map(&val))?;
        return Some(format!("texture(u_tex, {})", coord));
    }
    if name.starts_with("air.read_texture_2d") {
        let coord = a(1).or_else(|| args.last().map(&val))?;
        return Some(format!("texelFetch(u_tex, ivec2({}), 0)", coord));
    }
    let _ = ty;
    None
}

fn float32(bits: u64) -> String {
    let f = f32::from_bits(bits as u32);
    if f.is_finite() {
        if f == f.trunc() && f.abs() < 1.0e7 {
            format!("{:.1}", f)
        } else {
            format!("{:?}", f)
        }
    } else {
        "0.0".to_string()
    }
}

fn int_symbol(p: IntPredicate) -> &'static str {
    match p {
        IntPredicate::Eq => "==",
        IntPredicate::Ne => "!=",
        IntPredicate::Ult | IntPredicate::Slt => "<",
        IntPredicate::Ugt | IntPredicate::Sgt => ">",
        IntPredicate::Ule | IntPredicate::Sle => "<=",
        IntPredicate::Uge | IntPredicate::Sge => ">=",
    }
}

fn float_symbol(p: FloatPredicate) -> &'static str {
    match p {
        FloatPredicate::Oeq | FloatPredicate::Ueq => "==",
        FloatPredicate::One | FloatPredicate::Une => "!=",
        FloatPredicate::Olt | FloatPredicate::Ult => "<",
        FloatPredicate::Ogt | FloatPredicate::Ugt => ">",
        FloatPredicate::Ole | FloatPredicate::Ule => "<=",
        FloatPredicate::Oge | FloatPredicate::Uge => ">=",
        _ => "==",
    }
}
