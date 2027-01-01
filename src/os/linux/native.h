// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant

#pragma once
namespace Ftl::Backend {

#if defined(FTL_ARCH_A64)
constexpr u32 nat_abs64 = 257, nat_abs32 = 258, nat_prel32 = 261, nat_adr_prel_pg_hi21 = 275,
              nat_add_lo12 = 277, nat_ldst8_lo12 = 278, nat_ldst16_lo12 = 284, nat_ldst32_lo12 = 285,
              nat_ldst64_lo12 = 286, nat_ldst128_lo12 = 299, nat_call26 = 283, nat_jump26 = 282,
              nat_tls_unsupported = 562;
#else
constexpr u32 nat_abs64 = 1, nat_pc32 = 2, nat_plt32 = 4, nat_gotpc = 9, nat_abs32 = 11,
              nat_tlsgd = 19, nat_gottpoff = 22, nat_tpoff32 = 23;
#endif

// Whole-program ELF object. Keep FTLC's runtime private to avoid interposing on libc.
static void write_native_object(const char* path, const LinkImage& img, const IR::Module& m,
                                const Vec<u8>& live, const Vec<u8>& strings, const Vec<u8>& ro_glob) {
    enum : u16 { Null, Text, Rodata, Data, Tdata, Bss, TextRel, RoRel, DataRel, TlsRel, Symbols, Names, Stack, Count };
    enum : u16 { Init = Count, Fini, InitRel, FiniRel, NewCount };
    Elf64_Shdr sh[NewCount] = {};
    String names(1, 0);
    auto name = [&](StringView s) {
        u32 i = u32(names.size());
        names += s;
        names += '\0';
        return i;
    };
    Vec<Elf64_Sym> symbols(1);
    for (u16 k = Text; k <= Bss; ++k) symbols.push_back({0, STT_SECTION, 0, k, 0, 0});
    // LLD calculates TPOFF32 from a TLS symbol.
    symbols[Tdata] = {name(".Lftlc_tls"), STT_TLS, 0, Tdata, 0, 0};
    Vec<u32> tls_symbols(live.size(), 0);
    if (Ftl::pic) {
        for (usize i = 0; i < live.size(); ++i)
            if (live[i] && m.globals[i].tls && !m.globals[i].external) {
                tls_symbols[i] = u32(symbols.size());
                symbols.push_back({name("__ftl_tls." + std::to_string(i)), ELF64_ST_INFO(STB_LOCAL, STT_TLS),
                                   STV_DEFAULT, Tdata, 0, 0});
            }
    }
    if (img.entry_name && *img.entry_name)
        symbols.push_back({name(img.entry_name), ELF64_ST_INFO(STB_GLOBAL, STT_FUNC), 0, Text, u64(max<i64>(img.entry, 0)), 0});
    else if (!Ftl::freestanding && !Ftl::runtime_object && !Ftl::module_object)
        symbols.push_back({name("main"), ELF64_ST_INFO(STB_GLOBAL, STT_FUNC), 0, Text, 0, 0});

    UnorderedSet<String> symbol_names;
    for (const auto& [fn, label] : m.host_exports) {
        if (fn->text_pos < 0) fatal("missing native export '{}'", label);
        symbol_names.insert(label);
        symbols.push_back({name(label), ELF64_ST_INFO(STB_GLOBAL, STT_FUNC), 0, Text, u64(fn->text_pos), 0});
    }
    if (img.entry_name && *img.entry_name) symbol_names.insert(String(img.entry_name));
    if (Ftl::runtime_object) {
        for (const Function* fn : m.funcs) {
            if (fn->text_pos < 0 || fn->name.empty()) continue;
            String sym = runtime_symbol_name(fn->name);
            if (!symbol_names.insert(sym).second) continue;
            symbols.push_back({name(sym), ELF64_ST_INFO(STB_GLOBAL, STT_FUNC), 0, Text, u64(fn->text_pos), 0});
        }
    } else {
        for (const Function* fn : m.funcs) {
            if (!(Ftl::freestanding || Ftl::module_object || Ftl::external_runtime) || fn->text_pos < 0
                || fn->is_runtime || (fn->attrs & FnAttr::Internal) || fn->fnptr_thunk || fn->dispatch_arg >= 0)
                continue;
            if (fn == m.main && !Ftl::module_object && !Ftl::freestanding) continue;
            String sym;
            if (!fn->link_name.empty())
                sym = fn->link_name;
            else {
                if (fn->in_class || fn->name.starts_with("__ftl_")
                    || fn->name.find_first_of(".<> :") != String::npos)
                    continue;
                sym = fn->name;
            }
            if (!symbol_names.insert(sym).second) continue;
            bool weak = fn->weak_def;
            symbols.push_back({name(sym), u8(ELF64_ST_INFO(weak ? STB_WEAK : STB_GLOBAL, STT_FUNC)), 0, Text,
                               u64(fn->text_pos), 0});
        }
    }

    struct Address { u32 symbol; i64 offset; };
    Vec<Address> globals(live.size()), literals(strings.size());
    Vec<u32> global_symbols(live.size(), 0);
    Vec<u8> bytes[Bss];
    Vec<Elf64_Rela> rel[NewCount];
    for (u16 k = Rodata; k <= Bss; ++k) sh[k].sh_addralign = 1;
    for (usize i = 0; i < strings.size(); ++i) {
        if (!strings[i]) continue;
        const auto& s = m.strings[i];
        auto& ro = bytes[Rodata];
        literals[i] = {Rodata, i64(ro.size())};
        ro.insert(ro.end(), s.begin(), s.end());
        ro.push_back(0);
    }
    UnorderedMap<String, u32> external_globals;
    for (usize i = 0; i < live.size(); ++i) {
        if (!live[i]) continue;
        const auto& g = m.globals[i];
        if (i32(i) == img.tcb) fatal("unexpected private thread control block in native object");
        if (g.external) {
            const String& sym = g.link_name.empty() ? g.name : g.link_name;
            auto [it, fresh] = external_globals.emplace(sym, u32(symbols.size()));
            if (fresh)
                symbols.push_back({name(sym), u8(ELF64_ST_INFO(g.weak ? STB_WEAK : STB_GLOBAL,
                                                                g.tls ? STT_TLS : STT_OBJECT)),
                                   0, SHN_UNDEF, 0, 0});
            globals[i] = {it->second, 0};
            global_symbols[i] = it->second;
            if (g.tls) tls_symbols[i] = it->second;
            continue;
        }
        if (g.common) {
            const String& sym = g.link_name.empty() ? g.name : g.link_name;
            u32 at = u32(symbols.size());
            symbol_names.insert(sym);
            symbols.push_back({name(sym), u8(ELF64_ST_INFO(g.weak ? STB_WEAK : STB_GLOBAL, STT_OBJECT)),
                               0, SHN_COMMON, g.align, g.size});
            globals[i] = {at, 0};
            global_symbols[i] = at;
            continue;
        }
        u32 k = g.tls ? Tdata : g.zero ? Bss : ro_glob[i] ? Rodata : Data;
        u64 size = k == Bss ? sh[Bss].sh_size : bytes[k].size();
        u64 off = (size + g.align - 1) & ~u64(g.align - 1);
        globals[i] = {k, i64(off)};
        sh[k].sh_addralign = max<u64>(sh[k].sh_addralign, g.align);
        if (k == Bss) sh[Bss].sh_size = off + g.size;
        else if (g.zero) bytes[k].resize(off + g.size);
        else {
            bytes[k].resize(off);
            bytes[k].insert(bytes[k].end(), g.data.begin(), g.data.end());
        }
        if (g.tls && tls_symbols[i]) {
            symbols[tls_symbols[i]].st_value = off;
            symbols[tls_symbols[i]].st_shndx = u16(k);
            symbols[tls_symbols[i]].st_size = g.size;
        }
    }
    for (usize i = 0; i < live.size(); ++i) {
        if (!live[i]) continue;
        const auto& g = m.globals[i];
        if ((!g.exported && !(g.runtime && g.weak && !g.external)) || g.common || g.imported || g.name.empty()) continue;
        const String& sym = g.link_name.empty() ? g.name : g.link_name;
        if (!symbol_names.insert(sym).second) continue;
        global_symbols[i] = u32(symbols.size());
        symbols.push_back({name(sym), u8(ELF64_ST_INFO(g.weak ? STB_WEAK : STB_GLOBAL, g.tls ? STT_TLS : STT_OBJECT)),
                           0, u16(globals[i].symbol), u64(max<i64>(globals[i].offset, 0)), g.size});
    }
    symbols[Tdata].st_size = bytes[Tdata].size();
    auto gaddr = [&](usize i) -> Address {
        const Global& g = m.globals[i];
        return !g.exported && g.runtime && g.weak && !g.external && global_symbols[i] ? Address{global_symbols[i], 0} : globals[i];
    };
    auto tlsaddr = [&](usize i) -> Address {
        const Global& g = m.globals[i];
        if (!g.exported && g.runtime && g.weak && !g.external && global_symbols[i]) return {global_symbols[i], 0};
        return tls_symbols[i] ? Address{tls_symbols[i], 0} : globals[i];
    };
    auto fix = [&](u32 k, u64 at, u32 type, Address a, i64 addend) {
        rel[k].push_back({at, (u64(a.symbol) << 32) | type, a.offset + addend});
    };
    // Imported functions are undefined ELF symbols, just like calls to them. Data relocations need
    // the same symbol so an address taken in a static initializer can be resolved by the linker.
    UnorderedMap<String, u32> imported_functions;
    auto import_symbol = [&](StringView sym) -> u32 {
        auto it = imported_functions.find(String(sym));
        if (it != imported_functions.end()) return it->second;
        u32 id = u32(symbols.size());
        symbols.push_back({name(sym), ELF64_ST_INFO(STB_GLOBAL, STT_FUNC), 0, SHN_UNDEF, 0, 0});
        imported_functions.emplace(String(sym), id);
        return id;
    };
    auto import_function_symbol = [&](const Function* fn) -> u32 {
        auto it = m.host_imports.find(fn);
        if (it == m.host_imports.end() || it->second.second.empty())
            fatal("missing native import for '{}'", fn->name);
        return import_symbol(it->second.second);
    };
    auto find_imported_function = [&](StringView name) -> const Function* {
        for (const auto& [fn, imp] : m.host_imports)
            if (fn && fn->name == name) return fn;
        return nullptr;
    };
    // An imported object's own global holds its address, for the code. Another global's initializer names the object.
    Vec<Address> named = globals;
    for (usize i = 0; i < live.size(); ++i) {
        if (!live[i] || !m.globals[i].imported) continue;
        const String& sym = m.globals[i].link_name.empty() ? m.globals[i].name : m.globals[i].link_name;
        named[i] = {u32(symbols.size()), 0};
        symbols.push_back({name(sym), ELF64_ST_INFO(STB_GLOBAL, STT_NOTYPE), 0, SHN_UNDEF, 0, 0});
        fix(globals[i].symbol, u64(globals[i].offset), nat_abs64, named[i], 0);
    }
    bool module_init = false, module_fini = false;
    Vec<u8> init_bytes, fini_bytes;
    if (Ftl::module_object) {
        const Function* init_fn = nullptr, *fini_fn = nullptr;
        for (const Function* fn : m.funcs) {
            if (fn->name == "__ftl_global_init" && fn->text_pos >= 0) init_fn = fn;
            if (fn->name == "__ftl_module_fini" && fn->text_pos >= 0) fini_fn = fn;
        }
        if (init_fn) {
            module_init = true;
            init_bytes.assign(8, 0);
            fix(Init, 0, nat_abs64, {Text, init_fn->text_pos}, 0);
            sh[Init].sh_addralign = 8;
        }
        if (fini_fn) {
            module_fini = true;
            fini_bytes.assign(8, 0);
            fix(Fini, 0, nat_abs64, {Text, fini_fn->text_pos}, 0);
            sh[Fini].sh_addralign = 8;
        }
    }
    auto find_fn = [&](StringView name) -> const Function* {
        for (const Function* f : m.funcs)
            if (f->name == name) return f;
        return nullptr;
    };
    for (usize i = 0; i < live.size(); ++i) {
        if (!live[i]) continue;
        for (const auto& r : m.globals[i].relocs) {
            if (!r.func_name.empty()) {
                const Function* fn = find_fn(r.func_name);
                if (fn && fn->text_pos >= 0) {
                    fix(globals[i].symbol, globals[i].offset + r.offset, nat_abs64, {Text, fn->text_pos}, r.addend);
                } else {
                    if (!fn) fn = find_imported_function(r.func_name);
                    if (!fn) fatal("native object: missing function address target '{}'", r.func_name);
                    u32 sym = import_function_symbol(fn);
                    fix(globals[i].symbol, globals[i].offset + r.offset, nat_abs64, {sym, 0}, r.addend);
                }
            } else if (r.global_index >= 0) {
                usize gi = usize(r.global_index);
                Address a = m.globals[gi].imported ? named[gi] : gaddr(gi);
                fix(globals[i].symbol, globals[i].offset + r.offset, nat_abs64, a, r.addend);
            } else {
                fix(globals[i].symbol, globals[i].offset + r.offset, nat_abs64, literals[r.string_index], r.addend);
            }
        }
    }
#if defined(FTL_ARCH_X64)
    if (native_fn_slots()) {
        const u64 slots = bytes[Rodata].size(),
                  slots_size = u64(fn_pointer(first_fn + i64(m.fn_entries.size())) - native_fns);
        bytes[Rodata].resize(slots + slots_size, 0xCC);
        // jmp rel32 in each slot; its address is known here, and so the linker sees a 32-bit absolute one.
        for (usize k = 0; k < m.fn_entries.size(); ++k) {
            const IR::Function* f = m.fn_entries[k];
            if (!f || f->text_pos < 0) fatal("internal: no entry for a function pointer in a native object");
            const i64 slot = fn_pointer(first_fn + i64(k));
            const u64 at = slots + u64(slot - native_fns);
            bytes[Rodata][at] = 0xE9;
            fix(Rodata, at + 1, nat_abs32, {Text, f->text_pos}, -(slot + 5));
        }
        for (usize i = 0; i < live.size(); ++i)
            if (live[i] && m.globals[i].name == "__ftl_native_fns") {
                fix(Data, u64(globals[i].offset), nat_abs64, {Rodata, i64(slots)}, 0);
                if (bytes[Data].size() < usize(globals[i].offset) + 16) bytes[Data].resize(usize(globals[i].offset) + 16);
                std::memcpy(bytes[Data].data() + globals[i].offset + 8, &slots_size, 8);
            }
    }
#endif
    for (const Reloc& r : img.relocs) {
#if defined(FTL_ARCH_A64)
        switch (r.kind) {
        case RelocKind::A64Call26: {
            if (r.func->undefined) {
                u32 sym = import_function_symbol(r.func);
                u32 w;
                std::memcpy(&w, img.code + r.at, 4);
                u32 type = (w & 0xFC000000u) == 0x14000000u ? nat_jump26 : nat_call26;
                fix(Text, r.at, type, {sym, 0}, 0);
            } else {
                if (r.func->text_pos < 0) fatal("invalid native call target");
                i64 disp = r.func->text_pos + r.addend - i64(r.at);
                if ((disp & 3) || disp < -(i64{1} << 27) || disp >= (i64{1} << 27))
                    fatal("AArch64 native call target out of range");
                u32 w;
                std::memcpy(&w, img.code + r.at, 4);
                w = (w & 0xFC000000u) | (u32(disp >> 2) & 0x03FFFFFFu);
                std::memcpy(img.code + r.at, &w, 4);
            }
            break;
        }
        case RelocKind::A64AdrPage21: {
            Address a = r.is_string ? literals[r.index] : gaddr(r.index);
            fix(Text, r.at, nat_adr_prel_pg_hi21, a, r.addend);
            break;
        }
        case RelocKind::A64Lo12: {
            Address a = r.is_string ? literals[r.index] : gaddr(r.index);
            u32 w;
            std::memcpy(&w, img.code + r.at, 4);
            u32 type = nat_add_lo12;
            if ((w & 0x3B000000u) == 0x39000000u) {
                u32 scale = a64_lo12_scale(w);
                type = scale == 0 ? nat_ldst8_lo12 : scale == 1 ? nat_ldst16_lo12
                     : scale == 2 ? nat_ldst32_lo12 : scale == 3 ? nat_ldst64_lo12 : nat_ldst128_lo12;
            }
            fix(Text, r.at, type, a, r.addend);
            break;
        }
        case RelocKind::A64TpSub12:
        case RelocKind::A64MovTpOff32:
            fix(Text, r.at, nat_tls_unsupported, gaddr(r.index), r.addend);
            break;
        default: fatal("unsupported relocation in native object");
        }
#else
        switch (r.kind) {
        case RelocKind::CallRel32: case RelocKind::CallRel32Off:
            if (r.func->undefined) {
                u32 sym = import_function_symbol(r.func);
                fix(Text, r.at, nat_plt32, {sym, 0}, r.addend - 4);
            } else {
                i64 displacement = r.func->text_pos + r.addend - (r.at + 4);
                if (r.func->text_pos < 0 || i32(displacement) != displacement) fatal("invalid native call target");
                i32 d = i32(displacement);
                std::memcpy(img.code + r.at, &d, 4);
            }
            break;
        case RelocKind::FuncAbs32: case RelocKind::TableAbs32: {
            i64 off = r.kind == RelocKind::FuncAbs32 ? r.func->text_pos : r.func->table_pos;
            if (off < 0) {
                if (r.kind == RelocKind::FuncAbs32 && r.func->undefined) {
                    u32 sym = import_function_symbol(r.func);
                    fix(Text, r.at, nat_abs32, {sym, 0}, 0);
                    break;
                }
                fatal("unsupported function address in native object");
            }
            fix(Text, r.at, nat_abs32, {Text, off}, 0);
            break;
        }
        case RelocKind::TpOff32: fix(Text, r.at, nat_tpoff32, gaddr(r.index), r.addend); break;
        case RelocKind::GotPcRel: fix(Text, r.at, nat_gotpc, gaddr(r.index), r.addend - 4); break;
        case RelocKind::GotTpOff: fix(Text, r.at, nat_gottpoff, tlsaddr(r.index), r.addend - 4); break;
        case RelocKind::TlsGd: fix(Text, r.at, nat_tlsgd, tlsaddr(r.index), r.addend - 4); break;
        case RelocKind::Abs32Code: fix(Text, r.at, nat_abs32, {Text, 0}, r.addend); break;
        case RelocKind::Abs32: case RelocKind::Rel32: {
            bool pc = r.kind == RelocKind::Rel32;
            fix(Text, r.at, pc ? nat_pc32 : nat_abs32, r.is_string ? literals[r.index] : gaddr(r.index), r.addend - (pc ? 4 : 0));
            break;
        }
        default: fatal("unsupported relocation in native object");
        }
#endif
    }
    Elf64_Ehdr h = {};
    std::memcpy(h.e_ident, "\177ELF\2\1\1", 7);
    h.e_type = ET_REL; h.e_machine = arch_info.elf_machine; h.e_version = EV_CURRENT;
    h.e_ehsize = sizeof h; h.e_shentsize = sizeof *sh; h.e_shnum = NewCount; h.e_shstrndx = Names;
    String out(sizeof h, 0);
    auto section = [&](u16 k, const char* label, u32 type, u64 flags, u64 align, const void* p, usize n) {
        auto& s = sh[k];
        s.sh_name = name(label); s.sh_type = type; s.sh_flags = flags; s.sh_addralign = align;
        while (out.size() % align) out.push_back(0);
        s.sh_offset = out.size(); s.sh_size = n;
        if (p && n) out.append(static_cast<const char*>(p), n);
    };
    section(Text, ".text", SHT_PROGBITS, SHF_ALLOC|SHF_EXECINSTR, img.code_align, img.code, img.code_size);
    section(Rodata, ".rodata", SHT_PROGBITS, SHF_ALLOC, sh[Rodata].sh_addralign, bytes[Rodata].data(), bytes[Rodata].size());
    section(Data, ".data", SHT_PROGBITS, SHF_ALLOC|SHF_WRITE, sh[Data].sh_addralign, bytes[Data].data(), bytes[Data].size());
    constexpr u64 tls = 0x400; // SHF_TLS
    section(Tdata, ".tdata", SHT_PROGBITS, SHF_ALLOC|SHF_WRITE|tls, sh[Tdata].sh_addralign, bytes[Tdata].data(), bytes[Tdata].size());
    section(Bss, ".bss", SHT_NOBITS, SHF_ALLOC|SHF_WRITE, sh[Bss].sh_addralign, nullptr, sh[Bss].sh_size);
    const char* labels[] = {"", ".rela.text", ".rela.rodata", ".rela.data", ".rela.tdata"};
    for (u16 k = Text; k <= Tdata; ++k) {
        u16 j = TextRel + k - Text;
        section(j, labels[k], SHT_RELA, 0, 8, rel[k].data(), rel[k].size()*sizeof(Elf64_Rela));
        sh[j].sh_link = Symbols; sh[j].sh_info = k; sh[j].sh_entsize = sizeof(Elf64_Rela);
    }
    if (module_init) {
        section(Init, ".init_array", 14, 3, 8, init_bytes.data(), init_bytes.size());
        section(InitRel, ".rela.init_array", SHT_RELA, 0, 8, rel[Init].data(), rel[Init].size() * sizeof(Elf64_Rela));
        sh[InitRel].sh_link = Symbols; sh[InitRel].sh_info = Init; sh[InitRel].sh_entsize = sizeof(Elf64_Rela);
    }
    if (module_fini) {
        section(Fini, ".fini_array", 15, 3, 8, fini_bytes.data(), fini_bytes.size());
        section(FiniRel, ".rela.fini_array", SHT_RELA, 0, 8, rel[Fini].data(), rel[Fini].size() * sizeof(Elf64_Rela));
        sh[FiniRel].sh_link = Symbols; sh[FiniRel].sh_info = Fini; sh[FiniRel].sh_entsize = sizeof(Elf64_Rela);
    }
    u32 first_global = u32(symbols.size());
    for (u32 i = 1; i < symbols.size(); ++i)
        if (ELF64_ST_BIND(symbols[i].st_info) != STB_LOCAL) {
            first_global = i;
            break;
        }
    section(Symbols, ".symtab", SHT_SYMTAB, 0, 8, symbols.data(), symbols.size()*sizeof(Elf64_Sym));
    sh[Symbols].sh_link = Names; sh[Symbols].sh_info = first_global; sh[Symbols].sh_entsize = sizeof(Elf64_Sym);
    section(Stack, ".note.GNU-stack", SHT_PROGBITS, 0, 1, nullptr, 0);
    section(Names, ".strtab", SHT_STRTAB, 0, 1, nullptr, 0);
    sh[Names].sh_size = names.size();
    out += names;
    while (out.size() % 8) out.push_back(0);
    h.e_shoff = out.size();
    out.append(reinterpret_cast<const char*>(sh), sizeof sh);
    std::memcpy(out.data(), &h, sizeof h);
    write_output_file(path, {out}, false);
}
}
