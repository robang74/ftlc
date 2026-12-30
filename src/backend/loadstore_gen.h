// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

// What the code generators of the load/store targets (arm64, RISC-V) share: which values are made in place, saves
// around calls, where the frame is needed, the moves between blocks, and the loop over the blocks. The target makes
// the instructions: move, inst, prologue, epilogue, frame_facts, ... are its own.
#pragma once
#include "backend/funcalloc.h"
#include "ir/util.h"

namespace Ftl::Backend {

constexpr i32 V = 32;

inline bool is_fp(Ty t) { return t == Ty::F64 || t == Ty::F32; }
inline bool in_v(Ty t) { return is_fp(t) || is_vec_ty(t); }
inline u32 log2_size(Ty t) { return u32(std::countr_zero(ty_size(t))); }
inline i32 next_arg(bool fp, u32 (&n)[3]) { return n[fp] < 8 ? i32(n[fp]++) : -1 - i32(n[2]++); }
// The place of argument k of the call c. macOS passes the variable arguments of its own functions on the stack.
inline i32 next_call_arg(const Inst* c, usize k, bool fp, u32 (&n)[3]) {
    if (target_os_macos && c->callee && c->callee->undefined && c->callee->variadic && k >= c->callee->fixed_params)
        return -1 - i32(n[2]++);
    return next_arg(fp, n);
}

enum class Fold : u8 { None, Remat, Fused, Address, Index, Operand, Page, Low };
inline bool reads_operands(Fold k) { return k != Fold::None && k != Fold::Remat; }

template <class Target>
class LoadStoreGen : public FuncAlloc<Target> {
   protected:
    using Base = FuncAlloc<Target>;
    using typename Base::CallSave;
    using typename Base::SegEvent;
    using Base::f_, Base::opt_, Base::any_split_, Base::loc_, Base::pos_, Base::block_from_,
          Base::block_regions_, Base::region_children_, Base::split_home_, Base::def_slot_, Base::any_def_slot_,
          Base::seg_at_, Base::slot_of_, Base::block_segs_, Base::pre_loads_, Base::entry_loads_,
          Base::loop_slot_, Base::home_loc_, Base::uses_, Base::remat_, Base::n_spills_, Base::used_mask_,
          Base::intervals_, Base::inst_of_, Base::call_positions_, Base::call_saves_, Base::call_block_,
          Base::first_save_slot_, Base::exits_, Base::rf_, Base::dom, Base::block_freq, Base::loc_at,
          Base::split_moves, Base::wrap_regions, Base::find_def_slots;
    using Base::t;

    const Module& mod_;
    bool optimized_;
    Vec<Fold> skip_;
    usize at_ = 0;
    Vec<usize> block_pos_;
    Vec<i64> alloca_off_;
    i64 spill_off_ = 0, slot_ = 8;
    u32 align_ = 16;
    bool frame_ = false, record_ = true;
    bool may_tail_ = false;
    bool facts_ = false, has_call_ = false, needs_fp_ = false, stack_params_ = false;
    Inst* tail_ret_ = nullptr;
    Vec<u32> saved_int_, saved_fp_;

    LoadStoreGen(Function& f, const Module& m, bool optimized) : Base(f, false), mod_(m), optimized_(optimized) {}

    i64 slot_off(i32 l) const { return spill_off_ + slot_ * (-1 - l); }
    static i32 arg_reg(bool fp, i32 k) { return (fp ? V : 0) + Target::first_arg_reg + k; }
    bool stack_params() { return t().frame_facts(), stack_params_; }
    bool frame_can_move() { return t().frame_facts(), has_call_ && wrappable(); }
    bool wrappable() const { return opt_ && !stack_params_ && !needs_fp_ && !f_.calls_setjmp; }

