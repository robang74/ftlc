// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant
//
// Native in-memory JIT module loader for the compiler library C ABI.

#include "../../include/lzcc/compile.h"

#include <cstring>

#if (defined(FTL_ARCH_X64) || defined(FTL_ARCH_A64)) && defined(FTL_OS_LINUX)
#  include <elf.h>
#  include <sys/mman.h>
#  include <unistd.h>

extern "C" {
void* dlopen(const char*, int);
void* dlsym(void*, const char*);
int dlclose(void*);
long sysconf(int);
}
#endif

struct lzcc_jit_image {
#if (defined(FTL_ARCH_X64) || defined(FTL_ARCH_A64)) && defined(FTL_OS_LINUX)
    void* mapping = nullptr;
    usize mapping_size = 0;
    Vec<Pair<String, void*>> exports;
#else
    int unused = 0;
#endif
};

#ifndef LZCC_API_EXPORT
#  if defined(__wasi__)
#    define LZCC_API_EXPORT(name) __attribute__((export_name(name)))
#  else
#    define LZCC_API_EXPORT(name)
#  endif
#endif

namespace {

#if (defined(FTL_ARCH_X64) || defined(FTL_ARCH_A64)) && defined(FTL_OS_LINUX)

constexpr int jit_rtld_now = 2, jit_rtld_local = 0;
constexpr int jit_map_32bit = 0x40;

void* jit_runtime_symbol(const char* name) {
    if (void* p = dlsym(nullptr, name)) return p;
    static void* rt = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        rt = dlopen("libftlc.so", jit_rtld_now | jit_rtld_local);
        if (!rt) {
            if (const char* dir = std::getenv("LZCC_RUNTIME_DIR"); dir && *dir) {
                String path = dir;
                path += "/libftlc.so";
                rt = dlopen(path.c_str(), jit_rtld_now | jit_rtld_local);
            }
        }
    }
    return rt ? dlsym(rt, name) : nullptr;
}

void jit_remove_atexit(const void* base, usize size) {
    auto* recs_var = static_cast<void**>(jit_runtime_symbol("__ftlc_rt___ftl_atexit_recs"));
    auto* count = static_cast<int*>(jit_runtime_symbol("__ftlc_rt___ftl_atexit_n"));
    if (!recs_var || !count || !*recs_var || *count <= 0) return;
    struct ExitRec {
        void (*fn)(void);
        long seq;
    };
    auto* recs = static_cast<ExitRec*>(*recs_var);
    int n = *count, w = 0;
    for (int i = 0; i < n; ++i) {
        auto addr = reinterpret_cast<uptr>(recs[i].fn);
        bool owned = addr >= reinterpret_cast<uptr>(base) && addr < reinterpret_cast<uptr>(base) + size;
        if (!owned) recs[w++] = recs[i];
    }
    *count = w;
}

constexpr usize jit_none = ~usize{0};
constexpr int jit_sc_pagesize = 30;
usize jit_page_size() {
    static usize page = [] {
        long v = sysconf(jit_sc_pagesize);
        return v > 0 && (v & (v - 1)) == 0 ? usize(v) : 4096;
    }();
    return page;
}
constexpr int jit_sht_progbits = 1, jit_sht_symtab = 2, jit_sht_strtab = 3, jit_sht_rela = 4,
              jit_sht_nobits = 8, jit_sht_init_array = 14;
constexpr u64 jit_shf_write = 1, jit_shf_alloc = 2, jit_shf_exec = 4, jit_shf_tls = 0x400;
constexpr u16 jit_shn_undef = 0, jit_shn_abs = 0xfff1, jit_shn_common = 0xfff2;
constexpr u8 jit_stb_local = 0, jit_stb_global = 1, jit_stb_weak = 2;
constexpr u8 jit_stt_notype = 0, jit_stt_object = 1, jit_stt_func = 2, jit_stt_tls = 6;

constexpr u32 jit_r_none = 0, jit_r_64 = 1, jit_r_pc32 = 2, jit_r_plt32 = 4, jit_r_gotpcrel = 9,
                  jit_r_32 = 10, jit_r_32s = 11, jit_r_pc64 = 24;
constexpr u32 jit_r_tls_first = 16, jit_r_tls_last = 23;
constexpr u32 jit_r_gotpcrelx = 41, jit_r_rex_gotpcrelx = 42;

