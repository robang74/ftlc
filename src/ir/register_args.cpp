// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

#include "ir/passes.h"

#include "ir/util.h"
#include "ir/x86_vops.h"

namespace Ftl::IR {

template <class Pieces>
static int word_bytes(const Pieces& ps, usize most) {
    if (!target_floats_in_own_registers || ps.size() < 2 || ps.size() > most) return 8;
    for (usize k = 0; k < ps.size(); ++k)
        if (ps[k].mem != Ty::F32 || usize(ps[k].offset) != 4 * k) return 8;
    return 4;
}
constexpr usize most_arg_words = 4, most_ret_words = 2;
template <class Pieces>
static int reg_words(const Pieces& ps, Ty* ty, bool* pair, usize most = most_arg_words) {
    int bytes = word_bytes(ps, most);
    for (int w = 0; w < 4; ++w) ty[w] = Ty::None, pair[w] = false;
    if (ps.size() == 1 && ps[0].mem == Ty::V128) return ty[0] = Ty::V128, 1;
    int n = 0, nf32[4] = {}, nf64[4] = {}, nint[4] = {};
    bool wide[4] = {}, f32_odd[4] = {};
    for (const Function::RetPiece& p : ps) {
        int w = p.offset / bytes;
        n = max(n, w + 1);
        if (p.mem == Ty::F32) ++nf32[w], f32_odd[w] |= p.offset % bytes != 0;
        else if (p.mem == Ty::F64) ++nf64[w];
        else ++nint[w];
        wide[w] |= p.offset % 8 + ty_size(p.mem) > 4;
    }
    for (int w = 0; w < n; ++w) {
        if (!nint[w] && nf64[w] == 1 && !nf32[w]) ty[w] = Ty::F64;
        else if (!nint[w] && !nf64[w] && nf32[w] == 1 && !f32_odd[w]) ty[w] = Ty::F32;
        else if ((target_has_x86_vector_ops || target_has_neon) && !nint[w] && !nf64[w] && nf32[w] == 2) ty[w] = Ty::F64, pair[w] = true;
        else if (!nf32[w] && !nf64[w] && !nint[w]) ty[w] = Ty::I64;
        else ty[w] = wide[w] ? Ty::I64 : Ty::I32;
    }
    return n;
}

namespace {
Inst* float_lane(IRBuilder& ib, Inst* x) {
    Inst* s = ib.make(Op::Splat, Ty::V128, {x});
    s->mem = x->ty;
    set_imm(s, splat_low_any);
    return s;
}
Inst* low_lane(IRBuilder& ib, Inst* v, Ty t) {
    Inst* r = ib.make(Op::VToInt, t, {v});
    set_imm(r, i64(t == Ty::F32 ? VToIntKind::LowF32 : VToIntKind::LowF64));
    return r;
}
template <class Pieces>
void unpack_words(IRBuilder ib, const Pieces& ps, Inst** w, const Ty* wty, const bool* pair, Inst* base, usize most = most_arg_words) {
    int bytes = word_bytes(ps, most);
    for (const Function::RetPiece& pc : ps) {
        int j = pc.offset / bytes;
        Inst* v = w[j];
        if (pc.mem == Ty::V128) {
            ib.store(pc.mem, base, v);
            continue;
        }
        if (pair[j]) {
            Inst* x = float_lane(ib, v);
            if (pc.offset % 8) {
                x = ib.make(Op::VOp, Ty::V128, {x, x});
                set_imm(x, x86_vop_shufps(target_has_neon ? 0x55 : 1));
            }
            v = low_lane(ib, x, Ty::F32);
        } else if (wty[j] != Ty::F32) {
            if (pc.offset % 8) v = ib.make(Op::Shr, wty[j], {v, ib.constant(wty[j], pc.offset % 8 * 8)});
            if (pc.mem == Ty::F64 && v->ty != Ty::F64) v = ib.make(Op::Bitcast, Ty::F64, {v});
            else if (pc.mem != Ty::I64 && v->ty == Ty::I64) v = ib.make(Op::Trunc, Ty::I32, {v});
            if (pc.mem == Ty::F32) v = ib.make(Op::Bitcast, Ty::F32, {v});
            if (pc.mem == Ty::I8) v = ib.make(pc.sign ? Op::SExt8 : Op::ZExt8, Ty::I32, {v});
            if (pc.mem == Ty::I16) v = ib.make(pc.sign ? Op::SExt16 : Op::ZExt16, Ty::I32, {v});
        }
        if (pc.mem == Ty::F32) v = ib.make(Op::FExt, Ty::F64, {v});
        ib.store(pc.mem, ib.offset(base, pc.offset), v);
    }
}
template <class Pieces>
void pack_words(
    IRBuilder ib, const Pieces& ps, Inst** w, const Ty* wty, const bool* pair, Inst* base, Inst* const* vals, usize most = most_arg_words
) {
    int bytes = word_bytes(ps, most);
    w[0] = w[1] = w[2] = w[3] = nullptr;
    Inst* lo[4] = {};
    for (usize pi = 0; pi < ps.size(); ++pi) {
        const Function::RetPiece& p = ps[pi];
        int k = p.offset / bytes;
        if (p.mem == Ty::V128) {
            w[k] = vals ? vals[pi] : ib.load(p.mem, p.mem, base, false);
            continue;
        }
        bool sse = wty[k] == Ty::F32 || wty[k] == Ty::F64;
        Ty lt = p.mem == Ty::I64 || p.mem == Ty::F64 ? p.mem : p.mem == Ty::F32 ? Ty::F64 : Ty::I32;
        Inst* l = vals ? vals[pi] : ib.load(lt, p.mem, ib.offset(base, p.offset), p.sign);
        if (p.mem == Ty::F32) l = ib.make(Op::FTrunc, Ty::F32, {l});
        if (sse) {
            if (!pair[k]) {
                w[k] = l;
            } else if (!lo[k]) {
                lo[k] = l;
            } else {
                Inst *x = float_lane(ib, p.offset % 8 ? lo[k] : l), *y = float_lane(ib, p.offset % 8 ? l : lo[k]);
                Inst* u = ib.make(Op::VOp, Ty::V128, {x, y});
                set_imm(u, x86_vop_unpcklps);
                w[k] = low_lane(ib, u, Ty::F64);
            }
            continue;
        }
        if (l->ty == Ty::F32) l = ib.make(Op::Bitcast, Ty::I32, {l});
        if (l->ty == Ty::F64) l = ib.make(Op::Bitcast, Ty::I64, {l});
        if ((vals || p.sign) && p.mem == Ty::I8) l = ib.make(Op::ZExt8, Ty::I32, {l});
        if ((vals || p.sign) && p.mem == Ty::I16) l = ib.make(Op::ZExt16, Ty::I32, {l});
        if (wty[k] == Ty::I64 && l->ty == Ty::I32) l = ib.make(Op::ZExt, Ty::I64, {l});
        if (p.offset % 8) l = ib.make(Op::Shl, wty[k], {l, ib.constant(wty[k], p.offset % 8 * 8)});
        w[k] = w[k] ? ib.make(Op::Or, wty[k], {w[k], l}) : l;
    }
    for (int k = 0; k < 4; ++k)
        if (!w[k] && wty[k] != Ty::None) w[k] = ib.constant(wty[k], 0);
}
}

static bool only_addressed(const Function& f, usize k) {
    InstMap<u8> addr(f);
    auto is = [&](const Inst* i) { return addr[i] != 0; };
    for (bool grew = true; grew;) {
        grew = false;
        for (const Inst* i : insts_of(f))
            if (!is(i)
                && ((i->op == Op::Arg && usize(i->imm) == k)
                    || (i->op == Op::Add && i->ops[1]->is_const() && is(i->ops[0]))))
                addr[i] = 1, grew = true;
    }
    for (const Inst* i : insts_of(f))
        for (usize j = 0; j < i->ops.size(); ++j) {
            if (!is(i->ops[j])) continue;
            bool ok = ((i->op == Op::Load || i->op == Op::Store) && j == 0)
                      || (i->op == Op::MemCopy && j < 2)
                      || (i->op == Op::Add && j == 0 && i->ops[1]->is_const());
            if (!ok) return false;
        }
    return true;
}

static Vec<Function*> abi_functions(Module& m);

void pass_in_registers(Module& m) {
    using Pieces = SmallVec<Function::RetPiece, 2>;
    struct Plan {
        Vec<Pieces> pieces;
        Vec<u8> align;
    };
    Vec<Function*> funcs = abi_functions(m);
    Vec<Plan> plans(funcs.size());
    bool any = false;
    for (usize fi = 0; fi < funcs.size(); ++fi) {
        Function& f = *funcs[fi];
        if (f.c_abi || f.arg_pieces.empty() || f.dispatch_arg >= 0) continue;
        Plan& pl = plans[fi];
        pl.pieces.resize(f.params.size());
        pl.align.resize(f.params.size(), 8);
        for (const Function::ArgPiece& a : f.arg_pieces)
            if (a.param < f.params.size() && f.params[a.param] == Ty::I64) {
                pl.pieces[a.param].push_back(a.p);
                pl.align[a.param] = a.align;
            }
        for (usize k = 0; k < pl.pieces.size(); ++k)
            if (!pl.pieces[k].empty() && (pl.pieces[k].back().offset >= 16 || pl.align[k] > 16)
                && !only_addressed(f, k))
                pl.pieces[k].clear();
        for (;;) {
            int gi = 0, xi = 0;
            for (usize k = 0; k < f.params.size(); ++k) {
                Ty wt[4];
                bool pr[4];
                int n = pl.pieces[k].empty() ? 0 : reg_words(pl.pieces[k], wt, pr, most_arg_words);
                if (!n) (f.params[k] == Ty::F64 || f.params[k] == Ty::F32 ? xi : gi)++;
                for (int j = 0; j < n; ++j) (wt[j] == Ty::F64 || wt[j] == Ty::F32 || wt[j] == Ty::V128 ? xi : gi)++;
            }
            if (gi <= target_int_arg_regs && xi <= target_fp_arg_regs) break;
            usize k = f.params.size();
            while (k > 0 && pl.pieces[k - 1].empty()) --k;
            if (k == 0) break;
            pl.pieces[k - 1].clear();
        }
        if (std::ranges::all_of(pl.pieces, [](const Pieces& ps) { return ps.empty(); })) continue;
        f.byval_plan = i32(fi);
        any = true;
    }
    if (!any) return;
    for_each_function(m, m.funcs, [&](Function& f) {
        if (f.byval_plan >= 0) {
            const Plan& pl = plans[f.byval_plan];
            usize np = f.params.size();
            Vec<i64> start(np, 0);
            Vec<Ty> params;
            Vec<u8> restrict_params, no_capture;
            Vec<u32> deref_params;
            for (usize k = 0; k < np; ++k) {
                start[k] = i64(params.size());
                Ty wt[4];
                bool pr[4];
                int n = pl.pieces[k].empty() ? 0 : reg_words(pl.pieces[k], wt, pr, most_arg_words);
                auto push = [&](Ty t, bool keep) {
                    params.push_back(t);
                    if (k < f.restrict_params.size()) restrict_params.push_back(keep ? f.restrict_params[k] : u8{0});
                    if (k < f.no_capture.size()) no_capture.push_back(keep ? f.no_capture[k] : u8{0});
                    if (k < f.deref_params.size()) deref_params.push_back(keep ? f.deref_params[k] : 0u);
                };
                if (!n) push(f.params[k], true);
                for (int j = 0; j < n; ++j) push(wt[j], false);
            }
            Block* entry = f.blocks[0];
            Vec<Inst*> slot(np, nullptr);
            for (usize k = 0; k < np; ++k) {
                if (pl.pieces[k].empty()) continue;
                Inst* s = f.new_inst(Op::Alloca, ptr_ty);
                s->imm = 32;
                s->set_align(min<u32>(pl.align[k], 16));
                s->block = entry;
                slot[k] = s;
            }
            for (Inst* i : insts_of(f)) {
                if (usize k = usize(i->imm); i->op == Op::Arg && k < np)
                    slot[k] ? kill(i) : set_imm(i, start[k]);
                for (Inst* const& o : i->ops)
                    if (o->op == Op::Arg && o->dead)
                        set_operand(i, usize(&o - i->ops.data()), slot[o->imm]);
            }
            entry->erase_if([](const Inst* i) { return i->op == Op::Arg && i->dead; });
            usize at = entry->count_leading(Op::Arg);
            struct Words {
                usize k;
                Inst* w[4];
                Ty wt[4];
                bool pr[4];
            };
            Vec<Words> words_of;
            for (usize k = 0; k < np; ++k) {
                if (!slot[k]) continue;
                Words& ws = words_of.emplace_back(Words{.k = k});
                int n = reg_words(pl.pieces[k], ws.wt, ws.pr, most_arg_words);
                for (int j = 0; j < n; ++j) {
                    ws.w[j] = IRBuilder(f).at(entry, at).make(Op::Arg, ws.wt[j]);
                    set_imm(ws.w[j], start[k] + j);
                }
            }
            for (Words& ws : words_of) {
                entry->insert_at(at++, slot[ws.k]);
                unpack_words(IRBuilder(f).at(entry, at), pl.pieces[ws.k], ws.w, ws.wt, ws.pr, slot[ws.k], most_arg_words);
            }
            f.params = params;
            if (!f.restrict_params.empty()) f.restrict_params = restrict_params;
            if (!f.deref_params.empty()) f.deref_params = deref_params;
            if (!f.no_capture.empty()) f.no_capture = no_capture;
        }
        Vec<u32> uses;
        auto private_temp = [&](const Inst* t, const Inst* c) {
            return t->op == Op::Alloca && uses[t->id] == 2 && contains(c->ops, t);
        };
        auto copied_from = [&](Block* b, usize k, Inst* c, Inst* t, const Pieces& ps) -> Inst* {
            if (!private_temp(t, c)) return nullptr;
            for (usize q = k; q-- > 0;) {
                Inst* i = b->insts[q];
                if (i->op == Op::MemCopy && i->ops[0] == t) {
                    for (const Function::RetPiece& p : ps)
                        if (p.offset + ty_size(p.mem) > u64(i->imm)) return nullptr;
                    return i;
                }
                if (i->op == Op::MemCopy ? !private_temp(i->ops[0], c) : has_side_effects(i->op)) return nullptr;
            }
            return nullptr;
        };
        auto stored_values = [&](Block* b, usize k, Inst* c, Inst* t, const Pieces& ps, Inst** vals) {
            if (t->op != Op::Alloca || std::ranges::count(c->ops, t) != 1) return false;
            u32 need = uses[t->id] - 1, seen = 0;
            SmallVec<Inst*, 4> stores, adds;
            for (usize pi = 0; pi < ps.size(); ++pi) vals[pi] = nullptr;
            for (usize q = k; q-- > 0 && seen < need;) {
                Inst* i = b->insts[q];
                if (i->op == Op::Add && i->ops[0] == t) {
                    if (!contains(adds, i)) return false;
                    ++seen;
                    continue;
                }
                if (i->op != Op::Store) continue;
                Inst* a = i->ops[0];
                u64 off = 0;
                if (a != t) {
                    if (a->op != Op::Add || a->ops[0] != t || !a->ops[1]->is_const()
                        || uses[a->id] != 1)
                        continue;
                    off = u64(a->ops[1]->imm);
                }
                if (i->ops[1] == t || i->lifetime) return false;
                if (a == t) ++seen;
                else adds.push_back(a);
                stores.push_back(i);
                u64 end = off + ty_size(i->mem);
                for (usize pi = 0; pi < ps.size(); ++pi) {
                    const Function::RetPiece& p = ps[pi];
                    if (p.offset + ty_size(p.mem) <= off || end <= p.offset) continue;
                    if (p.offset != off || p.mem != i->mem) return false;
                    if (!vals[pi]) vals[pi] = i->ops[1];
                }
            }
            if (seen != need) return false;
            for (usize pi = 0; pi < ps.size(); ++pi) {
                Inst* v = vals[pi];
                Ty mem = ps[pi].mem;
                Ty want = mem == Ty::I64 || mem == Ty::V128                   ? mem
                          : mem == Ty::F64 || mem == Ty::F32                    ? Ty::F64
                          : mem == Ty::I32 || mem == Ty::I8 || mem == Ty::I16 ? Ty::I32
                                                                              : Ty::None;
                if (!v || want == Ty::None || v->ty != want) return false;
            }
            for (Inst* i : stores) kill(i);
            for (Inst* i : adds) kill(i);
            return true;
        };
        check_calls(f);
        if (none_of(f.calls, [](const Inst* c) { return c->callee && c->callee->byval_plan >= 0; })) return;
        for (Block* b : f.blocks) {
            bool erase = false;
            for (usize k = 0; k < b->insts.size(); ++k) {
                Inst* c = b->insts[k];
                if (c->op != Op::Call || !c->callee || c->callee->c_abi || c->callee->byval_plan < 0) continue;
                const Plan& pl = plans[c->callee->byval_plan];
                if (c->ops.size() != pl.pieces.size()) fatal("internal: pass_in_registers: call arity");
                if (uses.empty()) {
                    uses.resize(usize(f.next_id), 0);
                    for (Inst* i : insts_of(f))
                        for (Inst* o : i->ops)
                            if (o->op == Op::Alloca || o->op == Op::Add) ++uses[o->id];
                }
                OpList ops;
                usize at = k;
                for (usize j = 0; j < c->ops.size(); ++j) {
                    if (pl.pieces[j].empty()) {
                        ops.push_back(c->ops[j]);
                        continue;
                    }
                    Ty wt[4];
                    bool pr[4];
                    int n = reg_words(pl.pieces[j], wt, pr, most_arg_words);
                    Inst* w[4];
                    Inst* from = c->ops[j];
                    Inst* vals[16];
                    bool stored = false;
                    if (Inst* mc = copied_from(b, k, c, from, pl.pieces[j])) {
                        from = mc->ops[1];
                        kill(mc), erase = true;
                    } else if (pl.pieces[j].size() <= 16 && stored_values(b, k, c, from, pl.pieces[j], vals)) {
                        stored = erase = true;
                    }
                    pack_words(IRBuilder(f).at(b, at), pl.pieces[j], w, wt, pr, from, stored ? vals : nullptr,
                               most_arg_words);
                    for (int q = 0; q < n; ++q) ops.push_back(w[q]);
                }
                edit_ops(c, [&](OpList& o) { o = std::move(ops); });
                k = at;
            }
            if (erase)
                b->erase_if([](const Inst* i) {
                    return i->dead && (i->op == Op::MemCopy || i->op == Op::Store || i->op == Op::Add);
                });
        }
    });
    for (Function* f : funcs) f->byval_plan = -1;
}



static Vec<Function*> abi_functions(Module& m) {
    Vec<Function*> all = m.funcs;
    for (Function* f : m.funcs)
        for (Block* b : f->blocks)
            for (Inst* i : b->insts)
                if (i->op == Op::Call && i->callee && !std::ranges::contains(all, i->callee))
                    all.push_back(i->callee);
    return all;
}

namespace {
struct CPlan {
    Vec<SmallVec<Function::RetPiece, 2>> pieces;
    Vec<u8> align;
    Vec<u8> stack_words;
    Vec<u32> stack_size;
    Vec<u8> stack_align;
    bool any = false;
};

Inst* c_load_chunk(IRBuilder ib, Inst* base, u32 off, u32 len) {
    auto load1 = [&](u32 at, u32 n) -> Inst* {
        Inst* addr = ib.offset(base, at);
        if (n == 1) return ib.make(Op::ZExt, Ty::I64, {ib.load(Ty::I32, Ty::I8, addr, false)});
        if (n == 2) return ib.make(Op::ZExt, Ty::I64, {ib.load(Ty::I32, Ty::I16, addr, false)});
        if (n == 4) return ib.make(Op::ZExt, Ty::I64, {ib.load(Ty::I32, Ty::I32, addr, false)});
        return ib.load(Ty::I64, Ty::I64, addr, false);
    };
    if (len == 1 || len == 2 || len == 4 || len == 8) return load1(off, len);
    Inst* res = nullptr;
    u32 at = 0, left = len;
    for (u32 c = 4; c; c /= 2)
        while (left >= c) {
            Inst* v = load1(off + at, c);
            if (at) v = ib.make(Op::Shl, Ty::I64, {v, ib.constant(Ty::I64, i64(at) * 8)});
            res = res ? ib.make(Op::Or, Ty::I64, {res, v}) : v;
            at += c, left -= c;
        }
    return res;
}
}

void pass_in_registers_c(Module& m) {
    Vec<Function*> funcs = abi_functions(m);
    Vec<CPlan> plans(funcs.size());
    for (usize fi = 0; fi < funcs.size(); ++fi) {
        Function& f = *funcs[fi];
        CPlan& pl = plans[fi];
        if (!f.c_abi) { f.c_byval_plan = -1; continue; }
        pl.pieces.resize(f.params.size());
        pl.align.assign(f.params.size(), 8);
        pl.stack_words.assign(f.params.size(), 0);
        pl.stack_size.assign(f.params.size(), 0);
        pl.stack_align.assign(f.params.size(), 8);
        for (const Function::ArgPiece& a : f.arg_pieces)
            if (a.param < f.params.size() && f.params[a.param] == Ty::I64) {
                pl.pieces[a.param].push_back(a.p);
                pl.align[a.param] = max<u8>(pl.align[a.param], a.align);
            }
        for (const Function::StackAgg& s : f.stack_aggs)
            if (s.param < f.params.size()) {
                pl.stack_words[s.param] = u8((s.size + 7) / 8);
                pl.stack_size[s.param] = s.size;
                pl.stack_align[s.param] = s.align;
            }
        for (usize k = 0; k < pl.pieces.size(); ++k)
            if (!pl.pieces[k].empty() || pl.stack_words[k]) pl.any = true;
        f.c_byval_plan = pl.any ? i32(fi) : -1;
    }
    for (usize fi = 0; fi < funcs.size(); ++fi) {
        Function& f = *funcs[fi];
        CPlan& pl = plans[fi];
        if (!f.c_abi || !pl.any) continue;
        usize np = f.params.size();
        ThinVec<Ty> old_params = f.params;
        ThinVec<Ty> params;
        Vec<u8> param_stack;
        Vec<i64> start(np, 0);
        Vec<u8> new_restrict, new_nocap;
        Vec<u32> new_deref;
        // Rebuild metadata vectors explicitly with old-index mapping.
        new_restrict.clear();
        new_nocap.clear();
        new_deref.clear();
        for (usize k = 0; k < np; ++k) {
            start[k] = i64(params.size());
            Ty wt[4] = {};
            bool pr[4] = {};
            int n = pl.pieces[k].empty() ? 0 : reg_words(pl.pieces[k], wt, pr);
            if (!n && !pl.stack_words[k]) {
                params.push_back(old_params[k]);
                param_stack.push_back(0);
                if (!f.restrict_params.empty()) new_restrict.push_back(f.restrict_params[k]);
                if (!f.no_capture.empty()) new_nocap.push_back(k < f.no_capture.size() ? f.no_capture[k] : 0);
                if (!f.deref_params.empty()) new_deref.push_back(k < f.deref_params.size() ? f.deref_params[k] : 0);
            } else if (n) {
                for (int q = 0; q < n; ++q) {
                    params.push_back(wt[q]);
                    param_stack.push_back(0);
                    if (!f.restrict_params.empty()) new_restrict.push_back(0);
                    if (!f.no_capture.empty()) new_nocap.push_back(0);
                    if (!f.deref_params.empty()) new_deref.push_back(0);
                }
            } else {
                for (u8 q = 0; q < pl.stack_words[k]; ++q) {
                    params.push_back(Ty::I64);
                    param_stack.push_back(1);
                    if (!f.restrict_params.empty()) new_restrict.push_back(0);
                    if (!f.no_capture.empty()) new_nocap.push_back(0);
                    if (!f.deref_params.empty()) new_deref.push_back(0);
                }
            }
        }
        if (!f.restrict_params.empty()) f.restrict_params = std::move(new_restrict);
        if (!f.no_capture.empty()) f.no_capture = std::move(new_nocap);
        if (!f.deref_params.empty()) f.deref_params = std::move(new_deref);
        f.params = std::move(params);
        f.param_stack = std::move(param_stack);
        if (f.blocks.empty()) continue;
        Block* entry = f.blocks[0];
        Vec<Inst*> slot(np, nullptr);
        for (usize k = 0; k < np; ++k) {
            if (pl.pieces[k].empty() && !pl.stack_words[k]) continue;
            Inst* s = f.new_inst(Op::Alloca, ptr_ty);
            u32 sz = pl.stack_words[k] ? pl.stack_size[k] : 32;
            sz = (sz + 7) & ~u32{7};
            s->imm = sz ? sz : 8;
            s->set_align(min<u32>(max<u32>(pl.align[k], pl.stack_align[k]), 16));
            s->block = entry;
            slot[k] = s;
        }
        for (Inst* i : insts_of(f)) {
            usize k = i->op == Op::Arg ? usize(i->imm) : ~usize{0};
            if (k < np) {
                if (slot[k]) kill(i);
                else set_imm(i, start[k]);
            }
        }
        for (Inst* i : insts_of(f))
            for (Inst* const& o : i->ops)
                if (o->op == Op::Arg && o->dead && usize(o->imm) < np && slot[o->imm])
                    set_operand(i, usize(&o - i->ops.data()), slot[o->imm]);
        entry->erase_if([](const Inst* i) { return i->op == Op::Arg && i->dead; });
        usize at = entry->count_leading(Op::Arg);
        struct ArgBuild {
            usize k;
            Inst* w[4] = {};
            Ty wt[4] = {};
            bool pr[4] = {};
            bool pair[4] = {};
            Vec<Inst*> stack;
        };
        Vec<ArgBuild> builds;
        for (usize k = 0; k < np; ++k) {
            if (!slot[k]) continue;
            ArgBuild& b = builds.emplace_back();
            b.k = k;
            if (pl.pieces[k].empty()) {
                for (u8 q = 0; q < pl.stack_words[k]; ++q) {
                    Inst* a = IRBuilder(f).at(entry, at).make(Op::Arg, Ty::I64);
                    set_imm(a, start[k] + q);
                    b.stack.push_back(a);
                }
            } else {
                int n = reg_words(pl.pieces[k], b.wt, b.pr);
                for (int q = 0; q < n; ++q) {
                    Inst* a = IRBuilder(f).at(entry, at).make(Op::Arg, b.wt[q]);
                    set_imm(a, start[k] + q);
                    b.w[q] = a;
                }
            }
        }
        for (ArgBuild& b : builds) {
            entry->insert_at(at++, slot[b.k]);
            if (pl.pieces[b.k].empty()) {
                IRBuilder ib = IRBuilder(f).at(entry, at);
                for (u32 q = 0; q < b.stack.size(); ++q) {
                    Inst* addr = ib.offset(slot[b.k], i64(q) * 8);
                    ib.store(Ty::I64, addr, b.stack[q]);
                }
            } else {
                unpack_words(IRBuilder(f).at(entry, at), pl.pieces[b.k], b.w, b.wt, b.pr, slot[b.k]);
            }
        }
    }
    for (usize fi = 0; fi < funcs.size(); ++fi) {
        Function& f = *funcs[fi];
        if (f.blocks.empty()) continue;
        for (Block* b : f.blocks) {
            for (usize k = 0; k < b->insts.size(); ++k) {
                Inst* c = b->insts[k];
                if (c->op != Op::Call || !c->callee || c->callee->c_byval_plan < 0) continue;
                const CPlan& pl = plans[c->callee->c_byval_plan];
                usize at = k;
                OpList ops;
                for (usize j = 0; j < c->ops.size(); ++j) {
                    Inst* from = c->ops[j];
                    if (j < pl.pieces.size() && !pl.pieces[j].empty()) {
                        Ty wt[4] = {};
                        bool pr[4] = {};
                        int n = reg_words(pl.pieces[j], wt, pr);
                        Inst* w[4] = {};
                        pack_words(IRBuilder(f).at(b, at), pl.pieces[j], w, wt, pr, from, nullptr);
                        for (int q = 0; q < n; ++q) ops.push_back(w[q]);
                    } else if (j < pl.stack_words.size() && pl.stack_words[j]) {
                        IRBuilder ib = IRBuilder(f).at(b, at);
                        u32 size = pl.stack_size[j], off = 0;
                        while (off < size) {
                            u32 len = std::min<u32>(8, size - off);
                            ops.push_back(c_load_chunk(ib, from, off, len));
                            off += 8;
                        }
                    } else {
                        ops.push_back(from);
                    }
                }
                edit_ops(c, [&](OpList& o) { o = std::move(ops); });
                k = at;
            }
        }
    }
}

void return_in_registers(Module& m, bool calls_listed) {
    Vec<Function*> funcs = abi_functions(m);
    bool any = false;
    for (Function* f : funcs) {
        if (f->attrs & (FnAttr::Pure | FnAttr::Const)) f->reg_ret = false;
        any |= f->reg_ret;
    }
    if (!any) return;
    for (Function* fp : funcs) {
        Function& f = *fp;
        Ty wty[4];
        bool pair[4];
        if (f.reg_ret) {
            int n = reg_words(f.ret_pieces, wty, pair, most_ret_words);
            if (!f.blocks.empty()) {
                Block* entry = f.blocks[0];
                Inst* slot = f.new_inst(Op::Alloca, ptr_ty);
                slot->imm = 16;
                slot->set_align(max<u32>(f.ret_align, 8));
                usize first = entry->count_leading(Op::Arg);
                entry->insert_at(first, slot);
                for (Inst* i : insts_of(f)) {
                    if (i->op == Op::Arg) i->imm == 0 ? kill(i) : set_imm(i, i->imm - 1);
                    for (Inst* const& o : i->ops)
                        if (o->op == Op::Arg && o->dead) set_operand(i, usize(&o - i->ops.data()), slot);
                }
                for (Block* b : f.blocks) {
                    b->erase_if([](const Inst* i) { return i->op == Op::Arg && i->dead; });
                    Inst* r = b->terminator();
                    if (!r || r->op != Op::Ret) continue;
                    usize at = b->insts.size() - 1;
                    Inst* w[4];
                    pack_words(IRBuilder(f).at(b, at), f.ret_pieces, w, wty, pair, slot, nullptr, most_ret_words);
                    set_operands(r, w, w + n);
                }
            }
            if (!f.params.empty()) f.params.erase(f.params.begin());
            if (!f.param_stack.empty()) f.param_stack.erase(f.param_stack.begin());
            if (!f.restrict_params.empty()) f.restrict_params.erase(f.restrict_params.begin());
            if (!f.deref_params.empty()) f.deref_params.erase(f.deref_params.begin());
            if (!f.no_capture.empty()) f.no_capture.erase(f.no_capture.begin());
            if (f.dispatch_arg > 0) --f.dispatch_arg;
            f.ret_ty = n ? wty[0] : Ty::None;
            f.sret_size = 0;
        }
        if (calls_listed) {
            check_calls(f);
            if (none_of(f.calls, [](const Inst* c) { return c->callee && c->callee->reg_ret; })) continue;
        }
        for (Block* b : f.blocks)
            for (usize k = 0; k < b->insts.size(); ++k) {
                Inst* c = b->insts[k];
                if (c->op != Op::Call || !c->callee || !c->callee->reg_ret || c->ops.empty()) continue;
                const Function& g = *c->callee;
                int n = reg_words(g.ret_pieces, wty, pair, most_ret_words);
                Inst* p = c->ops[0];
                erase_operand(c, 0);
                set_ty(c, n ? wty[0] : Ty::None);
                usize at = k + 1;
                Inst* w[2] = {c, n == 2 ? IRBuilder(f).at(b, at).make(Op::CallHi, wty[1], {c}) : nullptr};
                f.has_call_hi |= n == 2;
                unpack_words(IRBuilder(f).at(b, at), g.ret_pieces, w, wty, pair, p, most_ret_words);
                k = at - 1;
            }
    }
}

}