    bool folded(usize id) const { return skip_[id] != Fold::None; }
    template <class F>
    void for_each_use(Inst* i, F&& fn) {
        for_each_use_by(i, [&](Inst*, Inst* o) { fn(o); });
    }
    template <class F>
    void for_each_use_by(Inst* i, F&& fn) {
        if (i->op == Op::CallHi) return;
        for (Inst* o : i->ops) {
            Fold s = skip_[o->id];
            if (s == Fold::None) fn(i, o);
            else if (reads_operands(s)) for_each_use_by(o, fn);
        }
    }
    static bool calls(const Inst* i) {
        return i->op == Op::Call || i->op == Op::Syscall || (i->op == Op::MemCopy && i->imm >= 128);
    }
    static bool fixed_reg_op(Op op) { return op == Op::Call || op == Op::Syscall || op == Op::MemCopy; }
    void operand_hints(Inst* i) {
        auto hint = [&](Inst* o, i32 r) {
            if (!folded(o->id) && intervals_[o->id].fixed_hint < 0) intervals_[o->id].fixed_hint = i8(r);
        };
        if (i->op == Op::Ret)
            for (usize k = 0; k < i->ops.size() && k < 2; ++k) hint(i->ops[k], result_reg(i->ops[0], k ? i->ops[1] : nullptr));
        if (i->op == Op::Call) {
            u32 n[3] = {};
            for (usize k = 0; k < i->ops.size(); ++k) {
                Inst* o = i->ops[k];
                if (i32 r = next_call_arg(i, k, is_fp(o->ty), n); r >= 0) hint(o, arg_reg(is_fp(o->ty), r));
            }
        }
    }
    void arg_hints() {
        Vec<i32> reg(f_.params.size(), -1);
        u32 n[3] = {};
        for (usize k = 0; k < f_.params.size(); ++k)
            if (i32 r = next_arg(is_fp(f_.params[k]), n); r >= 0) reg[k] = arg_reg(is_fp(f_.params[k]), r);
        for (Inst* i : f_.blocks[0]->insts)
            if (i->op == Op::Arg && usize(i->imm) < reg.size() && reg[i->imm] >= 0)
                intervals_[i->id].fixed_hint = i8(reg[i->imm]);
    }
    f32 spill_cost(i32 v) {
        Inst* d = inst_of_[v];
        f32 c = d && d->block && d->op != Op::Phi ? 0.5f * block_freq(d->block) : 0;
        for_each_reader(v, [&](const Block* b, const Inst*) { c += block_freq(b); });
        return c;
    }
    template <class F>
    void for_each_reader(i32 v, F&& fn, int depth = 0) {
        for (Inst* u : uses_[v]) {
            if (!u->block || u->op == Op::Phi) continue;
            if (reads_operands(skip_[u->id]) && depth < 8) for_each_reader(u->id, fn, depth + 1);
            else fn(u->block, u);
        }
    }
    template <class F>
    void split_uses(i32 v, F&& add) {
        const Inst* d = inst_of_[v];
        for_each_reader(v, [&](const Block* b, const Inst* u) {
            if (d && d->op == Op::Const && t().imm_use(u, d)) return;
            add(b);
        });
    }
    bool lone_switch() const {
        return any_of(f_.blocks, [](const Block* b) {
            return b->succs.size() == 1 && b->terminator() && b->terminator()->op == Op::Switch;
        });
    }
    static bool is_xmm_ty(Ty t) { return in_v(t); }
    static bool reads_slot_operand(const Inst*, const Inst*) { return false; }
    static const Block* edge_owner(const Block* p, const Block* s) { return p->succs.size() != 1 ? s : p; }
    static bool table_target(i32) { return false; }
    static bool is_table_root(const Block*) { return false; }
    static bool table_touch(const Block*) { return false; }
    static constexpr bool follow_outer_part = true;
    static bool rematerializable(const Inst* i) {
        return i->op == Op::Const || i->op == Op::FConst || i->op == Op::GlobalAddr || i->op == Op::StrAddr;
    }
    enum RematKind : u8 { RematValue = 1, RematChild = 2 };
    void finish_allocation() {
        for (i32 l : loc_)
            if (l >= 0) used_mask_ |= RegMask{1} << l;
        remat_.assign(usize(f_.next_id), 0);
        for (Inst* i : insts_of(f_))
            if (rematerializable(i) && skip_[i->id] == Fold::None && is_slot(loc_[i->id]))
                skip_[i->id] = Fold::Remat, remat_[i->id] = RematValue;
        if (!opt_) return;
        if (any_split_)
            for (const auto& list : region_children_)
                for (auto& [v, c] : list) {
                    usize u = usize(v);
                    const Inst* i = inst_of_[u];
                    if (!remat_[u] && is_slot(loc_[c]) && loc_[u] >= 0 && skip_[u] == Fold::None && i
                        && rematerializable(i))
                        remat_[u] = RematChild;
                }
        assign_call_saves();
        find_def_slots();
    }
    void assign_call_saves() {
        call_saves_.clear();
        first_save_slot_ = n_spills_;
        if (call_positions_.empty()) return;
        const Vec<i32>& c = call_positions_;
        for (usize v = 0; v < intervals_.size(); ++v) {
            const LiveInterval& iv = intervals_[v];
            if (!iv.saved || loc_[v] < 0) continue;
            if (call_saves_.empty()) call_saves_.assign(c.size(), {});
            i32 slot = n_spills_++;
            usize root = v;
            while (intervals_[root].parent >= 0) root = usize(intervals_[root].parent);
            Inst* k = inst_of_[root];
            save_vals_.push_back(k);
            if (k && !rematerializable(k)) k = nullptr;
            Vec<i32> stored_in;
            for (const LiveRange& r : iv.ranges)
                for (auto it = std::lower_bound(c.begin(), c.end(), r.from); it != c.end() && *it < r.to; ++it) {
                    usize j = usize(it - c.begin());
                    call_saves_[j].push_back({k, slot, i8(loc_[v])});
                    if (iv.parent >= 0 || k) continue;
                    i32 bj = call_block_[j];
                    bool stored = any_of(stored_in, [&](i32 q) {
                        return dom(f_.blocks[q], f_.blocks[bj]);
                    });
                    call_saves_[j].back().dom_saved = stored;
                    if (!stored && stored_in.size() < 8) stored_in.push_back(bj);
                }
        }
    }
    const Vec<CallSave>* saves_at(const Inst* i) const {
        if (call_saves_.empty()) return nullptr;
        auto it = std::ranges::lower_bound(call_positions_, pos_[i->id]);
        return &call_saves_[it - call_positions_.begin()];
    }
    void save_before_call(const Inst* i) {
        if (const Vec<CallSave>* s = saves_at(i))
            for (const CallSave& cs : *s)
                if (!cs.konst && (!cs.dom_saved || wrap_)) t().move(-1 - cs.slot, cs.reg, saved_val(cs));
    }
    void restore_after_call(const Inst* i) {
        if (const Vec<CallSave>* s = saves_at(i))
            for (const CallSave& cs : *s) t().move(cs.reg, cs.konst ? no_loc : -1 - cs.slot, cs.konst ? cs.konst : saved_val(cs));
    }
    const Inst* saved_val(const CallSave& cs) const { return save_vals_[cs.slot - first_save_slot_]; }
    Vec<const Inst*> save_vals_;

