// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

// Calls between FTLC's code and another compiler's (the host's): the
// libraries of --native-object and -fdlopen. Both sides of such a call follow the System V ABI, which differs from
// FTLC's own only for classes: FTLC passes the address of a copy.

#include "ir/builder.h"
#include "ir/lower.h"

namespace Ftl::IR {

namespace {

struct HostValue {
    enum Kind : u8 { None, Scalar, Words, Memory, X87 };
    SmallVec<Ty, 2> words;       // Words: the register each eight bytes go in (V128: all sixteen)
    SmallVec<u8, 2> offsets;
    const Type* ty = nullptr;
    Kind kind = None;
};

bool has_destructor(const Type* t) {
    while (t->kind == TypeKind::Array) t = t->base;
    if (!t->is_struct() || !t->sd) return t->is_owning();
    if (t->sd->dtor && !t->sd->dtor->defaulted) return true;
    return any_of(t->sd->bases, [](const BaseSpec& b) { return b.ty && has_destructor(b.ty); })
        || any_of(t->sd->fields, [&](const Field& f) { return f.ty && f.ty != t && has_destructor(f.ty); });
}

u32 round8(u32 n) { return (n + 7) & ~7u; }

// Why the host cannot pass or receive a t, or null.
const char* host_value(Type* t, HostValue& v) {
    v.ty = t;
    if (t->kind == TypeKind::Void) return nullptr;
    if (t->kind == TypeKind::Ref && !t->copy_in) return v.kind = HostValue::Scalar, nullptr;
    if (t->kind == TypeKind::Ref) t = t->base, v.ty = t;
    if (t->is_vector() && !t->is_struct()) return "a vector or std::vector by value";
    if (t->mem_of) return "a pointer to a member";
    if (t->is_scalar()) {
        v.kind = HostValue::Scalar;
        return nullptr;
    }
    if (!t->is_struct()) return "a type the host cannot pass by value";
    if (!trivially_copyable(t) || has_destructor(t)) return "a class by value that is not trivially copyable";
    if (t->align > 16) return "a type aligned to more than 16 bytes by value";
    if (t->size > 4096) return "a class of more than 4096 bytes by value";
    if (t->sd && !vector_lanes(t->sd).empty() && t->size != 16) return "a vector that is not of 16 bytes by value";
    v.kind = HostValue::Memory;
    if (t->size > 16) return nullptr;
    SysvClass cls[2] = {SysvClass::None, SysvClass::None};
    bool bad = false;
    sysv_classify(t, 0, cls, bad);
    for (SysvClass c : cls) {
        if (c == SysvClass::Memory) return nullptr;
        if (c == SysvClass::X87) return v.kind = HostValue::X87, nullptr;
    }
    v.kind = HostValue::Words;
    if (cls[0] == SysvClass::Sse && cls[1] == SysvClass::SseUp) {
        v.words.push_back(Ty::V128), v.offsets.push_back(0);
        return nullptr;
    }
    for (u8 w = 0; w < 2; ++w)
        if (cls[w] != SysvClass::None)
            v.words.push_back(cls[w] == SysvClass::Integer ? Ty::I64 : Ty::F64), v.offsets.push_back(u8(8 * w));
    return nullptr;
}

struct HostSignature {
    HostValue ret;
    Vec<HostValue> params;
    String why;
    bool plain = true;   // FTLC's own way to call it is the host's
};

HostSignature host_signature(const Func* f) {
    HostSignature s;
    auto refuse = [&](const char* what, const char* why) { s.why = String(what) + why, s.plain = false; };
    if (f->va || f->ty->variadic) return refuse("", "takes variable arguments"), s;
    if (const char* why = host_value(f->ty->base, s.ret)) return refuse("returns ", why), s;
    s.plain = s.ret.kind == HostValue::Scalar || s.ret.kind == HostValue::None;
    for (usize k = f->ty->base->is_aggregate(); k < f->ty->params.size(); ++k) {
        HostValue v;
        if (const char* why = host_value(f->ty->params[k], v)) return refuse("takes ", why), s;
        s.plain &= v.kind == HostValue::Scalar;
        s.params.push_back(std::move(v));
    }
    return s;
}

struct Glue {
    Module& mod;
    Function& f;
    IRBuilder b;
    u32 allocas = 0;

