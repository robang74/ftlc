#pragma once
#include <cctype>
#include <cstring>
#include <string>

namespace Ftl {

// Parse an AArch64 register name (lowercase, optional leading '%').
// cls: 8 = 64-bit GPR (0..30, 31=sp, 32=xzr), 4 = 32-bit GPR (0..30, 31=wsp, 32=wzr),
//      16 = v/q (0..31), 17 = d (0..31), 18 = s (0..31), 19 = h (0..31), 20 = b (0..31).
inline bool a64_register(StringView name, int& num, int& cls) {
    if (!name.empty() && name[0] == '%') name.remove_prefix(1);
    if (name.empty()) return false;
    auto parse_u = [&](StringView s, int hi) -> int {
        if (s.empty() || s.size() > 2) return -1;
        if (s.size() == 2 && s[0] == '0') return -1;
        int v = 0;
        for (char c : s) {
            if (c < '0' || c > '9') return -1;
            v = v * 10 + (c - '0');
        }
        return v <= hi ? v : -1;
    };
    if (name == "sp") return num = 31, cls = 8, true;
    if (name == "wsp") return num = 31, cls = 4, true;
    if (name == "xzr") return num = 32, cls = 8, true;
    if (name == "wzr") return num = 32, cls = 4, true;
    if (name == "fp") return num = 29, cls = 8, true;
    if (name == "lr") return num = 30, cls = 8, true;
    char p = name[0];
    StringView rest = name.substr(1);
    if (p == 'x' || p == 'w') {
        int n = parse_u(rest, 30);
        if (n < 0) return false;
        return num = n, cls = (p == 'x' ? 8 : 4), true;
    }
    if (p == 'v' || p == 'q' || p == 'd' || p == 's' || p == 'h' || p == 'b') {
        int n = parse_u(rest, 31);
        if (n < 0) return false;
        cls = (p == 'v' || p == 'q') ? 16 : p == 'd' ? 17 : p == 's' ? 18 : p == 'h' ? 19 : 20;
        return num = n, true;
    }
    return false;
}

inline String a64_reg_name(int num, int cls) {
    if (cls == 8) return num == 31 ? "sp" : num == 32 ? "xzr" : "x" + std::to_string(num);
    if (cls == 4) return num == 31 ? "wsp" : num == 32 ? "wzr" : "w" + std::to_string(num);
    if (cls == 16) return "q" + std::to_string(num);
    if (cls == 17) return "d" + std::to_string(num);
    if (cls == 18) return "s" + std::to_string(num);
    return "x" + std::to_string(num);
}

inline String assemble_a64(StringView src, String& out) {
    auto trim = [](StringView s) -> StringView {
        while (!s.empty() && std::isspace(u8(s.front()))) s.remove_prefix(1);
        while (!s.empty() && std::isspace(u8(s.back()))) s.remove_suffix(1);
        return s;
    };
    auto lower_str = [](StringView s) -> String {
        String r(s);
        for (char& c : r)
            if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        return r;
    };

    // Strip /* ... */ and // ... comments and split into statements on '\n' or ';'.
    String clean;
    clean.reserve(src.size());
    for (usize i = 0; i < src.size(); ++i) {
        if (src[i] == '/' && i + 1 < src.size() && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
            if (i < src.size()) clean += '\n';
        } else if (src[i] == '/' && i + 1 < src.size() && src[i + 1] == '*') {
            usize e = src.find("*/", i + 2);
            i = (e == StringView::npos) ? src.size() : e + 1;
            clean += ' ';
        } else {
            clean += src[i];
        }
    }

    struct Stmt {
        String raw;
        usize pc = 0;
        bool is_label = false;
        String label;
    };
    Vec<Stmt> stmts;
    usize pos = 0;
    while (pos < clean.size()) {
        usize end = clean.find_first_of("\n;", pos);
        if (end == String::npos) end = clean.size();
        StringView line = trim(StringView(clean).substr(pos, end - pos));
        pos = end + 1;
        while (!line.empty()) {
            // Check for leading label: ident ':'
            usize col = line.find(':');
            if (col != StringView::npos) {
                StringView cand = trim(line.substr(0, col));
                bool ok = !cand.empty();
                for (char c : cand)
                    if (!std::isalnum(u8(c)) && c != '_' && c != '.' && c != '$') ok = false;
                if (ok) {
                    stmts.push_back({String(cand), 0, true, String(cand)});
                    line = trim(line.substr(col + 1));
                    continue;
                }
            }
            stmts.push_back({String(line), 0, false, {}});
            break;
        }
    }

    auto split_ops = [&](StringView s) -> Vec<String> {
        Vec<String> r;
        int br = 0;
        usize st = 0;
        for (usize i = 0; i < s.size(); ++i) {
            if (s[i] == '[') ++br;
            else if (s[i] == ']') --br;
            else if (s[i] == ',' && br == 0) {
                r.push_back(String(trim(s.substr(st, i - st))));
                st = i + 1;
            }
        }
        if (st < s.size()) {
            StringView last = trim(s.substr(st));
            if (!last.empty()) r.push_back(String(last));
        }
        return r;
    };

    auto parse_int = [&](StringView s, i64& v) -> bool {
        s = trim(s);
        if (!s.empty() && s[0] == '#') s = trim(s.substr(1));
        if (s.empty()) return false;
        bool neg = false;
        if (s[0] == '-') neg = true, s = trim(s.substr(1));
        else if (s[0] == '+') s = trim(s.substr(1));
        if (s.empty()) return false;
        int base = 10;
        if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) base = 16, s.remove_prefix(2);
        else if (s.size() >= 2 && s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) base = 2, s.remove_prefix(2);
        else if (s.size() >= 2 && s[0] == '0' && std::isdigit(u8(s[1]))) base = 8, s.remove_prefix(1);
        if (s.empty()) return false;
        u64 acc = 0;
        for (char c : s) {
            int d = (c >= '0' && c <= '9') ? c - '0'
                  : (c >= 'a' && c <= 'f') ? c - 'a' + 10
                  : (c >= 'A' && c <= 'F') ? c - 'A' + 10
                                           : -1;
            if (d < 0 || d >= base) return false;
            acc = acc * u64(base) + u64(d);
        }
        v = neg ? -i64(acc) : i64(acc);
        return true;
    };