    bool tail_call(const Inst* c) const {
        if (c->op != Op::Call || !may_tail_ || !c->block) return false;
        const Vec<Inst*>& v = c->block->insts;
        usize k = v.size();
        while (k > 0 && v[k - 1]->dead) --k;
        if (k < 2 || v[k - 1]->op != Op::Ret) return false;
        const Inst* r = v[--k];
        while (k > 0 && v[k - 1]->dead) --k;
        if (!k || v[k - 1] != c || !(r->ops.empty() || (r->ops.size() == 1 && r->ops[0] == c))) return false;
        if (target_os_macos && c->callee && c->callee->undefined && c->ty == Ty::I32) return false;
        u32 n[3] = {};
        for (usize k = 0; k < c->ops.size(); ++k) next_call_arg(c, k, is_fp(c->ops[k]->ty), n);
        return n[2] == 0;
    }
    bool reads_frame(const Inst* i) const {
        return any_of(i->ops, [&](const Inst* o) {
            return o->op == Op::Alloca || (o != i && reads_operands(skip_[o->id]) && reads_frame(o));
        });
    }
    Vec<u8> blocks_needing_frame(bool locations) {
        t().frame_facts();
        usize nb = f_.blocks.size();
        Vec<u8> need(nb, 0);
        for (Block* b : f_.blocks) {
            need[b->id] = any_of(b->insts, [&](const Inst* i) {
                if (i->dead) return false;
                if (i->op == Op::Call) return !tail_call(i);
                if (i->op == Op::Phi) return false;
                return (skip_[i->id] == Fold::None && (i->op == Op::Alloca || reads_frame(i)));
            });
            for (Block* s : b->succs) {
                usize k = pred_index(s, b);
                for (const Inst* phi : s->phis())
                    if (phi->ops[k]->op == Op::Alloca) need[b->id] = need[s->id] = 1;
            }
        }
        if (!locations) return need;
        auto frame_loc = [&](i32 l) { return l != no_loc && (l < 0 || rf_->preserved(l)); };
        auto slotless = [&](usize v) {
            if (v < remat_.size()) return remat_[v] == RematValue;
            i32 p = intervals_[v].parent;
            while (usize(p) >= remat_.size() && p >= 0) p = intervals_[p].parent;
            return p >= 0 && remat_[p] != 0;
        };
        Vec<i32> depth(nb + 1, 0);
        for (usize v = 0; v < intervals_.size(); ++v) {
            if (!frame_loc(loc_[v]) || (loc_[v] < 0 && !remat_.empty() && slotless(v))) continue;
            for (const LiveRange& r : intervals_[v].ranges) {
                usize first = usize(std::ranges::upper_bound(block_from_, r.from) - block_from_.begin());
                first = first ? first - 1 : 0;
                usize past = usize(std::ranges::lower_bound(block_from_, r.to) - block_from_.begin());
                if (first < past) ++depth[first], --depth[past];
            }
        }
        for (i32 k = 0, run = 0; k < i32(nb); ++k)
            if ((run += depth[k]) > 0) need[k] = 1;
        for (usize k = 0; k < call_saves_.size(); ++k)
            for (const CallSave& cs : call_saves_[k])
                if (!cs.konst) need[call_block_[k]] = 1;
        Vec<PMove> moves;
        for (Block* b : f_.blocks)
            for (Block* s : b->succs) {
                moves.clear();
                split_moves(b, s, moves);
                for (const Inst* phi : s->phis()) {
                    if (frame_loc(loc_[phi->id])) need[b->id] = 1;
                    if (b->succs.size() != 1) need[s->id] = 1;
                }
                if (!moves.empty()) need[edge_owner(b, s)->id] = 1;
            }
        for (usize b = 0; b < block_segs_.size(); ++b)
            if (!block_segs_[b].empty() || !pre_loads_[b].empty()) need[b] = 1;
        for (usize b = 0; b < entry_loads_.size(); ++b)
            if (!entry_loads_[b].empty()) need[b] = 1;
        return need;
    }
    Vec<u8> wrap_roots_, framed_blocks_, restore_at_;
    bool wrap_ = false, framed_ = false;
    void shrink_wrap() {
        framed_ = frame_;
        if (!frame_ || !wrappable()) return;
        Vec<u8> in;
        Vec<Block*> roots;
        bool def_slots = exchange(any_def_slot_, false);
        if (!wrap_regions(blocks_needing_frame(true), in, roots)) return void(any_def_slot_ = def_slots);
        wrap_ = true, framed_blocks_ = std::move(in);
        wrap_roots_.assign(f_.blocks.size(), 0), restore_at_.assign(f_.blocks.size(), 0);
        for (const Block* r : roots) wrap_roots_[r->id] = 1;
        for (auto [x, y] : exits_) restore_at_[edge_owner(x, y)->id] = 1;
    }
    void prepare() {
        expand_ovf(f_);
        if (optimized_) form_switches(f_);
        remove_unreachable(f_);
        if (any_of(f_.blocks, [](const Block* b) { return !b->insts.empty() && b->insts[0]->op == Op::Phi; })) {
            remove_trivial_phis(f_);
            split_critical_edges(f_);
        }
        if (optimized_) {
            Vec<Block*> layout = f_.blocks;
            compute_rpo(f_);
            compute_dominators(f_);
            number_dominators(f_);
            compute_loop_depth(f_);
            f_.blocks = std::move(layout);
        }
        number_blocks(f_);
        place_call_hi_insts(f_);
        f_.cfg_changed();
        if (optimized_) {
            compute_block_freq(f_);
            place_constants();
        }
    }
    void place_constants() {
        auto wanted = [](const Inst* c) {
            return c->op == Op::Const || c->op == Op::FConst || (c->op == Op::GlobalAddr && !c->func_addr) || c->op == Op::StrAddr;
        };
        if (f_.blocks.size() < 2) return;
        uses_.build(f_);
        usize nb = f_.blocks.size();
        struct Node {
            f32 below = 0;
            bool direct = false, on = false;
            i32 depth = 0, first = INT32_MAX;
            Inst* rep = nullptr;
        };
        Vec<Node> node(nb);
        Vec<Block*> work(1, f_.blocks[0]);
        while (!work.empty()) {
            Block* x = take_back(work);
            for (Block* c : x->dom_children()) node[c->id].depth = node[x->id].depth + 1, work.push_back(c);
        }
        Vec<i32> at(usize(f_.next_id), 0);
        for (Block* b : f_.blocks)
            for (usize k = 0; k < b->insts.size(); ++k) at[b->insts[k]->id] = i32(k);
        struct New {
            Block* b;
            i32 at;
            Inst* c;
        };
        Vec<New> made;
        Vec<Block*> path;
        Vec<Pair<Inst*, usize>> sites;
        Vec<Inst*> cs;
        for (Inst* c : insts_of(f_))
            if (wanted(c) && !c->dead) cs.push_back(c);
        for (Inst* c : cs) {
            sites.clear(), path.clear();
            const Inst* last = nullptr;
            for (Inst* u : uses_[c->id]) {
                if (u == last || t().in_place(u, c))
                    continue;
                last = u;
                for (usize k = 0; k < u->ops.size(); ++k)
                    if (u->ops[k] == c) sites.push_back({u, k});
            }
            if (sites.empty()) continue;
            auto home = [](const Pair<Inst*, usize>& s) {
                return s.first->op == Op::Phi ? s.first->block->preds[s.second] : s.first->block;
            };
            Block* top = home(sites[0]);
            for (const auto& s : sites)
                for (Block* b = home(s); b != top;) {
                    if (node[b->id].depth >= node[top->id].depth) b = b->idom;
                    else top = top->idom;
                }
            while (top->idom && top->loop_depth > 0) top = top->idom;
            for (const auto& s : sites) {
                Block* b = home(s);
                node[b->id].direct = true;
                if (s.first->op != Op::Phi) node[b->id].first = std::min(node[b->id].first, at[s.first->id]);
                for (; !node[b->id].on; b = b->idom) {
                    node[b->id].on = true, path.push_back(b);
                    if (b == top) break;
                }
            }
            stable_sort(path, [&](const Block* x, const Block* y) {
                return node[x->id].depth > node[y->id].depth;
            });
            for (Block* b : path) {
                Node& n = node[b->id];
                if (f32 bf = freq_of(f_, b).freq; n.direct || bf < n.below * 0.99f) n.direct = true, n.below = bf;
                if (b != top) node[b->idom->id].below += n.below;
            }
            for (usize k = path.size(); k-- > 0;) {
                Block* b = path[k];
                Node& n = node[b->id];
                n.rep = b != top ? node[b->idom->id].rep : nullptr;
                if (n.rep || !n.direct) continue;
                Inst* d = f_.new_inst(c->op, c->ty);
                d->imm = c->imm, d->mem = c->mem;
                n.rep = d;
                usize p = std::min(b->insts.size() - 1, usize(n.first));
                while (p > 0 && b->insts[p - 1]->op == b->insts[p]->op
                       && (b->insts[p]->op == Op::Load || b->insts[p]->op == Op::Store))
                    --p;
                made.push_back({b, i32(p), d});
            }
            for (const auto& s : sites) set_operand(s.first, s.second, node[home(s)->id].rep);
            for (Block* b : path) node[b->id] = {0, false, false, node[b->id].depth, INT32_MAX, nullptr};
        }
        if (made.empty()) return;
        stable_sort(made, [](const New& x, const New& y) {
            return x.b->id != y.b->id ? x.b->id < y.b->id : x.at > y.at;
        });
        for (const New& n : made) n.b->insert_at(usize(n.at), n.c);
        eliminate_dead_code(f_);
        f_.cross_valid = false;
    }
    bool tls_global(const Inst* g) const { return g->op == Op::GlobalAddr && !g->func_addr && g->imm >= 0 && mod_.globals[g->imm].tls; }
    static bool cond_reader(const Inst* u, const Inst* i) {
        return u->op == Op::CondBr || (u->op == Op::Select && u->ops[0] == i && u->ops[1] != i && u->ops[2] != i);
    }
    static bool mem_user(const Inst* u, const Inst* a) {
        return (u->op == Op::Load || (u->op == Op::Store && u->ops[1] != a)) && u->ops[0] == a;
    }
    static i32 result_reg(const Inst* first, const Inst* second) {
        if (!second) return arg_reg(is_fp(first->ty), 0);
        return arg_reg(is_fp(second->ty), is_fp(first->ty) == is_fp(second->ty) ? 1 : 0);
    }
    Inst* next_inst(const Inst* i) const {
        const Vec<Inst*>& v = i->block->insts;
        if (at_ >= v.size() || v[at_] != i) fatal("internal: next_inst of an instruction not being emitted");
        auto at = v.begin() + at_ + 1;
        while (at != v.end() && (*at)->dead) ++at;
        return at == v.end() ? nullptr : *at;
    }
    static bool is_slot(i32 l) { return l < 0 && l != no_loc; }
    i32 loc_of(const Inst* v) const { return skip_[v->id] == Fold::Remat ? no_loc : loc_[v->id]; }
    bool live(const Inst* i) const { return loc_[i->id] != no_loc; }
    void parallel(Vec<PMove>& moves) {
        sequence_moves(
            moves, [&](const PMove& m) { t().move(m.dst, m.src, m.val); },
            [&](Vec<PMove>& ms) {
                i32 park = t().park_reg(in_v(ms[0].val->ty));
                t().move(park, ms[0].src, ms[0].val);
                redirect(ms, ms[0].src, park);
            });
    }
    void edge_moves(Block* p, Block* s, bool from_p) {
        Vec<PMove> moves;
        plan_moves(p, s, moves);
        for (PMove& m : moves)
            if (from_p && is_slot(m.src) && skip_[m.val->id] == Fold::None && loc_[m.val->id] >= 0) m.src = loc_[m.val->id];
        parallel(moves);
    }
    i32 loc_out(const Inst* v, Block* b) const {
        i32 l = any_split_ ? loc_at(v->id, b) : loc_[v->id];
        if (remat_[v->id]) return l >= 0 ? l : no_loc;
        return skip_[v->id] == Fold::Remat ? no_loc : l;
    }
    void plan_moves(Block* p, Block* s, Vec<PMove>& moves) {
        split_moves(p, s, moves);
        if (s->insts.empty() || s->insts[0]->op != Op::Phi) return;
        usize k = pred_index(s, p);
        if (k == SIZE_MAX) return;
        for (Inst* phi : s->phis()) {
            if (phi->dead) continue;
            i32 dst = any_split_ ? loc_at(phi->id, s) : loc_[phi->id], src = loc_out(phi->ops[k], p);
            if (dst != no_loc && src != dst) moves.push_back({dst, src, phi->ops[k]});
        }
    }
    static bool moves_at_entry(const Block* b) { return b->preds.size() == 1 && b->preds[0]->succs.size() > 1; }
    Vec<Block*> fwd_;
    void find_forwarders() {
        usize nb = f_.blocks.size();
        auto empty = [&](Block* b) {
            if (b->id == 0 || b->insts.size() != 1 || b->insts[0]->op != Op::Br) return false;
            if (wrap_ && (wrap_roots_[b->id] || restore_at_[b->id])) return false;
            if (!pre_loads_.empty() && !pre_loads_[b->id].empty()) return false;
            if (!entry_loads_.empty() && !entry_loads_[b->id].empty()) return false;
            Vec<PMove> moves;
            plan_moves(b, b->succs[0], moves);
            if (moves_at_entry(b)) split_moves(b->preds[0], b, moves);
            return moves.empty();
        };
        fwd_.assign(nb, nullptr);
        Vec<u8> kept(nb, 0);
        for (Block* b : f_.blocks) {
            Block* t = b;
            usize steps = 0;
            while (empty(t) && !kept[t->id] && steps++ <= nb) t = t->succs[0];
            if (steps > nb) t = b, kept[b->id] = 1;
            fwd_[b->id] = t;
        }
    }
    bool forwards(const Block* b) const { return fwd_[b->id] != b; }
    Block* next_block(const Block* b) const {
        for (usize k = usize(b->id) + 1; k < f_.blocks.size(); ++k)
            if (!forwards(f_.blocks[k])) return f_.blocks[k];
        return nullptr;
    }
    void entry_moves() {
        Vec<Inst*> args(f_.params.size(), nullptr);
        for (Inst* i : f_.blocks[0]->insts)
            if (i->op == Op::Arg && !i->dead && usize(i->imm) < args.size() && live(i)) args[i->imm] = i;
        Vec<PMove> moves;
        Vec<Pair<Inst*, i32>> stack;
        u32 n[3] = {};
        for (usize k = 0; k < f_.params.size(); ++k) {
            bool fp = is_fp(f_.params[k]);
            i32 r = next_arg(fp, n);
            if (!args[k]) continue;
            if (r >= 0) moves.push_back({loc_[args[k]->id], arg_reg(fp, r), args[k]});
            else stack.push_back({args[k], -1 - r});
        }
        parallel(moves);
        for (auto [arg, k] : stack) t().load_stack_arg(loc_[arg->id], k);
    }