    Glue(Module& m, Function& fn) : mod(m), f(fn), b(fn, fn.new_block()) {}
    Inst* arg(Ty t, bool declare = true) {
        if (declare) f.params.push_back(t);
        Inst* a = f.new_inst(Op::Arg, t);
        a->imm = i64(args);
        f.blocks[0]->insert_at(args++, a);
        return a;
    }
    Inst* slot(u32 size) {
        Inst* a = f.new_inst(Op::Alloca, ptr_ty);
        a->imm = max(size, 16u);
        a->set_align(16);
        f.blocks[0]->insert_at(args + allocas++, a);
        return a;
    }
    Inst* call(Function* g, Ty t, InitList<Inst*> ops = {}) {
        Inst* c = b.make(Op::Call, t, ops);
        c->callee = g;
        return c;
    }
    void copy(Inst* to, Inst* from, u32 size) {
        Inst* m = b.make(Op::MemCopy, Ty::None, {to, from});
        m->imm = size;
        m->set_align(1);
    }
    // fld or fstp of the long double at p
    void x87(bool load, Inst* p) {
        mod.strings.push_back(load ? "\xDB\x2F" : "\xDB\x3F");
        mod.string_used.push_back(true);
        Inst* zero = b.constant(Ty::I64, 0);
        b.make(Op::Syscall, Ty::I64, {zero, p})->imm = asm_imm(AsmOp::Blob, i64(mod.strings.size() - 1));
    }
    Inst* load_word(Inst* p, u32 at, Ty t) { return b.load(t, t, b.offset(p, at)); }
    usize args = 0;
};

// Counts registers as the ABI does; takes() says whether a value still fits in them.
struct Registers {
    u32 ints = 0, floats = 0;
    bool takes(const HostValue& v, Ty scalar) {
        if (v.kind == HostValue::Memory || v.kind == HostValue::X87) return false;
        u32 i = 0, x = 0;
        if (v.kind == HostValue::Scalar) (scalar == Ty::F32 || scalar == Ty::F64 ? x : i) = 1;
        for (Ty t : v.words) ++(t == Ty::I64 ? i : x);
        if (ints + i > 6 || floats + x > 8) return false;
        ints += i, floats += x;
        return true;
    }
};

}

struct JitNames {
    const Program& prog;
    Module& mod;
    Function* (*irf_of)(const Func*);
    Function *enter = nullptr, *leave = nullptr;
    UnorderedMap<const Func*, Function*> entries;

    // What the host calls: takes its arguments as the ABI has them and ends an exception f let out.
    Function* entry(const Func* src, const HostSignature& s) __attribute__((__unused__)) {
        if (auto it = entries.find(src); it != entries.end()) return it->second;
        Function* f = irf_of(src);
        if (!f || (f->blocks.empty() && !f->undefined)) return nullptr;
        Function* w = arena().make<Function>();
        w->name = "__ftl_entry." + f->name;
        w->attrs |= FnAttr::NoInline;
        Glue g(mod, *w);
        Vec<Inst*> ops;
        Inst *result = nullptr, *to = nullptr;
        if (s.ret.kind == HostValue::Memory) to = g.arg(Ty::I64);
        usize hidden = src->ty->base->is_aggregate();
        if (hidden) result = to, ops.push_back(nullptr);
        Registers regs{to != nullptr, 0};
        struct OnStack {
            usize op;
            u32 at;
            Ty t;
            bool addr;
        };
        struct InWords {
            usize op;
            const HostValue* v;
            Vec<Inst*> words;
        };
        Vec<OnStack> stack;
        Vec<InWords> packed;
        u32 at = 16;
        for (usize k = 0; k < s.params.size(); ++k) {
            const HostValue& v = s.params[k];
            Ty t = f->params[k + hidden];
            if (regs.takes(v, t)) {
                if (v.kind == HostValue::Scalar) {
                    ops.push_back(g.arg(t));
                    continue;
                }
                InWords in{ops.size(), &v, {}};
                for (Ty x : v.words) in.words.push_back(g.arg(x));
                packed.push_back(std::move(in));
            } else {
                bool scalar = v.kind == HostValue::Scalar;
                if (!scalar && v.ty->align == 16) at = (at + 15) & ~15u;
                stack.push_back({ops.size(), at, t, !scalar});
                at += scalar ? 8 : round8(v.ty->size);
            }
            ops.push_back(nullptr);
        }
        if (hidden && !to) result = g.slot(16);
        if (hidden) ops[0] = result;
        for (InWords& in : packed) {
            Inst* p = ops[in.op] = g.slot(16);
            for (usize k = 0; k < in.words.size(); ++k)
                g.b.store(in.words[k]->ty, g.b.offset(p, in.v->offsets[k]), in.words[k]);
        }
        if (!stack.empty()) {
            Inst* frame = g.b.make(Op::Syscall, Ty::I64);
            frame->imm = asm_imm(AsmOp::FrameAddr);
            for (const OnStack& x : stack) {
                if (x.addr) ops[x.op] = g.b.offset(frame, x.at);
                else if (x.t == Ty::F32) ops[x.op] = g.b.make(Op::Bitcast, Ty::F32, {g.load_word(frame, x.at, Ty::I32)});
                else ops[x.op] = g.load_word(frame, x.at, x.t);
            }
        }
        Inst* kept = enter && leave && !src->runtime ? g.slot(24) : nullptr;
        if (kept) g.call(enter, Ty::None, {kept});
        Inst* c = g.b.make(Op::Call, f->ret_ty);
        c->callee = f;
        for (Inst* o : ops) c->ops.push_back(o);
        if (f->undefined) mark_narrow(c, s.ret.ty);
        if (kept) g.call(leave, Ty::None, {kept});
        if (s.ret.kind == HostValue::Scalar) {
            w->ret_ty = f->ret_ty, w->ret_bool = f->ret_bool;
            g.b.make(Op::Ret, Ty::None, {c});
        } else if (s.ret.kind == HostValue::Memory) {
            w->ret_ty = Ty::I64;
            g.b.make(Op::Ret, Ty::None, {to});
        } else if (s.ret.kind == HostValue::Words && !s.ret.words.empty()) {
            Inst* lo = g.load_word(result, s.ret.offsets[0], s.ret.words[0]);
            Inst* hi = s.ret.words.size() == 2 ? g.load_word(result, 8, s.ret.words[1]) : nullptr;
            w->ret_ty = s.ret.words[0];
            if (hi) g.b.make(Op::Ret, Ty::None, {lo, hi});
            else g.b.make(Op::Ret, Ty::None, {lo});
        } else {
            if (s.ret.kind == HostValue::X87) g.x87(true, result);
            g.b.make(Op::Ret, Ty::None);
        }
        mod.funcs.push_back(w);
        entries.emplace(src, w);
        return w;
    }