constexpr u32 jit_a64_none = 0, jit_a64_abs64 = 257, jit_a64_abs32 = 258, jit_a64_prel32 = 261,
                  jit_a64_prel64 = 260, jit_a64_adr_page = 275, jit_a64_add_lo12 = 277,
                  jit_a64_ldst8_lo12 = 278, jit_a64_ldst16_lo12 = 284, jit_a64_ldst32_lo12 = 285,
                  jit_a64_ldst64_lo12 = 286, jit_a64_ldst128_lo12 = 299, jit_a64_call26 = 283,
                  jit_a64_jump26 = 282, jit_a64_tls_unsupported = 562;

struct JitRelaList {
    u16 target = 0;
    const Elf64_Rela* entries = nullptr;
    usize count = 0;
};

struct JitLoader {
    const u8* data = nullptr;
    usize size = 0;
    const Elf64_Ehdr* eh = nullptr;
    const Elf64_Shdr* sh = nullptr;
    usize shnum = 0;
    const Elf64_Sym* syms = nullptr;
    usize nsyms = 0;
    const char* strtab = nullptr;
    usize strtab_size = 0;
    Vec<JitRelaList> relas;
    String error;

    lzcc_jit_symbol_fn resolve = nullptr;
    void* resolve_user = nullptr;

    Vec<usize> sec_off;
    Vec<usize> common_off;
    Vec<usize> got_off;
    Vec<usize> tramp_off;
    Vec<u8> sym_ready;
    Vec<uptr> sym_value;

    void* mapping = nullptr;
    usize mapping_size = 0;
    usize text_end = 0, ro_base = 0, ro_end = 0, rw_base = 0, rw_end = 0;
    Vec<void*> init_funcs;

    bool fail(const String& msg) {
        if (error.empty()) error = msg;
        return false;
    }

    bool fail_symbol(const char* prefix, StringView name) {
        String msg = prefix;
        msg += name;
        return fail(msg);
    }

    bool in_object(usize off, usize len) const {
        return off <= size && len <= size - off;
    }

    bool valid_section(usize idx) const { return idx < shnum; }

    bool section_alloc(usize idx) const {
        return valid_section(idx) && (sh[idx].sh_flags & jit_shf_alloc) != 0;
    }

    bool section_tls(usize idx) const {
        return valid_section(idx) && (sh[idx].sh_flags & jit_shf_tls) != 0;
    }

    static usize align_up(usize v, usize a) {
        return a <= 1 ? v : (v + a - 1) / a * a;
    }

    bool sym_name(u32 idx, StringView& out) {
        if (idx >= nsyms) return fail("invalid ELF symbol index");
        u32 at = syms[idx].st_name;
        if (at >= strtab_size) return fail("invalid ELF symbol name offset");
        usize max = strtab_size - at;
        const void* zero = std::memchr(strtab + at, 0, max);
        if (!zero) return fail("unterminated ELF symbol name");
        usize n = static_cast<const char*>(zero) - (strtab + at);
        out = StringView(strtab + at, n);
        return true;
    }

    bool parse_header() {
        if (size < sizeof(Elf64_Ehdr)) return fail("JIT object is too small");
        eh = reinterpret_cast<const Elf64_Ehdr*>(data);
        if (std::memcmp(eh->e_ident, "\177ELF", 4) != 0) return fail("JIT object is not an ELF file");
        if (eh->e_ident[4] != 2 || eh->e_ident[5] != 1) return fail("JIT object is not 64-bit little-endian ELF");
        if (eh->e_type != ET_REL) return fail("JIT object is not a relocatable ELF object");
#if defined(FTL_ARCH_A64)
        if (eh->e_machine != EM_AARCH64) return fail("JIT object is not for AArch64");
#else
        if (eh->e_machine != EM_X86_64) return fail("JIT object is not for x86-64");
#endif
        if (eh->e_shentsize != sizeof(Elf64_Shdr) || eh->e_shnum == 0) return fail("invalid ELF section table");
        shnum = eh->e_shnum;
        if (eh->e_shoff > size || shnum > (size - eh->e_shoff) / sizeof(Elf64_Shdr))
            return fail("ELF section table is out of bounds");
        sh = reinterpret_cast<const Elf64_Shdr*>(data + eh->e_shoff);
        return true;
    }

