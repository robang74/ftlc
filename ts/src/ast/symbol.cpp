// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Ast {
Str Symbol::name() { return data->name; }
INLINE u32 Symbol::name_hash() { return data->name.a->h; }

INLINE int Symbol::count() {
    return std::atomic_ref(data->declaration_count).load(std::memory_order_acquire);
}
INLINE Slice<Node*> Symbol::declarations() {
    int n = count();
    if (LIKELY(n == 1)) return {&data->single, 1, 1};
    return n >= 0 ? Slice<Node*>(static_cast<P<Node>*>(reinterpret_cast<P<P<Node>, 2>&>(data->single)), n, n)
                  : other_declarations();
}

INLINE Node* Symbol::first_declaration() { return LIKELY(count() == 1) ? data->single.get() : first_of_others(); }

Node* Symbol::first_of_others() {
    int n = count();
    if (n < 0 && n > INT_MIN / 2) return declarations()[0];
    n &= INT_MAX;
    return n == 0 ? nullptr : n == 1 ? data->single.get() : reinterpret_cast<P<P<Node>, 2>&>(data->single)[0].get();
}

INLINE bool Symbol::is_lazy() { return count() < INT_MIN / 2; }

void Symbol::set_lazy() {
    if (!is_lazy()) data->declaration_count += INT_MIN;
}

void Symbol::set_declarations(Slice<Node*> value) {
    if (value.n == 1) data->single = value.p[0];
    else reinterpret_cast<P<P<Node>, 2>&>(data->single) = value.n ? value.p : nullptr;
    data->declaration_count = value.n;
}

void Symbol::set_declarations_of(Slice<Symbol*> symbols) {
    auto copy = Slices::clone<Slice<Symbol*>>(symbols);
    reinterpret_cast<P<P<Symbol>, 2>&>(data->single) = copy.p;
    data->declaration_count = -copy.n;
}

Slice<Node*> Symbol::other_declarations() {
    int count = this->count();
    if (count >= 0) return declarations();
    if (count < INT_MIN / 2) {
        if (!building) {
            build(this);
            return declarations();
        }
        int n = count - INT_MIN;
        return n == 1 ? Slice<Node*>(&data->single, 1, 1)
                      : Slice<Node*>(static_cast<P<Node>*>(reinterpret_cast<P<P<Node>, 2>&>(data->single)), n, n);
    }
    int n = -count;
    auto symbols = Slice<Symbol*>(static_cast<P<Symbol>*>(reinterpret_cast<P<P<Symbol>, 2>&>(data->single)), n, n);
    UniqueList<Node*, 16> all;
    for (auto s : symbols)
        for (auto d : s->declarations()) all.add(d);
    set_declarations(all.n == 1 ? Slice<Node*>(all) : Slices::clone<Slice<Node*>>(all));
    return declarations();
}

Slice<Node*> Symbol::known_declarations() {
    auto was = building;
    building = true;
    auto all = declarations();
    building = was;
    return all;
}

INLINE Node* Symbol::known_value_declaration() { return data->value_declaration; }

Node* Symbol::value_declaration() {
    if (UNLIKELY(is_lazy()) && !building) build(this);
    return data->value_declaration;
}

Symbol* Symbol::parent() { return data->parent; }

SymbolMap* Symbol::members() {
    if (UNLIKELY(is_lazy()) && !building && (flags_ & (SymbolFlagsInterface | SymbolFlagsClass))) build(this);
    if (!data->extra) return nullptr;
    return data->extra->members;
}

SymbolMap* Symbol::exports() {
    if (UNLIKELY(is_lazy()) && !building && (flags_ & SymbolFlagsClass)) build(this);
    if (!data->extra) return nullptr;
    return data->extra->exports;
}

Symbol* Symbol::export_symbol() {
    if (!data->extra) return nullptr;
    return data->extra->export_symbol;
}

void Symbol::set_flags(SymbolFlags value) { flags_ = value | (flags_ & SymbolFlagsOwn); }
void Symbol::set_check_flags(CheckFlags value) { check_flags_ = value; }
void Symbol::set_name(Str value) { data->name = value.hashed(); }
void Symbol::set_value_declaration(Node* value) { data->value_declaration = value; }
void Symbol::set_parent(Symbol* value) { data->parent = value; }