    // Gives f, a function of the host's, a body that calls it as the ABI has it; with by_address, the one whose address
    // is f's last argument.
    void import(const Func* src, Function* f, const HostSignature& s, bool by_address = false) {
        Function* h = arena().make<Function>();
        h->name = f->name, h->undefined = true;
        f->undefined = false;
        if (!by_address) f->name = "__ftl_import." + f->name;
        f->attrs |= FnAttr::NoInline;
        Glue g(mod, *f);
        usize hidden = src->ty->base->is_aggregate();
        Vec<Inst*> in, ops, stack;
        for (Ty t : f->params) in.push_back(g.arg(t, false));
        Registers regs;
        if (s.ret.kind == HostValue::Memory) ops.push_back(in[0]), regs.ints = 1;
        auto whole = [&](Inst* p, u32 size) {   // (no read past the end of the class)
            if (size % 8 == 0) return p;
            Inst* t = g.slot(round8(size));
            g.copy(t, p, size);
            return t;
        };
        for (usize k = 0; k < s.params.size() - by_address; ++k) {
            const HostValue& v = s.params[k];
            Inst* a = in[k + hidden];
            if (v.kind == HostValue::Scalar) {
                bool fits = regs.takes(v, a->ty);
                if (!fits && a->ty == Ty::F32) a = g.b.make(Op::Bitcast, Ty::I32, {a});
                else if (!fits && a->ty == Ty::F64) a = g.b.make(Op::Bitcast, Ty::I64, {a});
                (fits ? ops : stack).push_back(a);
                continue;
            }
            if (v.kind == HostValue::Words && v.words.empty()) continue;
            Inst* p = whole(a, v.ty->size);
            if (regs.takes(v, Ty::None)) {
                for (usize w = 0; w < v.words.size(); ++w) ops.push_back(g.load_word(p, v.offsets[w], v.words[w]));
                continue;
            }
            if (v.ty->align == 16 && stack.size() % 2) stack.push_back(g.b.constant(Ty::I64, 0));
            for (u32 at = 0; at < v.ty->size; at += 8) stack.push_back(g.load_word(p, at, Ty::I64));
        }
        // Integer registers the host will not read: they keep the rest on the stack.
        // The address comes after them all, where the host does not look.
        if (by_address) h->address_arg = i32(stack.size()), stack.push_back(in.back());
        if (!stack.empty())
            for (; regs.ints < 6; ++regs.ints) ops.push_back(g.b.constant(Ty::I64, 0));
        ops.insert(ops.end(), stack.begin(), stack.end());
        for (Inst* o : ops) h->params.push_back(o->ty);
        Ty first = s.ret.kind == HostValue::Scalar ? f->ret_ty
            : s.ret.kind == HostValue::Words && !s.ret.words.empty() ? s.ret.words[0] : Ty::None;
        h->ret_ty = first, h->ret_bool = f->ret_bool;
        Inst* to = hidden && s.ret.kind != HostValue::Memory ? g.slot(16) : nullptr;
        Inst* c = g.b.make(Op::Call, first);
        c->callee = h;
        for (Inst* o : ops) c->ops.push_back(o);
        if (s.ret.kind == HostValue::Scalar) {
            mark_narrow(c, s.ret.ty);
            g.b.make(Op::Ret, Ty::None, {c});
        } else {
            if (s.ret.kind == HostValue::Words && first != Ty::None) {
                Inst* hi = nullptr;
                if (s.ret.words.size() == 2) hi = g.b.make(Op::CallHi, s.ret.words[1], {c}), f->has_call_hi = true;
                g.b.store(first, g.b.offset(to, s.ret.offsets[0]), c);
                if (hi) g.b.store(hi->ty, g.b.offset(to, 8), hi);
            } else if (s.ret.kind == HostValue::X87) {
                g.x87(false, to);
            }
            if (to) g.copy(in[0], to, s.ret.kind == HostValue::X87 ? 10 : s.ret.ty->size);
            g.b.make(Op::Ret, Ty::None);
        }
        mod.funcs.push_back(f);
        if (!by_address) mod.host_imports[h] = {"", h->name};
    }