    bool parse_symbols() {
        u32 symtab = 0xffffffffu;
        for (usize i = 0; i < shnum; ++i)
            if (sh[i].sh_type == jit_sht_symtab) {
                symtab = u32(i);
                break;
            }
        if (symtab == 0xffffffffu) return fail("JIT object has no symbol table");
        const Elf64_Shdr& st = sh[symtab];
        if (st.sh_link >= shnum || sh[st.sh_link].sh_type != jit_sht_strtab)
            return fail("JIT object symbol table has no string table");
        const Elf64_Shdr& str = sh[st.sh_link];
        if (!in_object(st.sh_offset, st.sh_size) || !in_object(str.sh_offset, str.sh_size))
            return fail("JIT object symbol/string table is out of bounds");
        if (st.sh_size % sizeof(Elf64_Sym)) return fail("JIT object symbol table has invalid size");
        syms = reinterpret_cast<const Elf64_Sym*>(data + st.sh_offset);
        nsyms = st.sh_size / sizeof(Elf64_Sym);
        strtab = reinterpret_cast<const char*>(data + str.sh_offset);
        strtab_size = str.sh_size;
        return true;
    }

    bool parse_relocations() {
        for (usize i = 0; i < shnum; ++i) {
            if (sh[i].sh_type != jit_sht_rela) continue;
            if (sh[i].sh_info >= shnum) return fail("ELF relocation section has invalid target");
            if (!section_alloc(sh[i].sh_info)) continue;
            if (!in_object(sh[i].sh_offset, sh[i].sh_size)) return fail("ELF relocations are out of bounds");
            if (sh[i].sh_size % sizeof(Elf64_Rela)) return fail("ELF relocation section has invalid size");
            JitRelaList list;
            list.target = u16(sh[i].sh_info);
            list.entries = reinterpret_cast<const Elf64_Rela*>(data + sh[i].sh_offset);
            list.count = sh[i].sh_size / sizeof(Elf64_Rela);
            relas.push_back(list);
        }
        return true;
    }

    bool make_layout() {
        sec_off.assign(shnum, 0);
        common_off.assign(nsyms, jit_none);
        got_off.assign(nsyms, jit_none);
        tramp_off.assign(nsyms, jit_none);
        sym_ready.assign(nsyms, 0);
        sym_value.assign(nsyms, 0);
        Vec<u8> need_got(nsyms, 0), need_tramp(nsyms, 0);

        for (usize i = 1; i < shnum; ++i) {
            if (!section_alloc(i)) continue;
            if (section_tls(i)) {
                if (sh[i].sh_size != 0) return fail("JIT modules with thread-local storage are not supported yet");
                continue;
            }
            if (sh[i].sh_type != jit_sht_nobits && !in_object(sh[i].sh_offset, sh[i].sh_size))
                return fail("ELF section contents are out of bounds");
        }

        for (const JitRelaList& list : relas) {
            if (section_tls(list.target) && sh[list.target].sh_size != 0)
                return fail("JIT modules with thread-local storage are not supported yet");
            for (usize k = 0; k < list.count; ++k) {
                const Elf64_Rela& r = list.entries[k];
                u32 sym = u32(r.r_info >> 32), type = u32(r.r_info);
                if (sym >= nsyms) return fail("ELF relocation has invalid symbol index");
#if defined(FTL_ARCH_A64)
                if (type == jit_a64_tls_unsupported)
                    return fail("JIT modules with thread-local storage are not supported yet");
                if ((type == jit_a64_call26 || type == jit_a64_jump26) && syms[sym].st_shndx == jit_shn_undef)
                    need_tramp[sym] = 1;
#else
                if (type >= jit_r_tls_first && type <= jit_r_tls_last)
                    return fail("JIT modules with thread-local storage are not supported yet");
                if (type == jit_r_gotpcrel || type == jit_r_gotpcrelx || type == jit_r_rex_gotpcrelx)
                    need_got[sym] = 1;
                if (type == jit_r_plt32 && syms[sym].st_shndx == jit_shn_undef) need_tramp[sym] = 1;
#endif
            }
        }

        usize page = jit_page_size();
        usize cursor = 0;
        for (usize i = 1; i < shnum; ++i) {
            if (!section_alloc(i) || section_tls(i) || !(sh[i].sh_flags & jit_shf_exec)) continue;
            cursor = align_up(cursor, max<usize>(1, usize(sh[i].sh_addralign)));
            sec_off[i] = cursor;
            cursor += usize(sh[i].sh_size);
        }
        for (usize i = 0; i < nsyms; ++i)
            if (need_tramp[i]) {
                cursor = align_up(cursor, 16);
                tramp_off[i] = cursor;
                cursor += 16;
            }
        text_end = cursor;
        ro_base = align_up(text_end, page);
        cursor = ro_base;
        for (usize i = 1; i < shnum; ++i) {
            if (!section_alloc(i) || section_tls(i) || (sh[i].sh_flags & jit_shf_exec)
                || (sh[i].sh_flags & jit_shf_write))
                continue;
            cursor = align_up(cursor, max<usize>(1, usize(sh[i].sh_addralign)));
            sec_off[i] = cursor;
            cursor += usize(sh[i].sh_size);
        }
        ro_end = cursor;
        rw_base = align_up(ro_end, page);
        cursor = rw_base;
        for (usize i = 1; i < shnum; ++i) {
            if (!section_alloc(i) || section_tls(i) || (sh[i].sh_flags & jit_shf_exec)
                || !(sh[i].sh_flags & jit_shf_write))
                continue;
            cursor = align_up(cursor, max<usize>(1, usize(sh[i].sh_addralign)));
            sec_off[i] = cursor;
            cursor += usize(sh[i].sh_size);
        }
        for (usize i = 0; i < nsyms; ++i) {
            if (syms[i].st_shndx != jit_shn_common) continue;
            usize align = max<usize>(1, usize(syms[i].st_value));
            cursor = align_up(cursor, align);
            common_off[i] = cursor;
            cursor += usize(syms[i].st_size);
        }
        for (usize i = 0; i < nsyms; ++i)
            if (need_got[i]) {
                cursor = align_up(cursor, 8);
                got_off[i] = cursor;
                cursor += 8;
            }
        rw_end = cursor;
        mapping_size = align_up(rw_end, page);
        if (mapping_size == 0) mapping_size = page;
        return true;
    }