    auto cond_code = [&](StringView c) -> int {
        static constexpr Pair<StringView, int> tbl[] = {
            {"eq", 0}, {"ne", 1}, {"cs", 2}, {"hs", 2}, {"cc", 3}, {"lo", 3}, {"mi", 4}, {"pl", 5},
            {"vs", 6}, {"vc", 7}, {"hi", 8}, {"ls", 9}, {"ge", 10}, {"lt", 11}, {"gt", 12}, {"le", 13},
            {"al", 14}, {"nv", 15}
        };
        for (auto [k, v] : tbl)
            if (k == c) return v;
        return -1;
    };

    auto sysreg_enc = [&](StringView s) -> u32 {
        String l = lower_str(s);
        auto mk = [](u32 op0, u32 op1, u32 crn, u32 crm, u32 op2) -> u32 {
            return ((op0 & 3) << 19) | ((op1 & 7) << 16) | ((crn & 15) << 12) | ((crm & 15) << 8) | ((op2 & 7) << 5);
        };
        if (l == "tpidr_el0") return mk(3, 3, 13, 0, 2);
        if (l == "tpidrro_el0") return mk(3, 3, 13, 0, 3);
        if (l == "cntvct_el0") return mk(3, 3, 14, 0, 2);
        if (l == "cntfrq_el0") return mk(3, 3, 14, 0, 0);
        if (l == "fpcr") return mk(3, 3, 4, 4, 0);
        if (l == "fpsr") return mk(3, 3, 4, 4, 1);
        if (l == "nzcv") return mk(3, 3, 4, 2, 0);
        if (l == "dczid_el0") return mk(3, 3, 0, 0, 7);
        if (l == "ctr_el0") return mk(3, 3, 0, 0, 1);
        if (l == "midr_el1") return mk(3, 0, 0, 0, 0);
        // Generic S<op0>_<op1>_C<crn>_C<crm>_<op2>
        if (l.size() >= 11 && l[0] == 's') {
            u32 op0 = 0, op1 = 0, crn = 0, crm = 0, op2 = 0;
            if (std::sscanf(l.c_str(), "s%u_%u_c%u_c%u_%u", &op0, &op1, &crn, &crm, &op2) == 5)
                return mk(op0, op1, crn, crm, op2);
        }
        return 0;
    };

    auto barrier_crm = [&](StringView s) -> int {
        String l = lower_str(s);
        if (l.empty() || l == "sy") return 15;
        if (l == "st") return 14;
        if (l == "ld") return 13;
        if (l == "ish") return 11;
        if (l == "ishst") return 10;
        if (l == "ishld") return 9;
        if (l == "nsh") return 7;
        if (l == "nshst") return 6;
        if (l == "nshld") return 5;
        if (l == "osh") return 3;
        if (l == "oshst") return 2;
        if (l == "oshld") return 1;
        i64 v = 0;
        if (parse_int(l, v) && v >= 0 && v <= 15) return int(v);
        return -1;
    };

    // Label table (built on pass 0, resolved on pass 1).
    UnorderedMap<String, usize> labels;
    Vec<Pair<String, usize>> local_labels;

