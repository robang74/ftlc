// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "ir/builder.h"
#include "ir/lower.h"

namespace Ftl::IR {

static bool narrow_pointer(const Type* t) { return target_ptr_size == 4 && t->kind == TypeKind::Ptr; }

static Function* host_wrapper(Function* f, const Type* ft) __attribute__((__unused__)) {
    Function* w = arena().make<Function>();
    w->name = "__ftl_export." + f->name;
    w->params = f->params, w->ret_ty = f->ret_ty, w->ret_bool = f->ret_bool;
    IRBuilder b(*w, w->new_block());
    Vec<Inst*> args;
    for (usize k = 0; k < f->params.size(); ++k) {
        bool narrow = arch_info.arch == Arch::A64
            && f->params[k] == Ty::I32;
        bool pointer = k < ft->params.size() && narrow_pointer(ft->params[k]);
        Inst* arg = w->new_inst(Op::Arg, narrow ? w->params[k] = Ty::I64 : pointer ? w->params[k] = Ty::I32 : f->params[k]);
        arg->imm = i64(k);
        w->blocks[0]->insert_at(k, arg);
        args.push_back(narrow ? b.make(Op::Trunc, Ty::I32, {arg}) : pointer ? b.make(Op::ZExt, Ty::I64, {arg}) : arg);
    }
    Inst* call = b.make(Op::Call, f->ret_ty);
    call->callee = f;
    for (Inst* arg : args) call->ops.push_back(arg);
    if (narrow_pointer(ft->base)) w->ret_ty = Ty::I32, call = b.make(Op::Trunc, Ty::I32, {call});
    if (f->ret_ty == Ty::None) b.make(Op::Ret, Ty::None);
    else b.make(Op::Ret, Ty::None, {call});
    return w;
}

void lower_host_names(const Program& prog, Module& mod, Function* (*irf_of)(const Func*)) __attribute__((__unused__)) {
    Vec<Pair<Function*, const Func*>> named;
    for (const auto& [f, names] : prog.host_names)
        if (Function* irf = irf_of(f)) named.push_back({irf, f});
    sort(named, [](const auto& a, const auto& b) { return a.first->name < b.first->name; });
    auto text = [](u32 sym) { return String(interner().name(sym - 1)); };
    for (auto [irf, f] : named) {
        const Array<u32, 3>& names = prog.host_names.at(f);
        auto number = [](const Type* t) {
            return (t->is_scalar() && t->size <= 8)
                || (Ftl::c_abi && ((t->is_struct() && t->size > 0)
                                   || (t->kind == TypeKind::Ref && t->copy_in && t->base && t->base->is_struct())
                                   || (t->is_ptr() && t->base && t->base->kind == TypeKind::Func)));
        };
        bool numbers =
            (f->ty->base->kind == TypeKind::Void || number(f->ty->base)) && std::ranges::all_of(f->ty->params, number);
        if (f->va || !numbers || (native_object && f->ty->variadic && !Ftl::c_abi))
            fatal(f->loc, "'{}' is imported or exported: its parameters and result must be numbers or pointers",
                  irf->name);
        if constexpr (target_os_unix) {
            auto code = [](const Type* t) { return t->kind == TypeKind::Ptr && t->base && t->base->kind == TypeKind::Func; };
            auto word = [](const Type* t) {
                return t->is_scalar() && t->kind != TypeKind::Ref && !(t->is_ptr() && t->base && t->base->kind == TypeKind::Func);
            };
            auto fp_ok = [&](const Type* fn) {
                if (!fn || fn->kind != TypeKind::Func || fn->variadic
                    || !(fn->base->kind == TypeKind::Void || word(fn->base)))
                    return false;
                return std::ranges::all_of(fn->params, word);
            };
            bool has_fp = any_of(f->ty->params, code) || (native_object && code(f->ty->base));
            if (has_fp && !native_object
                && !(Ftl::c_abi && (code(f->ty->base) ? fp_ok(f->ty->base->base) : true)
                     && std::ranges::all_of(f->ty->params, [&](const Type* t) { return !code(t) || fp_ok(t->base); })))
                fatal(
                    f->loc,
                    "'{}' is named to the host: a function pointer of FTLC's is no address the host can call: "
                    "declare the parameter void* and pass the address the system finds for a function with "
                    "export_name ({})",
                    irf->name, target_os_windows ? "GetProcAddress" : "dlsym");
            usize darwin_off = 0, slot_off = 0;
            for (int left[2] = {8, 8}; const Type* t : f->ty->params)
                if (arch_info.arch == Arch::A64 && --left[t->is_float()] < 0) {
                    usize al = t->align ? t->align : 1;
                    darwin_off = (darwin_off + al - 1) & ~(al - 1);
                    if (darwin_off != slot_off)
                        fatal(
                            f->loc, "'{}' is named to the host: a parameter passed on the stack must have 8 bytes",
                            irf->name);
                    darwin_off += t->size;
                    slot_off += 8;
                }
        }
        if (!f->body && (names[0] || names[1])) {
            mod.host_imports[irf] = {names[0] ? text(names[0]) : String("env"), names[1] ? text(names[1]) : irf->name};
            for (usize k = 0; k < f->ty->params.size(); ++k)
                if (narrow_pointer(f->ty->params[k])) irf->params[k] = Ty::I32;
            if (narrow_pointer(f->ty->base)) irf->ret_ty = Ty::I32;
        }
        if (f->body && names[2]) {
            if (irf->c_abi) {
                mod.host_exports.push_back({irf, text(names[2])});
            } else {
                Function* w = host_wrapper(irf, f->ty);
                mod.funcs.push_back(w);
                mod.host_exports.push_back({w, text(names[2])});
            }
        }
    }
}

}