    template <class F>
    void for_each_child(const Block* b, F&& fn) {
        if (!any_split_) return;
        for (i32 sl : block_regions_[b->id])
            for (auto& [v, c] : region_children_[sl]) fn(usize(v), loc_[c]);
    }
    void load_promoted(const Vec<Pair<i32, i8>>& loads) {
        for (auto& [v, r] : loads) t().move(r, home_loc_[v], inst_of_[v]);
    }
    void store_def_slot(const Inst* i) {
        if (i32 s = def_slot_[i->id], l = loc_[i->id]; s != no_loc && l >= 0) t().move(s, l, i);
    }
    void segments_before(const Inst* i) {
        for (const SegEvent& e : seg_at_[i->id]) {
            if (e.kind == SegEvent::End) continue;
            usize v = usize(e.v);
            slot_of_[v] = loc_[v];
            if (e.kind == SegEvent::Load || i->op == Op::CallHi) t().move(e.reg, slot_of_[v], inst_of_[v]);
            loc_[v] = e.reg;
        }
    }
    void segments_after(const Inst* i) {
        for (const SegEvent& e : seg_at_[i->id])
            if (usize v = usize(e.v); e.kind == SegEvent::Def) {
                if (i->op != Op::CallHi) t().move(home_loc_[v], e.reg, inst_of_[v]);
            } else if (e.kind == SegEvent::End) loc_[v] = slot_of_[v];
    }
    // A target can rewrite the instructions it has made since run_begin or the last run_after.
    void run_begin() {}
    void run_before(const Inst*) {}
    void run_after(const Inst*) {}
    void run_end() {}
    void emit() {
        if (!wrap_) t().prologue();
        entry_moves();
        find_forwarders();
        block_pos_.assign(f_.blocks.size(), 0);
        for (Block* b : f_.blocks) {
            if (forwards(b)) continue;
            block_pos_[b->id] = t().block_start();
            if (wrap_) {
                framed_ = framed_blocks_[b->id];
                if (wrap_roots_[b->id]) t().prologue();
                if (!framed_ && restore_at_[b->id]) framed_ = true, t().epilogue(false), framed_ = false;
            }
            for_each_child(b, [&](usize v, i32 l) {
                loc_[v] = l;
                if (remat_[v]) skip_[v] = l < 0 ? Fold::Remat : Fold::None;
            });
            if (moves_at_entry(b)) edge_moves(b->preds[0], b, false);
            if (!block_segs_.empty())
                for (auto& [v, r] : block_segs_[b->id]) loop_slot_[v] = loc_[v], loc_[v] = r;
            if (!entry_loads_.empty()) load_promoted(entry_loads_[b->id]);
            if (any_def_slot_)
                for (const Inst* i : b->insts)
                    if (i->op == Op::Arg || i->op == Op::Phi) store_def_slot(i);
            t().run_begin();
            for (at_ = 0; at_ < b->insts.size(); ++at_) {
                Inst* i = b->insts[at_];
                if (i->dead) continue;
                t().run_before(i);
                bool segs = !seg_at_.empty() && !seg_at_[i->id].empty();
                if (segs) segments_before(i);
                t().inst(i);
                if (any_def_slot_ && i->op != Op::Arg && i->op != Op::Phi) store_def_slot(i);
                if (segs) segments_after(i);
                t().run_after(i);
            }
            t().run_end();
            if (!block_segs_.empty())
                for (auto& [v, r] : block_segs_[b->id]) loc_[v] = loop_slot_[v];
            for_each_child(b, [&](usize v, i32) {
                loc_[v] = split_home_[v];
                if (remat_[v]) skip_[v] = remat_[v] == RematValue ? Fold::Remat : Fold::None;
            });
        }
    }
};

}