    auto resolve_target = [&](StringView expr, usize cur_pc, i64& off, int pass) -> bool {
        expr = trim(expr);
        if (expr == ".") return off = 0, true;
        if (expr.size() >= 2 && expr[0] == '.' && (expr[1] == '+' || expr[1] == '-')) {
            i64 delta = 0;
            if (parse_int(expr.substr(1), delta)) return off = delta, true;
        }
        if (pass == 0) return off = 0, true;
        // Numeric local label 1f / 1b
        if (expr.size() >= 2 && (expr.back() == 'f' || expr.back() == 'b')) {
            StringView num = expr.substr(0, expr.size() - 1);
            bool digits = !num.empty();
            for (char c : num)
                if (!std::isdigit(u8(c))) digits = false;
            if (digits) {
                bool fwd = expr.back() == 'f';
                usize best = SIZE_MAX;
                for (auto& [nm, lpc] : local_labels) {
                    if (nm != num) continue;
                    if (fwd && lpc > cur_pc && (best == SIZE_MAX || lpc < best)) best = lpc;
                    if (!fwd && lpc <= cur_pc && (best == SIZE_MAX || lpc > best)) best = lpc;
                }
                if (best != SIZE_MAX) return off = i64(best) - i64(cur_pc), true;
                return false;
            }
        }
        auto it = labels.find(String(expr));
        if (it != labels.end()) return off = i64(it->second) - i64(cur_pc), true;
        return false;
    };

    auto parse_mem = [&](StringView s, int& rn, i64& imm, int& mode, int& rm) -> bool {
        // mode: 0 = [rn] / [rn, #imm], 1 = post-index [rn], #imm, 2 = pre-index [rn, #imm]!, 3 = [rn, rm]
        s = trim(s);
        if (s.empty() || s[0] != '[') return false;
        usize rb = s.find(']');
        if (rb == StringView::npos) return false;
        StringView inside = trim(s.substr(1, rb - 1));
        StringView after = trim(s.substr(rb + 1));
        rm = -1;
        imm = 0;
        mode = 0;
        Vec<String> parts = split_ops(inside);
        if (parts.empty()) return false;
        int rcls = 0;
        if (!a64_register(lower_str(parts[0]), rn, rcls) || rcls != 8 || rn == 32) return false;
        if (parts.size() == 2) {
            int mnum = 0, mcls = 0;
            if (parse_int(parts[1], imm)) {
                mode = (after == "!") ? 2 : 0;
                return after.empty() || after == "!";
            }
            if (a64_register(lower_str(parts[1]), mnum, mcls) && mcls == 8 && after.empty()) {
                rm = mnum & 31;
                mode = 3;
                return true;
            }
            return false;
        }
        if (parts.size() != 1) return false;
        if (after.empty()) return true;
        if (after[0] == ',') {
            if (parse_int(after.substr(1), imm)) return mode = 1, true;
        }
        return false;
    };

    auto gpr_enc = [](int num) -> u32 { return u32(num == 32 ? 31 : num); };