SymbolExtra* Symbol::ensure_extra(SymbolExtraArena* arena) {
    if (!data->extra) {
        auto extra = arena->arena.create();
        __atomic_thread_fence(__ATOMIC_RELEASE);
        data->extra = extra;
    }
    return data->extra;
}

void Symbol::set_members(SymbolMap* value, SymbolExtraArena* arena) {
    if (value || data->extra) ensure_extra(arena)->members = value;
}

void Symbol::set_exports(SymbolMap* value, SymbolExtraArena* arena) {
    if (value || data->extra) ensure_extra(arena)->exports = value;
}

void Symbol::set_export_symbol(Symbol* value, SymbolExtraArena* arena) {
    if (value || data->extra) ensure_extra(arena)->export_symbol = value;
}

Symbol* SymbolWithData::initialize() {
    s.data = &d;
    return &s;
}

Symbol* new_symbol() { return create<SymbolWithData>()->initialize(); }
void Symbol::set_symbol_data(Symbol* other) { data = other->data; }
bool Symbol::is_external_module() { return (flags() & SymbolFlagsModule) && is_ambient_module_symbol_name(name()); }
SymbolMap* new_symbol_table() { return new_symbol_table_with_capacity(0); }

SymbolMap* new_symbol_table_with_capacity(int capacity) {
    auto m = create<SymbolMap>();
    if (capacity > 0) m->reserve(capacity);
    if (capacity > SymbolMap::linear_max) m->build_index(capacity);
    return m;
}

SymbolMap* symbol_table_of(Str name, Symbol* symbol) {
    auto m = new_symbol_table_with_capacity(1);
    m->set(name, symbol);
    return m;
}

Str SymbolMap::key_at(int i) { return raw(i)->data->name; }

Symbol* SymbolMap::symbol_at(int i) {
    auto symbol = raw(i);
    return UNLIKELY(symbol->flags_ == SymbolFlagsNameProxy) ? symbol->data->parent.get() : symbol;
}

int SymbolMap::search(Str key) {
    if (!index_room) {
        u32 same = bytes_equal(tags_end() - 16, tag(key.h));
        int i = __builtin_clz(same | 1) - 16;
        return !same || i >= n ? -1 : raw(i)->name_hash() == key.h ? confirm(key, i) : compare(key, i);
    }
    if (UNLIKELY(wide)) return search_wide(key);
    auto at = index.get();
    auto end = tags_end();
    u32 mask = (u32(1) << (index_room - 1)) - 1;
    for (u32 slot = key.h;; ++slot) {
        u32 i = at[slot & mask];
        if (!i) return -1;
        if (*(end - i) == tag(key.h) && raw(int(i - 1))->name_hash() == key.h) return confirm(key, int(i - 1));
    }
}

INLINE int SymbolMap::confirm(Str key, int i) {
    return symbols[i]->data->name.a->chars() == key.p ? i : compare(key, i);
}

int SymbolMap::compare(Str key, int i) {
    if (key_at(i) == key) return i;
    for (i = 0; i < n; ++i)
        if (key_at(i) == key) return i;
    return -1;
}

int SymbolMap::search_wide(Str key) {
    u32 mask = slots() - 1;
    for (u32 slot = key.h & mask;; slot = (slot + 1) & mask)
        if (int i = indexed(slot) - 1; i < 0 || key_at(i) == key) return i;
}

INLINE Symbol* SymbolMap::get(Str key) {
    auto i = find(this, key);
    return i >= 0 ? symbol_at(i) : nullptr;
}

Tup2<Symbol*, bool> SymbolMap::lookup(Str key) {
    if (auto i = find(this, key); i >= 0) return {symbol_at(i), true};
    return {nullptr, false};
}

COLD static Symbol* proxy_for(Str key, Symbol* symbol) {
    auto proxy = new_symbol();
    proxy->flags_ = SymbolFlagsNameProxy;
    proxy->set_name(key);
    proxy->data->parent = symbol;
    return proxy;
}

INLINE static Symbol* under_name(Str key, Symbol* symbol) {
    return key == symbol->name() ? symbol : proxy_for(key, symbol);
}

INLINE void SymbolMap::reserve(int want) {
    if (want * per_symbol > 1 << room) grow(want);
}