    // Parser::call_by_address
    void by_address(const Func* src, Function* f) __attribute__((__unused__)) {
        HostSignature s = host_signature(src);
        if (s.why.empty()) return import(src, f, s, true);
        f->undefined = false;
        Glue g(mod, *f);
        for (Ty t : f->params) g.arg(t, false);
        for (Function* bad : mod.funcs)
            if (bad->is_runtime && bad->name == "__ftl_dl_bad_call") g.call(bad, Ty::None);
        g.b.make(Op::Unreachable, Ty::None);
        mod.funcs.push_back(f);
    }
};

// --native-object: the library functions whose classes by value need an import, and the function pointers.
static void lower_native_names(const Program& prog, JitNames& names, const Vec<Pair<Func*, Func*>>& undefined) __attribute__((__unused__)) {
    if (prog.native_enter && (prog.has_handlers || !prog.uncaught))
        names.enter = names.irf_of(prog.native_enter), names.leave = names.irf_of(prog.native_leave);
    UnorderedSet<const Func*> seen;
    for (auto [f, user] : undefined) {
        Function* irf = names.irf_of(f);
        if (!seen.insert(f).second || !irf->undefined || f->runtime || names.mod.host_imports.contains(irf)) continue;
        if (prog.cxx && !f->extern_c && f->c_linkage != 1) continue;
        HostSignature s = host_signature(f);
        if (!s.why.empty() || s.plain) continue;
        irf->name = interner().name(f->name);
        names.import(f, irf, s);
    }
    Function* none = names.irf_of(prog.native_no_fn);
    if (!prog.fn_by_id.empty() && (!none || none->blocks.empty())) {
        Function* stub = arena().make<Function>();
        stub->name = "__ftl_native_no_fn";
        stub->is_runtime = true;
        stub->attrs |= FnAttr::Internal;
        IRBuilder b(*stub, stub->new_block());
        b.make(Op::Unreachable, Ty::None);
        names.mod.funcs.push_back(stub);
        none = stub;
    }
    for (const Func* f : prog.fn_by_id) {
        while (f->link) f = f->link;
        bool callable = (!f->cls || f->is_static) && (!f->runtime || f->c_runtime) && !f->dispatcher;
        HostSignature s;
        if (callable) s = host_signature(f);
        Function* e = callable && s.why.empty() ? names.entry(f, s) : nullptr;
        names.mod.fn_entries.push_back(e ? e : none);
    }
}

void lower_jit_names(const Program& prog, Module& mod, Function* (*irf_of)(const Func*),
                     const Vec<Pair<Func*, Func*>>& undefined) {
    JitNames names{prog, mod, irf_of};
    UnorderedSet<const Func*> through;
    for (auto [f, user] : undefined)
        if (prog.by_address.contains(f) && through.insert(f).second) names.by_address(f, irf_of(f));
    if (native_object) lower_native_names(prog, names, undefined);
}

}