    String err;
    for (int pass = 0; pass < 2; ++pass) {
        out.clear();
        auto emit32 = [&](u32 w) {
            out.push_back(char(w & 0xFF));
            out.push_back(char((w >> 8) & 0xFF));
            out.push_back(char((w >> 16) & 0xFF));
            out.push_back(char((w >> 24) & 0xFF));
        };
        if (pass == 0) labels.clear(), local_labels.clear();
        for (Stmt& st : stmts) {
            usize pc = out.size();
            st.pc = pc;
            if (st.is_label) {
                if (pass == 0) {
                    bool digits = !st.label.empty();
                    for (char c : st.label)
                        if (!std::isdigit(u8(c))) digits = false;
                    if (digits) local_labels.push_back({st.label, pc});
                    else labels[st.label] = pc;
                }
                continue;
            }
            StringView line = trim(st.raw);
            if (line.empty()) continue;
            usize sp = 0;
            while (sp < line.size() && !std::isspace(u8(line[sp]))) ++sp;
            String mn = lower_str(line.substr(0, sp));
            StringView rest = trim(line.substr(sp));
            Vec<String> ops = split_ops(rest);

            auto reg = [&](usize idx, int& num, int& cls) -> bool {
                return idx < ops.size() && a64_register(lower_str(ops[idx]), num, cls);
            };
            auto gpr = [&](usize idx, u32& r, u32& sf, bool allow_sp = false) -> bool {
                int num = 0, cls = 0;
                if (!reg(idx, num, cls) || (cls != 8 && cls != 4)) return false;
                if (num == 31 && !allow_sp) return false;
                sf = cls == 8 ? 1 : 0;
                r = gpr_enc(num);
                return true;
            };

            // Directives
            if (mn == ".inst" || mn == ".word" || mn == ".4byte") {
                for (const String& o : ops) {
                    i64 v = 0;
                    if (!parse_int(o, v)) return "invalid: bad .inst operand '" + o + "'";
                    emit32(u32(v));
                }
                continue;
            }
            if (mn == ".align" || mn == ".p2align" || mn == ".balign") {
                i64 n = 0;
                if (ops.empty() || !parse_int(ops[0], n) || n < 0) return "invalid: bad align directive";
                usize align = mn == ".balign" ? usize(n) : (usize{1} << min<i64>(n, 12));
                if (align < 4) align = 4;
                while (out.size() % align != 0) emit32(0xD503201Fu);
                continue;
            }

            // Hints / system / barriers
            if (mn == "nop") { emit32(0xD503201Fu); continue; }
            if (mn == "yield") { emit32(0xD503203Fu); continue; }
            if (mn == "wfe") { emit32(0xD503205Fu); continue; }
            if (mn == "wfi") { emit32(0xD503207Fu); continue; }
            if (mn == "sev") { emit32(0xD503209Fu); continue; }
            if (mn == "sevl") { emit32(0xD50320BFu); continue; }
            if (mn == "xpaclri") { emit32(0xD50320FFu); continue; }
            if (mn == "paci1716") { emit32(0xD503211Fu); continue; }
            if (mn == "paciasp") { emit32(0xD503233Fu); continue; }
            if (mn == "autiasp") { emit32(0xD50323BFu); continue; }
            if (mn == "bti") {
                u32 crm_op2 = 0x20u; // bti
                if (!ops.empty()) {
                    String a = lower_str(ops[0]);
                    if (a == "c") crm_op2 = 0x22u;
                    else if (a == "j") crm_op2 = 0x24u;
                    else if (a == "jc") crm_op2 = 0x26u;
                }
                emit32(0xD503201Fu | (crm_op2 << 5));
                continue;
            }
            if (mn == "hint") {
                i64 imm = 0;
                if (ops.size() != 1 || !parse_int(ops[0], imm) || imm < 0 || imm > 127)
                    return "invalid: bad hint operand";
                emit32(0xD503201Fu | (u32(imm) << 5));
                continue;
            }
            if (mn == "xpaci" || mn == "xpacd") {
                u32 rd = 0, sf = 0;
                if (ops.size() != 1 || !gpr(0, rd, sf) || sf != 1) return "invalid: bad xpaci/xpacd";
                emit32((mn == "xpaci" ? 0xDAC143E0u : 0xDAC147E0u) | rd);
                continue;
            }
            if (mn == "brk" || mn == "svc" || mn == "hlt") {
                i64 imm = 0;
                if (ops.size() > 1 || (ops.size() == 1 && !parse_int(ops[0], imm)))
                    return "invalid: bad " + mn + " immediate";
                u32 base = mn == "brk" ? 0xD4200000u : mn == "svc" ? 0xD4000001u : 0xD4400000u;
                emit32(base | ((u32(imm) & 0xFFFFu) << 5));
                continue;
            }
            if (mn == "isb") { emit32(0xD5033FDFu); continue; }
            if (mn == "dmb" || mn == "dsb") {
                int crm = barrier_crm(ops.empty() ? StringView("sy") : StringView(ops[0]));
                if (crm < 0) return "invalid: bad barrier option";
                emit32((mn == "dmb" ? 0xD50330BFu : 0xD503309Fu) | (u32(crm) << 8));
                continue;
            }
            if (mn == "mrs" || mn == "msr") {
                if (ops.size() != 2) return "invalid: bad " + mn;
                u32 rt = 0, sf = 0;
                if (mn == "mrs") {
                    u32 sr = sysreg_enc(ops[1]);
                    if (!gpr(0, rt, sf) || sf != 1 || !sr) return "unsupported mrs '" + st.raw + "'";
                    emit32(0xD5200000u | sr | rt);
                } else {
                    u32 sr = sysreg_enc(ops[0]);
                    if (!gpr(1, rt, sf) || sf != 1 || !sr) return "unsupported msr '" + st.raw + "'";
                    emit32(0xD5000000u | sr | rt);
                }
                continue;
            }

            // mov / mvn / movz / movn / movk
            if (mn == "mov") {
                if (ops.size() != 2) return "invalid: mov expects 2 operands";
                int dnum = 0, dcls = 0, snum = 0, scls = 0;
                if (!reg(0, dnum, dcls) || (dcls != 8 && dcls != 4)) return "unsupported mov dst '" + ops[0] + "'";
                u32 sf = dcls == 8 ? 1 : 0;
                if (reg(1, snum, scls) && (scls == 8 || scls == 4)) {
                    if (dnum == 31 || snum == 31) {
                        // mov rd, sp or mov sp, rn -> ADD (immediate) #0
                        emit32((sf << 31) | 0x11000000u | (gpr_enc(snum) << 5) | gpr_enc(dnum));
                    } else {
                        emit32((sf << 31) | 0x2A0003E0u | (gpr_enc(snum) << 16) | gpr_enc(dnum));
                    }
                    continue;
                }
                i64 imm = 0;
                if (parse_int(ops[1], imm)) {
                    u64 u = sf ? u64(imm) : u64(u32(imm));
                    u32 rd = gpr_enc(dnum);
                    if ((u & ~u64{0xFFFF}) == 0) {
                        emit32((sf << 31) | 0x52800000u | (u32(u) << 5) | rd);
                    } else if ((~u & ~u64{0xFFFF}) == 0) {
                        emit32((sf << 31) | 0x12800000u | (u32(~u & 0xFFFF) << 5) | rd);
                    } else {
                        emit32((sf << 31) | 0x52800000u | (u32(u & 0xFFFF) << 5) | rd);
                        for (u32 hw = 1; hw < (sf ? 4u : 2u); ++hw) {
                            u32 chunk = u32((u >> (hw * 16)) & 0xFFFF);
                            if (chunk) emit32((sf << 31) | 0x72800000u | (hw << 21) | (chunk << 5) | rd);
                        }
                    }
                    continue;
                }
                return "unsupported mov '" + st.raw + "'";
            }
            if (mn == "mvn") {
                u32 rd = 0, rm = 0, sf = 0, sf2 = 0;
                if (ops.size() != 2 || !gpr(0, rd, sf) || !gpr(1, rm, sf2)) return "invalid: bad mvn";
                emit32((sf << 31) | 0x2A2003E0u | (rm << 16) | rd);
                continue;
            }
            if (mn == "movz" || mn == "movn" || mn == "movk") {
                u32 rd = 0, sf = 0;
                i64 imm = 0, sh = 0;
                if (ops.size() < 2 || !gpr(0, rd, sf) || !parse_int(ops[1], imm)) return "invalid: bad " + mn;
                if (ops.size() == 3) {
                    String s3 = lower_str(ops[2]);
                    if (s3.starts_with("lsl")) parse_int(StringView(s3).substr(3), sh);
                }
                u32 hw = u32(sh / 16) & 3u;
                u32 base = mn == "movz" ? 0x52800000u : mn == "movn" ? 0x12800000u : 0x72800000u;
                emit32((sf << 31) | base | (hw << 21) | ((u32(imm) & 0xFFFFu) << 5) | rd);
                continue;
            }

            // stp / ldp
            if (mn == "stp" || mn == "ldp") {
                if (ops.size() < 3) return "invalid: " + mn + " expects 3 operands";
                int t1 = 0, c1 = 0, t2 = 0, c2 = 0;
                if (!reg(0, t1, c1) || !reg(1, t2, c2) || c1 != c2) return "invalid: bad " + mn + " registers";
                String mem_s = ops[2];
                for (usize k = 3; k < ops.size(); ++k) mem_s += ", " + ops[k];
                int rn = 0, mode = 0, rm = -1;
                i64 imm = 0;
                if (!parse_mem(mem_s, rn, imm, mode, rm) || mode == 3) return "invalid: bad " + mn + " memory '" + mem_s + "'";
                u32 opc = 0, V = 0, scale = 8;
                if (c1 == 8) opc = 2, V = 0, scale = 8;
                else if (c1 == 4) opc = 0, V = 0, scale = 4;
                else if (c1 == 17) opc = 1, V = 1, scale = 8;
                else if (c1 == 18) opc = 0, V = 1, scale = 4;
                else if (c1 == 16) opc = 2, V = 1, scale = 16;
                else return "unsupported " + mn + " register class";
                if (imm % i64(scale) != 0) return "invalid: misaligned " + mn + " offset";
                i64 simm = imm / i64(scale);
                if (simm < -64 || simm > 63) return "invalid: " + mn + " offset out of range";
                u32 m = mode == 0 ? 2u : mode == 1 ? 1u : 3u;
                u32 L = mn == "ldp" ? 1u : 0u;
                emit32((opc << 30) | (5u << 27) | (V << 26) | (m << 23) | (L << 22)
                       | ((u32(simm) & 0x7Fu) << 15) | (gpr_enc(t2) << 10) | (u32(rn) << 5) | gpr_enc(t1));
                continue;
            }

            // Single load/store: ldr, str, ldrb, strb, ldrh, strh, ldrsw, ldrsb, ldrsh, ldur, stur
            if (mn == "str" || mn == "ldr" || mn == "strb" || mn == "ldrb" || mn == "strh" || mn == "ldrh"
                || mn == "ldrsw" || mn == "ldrsb" || mn == "ldrsh" || mn == "stur" || mn == "ldur") {
                if (ops.size() < 2) return "invalid: " + mn + " expects 2 operands";
                int t1 = 0, c1 = 0;
                if (!reg(0, t1, c1)) return "invalid: bad " + mn + " register";
                String mem_s = ops[1];
                for (usize k = 2; k < ops.size(); ++k) mem_s += ", " + ops[k];
                int rn = 0, mode = 0, rm = -1;
                i64 imm = 0;
                if (!parse_mem(mem_s, rn, imm, mode, rm)) return "invalid: bad " + mn + " memory '" + mem_s + "'";
                bool load = mn[0] == 'l';
                u32 V = (c1 >= 16) ? 1u : 0u;
                u32 size = 0, opc = load ? 1u : 0u, scale = 1;
                if (mn == "strb" || mn == "ldrb") size = 0, scale = 1;
                else if (mn == "strh" || mn == "ldrh") size = 1, scale = 2;
                else if (mn == "ldrsb") size = 0, opc = c1 == 8 ? 2u : 3u, scale = 1;
                else if (mn == "ldrsh") size = 1, opc = c1 == 8 ? 2u : 3u, scale = 2;
                else if (mn == "ldrsw") size = 2, opc = 2u, scale = 4;
                else if (V == 0) { size = c1 == 8 ? 3u : 2u; scale = c1 == 8 ? 8u : 4u; }
                else if (c1 == 18) size = 2, scale = 4;
                else if (c1 == 17) size = 3, scale = 8;
                else if (c1 == 16) size = 0, opc = load ? 3u : 2u, scale = 16;
                else return "unsupported " + mn + " register class";
                u32 rt = gpr_enc(t1);
                bool unscaled = (mn == "stur" || mn == "ldur");
                if (mode == 3) {
                    // [rn, rm]
                    emit32((size << 30) | (7u << 27) | (V << 26) | (opc << 22) | (1u << 21)
                           | (u32(rm) << 16) | (3u << 13) | (2u << 10) | (u32(rn) << 5) | rt);
                } else if (mode == 0 && !unscaled && imm >= 0 && imm % i64(scale) == 0 && (imm / i64(scale)) <= 4095) {
                    u32 imm12 = u32(imm / i64(scale));
                    emit32((size << 30) | (7u << 27) | (V << 26) | (1u << 24) | (opc << 22)
                           | (imm12 << 10) | (u32(rn) << 5) | rt);
                } else if (imm >= -256 && imm <= 255) {
                    u32 m = mode == 0 ? 0u : mode == 1 ? 1u : 3u;
                    emit32((size << 30) | (7u << 27) | (V << 26) | (opc << 22)
                           | ((u32(imm) & 0x1FFu) << 12) | (m << 10) | (u32(rn) << 5) | rt);
                } else {
                    return "invalid: " + mn + " offset out of range";
                }
                continue;
            }

            // adr / adrp
            if (mn == "adr" || mn == "adrp") {
                u32 rd = 0, sf = 0;
                i64 off = 0;
                if (ops.size() != 2 || !gpr(0, rd, sf) || sf != 1 || !resolve_target(ops[1], pc, off, pass))
                    return "invalid: bad " + mn + " '" + st.raw + "'";
                if (mn == "adrp") off >>= 12;
                u32 immlo = u32(off) & 3u;
                u32 immhi = (u32(off >> 2) & 0x7FFFFu);
                emit32((mn == "adrp" ? 0x90000000u : 0x10000000u) | (immlo << 29) | (immhi << 5) | rd);
                continue;
            }

            // add / adds / sub / subs / cmp / cmn / neg / negs
            if (mn == "add" || mn == "adds" || mn == "sub" || mn == "subs" || mn == "cmp" || mn == "cmn"
                || mn == "neg" || mn == "negs") {
                bool is_sub = mn == "sub" || mn == "subs" || mn == "cmp" || mn == "neg" || mn == "negs";
                bool set_f = mn == "adds" || mn == "subs" || mn == "cmp" || mn == "cmn" || mn == "negs";
                u32 rd = 31, rn = 31, sf = 1;
                usize op_idx = 2;
                if (mn == "cmp" || mn == "cmn") {
                    if (ops.size() < 2 || !gpr(0, rn, sf, true)) return "invalid: bad " + mn;
                    rd = 31;
                    op_idx = 1;
                } else if (mn == "neg" || mn == "negs") {
                    if (ops.size() < 2 || !gpr(0, rd, sf)) return "invalid: bad " + mn;
                    rn = 31;
                    op_idx = 1;
                } else {
                    if (ops.size() < 3 || !gpr(0, rd, sf, !set_f) || !gpr(1, rn, sf, true))
                        return "invalid: bad " + mn;
                    op_idx = 2;
                }
                i64 imm = 0;
                u32 rm = 0, sf2 = 0;
                if (parse_int(ops[op_idx], imm)) {
                    u32 sh = 0;
                    if (imm < 0 && imm >= -4095) is_sub = !is_sub, imm = -imm;
                    if (imm >= 0 && imm <= 4095) {}
                    else if ((imm & 0xFFF) == 0 && (imm >> 12) >= 0 && (imm >> 12) <= 4095) sh = 1, imm >>= 12;
                    else return "invalid: " + mn + " immediate out of range";
                    if (op_idx + 1 < ops.size() && lower_str(ops[op_idx + 1]).contains("12")) sh = 1;
                    emit32((sf << 31) | (u32(is_sub) << 30) | (u32(set_f) << 29) | 0x11000000u
                           | (sh << 22) | ((u32(imm) & 0xFFFu) << 10) | (rn << 5) | rd);
                    continue;
                }
                if (gpr(op_idx, rm, sf2)) {
                    emit32((sf << 31) | (u32(is_sub) << 30) | (u32(set_f) << 29) | 0x0B000000u
                           | (rm << 16) | (rn << 5) | rd);
                    continue;
                }
                return "unsupported " + mn + " '" + st.raw + "'";
            }

            // Logical: and, ands, orr, orn, eor, eon, bic, tst
            if (mn == "and" || mn == "ands" || mn == "orr" || mn == "orn" || mn == "eor" || mn == "eon"
                || mn == "bic" || mn == "tst") {
                u32 opc = (mn == "and" || mn == "bic") ? 0u : (mn == "orr" || mn == "orn") ? 1u
                        : (mn == "eor" || mn == "eon") ? 2u : 3u;
                u32 N = (mn == "bic" || mn == "orn" || mn == "eon") ? 1u : 0u;
                u32 rd = 31, rn = 0, rm = 0, sf = 1, sf2 = 1;
                if (mn == "tst") {
                    if (ops.size() != 2 || !gpr(0, rn, sf) || !gpr(1, rm, sf2)) return "invalid: bad tst";
                } else {
                    if (ops.size() != 3 || !gpr(0, rd, sf) || !gpr(1, rn, sf2) || !gpr(2, rm, sf2))
                        return "invalid: bad " + mn;
                }
                emit32((sf << 31) | (opc << 29) | 0x0A000000u | (N << 21) | (rm << 16) | (rn << 5) | rd);
                continue;
            }

            // Shifts (register or immediate)
            if (mn == "lsl" || mn == "lsr" || mn == "asr" || mn == "ror") {
                u32 rd = 0, rn = 0, rm = 0, sf = 1, sf2 = 1;
                if (ops.size() != 3 || !gpr(0, rd, sf) || !gpr(1, rn, sf2)) return "invalid: bad " + mn;
                i64 imm = 0;
                if (parse_int(ops[2], imm)) {
                    u32 bits = sf ? 64u : 32u;
                    u32 s = u32(imm) & (bits - 1);
                    if (mn == "lsl") {
                        u32 immr = (bits - s) & (bits - 1), imms = bits - 1 - s;
                        emit32((sf << 31) | 0x53000000u | (sf << 22) | (immr << 16) | (imms << 10) | (rn << 5) | rd);
                    } else if (mn == "lsr" || mn == "asr") {
                        u32 base = mn == "lsr" ? 0x53000000u : 0x13000000u;
                        emit32((sf << 31) | base | (sf << 22) | (s << 16) | ((bits - 1) << 10) | (rn << 5) | rd);
                    } else {
                        emit32((sf << 31) | 0x13800000u | (sf << 22) | (rn << 16) | (s << 10) | (rn << 5) | rd);
                    }
                    continue;
                }
                if (gpr(2, rm, sf2)) {
                    u32 op2 = mn == "lsl" ? 8u : mn == "lsr" ? 9u : mn == "asr" ? 10u : 11u;
                    emit32((sf << 31) | 0x1AC00000u | (rm << 16) | (op2 << 10) | (rn << 5) | rd);
                    continue;
                }
                return "invalid: bad " + mn;
            }

            // mul / madd / msub / sdiv / udiv
            if (mn == "mul" || mn == "madd" || mn == "msub") {
                u32 rd = 0, rn = 0, rm = 0, ra = 31, sf = 1, sf2 = 1;
                if (mn == "mul") {
                    if (ops.size() != 3 || !gpr(0, rd, sf) || !gpr(1, rn, sf2) || !gpr(2, rm, sf2)) return "invalid: bad mul";
                } else {
                    if (ops.size() != 4 || !gpr(0, rd, sf) || !gpr(1, rn, sf2) || !gpr(2, rm, sf2) || !gpr(3, ra, sf2))
                        return "invalid: bad " + mn;
                }
                u32 o0 = mn == "msub" ? 1u : 0u;
                emit32((sf << 31) | 0x1B000000u | (rm << 16) | (o0 << 15) | (ra << 10) | (rn << 5) | rd);
                continue;
            }
            if (mn == "sdiv" || mn == "udiv") {
                u32 rd = 0, rn = 0, rm = 0, sf = 1, sf2 = 1;
                if (ops.size() != 3 || !gpr(0, rd, sf) || !gpr(1, rn, sf2) || !gpr(2, rm, sf2)) return "invalid: bad " + mn;
                emit32((sf << 31) | 0x1AC00800u | (rm << 16) | (u32(mn == "sdiv") << 10) | (rn << 5) | rd);
                continue;
            }

            // Bit ops: clz, rbit, rev, rev16, rev32
            if (mn == "clz" || mn == "rbit" || mn == "rev" || mn == "rev16" || mn == "rev32") {
                u32 rd = 0, rn = 0, sf = 1, sf2 = 1;
                if (ops.size() != 2 || !gpr(0, rd, sf) || !gpr(1, rn, sf2)) return "invalid: bad " + mn;
                u32 op = mn == "rbit" ? 0u : mn == "rev16" ? 1u : mn == "rev32" ? 2u
                       : mn == "rev" ? (sf ? 3u : 2u) : 4u;
                emit32((sf << 31) | 0x5AC00000u | (op << 10) | (rn << 5) | rd);
                continue;
            }

            // cset / csel
            if (mn == "cset") {
                u32 rd = 0, sf = 1;
                int cc = ops.size() == 2 ? cond_code(lower_str(ops[1])) : -1;
                if (!gpr(0, rd, sf) || cc < 0) return "invalid: bad cset";
                emit32((sf << 31) | 0x1A9F07E0u | (u32(cc ^ 1) << 12) | rd);
                continue;
            }
            if (mn == "csel") {
                u32 rd = 0, rn = 0, rm = 0, sf = 1, sf2 = 1;
                int cc = ops.size() == 4 ? cond_code(lower_str(ops[3])) : -1;
                if (!gpr(0, rd, sf) || !gpr(1, rn, sf2) || !gpr(2, rm, sf2) || cc < 0) return "invalid: bad csel";
                emit32((sf << 31) | 0x1A800000u | (rm << 16) | (u32(cc) << 12) | (rn << 5) | rd);
                continue;
            }

            // Branches: b, bl, b.<cond>, cbz, cbnz, br, blr, ret
            if (mn == "b" || mn == "bl") {
                i64 off = 0;
                if (ops.size() != 1 || !resolve_target(ops[0], pc, off, pass) || (off & 3))
                    return "invalid: bad " + mn + " target";
                emit32((mn == "bl" ? 0x94000000u : 0x14000000u) | (u32(off >> 2) & 0x03FFFFFFu));
                continue;
            }
            if (mn.starts_with("b.")) {
                int cc = cond_code(StringView(mn).substr(2));
                i64 off = 0;
                if (cc < 0 || ops.size() != 1 || !resolve_target(ops[0], pc, off, pass) || (off & 3))
                    return "invalid: bad " + mn;
                emit32(0x54000000u | ((u32(off >> 2) & 0x7FFFFu) << 5) | u32(cc));
                continue;
            }
            if (mn == "cbz" || mn == "cbnz") {
                u32 rt = 0, sf = 1;
                i64 off = 0;
                if (ops.size() != 2 || !gpr(0, rt, sf) || !resolve_target(ops[1], pc, off, pass) || (off & 3))
                    return "invalid: bad " + mn;
                emit32((sf << 31) | (mn == "cbnz" ? 0x35000000u : 0x34000000u)
                       | ((u32(off >> 2) & 0x7FFFFu) << 5) | rt);
                continue;
            }
            if (mn == "br" || mn == "blr" || mn == "ret") {
                u32 rn = 30, sf = 1;
                if (mn != "ret" || !ops.empty()) {
                    if (ops.size() != 1 || !gpr(0, rn, sf) || sf != 1) return "invalid: bad " + mn;
                }
                u32 base = mn == "br" ? 0xD61F0000u : mn == "blr" ? 0xD63F0000u : 0xD65F0000u;
                emit32(base | (rn << 5));
                continue;
            }

            return "unsupported AArch64 instruction '" + st.raw + "'";
        }
    }
    return "";
}

} // namespace Ftl