    bool map_and_copy() {
#if defined(FTL_ARCH_X64)
        int flags = MAP_PRIVATE | MAP_ANONYMOUS | jit_map_32bit;
        mapping = mmap(nullptr, mapping_size, PROT_READ | PROT_WRITE, flags, -1, 0);
        if (mapping == MAP_FAILED)
#endif
            mapping = mmap(nullptr, mapping_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (mapping == MAP_FAILED) {
            mapping = nullptr;
            return fail("cannot allocate executable memory for JIT module");
        }
        for (usize i = 1; i < shnum; ++i) {
            if (!section_alloc(i) || section_tls(i) || sh[i].sh_type == jit_sht_nobits || sh[i].sh_size == 0)
                continue;
            std::memcpy(static_cast<u8*>(mapping) + sec_off[i], data + sh[i].sh_offset, usize(sh[i].sh_size));
        }
        return true;
    }

    uptr external_address(StringView name, bool weak) {
        String owned(name);
        void* addr = nullptr;
        if (resolve) addr = resolve(owned.c_str(), resolve_user);
        if (!addr) addr = jit_runtime_symbol(owned.c_str());
        if (!addr && !weak) {
            error = "unresolved JIT symbol '";
            error += owned;
            error += "'";
        }
        return reinterpret_cast<uptr>(addr);
    }

    bool resolve_symbol(u32 idx, bool allow_weak, uptr& out) {
        if (idx == 0) {
            out = 0;
            return true;
        }
        if (idx >= nsyms) return fail("invalid ELF symbol index");
        if (sym_ready[idx]) {
            out = sym_value[idx];
            return true;
        }
        const Elf64_Sym& s = syms[idx];
        u8 bind = u8(s.st_info >> 4);
        uptr value = 0;
        if (s.st_shndx == jit_shn_undef) {
            StringView name;
            if (!sym_name(idx, name)) return false;
            value = external_address(name, allow_weak && bind == jit_stb_weak);
            if (!error.empty()) return false;
        } else if (s.st_shndx == jit_shn_abs) {
            value = uptr(s.st_value);
        } else if (s.st_shndx == jit_shn_common) {
            if (common_off[idx] == jit_none) return fail("common symbol has no allocation");
            value = reinterpret_cast<uptr>(mapping) + common_off[idx];
        } else if (s.st_shndx < shnum) {
            if (section_tls(s.st_shndx)) return fail("JIT modules with thread-local storage are not supported yet");
            if (!section_alloc(s.st_shndx)) return fail("ELF symbol refers to a non-allocated section");
            value = reinterpret_cast<uptr>(mapping) + sec_off[s.st_shndx] + usize(s.st_value);
        } else {
            return fail("ELF symbol has invalid section index");
        }
        sym_ready[idx] = 1;
        sym_value[idx] = value;
        out = value;
        return true;
    }

    bool apply_relocations() {
        for (const JitRelaList& list : relas) {
            if (section_tls(list.target) && sh[list.target].sh_size != 0)
                return fail("JIT modules with thread-local storage are not supported yet");
            if (!section_alloc(list.target)) continue;
            const Elf64_Shdr& target = sh[list.target];
            if (target.sh_flags & jit_shf_tls) continue;
            uptr target_base = reinterpret_cast<uptr>(mapping) + sec_off[list.target];
            for (usize k = 0; k < list.count; ++k) {
                const Elf64_Rela& r = list.entries[k];
                u32 sym = u32(r.r_info >> 32), type = u32(r.r_info);
                if (sym >= nsyms) return fail("ELF relocation has invalid symbol index");
#if defined(FTL_ARCH_A64)
                if (type == jit_a64_none) continue;
                if (type == jit_a64_tls_unsupported)
                    return fail("JIT modules with thread-local storage are not supported yet");
                usize width = type == jit_a64_abs64 || type == jit_a64_prel64 ? 8 : 4;
                if (r.r_offset > target.sh_size || width > target.sh_size - r.r_offset)
                    return fail("ELF relocation offset is out of bounds");
                u8* at = reinterpret_cast<u8*>(target_base + usize(r.r_offset));
                uptr P = reinterpret_cast<uptr>(at);
                uptr S = 0;
                i64 A = r.r_addend;
                bool weak = sym < nsyms && u8(syms[sym].st_info >> 4) == jit_stb_weak;
                if ((type == jit_a64_call26 || type == jit_a64_jump26) && sym < nsyms
                    && syms[sym].st_shndx == jit_shn_undef && tramp_off[sym] != jit_none) {
                    S = reinterpret_cast<uptr>(mapping) + tramp_off[sym];
                } else if (!resolve_symbol(sym, weak, S)) {
                    return false;
                }
                switch (type) {
                    case jit_a64_abs64: {
                        u64 v = u64(S) + u64(A);
                        std::memcpy(at, &v, 8);
                        break;
                    }
                    case jit_a64_abs32: {
                        i64 v = i64(S) + A;
                        if (v < 0 || v > 0xffffffffLL) return fail("ELF 32-bit absolute relocation does not fit");
                        u32 u = u32(v);
                        std::memcpy(at, &u, 4);
                        break;
                    }
                    case jit_a64_prel32: {
                        i64 rel = i64(S) + A - i64(P);
                        if (rel != i32(rel)) return fail("ELF PC-relative relocation is out of range");
                        i32 v = i32(rel);
                        std::memcpy(at, &v, 4);
                        break;
                    }
                    case jit_a64_prel64: {
                        i64 rel = i64(S) + A - i64(P);
                        std::memcpy(at, &rel, 8);
                        break;
                    }
                    case jit_a64_adr_page: {
                        u64 t = u64(S) + u64(A);
                        i64 pages = i64(t >> 12) - i64(u64(P) >> 12);
                        if (pages < -(i64{1} << 20) || pages >= (i64{1} << 20))
                            return fail("AArch64 ADRP relocation is out of range");
                        u32 imm = u32(pages) & 0x1FFFFFu;
                        u32 w;
                        std::memcpy(&w, at, 4);
                        w &= ~((3u << 29) | (0x7FFFFu << 5));
                        w |= (imm & 3u) << 29 | ((imm >> 2) & 0x7FFFFu) << 5;
                        std::memcpy(at, &w, 4);
                        break;
                    }
                    case jit_a64_add_lo12:
                    case jit_a64_ldst8_lo12:
                    case jit_a64_ldst16_lo12:
                    case jit_a64_ldst32_lo12:
                    case jit_a64_ldst64_lo12:
                    case jit_a64_ldst128_lo12: {
                        u32 scale = type == jit_a64_add_lo12 || type == jit_a64_ldst8_lo12 ? 0
                                   : type == jit_a64_ldst16_lo12 ? 1 : type == jit_a64_ldst32_lo12 ? 2
                                   : type == jit_a64_ldst64_lo12 ? 3 : 4;
                        u64 t = u64(S) + u64(A);
                        if (t & ((u64{1} << scale) - 1)) return fail("AArch64 low-12 relocation is misaligned");
                        u32 imm12 = u32((t & 0xFFF) >> scale);
                        u32 w;
                        std::memcpy(&w, at, 4);
                        w = (w & ~(0xFFFu << 10)) | ((imm12 & 0xFFFu) << 10);
                        std::memcpy(at, &w, 4);
                        break;
                    }
                    case jit_a64_call26:
                    case jit_a64_jump26: {
                        i64 delta = i64(S) + A - i64(P);
                        if (delta & 3) return fail("AArch64 branch target is misaligned");
                        if (delta < -(i64{1} << 27) || delta >= (i64{1} << 27))
                            return fail("AArch64 branch relocation is out of range");
                        u32 w;
                        std::memcpy(&w, at, 4);
                        w = (w & 0xFC000000u) | (u32(delta >> 2) & 0x03FFFFFFu);
                        std::memcpy(at, &w, 4);
                        break;
                    }
                    default: {
                        String msg = "unsupported AArch64 JIT relocation type ";
                        msg += std::to_string(type);
                        return fail(msg);
                    }
                }
#else
                if (type == jit_r_none) continue;
                if (type >= jit_r_tls_first && type <= jit_r_tls_last)
                    return fail("JIT modules with thread-local storage are not supported yet");
                usize width = type == jit_r_64 || type == jit_r_pc64 ? 8 : type == jit_r_32 || type == jit_r_32s ? 4 : 4;
                if (r.r_offset > target.sh_size || width > target.sh_size - r.r_offset)
                    return fail("ELF relocation offset is out of bounds");
                u8* at = reinterpret_cast<u8*>(target_base + usize(r.r_offset));
                uptr P = reinterpret_cast<uptr>(at);
                uptr S = 0;
                i64 A = r.r_addend;
                bool weak = sym < nsyms && u8(syms[sym].st_info >> 4) == jit_stb_weak;
                if (type == jit_r_plt32 && sym < nsyms && syms[sym].st_shndx == jit_shn_undef
                    && tramp_off[sym] != jit_none) {
                    S = reinterpret_cast<uptr>(mapping) + tramp_off[sym];
                } else if (type == jit_r_gotpcrel || type == jit_r_gotpcrelx || type == jit_r_rex_gotpcrelx) {
                    if (sym >= nsyms || got_off[sym] == jit_none) return fail("missing GOT slot for ELF relocation");
                    S = reinterpret_cast<uptr>(mapping) + got_off[sym];
                } else if (!resolve_symbol(sym, weak, S)) {
                    return false;
                }
                switch (type) {
                    case jit_r_64: {
                        u64 v = u64(S) + u64(A);
                        std::memcpy(at, &v, 8);
                        break;
                    }
                    case jit_r_pc32:
                    case jit_r_plt32:
                    case jit_r_gotpcrel:
                    case jit_r_gotpcrelx:
                    case jit_r_rex_gotpcrelx: {
                        i64 rel = i64(S) + A - i64(P);
                        if (rel != i32(rel)) return fail("ELF PC-relative relocation is out of range");
                        i32 v = i32(rel);
                        std::memcpy(at, &v, 4);
                        break;
                    }
                    case jit_r_32: {
                        i64 v = i64(S) + A;
                        if (v < 0 || v > 0xffffffffLL) return fail("ELF 32-bit absolute relocation does not fit");
                        u32 u = u32(v);
                        std::memcpy(at, &u, 4);
                        break;
                    }
                    case jit_r_32s: {
                        i64 v = i64(S) + A;
                        if (v != i32(v)) return fail("ELF signed 32-bit absolute relocation does not fit");
                        i32 sv = i32(v);
                        std::memcpy(at, &sv, 4);
                        break;
                    }
                    case jit_r_pc64: {
                        i64 v = i64(S) + A - i64(P);
                        std::memcpy(at, &v, 8);
                        break;
                    }
                    default: {
                        String msg = "unsupported x86-64 JIT relocation type ";
                        msg += std::to_string(type);
                        return fail(msg);
                    }
                }
#endif
            }
        }
        return true;
    }

    bool fill_trampolines_and_got() {
        for (usize i = 0; i < nsyms; ++i) {
            if (tramp_off[i] != jit_none) {
                uptr target = 0;
                if (!resolve_symbol(u32(i), true, target)) return false;
                u8* slot = static_cast<u8*>(mapping) + tramp_off[i];
#if defined(FTL_ARCH_A64)
                u32 insns[2] = {0x58000050u, 0xD61F0200u};
                std::memcpy(slot, insns, sizeof insns);
                u64 addr = u64(target);
                std::memcpy(slot + 8, &addr, 8);
#else
                const u8 code[6] = {0xFF, 0x25, 0x00, 0x00, 0x00, 0x00};
                std::memcpy(slot, code, sizeof code);
                u64 addr = u64(target);
                std::memcpy(slot + 6, &addr, 8);
#endif
            }
            if (got_off[i] != jit_none) {
                uptr target = 0;
                if (!resolve_symbol(u32(i), true, target)) return false;
                u8* slot = static_cast<u8*>(mapping) + got_off[i];
                u64 addr = u64(target);
                std::memcpy(slot, &addr, 8);
            }
        }
        return true;
    }

    bool collect_arrays_and_protect() {
        for (usize i = 1; i < shnum; ++i) {
            if (!section_alloc(i) || section_tls(i)) continue;
            if (sh[i].sh_type != jit_sht_init_array) continue;
            if (sh[i].sh_size % sizeof(void*)) return fail("invalid JIT module init array size");
            usize count = usize(sh[i].sh_size) / sizeof(void*);
            const u8* p = static_cast<const u8*>(mapping) + sec_off[i];
            for (usize k = 0; k < count; ++k) {
                void* fn = nullptr;
                std::memcpy(&fn, p + k * sizeof(void*), sizeof fn);
                init_funcs.push_back(fn);
            }
        }

        if (ro_base > 0 && mprotect(mapping, ro_base, PROT_READ | PROT_EXEC) != 0)
            return fail("cannot make JIT code executable");
        if (rw_base > ro_base && mprotect(static_cast<u8*>(mapping) + ro_base, rw_base - ro_base, PROT_READ) != 0)
            return fail("cannot protect JIT read-only data");
#if defined(FTL_ARCH_A64)
        __builtin___clear_cache(static_cast<char*>(mapping), static_cast<char*>(mapping) + mapping_size);
#endif
        for (void* fn : init_funcs)
            if (fn) reinterpret_cast<void (*)()>(fn)();
        return true;
    }

    lzcc_jit_image* finish() {
        auto* image = new lzcc_jit_image();
        image->mapping = mapping;
        image->mapping_size = mapping_size;
        for (usize i = 1; i < nsyms; ++i) {
            const Elf64_Sym& s = syms[i];
            u8 bind = u8(s.st_info >> 4);
            if (bind != jit_stb_global && bind != jit_stb_weak) continue;
            if (s.st_shndx == jit_shn_undef || s.st_shndx == jit_shn_common) continue;
            if (s.st_shndx >= shnum) continue;
            if (section_tls(s.st_shndx) || !section_alloc(s.st_shndx)) continue;
            StringView name;
            if (!sym_name(u32(i), name)) {
                delete image;
                return nullptr;
            }
            if (name.empty()) continue;
            u8 type = u8(s.st_info & 0xf);
            if (type != jit_stt_notype && type != jit_stt_object && type != jit_stt_func) continue;
            uptr addr = reinterpret_cast<uptr>(mapping) + sec_off[s.st_shndx] + usize(s.st_value);
            image->exports.push_back({String(name), reinterpret_cast<void*>(addr)});
        }
        mapping = nullptr;
        return image;
    }

    lzcc_jit_image* run(const String& object, lzcc_jit_symbol_fn resolver, void* resolver_user) {
        data = reinterpret_cast<const u8*>(object.data());
        size = object.size();
        resolve = resolver;
        resolve_user = resolver_user;
        if (!parse_header() || !parse_symbols() || !parse_relocations() || !make_layout() || !map_and_copy()
            || !apply_relocations() || !fill_trampolines_and_got() || !collect_arrays_and_protect()) {
            if (mapping) munmap(mapping, mapping_size);
            mapping = nullptr;
            return nullptr;
        }
        lzcc_jit_image* out = finish();
        if (!out && mapping) {
            munmap(mapping, mapping_size);
            mapping = nullptr;
        }
        return out;
    }
};

#endif  // (FTL_ARCH_X64 || FTL_ARCH_A64) && FTL_OS_LINUX

void jit_report(const lzcc_compile_callbacks* callbacks, StringView text) {
    if (callbacks && callbacks->diagnostic) {
        callbacks->diagnostic(text.data(), static_cast<size_t>(text.size()), callbacks->user);
    } else {
        std::fwrite(text.data(), 1, text.size(), stderr);
    }
}

struct JitArtifactSink {
    const lzcc_compile_callbacks* outer = nullptr;
    String bytes;
};

void jit_compile_diag(const char* data, size_t size, void* user) {
    auto* sink = static_cast<JitArtifactSink*>(user);
    if (sink->outer && sink->outer->diagnostic)
        sink->outer->diagnostic(data, size, sink->outer->user);
    else
        std::fwrite(data, 1, size, stderr);
}

void jit_compile_output(const char* data, size_t size, void* user) {
    auto* sink = static_cast<JitArtifactSink*>(user);
    if (sink->outer && sink->outer->output)
        sink->outer->output(data, size, sink->outer->user);
    else
        std::fwrite(data, 1, size, stdout);
}

void jit_compile_artifact(const char* data, size_t size, void* user) {
    auto* sink = static_cast<JitArtifactSink*>(user);
    sink->bytes.append(data, size);
}

}  // namespace

