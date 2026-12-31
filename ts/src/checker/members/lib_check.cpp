// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.

bool libs_are_clean() {
    if (libs_clean != Core::TSUnknown) return libs_clean == Core::TSTrue;
    UniqueList<Ast::SourceFile*, 128> libs;
    auto has = [&](Str name) { return Core::some(libs, [&](Ast::SourceFile* f) { return lib_name(f) == name; }); };
    for (auto f : program->source_files())
        if (program->is_source_file_default_library(f->path_key())) libs.add(f);
    bool clean = has("es2015") && !(has("dom") && has("webworker")), es2018 = has("es2018");
    for (auto f : libs) {
        Str name = lib_name(f);
        int dot = Strings::index_byte(name, '.');
        if (name == "?") clean = false;
        if (dot < 0 || !Strings::has_prefix(name, "es") || Strings::has_prefix(name, "es2015")) continue;
        if (!has(name.to(dot)) && (!es2018 || Strings::has_suffix(name, ".intl"))) clean = false;
    }
    libs_clean = clean ? Core::TSTrue : Core::TSFalse;
    if (!clean) return false;
    auto added = [&](Ast::SymbolMap* names) {
        for (auto added : Ast::SymbolMap::values(names)) {
            auto symbol = globals->get(added->name());
            if (!symbol) continue;
            bool ours = false;
            Ast::Node* theirs = nullptr;
            for (auto d : symbol->declarations())
                if (!libs.find(Ast::get_source_file_of_node(d))) ours = true;
                else if (!theirs || Ast::is_interface_declaration(d)) theirs = d;
            if (!ours || !theirs) continue;
            extended_lib_names.add(symbol->name());
            if (symbol->name() == "ArrayBufferTypes" || symbol->name() == "WeakKeyTypes") libs_clean = Core::TSFalse;
            if (Ast::is_interface_declaration(theirs))
                for (auto d : symbol->declarations())
                    if (Ast::is_interface_declaration(d) && changes_type_parameters(d, theirs))
                        libs_clean = Core::TSFalse;
        }
    };
    for (auto f : program->source_files()) {
        if (libs.find(f)) continue;
        if (!Ast::is_external_or_commonjs_module(f)) added(f->LocalsContainerBase::locals);
        for (auto name : f->module_augmentations)
            if (Ast::is_global_scope_augmentation(name->parent)) added(name->parent->symbol()->exports());
    }
    if (libs_clean == Core::TSFalse) return false;
    if (len(extended_lib_names.m) == 0) return true;
    Slice<Ast::Node*> interfaces;
    for (auto f : libs)
        each_lib_statement(f, [&](Ast::Node* statement) {
            if (Ast::is_interface_declaration(statement) && statement->as_interface_declaration()->heritage_clauses)
                interfaces.push(statement);
        });
    for (bool more = true; more;) {
        more = false;
        for (auto node : interfaces) {
            Str name = node->name()->text();
            if (extended_lib_names.has(name)) continue;
            for (auto clause : node->as_interface_declaration()->heritage_clauses->nodes)
                for (auto type : clause->as_heritage_clause()->types->nodes) {
                    Ast::Node* base = Ast::is_type_reference_node(type)
                        ? type->as_type_reference_node()->type_name.get()
                        : type->expression();
                    if (Ast::is_property_access_expression(base)) base = base->name();
                    if (Ast::is_identifier(base) && extended_lib_names.has(base->text()))
                        more |= extended_lib_names.add_if_absent(name);
                }
        }
    }
    return true;
}

void check_lib_lookups(Ast::SourceFile* file, Str name) {
    Str text = file->text(), lookup = "<" + name + "[";
    auto at = [](Slice<Ast::Node*> nodes, int pos) -> Ast::Node* {
        auto [i, _] =
            Slices::binary_search_func(nodes, pos, [](Ast::Node* n, int pos) { return n->end() <= pos ? -1 : 1; });
        return i < len(nodes) ? nodes[i] : nullptr;
    };
    Ast::Node* last = nullptr;
    for (int from = 0, i; (i = Strings::index(text.from(from), lookup)) >= 0; from += i + lookup.n) {
        int pos = from + i;
        auto node = at(file->statements->nodes, pos);
        if (node && Ast::is_interface_declaration(node))
            if (auto member = at(node->members(), pos); member && member->pos() <= pos) node = member;
        if (node && node != last) check_source_element(node);
        last = node;
    }
}

bool check_extended_lib_statements(Ast::SourceFile* file) {
    if (len(extended_lib_names.m) == 0) return true;
    auto extended = [&](Ast::Node* d) {
        return d->name() && Ast::is_identifier(d->name()) && extended_lib_names.has(d->name()->text());
    };
    each_lib_statement(file, [&](Ast::Node* statement) {
        bool check = Ast::is_variable_statement(statement)
            ? Core::some<Ast::Node*>(statement->as_variable_statement()
                                         ->declaration_list->as_variable_declaration_list()
                                         ->declarations->nodes,
                                     extended)
            : Ast::is_declaration(statement) && extended(statement);
        if (check) check_source_element(statement);
    });
    for (auto [name, _] : extended_lib_names.m)
        if (Strings::has_suffix(name, "TagNameMap")) check_lib_lookups(file, name);
    return len(diagnostics.get_diagnostics_for_file(file)) == 0;
}