void SymbolMap::grow(int want) {
    int log = room ? room : 4;
    while (want * per_symbol > 1 << log) log++;
    auto old = symbols;
    auto old_tags = room ? tags_end() - n : nullptr;
    int old_room = room;
    symbols = static_cast<P<Symbol>*>(alloc_block(usize(1) << log));
    room = u8(log);
    if (!old_room) return;
    memcpy(static_cast<void*>(symbols + 0), static_cast<const void*>(old + 0), sizeof(P<Symbol>) * usize(n));
    memcpy(tags_end() - n, old_tags, usize(n));
    free_block(old, usize(1) << old_room);
}

bool SymbolMap::set_or_add(Str key, Symbol* symbol, bool replace) {
    key = key.hashed();
    if (filter & bit(key.h))
        if (auto i = search(key); i >= 0) {
            if (replace) symbols[i] = under_name(key, symbol);
            return replace;
        }
    add(key, symbol);
    return true;
}

void SymbolMap::add(Str key, Symbol* symbol) {
    key = key.hashed();
    reserve(n + 1);
    symbols[n] = under_name(key, symbol);
    tags_end()[-++n] = tag(key.h);
    filter |= bit(key.h);
    if (index_room ? u32(n) * 4 > slots() * 3 || !wide && n > index_max : n > linear_max) build_index();
    else if (index_room) insert_index(key.h, n - 1);
}

INLINE void SymbolMap::append(Symbol* symbol) {
    u32 h = symbol->name_hash();
    symbols[n] = symbol;
    tags_end()[-++n] = tag(h);
    filter |= bit(h);
}

void SymbolMap::insert_index(u32 h, int i) {
    u32 mask = slots() - 1, slot = h & mask;
    if (UNLIKELY(wide)) {
        auto at = reinterpret_cast<u32*>(index.get());
        while (at[slot]) slot = (slot + 1) & mask;
        at[slot] = u32(i + 1);
        return;
    }
    auto at = index.get();
    while (at[slot]) slot = (slot + 1) & mask;
    at[slot] = u16(i + 1);
}

void SymbolMap::build_index(int expected) {
    int log = 6, most = max(n, expected);
    bool wider = most > index_max;
    while (3 << (log - 1) < most * 4) log++;
    if (wider) log++;
    if (log != index_room || wider != wide) {
        if (index_room) free_block(index, usize(1) << index_room);
        index_room = u8(log);
        wide = wider;
        index = static_cast<u16*>(alloc_zero(usize(1) << log));
    } else memset(static_cast<void*>(index), 0, usize(1) << log);
    if (wide) {
        for (int i = 0; i < n; ++i) insert_index(key_at(i).hash32(), i);
        return;
    }
    u32 mask = slots() - 1;
    auto at = index.get();
    auto all = symbols.get();
    for (int i = 0, count = n; i < count; ++i) {
        u32 slot = all[i]->name_hash() & mask;
        while (at[slot]) slot = (slot + 1) & mask;
        at[slot] = u16(i + 1);
    }
}

void SymbolMap::delete_(Str key) {
    auto d = find(this, key);
    if (d < 0) return;
    memmove(static_cast<void*>(symbols + d), static_cast<const void*>(symbols + d + 1),
            sizeof(P<Symbol>) * usize(n - 1 - d));
    memmove(tags_end() - n + 1, tags_end() - n, usize(n - 1 - d));
    --n;
    if (index_room) build_index();
}

SymbolMap* SymbolMap::clone(SymbolMap* m) {
    if (!m) return nullptr;
    auto clone = create<SymbolMap>();
    if (!m->n) return clone;
    clone->reserve(m->n);
    clone->n = m->n;
    clone->filter = m->filter;
    memcpy(static_cast<void*>(clone->symbols + 0), static_cast<const void*>(m->symbols + 0),
           sizeof(P<Symbol>) * usize(m->n));
    memcpy(clone->tags_end() - m->n, m->tags_end() - m->n, usize(m->n));
    if (m->n > linear_max) clone->build_index();
    return clone;
}

void SymbolMap::clear(SymbolMap* m) {
    if (!m) return;
    m->n = 0;
    m->filter = 0;
    if (m->index_room) memset(static_cast<void*>(m->index), 0, usize(1) << m->index_room);
}

Str symbol_name(Symbol* symbol) {
    if (symbol->value_declaration() && is_private_identifier_class_element_declaration(symbol->value_declaration()))
        return symbol->value_declaration()->name()->text();
    return symbol->name();
}

Str escape_internal_symbol_name(Str name) {
    if (auto [rest, ok] = Strings::cut_prefix(name, internal_symbol_name_prefix); ok) return Str("__") + rest;
    return name;
}

}