extern "C" int LZCC_API_EXPORT("lzcc_jit_compile") lzcc_jit_compile(
    const lzcc_compile_request_v3* request, lzcc_jit_symbol_fn resolve, void* resolve_user,
    const lzcc_compile_callbacks* callbacks, lzcc_jit_image** image) {
    if (image) *image = nullptr;
    if (!request || !image) return 2;
    const lzcc_compile_request& base = request->base;
    if (base.compile_only || base.syntax_only || base.preprocess || base.assembly
        || (request->emit_function && *request->emit_function)) {
        jit_report(callbacks, "lzcc_jit_compile: JIT modules cannot be combined with compile-only, preprocess, assembly, or raw-function output\n");
        return 2;
    }
#if (!defined(FTL_ARCH_X64) && !defined(FTL_ARCH_A64)) || !defined(FTL_OS_LINUX)
    jit_report(callbacks, "lzcc_jit_compile: native JIT modules are only implemented on x86-64/AArch64 Linux\n");
    return 4;
#else
    if (base.flag_count && !base.flags) return 2;
    Vec<const char*> flags;
    flags.reserve(base.flag_count + 1);
    for (size_t i = 0; i < base.flag_count; ++i) flags.push_back(base.flags[i]);
    flags.push_back("--module-object");

    lzcc_compile_request_v3 sub = *request;
    sub.base.flags = flags.data();
    sub.base.flag_count = flags.size();
    sub.base.pic = 1;
    sub.base.output = nullptr;
    sub.base.compile_only = 0;
    sub.base.syntax_only = 0;
    sub.base.preprocess = 0;
    sub.base.assembly = 0;
    sub.base.capture_output = 1;
    sub.emit_function = nullptr;

    JitArtifactSink sink;
    sink.outer = callbacks;
    lzcc_compile_callbacks inner{};
    inner.diagnostic = jit_compile_diag;
    inner.output = jit_compile_output;
    inner.user = &sink;
    inner.artifact = jit_compile_artifact;
    int status = lzcc_compile_v3(&sub, &inner);
    if (status != 0) return status;
    if (sink.bytes.empty()) {
        jit_report(callbacks, "lzcc_jit_compile: compiler produced no object data\n");
        return 4;
    }

    JitLoader loader;
    lzcc_jit_image* loaded = loader.run(sink.bytes, resolve, resolve_user);
    if (!loaded) {
        String msg = "lzcc_jit_compile: ";
        msg += loader.error.empty() ? String("failed to load JIT module") : loader.error;
        msg += "\n";
        jit_report(callbacks, msg);
        return 1;
    }
    *image = loaded;
    return 0;
#endif
}

extern "C" void* LZCC_API_EXPORT("lzcc_jit_lookup") lzcc_jit_lookup(const lzcc_jit_image* image, const char* name) {
    if (!image || !name) return nullptr;
#if (defined(FTL_ARCH_X64) || defined(FTL_ARCH_A64)) && defined(FTL_OS_LINUX)
    for (const auto& [symbol, address] : image->exports)
        if (symbol == name) return address;
#else
    (void)image;
    (void)name;
#endif
    return nullptr;
}

extern "C" int LZCC_API_EXPORT("lzcc_jit_destroy") lzcc_jit_destroy(lzcc_jit_image* image) {
    if (!image) return 0;
#if (defined(FTL_ARCH_X64) || defined(FTL_ARCH_A64)) && defined(FTL_OS_LINUX)
    if (image->mapping) {
        jit_remove_atexit(image->mapping, image->mapping_size);
        munmap(image->mapping, image->mapping_size);
    }
#endif
    delete image;
    return 0;
}
