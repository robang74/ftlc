// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

bool is_type_symbol_accessible(Ast::Symbol* type_symbol, Ast::Node* enclosing_declaration) {
    auto access = is_symbol_accessible_worker(type_symbol, enclosing_declaration, Ast::SymbolFlagsType, false, true);
    return access.accessibility == Printer::SymbolAccessibilityAccessible;
}

bool is_value_symbol_accessible(Ast::Symbol* symbol, Ast::Node* enclosing_declaration) {
    auto access = is_symbol_accessible_worker(symbol, enclosing_declaration, Ast::SymbolFlagsValue, false, true);
    return access.accessibility == Printer::SymbolAccessibilityAccessible;
}

bool is_symbol_accessible_by_flags(Ast::Symbol* symbol, Ast::Node* enclosing_declaration, Ast::SymbolFlags flags) {
    auto access = is_symbol_accessible_worker(symbol, enclosing_declaration, flags, false, false);
    return access.accessibility == Printer::SymbolAccessibilityAccessible;
}

Printer::SymbolAccessibilityResult* is_any_symbol_accessible(Slice<Ast::Symbol*> symbols,
                                                             Ast::Node* enclosing_declaration,
                                                             Ast::Symbol* initial_symbol, Ast::SymbolFlags meaning,
                                                             bool should_compute_aliases_to_make_visible,
                                                             bool allow_modules) {
    if (len(symbols) == 0) return nullptr;
    Ast::Symbol* had_accessible_chain{};
    bool early_module_bail = false;
    for (auto symbol : symbols) {
        auto accessible_symbol_chain = get_accessible_symbol_chain(symbol, enclosing_declaration, meaning);
        if (len(accessible_symbol_chain) > 0) {
            had_accessible_chain = symbol;
            auto has_accessible_declarations =
                has_visible_declarations(accessible_symbol_chain[0], should_compute_aliases_to_make_visible);
            if (has_accessible_declarations) return has_accessible_declarations;
        }
        if (allow_modules && Core::some(symbol->declarations(), has_non_global_augmentation_external_module_symbol)) {
            early_module_bail = true;
            if (!should_compute_aliases_to_make_visible) break;
            continue;
        }
        auto containers = get_containers_of_symbol(symbol, enclosing_declaration, meaning);
        auto next_meaning = meaning;
        if (initial_symbol == symbol) next_meaning = get_qualified_left_meaning(meaning);
        auto parent_result = is_any_symbol_accessible(containers, enclosing_declaration, initial_symbol, next_meaning,
                                                      should_compute_aliases_to_make_visible, allow_modules);
        if (parent_result) return parent_result;
    }
    if (early_module_bail)
        return create(Printer::SymbolAccessibilityResult{.accessibility = Printer::SymbolAccessibilityAccessible});
    if (had_accessible_chain) {
        Str module_name{};
        if (had_accessible_chain != initial_symbol)
            module_name = symbol_to_string_ex(had_accessible_chain, enclosing_declaration, Ast::SymbolFlagsNamespace);
        return create(Printer::SymbolAccessibilityResult{
            .accessibility = Printer::SymbolAccessibilityNotAccessible,
            .error_symbol_name = symbol_to_string_ex(initial_symbol, enclosing_declaration, meaning),
            .error_module_name = module_name});
    }
    return nullptr;
}

Slice<Ast::Symbol*> get_with_alternative_containers(Ast::Symbol* container, Ast::Symbol* symbol,
                                                    Ast::Node* enclosing_declaration, Ast::SymbolFlags meaning) {
    auto additional_containers =
        Core::map_non_nil<Ast::Node*, Ast::Symbol*>(container->declarations(), [&](Ast::Node* d) -> Ast::Symbol* {
            return get_file_symbol_if_file_symbol_export_equals_container(d, container);
        });
    Slice<Ast::Symbol*> reexport_containers{};
    if (enclosing_declaration) reexport_containers = get_alternative_containing_modules(symbol, enclosing_declaration);
    auto object_literal_container = get_variable_declaration_of_object_literal(container, meaning);
    auto left_meaning = get_qualified_left_meaning(meaning);
    if (enclosing_declaration && (container->flags() & left_meaning)
        && len(get_accessible_symbol_chain(container, enclosing_declaration, Ast::SymbolFlagsNamespace)) > 0) {
        auto res = concat(concat(slice_of<Ast::Symbol*>(container), additional_containers), reexport_containers);
        if (object_literal_container) res.push(object_literal_container);
        return res;
    }
    Slice<Ast::Symbol*> variable_matches{};
    if (meaning == Ast::SymbolFlagsValue && !(container->flags() & left_meaning)
        && (container->flags() & Ast::SymbolFlagsType)
        && (get_declared_type_of_symbol(container)->flags_ & TypeFlagsObject)) {
        some_symbol_table_in_scope(enclosing_declaration,
                                   [&](Ast::SymbolMap* t, SymbolTableID, bool, bool, Ast::Node*) -> bool {
                                       bool found = false;
                                       for (auto s : Ast::SymbolMap::values(t)) {
                                           if ((s->flags() & left_meaning)
                                               && get_type_of_symbol(s) == get_declared_type_of_symbol(container)) {
                                               variable_matches.push(s);
                                               found = true;
                                           }
                                       }
                                       return found;
                                   });
        sort_symbols(variable_matches);
    }
    Slice<Ast::Symbol*> res{};
    res.push_all(variable_matches);
    res.push_all(additional_containers);
    res.push(container);
    if (object_literal_container) res.push(object_literal_container);
    res.push_all(reexport_containers);
    return res;
}

Slice<Ast::Symbol*> get_alternative_containing_modules(Ast::Symbol* symbol, Ast::Node* enclosing_declaration) {
    if (!enclosing_declaration) return nullptr;
    auto containing_file = Ast::get_source_file_of_node(enclosing_declaration);
    auto id = Ast::get_node_id(containing_file->as_node());
    auto links = symbol_container_links.get(symbol);
    if (links->extended_containers_by_file == nullptr)
        links->extended_containers_by_file = make_map<Ast::NodeId, Slice<Ast::Symbol*>>();
    auto [existing, ok] = links->extended_containers_by_file.find(id);
    if (ok && existing != nullptr) return existing;
    Slice<Ast::Symbol*> results{};
    for (auto import_ref : containing_file->imports()) {
        if (Ast::node_is_synthesized(import_ref)) continue;
        auto resolved_module = resolve_external_module_name(
            enclosing_declaration, import_ref, true, get_import_attributes_type_for_module_specifier(import_ref));
        if (resolved_module && get_alias_for_symbol_in_container(resolved_module, symbol))
            results.push(resolved_module);
    }
    if (len(results) > 0) {
        links->extended_containers_by_file.set(id, results);
        return results;
    }
    if (!links->extended_containers) links->extended_containers = create(get_external_module_containers(symbol));
    return *links->extended_containers;
}

Slice<Ast::Symbol*> get_external_module_containers(Ast::Symbol* symbol) {
    if (!external_module_containers) build_external_module_container_index();
    auto index = external_module_containers;
    if (!index->complete) return scan_external_module_containers(symbol);
    auto containers = index->containers_by_target[get_resolved_target(symbol)];
    auto parent = get_parent_of_symbol(symbol);
    auto [parent_order, parent_is_module] = index->module_order.find(parent);
    if (!parent_is_module) return containers;
    auto [at, found] = Slices::binary_search_func(
        containers, parent_order,
        [&](Ast::Symbol* container, int order) -> int { return Cmp::compare(index->module_order[container], order); });
    return found ? containers : Slices::insert(Slices::clone(containers), at, slice_of<Ast::Symbol*>(parent));
}

void build_external_module_container_index() {
    auto index =
        create(ExternalModuleContainerIndex{.containers_by_target = make_map<Ast::Symbol*, Slice<Ast::Symbol*>>(),
                                            .module_order = make_map<Ast::Symbol*, int>(len(program->source_files()))});
    external_module_containers = index;
    for (auto file : program->source_files()) {
        if (!Ast::is_external_module(file)) continue;
        auto container = get_symbol_of_declaration(file->as_node());
        index->module_order.set(container, len(index->module_order));
        for (auto [name, exported] : Ast::SymbolMap::all(get_exports_of_symbol(container)))
            if (is_identifier_export_name(name)) index->add(get_resolved_target(exported), container);
        if (auto export_equals = container->exports()->get(Ast::internal_symbol_name_export_equals); export_equals)
            index->add(get_resolved_target(export_equals), container);
    }
    index->complete = true;
}

Slice<Ast::Symbol*> scan_external_module_containers(Ast::Symbol* symbol) {
    Slice<Ast::Symbol*> containers{};
    for (auto file : program->source_files()) {
        if (!Ast::is_external_module(file)) continue;
        if (auto container = get_symbol_of_declaration(file->as_node());
            get_alias_for_symbol_in_container(container, symbol))
            containers.push(container);
    }
    return containers;
}

Ast::Symbol* get_variable_declaration_of_object_literal(Ast::Symbol* symbol, Ast::SymbolFlags meaning) {
    if (!(meaning & Ast::SymbolFlagsValue) || len(symbol->declarations()) == 0) return nullptr;
    auto first_decl = symbol->declarations()[0];
    if (!first_decl->parent || !Ast::is_variable_declaration(first_decl->parent)) return nullptr;
    if (Ast::is_object_literal_expression(first_decl) && first_decl == first_decl->parent->initializer()
        || Ast::is_type_literal_node(first_decl) && first_decl == first_decl->parent->type()) {
        return get_symbol_of_declaration(first_decl->parent);
    }
    return nullptr;
}

Ast::Symbol* get_external_module_container(Ast::Node* declaration) {
    auto node = Ast::find_ancestor(declaration, has_external_module_symbol);
    return node ? get_symbol_of_declaration(node) : nullptr;
}

Ast::Symbol* get_file_symbol_if_file_symbol_export_equals_container(Ast::Node* d, Ast::Symbol* container) {
    auto file_symbol = get_external_module_container(d);
    if (!file_symbol || !file_symbol->exports()) return nullptr;
    auto [exported, ok] = file_symbol->exports()->lookup(Ast::internal_symbol_name_export_equals);
    return ok && exported && get_symbol_if_same_reference(exported, container) ? file_symbol : nullptr;
}

Slice<Ast::Symbol*> get_containers_of_symbol(Ast::Symbol* symbol, Ast::Node* enclosing_declaration,
                                             Ast::SymbolFlags meaning) {
    auto container = get_parent_of_symbol(symbol);
    if (container && !(symbol->flags() & Ast::SymbolFlagsTypeParameter))
        return get_with_alternative_containers(container, symbol, enclosing_declaration, meaning);
    Slice<Ast::Symbol*> candidates{};
    auto add_candidate = [&](Ast::Symbol* sym) {
        if (sym && !Slices::contains(candidates, sym)) candidates.push(sym);
    };
    for (auto d : symbol->declarations()) {
        if (!Ast::is_ambient_module(d) && d->parent) {
            if (has_non_global_augmentation_external_module_symbol(d->parent)) {
                add_candidate(get_symbol_of_declaration(d->parent));
                continue;
            }
            if (Ast::is_module_block(d->parent) && d->parent->parent
                && resolve_external_module_symbol(get_symbol_of_declaration(d->parent->parent), false) == symbol) {
                add_candidate(get_symbol_of_declaration(d->parent->parent));
                continue;
            }
        }
        if (!Ast::is_class_expression(d) || !Ast::is_binary_expression(d->parent)
            || d->parent->as_binary_expression()->operator_token->kind != Ast::KindEqualsToken)
            continue;
        Ast::Node* left = d->parent->as_binary_expression()->left;
        if (!Ast::is_access_expression(left) || !Ast::is_entity_name_expression(left->expression())) continue;
        if (Ast::is_module_exports_access_expression(left) || Ast::is_exports_identifier(left->expression())) {
            add_candidate(get_symbol_of_declaration(Ast::get_source_file_of_node(d)->as_node()));
        } else {
            check_expression_cached(left->expression());
            add_candidate(symbol_node_links.get(left->expression())->resolved_symbol);
        }
    }
    if (len(candidates) == 0) return nullptr;
    Slice<Ast::Symbol*> best_containers{};
    Slice<Ast::Symbol*> alternative_containers{};
    for (auto container : candidates) {
        if (!get_alias_for_symbol_in_container(container, symbol)) continue;
        auto all_alts = get_with_alternative_containers(container, symbol, enclosing_declaration, meaning);
        if (len(all_alts) == 0) continue;
        best_containers.push(all_alts[0]);
        alternative_containers.push_all(all_alts.from(1));
    }
    return concat(best_containers, alternative_containers);
}

Ast::Symbol* get_alias_for_symbol_in_container(Ast::Symbol* container, Ast::Symbol* symbol) {
    if (container == get_parent_of_symbol(symbol)) return symbol;
    if (container->exports()) {
        auto [export_equals, ok] = container->exports()->lookup(Ast::internal_symbol_name_export_equals);
        if (ok && export_equals && get_symbol_if_same_reference(export_equals, symbol)) return container;
    }
    auto exports = get_exports_of_symbol(container);
    auto [quick, ok] = exports->lookup(symbol->name());
    if (ok && quick && is_identifier_export_name(quick->name()) && get_symbol_if_same_reference(quick, symbol))
        return quick;
    Slice<Ast::Symbol*> candidates{};
    for (auto [name, exported] : Ast::SymbolMap::all(exports))
        if (is_identifier_export_name(name) && get_symbol_if_same_reference(exported, symbol))
            candidates.push(exported);
    sort_symbols(candidates);
    return Core::first_or_nil(candidates);
}

Slice<Ast::Symbol*> get_accessible_symbol_chain(Ast::Symbol* symbol, Ast::Node* enclosing_declaration,
                                                Ast::SymbolFlags meaning) {
    return get_accessible_symbol_chain_ex(AccessibleSymbolChainContext{
        .symbol = symbol,
        .enclosing_declaration = enclosing_declaration,
        .meaning = meaning,
        .visited_symbol_tables_map = make_map<Ast::SymbolId, HashMap<SymbolTableID, Unit>>()});
}

Slice<Ast::Symbol*> get_accessible_symbol_chain_ex(AccessibleSymbolChainContext ctx) {
    if (!ctx.symbol || is_property_or_method_declaration_symbol(ctx.symbol)) return nullptr;
    Ast::Node* first_relevant_location{};
    some_symbol_table_in_scope(ctx.enclosing_declaration,
                               [&](Ast::SymbolMap*, SymbolTableID, bool, bool, Ast::Node* node) -> bool {
                                   first_relevant_location = node;
                                   return true;
                               });
    auto links = symbol_container_links.get(ctx.symbol);
    auto link_key = AccessibleChainCacheKey{.location = first_relevant_location, .meaning = ctx.meaning};
    if (links->accessible_chain_cache == nullptr)
        links->accessible_chain_cache = make_map<AccessibleChainCacheKey, Slice<Ast::Symbol*>>();
    auto [existing, ok] = links->accessible_chain_cache.find(link_key);
    if (ok) return existing;
    Slice<Ast::Symbol*> result{};
    some_symbol_table_in_scope(ctx.enclosing_declaration,
                               [&](Ast::SymbolMap* t, SymbolTableID table_id, bool ignore_qualification,
                                   bool is_local_name_lookup, Ast::Node*) -> bool {
                                   auto res = get_accessible_symbol_chain_from_symbol_table(
                                       ctx, t, table_id, ignore_qualification, is_local_name_lookup);
                                   if (len(res) > 0) {
                                       result = res;
                                       return true;
                                   }
                                   return false;
                               });
    links->accessible_chain_cache.set(link_key, result);
    return result;
}

Slice<Ast::Symbol*> get_accessible_symbol_chain_from_symbol_table(AccessibleSymbolChainContext ctx, Ast::SymbolMap* t,
                                                                  SymbolTableID table_id, bool ignore_qualification,
                                                                  bool is_local_name_lookup) {
    auto sym_id = Ast::get_symbol_id(ctx.symbol);
    auto [visited_symbol_tables, ok] = ctx.visited_symbol_tables_map.find(sym_id);
    if (!ok) {
        visited_symbol_tables = make_map<SymbolTableID, Unit>();
        ctx.visited_symbol_tables_map.set(sym_id, visited_symbol_tables);
    }
    if (visited_symbol_tables.has(table_id)) return nullptr;
    visited_symbol_tables.set(table_id, Unit{});
    auto res = try_symbol_table(ctx, t, table_id, ignore_qualification, is_local_name_lookup);
    visited_symbol_tables.del(table_id);
    return res;
}

Slice<Ast::Symbol*> get_symbol_table_aliases(Ast::SymbolMap* symbols, SymbolTableID table_id) {
    auto kind = table_id & StKindMask;
    if (kind == StKindMembers) return nullptr;
    auto cached = kind == StKindGlobals || kind == StKindExports || kind == StKindResolvedExports;
    if (cached)
        if (auto [aliases, ok] = symbol_table_alias_cache.find(table_id); ok) return aliases;
    Slice<Ast::Symbol*> aliases{};
    for (auto sym : Ast::SymbolMap::values(symbols))
        if (sym->flags() & Ast::SymbolFlagsAlias) aliases.push(sym);
    if (cached) {
        if (symbol_table_alias_cache == nullptr)
            symbol_table_alias_cache = make_map<SymbolTableID, Slice<Ast::Symbol*>>();
        symbol_table_alias_cache.set(table_id, aliases);
    }
    return aliases;
}

Slice<Ast::Symbol*> try_symbol_table(AccessibleSymbolChainContext ctx, Ast::SymbolMap* symbols, SymbolTableID table_id,
                                     bool ignore_qualification, bool is_local_name_lookup) {
    auto is_globals = table_id == StKindGlobals;
    auto [res, ok] = symbols->lookup(ctx.symbol->name());
    if (ok && res && is_accessible(ctx, res, nullptr, ignore_qualification)) return slice_of<Ast::Symbol*>(ctx.symbol);
    Slice<Slice<Ast::Symbol*>> candidate_chains{};
    if (ok && res && res->export_symbol()) {
        if (is_accessible(ctx, get_merged_symbol(res->export_symbol()), nullptr, ignore_qualification))
            candidate_chains.push(slice_of<Ast::Symbol*>(ctx.symbol));
    }
    for (auto symbol_from_symbol_table : get_symbol_table_aliases(symbols, table_id)) {
        if (symbol_from_symbol_table->name() != Ast::internal_symbol_name_export_equals
            && symbol_from_symbol_table->name() != Ast::internal_symbol_name_default
            && !(is_umd_export_symbol(symbol_from_symbol_table) && ctx.enclosing_declaration
                 && Ast::is_external_module(Ast::get_source_file_of_node(ctx.enclosing_declaration)))
            && (!is_local_name_lookup
                || !Core::some(symbol_from_symbol_table->declarations(), is_namespace_reexport_declaration))
            && (ignore_qualification
                || len(get_declarations_of_kind(symbol_from_symbol_table, Ast::KindExportSpecifier)) == 0)
            && (!ignore_qualification || (ctx.meaning & Ast::SymbolFlagsValue) == Ast::SymbolFlagsValue
                || is_identifier_export_name(symbol_from_symbol_table->name()))) {
            auto resolved_imported_symbol = resolve_alias(symbol_from_symbol_table);
            auto candidate = get_candidate_list_for_symbol(ctx, symbol_from_symbol_table, resolved_imported_symbol,
                                                           ignore_qualification);
            if (len(candidate) > 0) candidate_chains.push(candidate);
        }
    }
    if (len(candidate_chains) > 0) {
        Slices::sort_stable_func(candidate_chains, compare_symbol_chains);
        return candidate_chains[0];
    }
    if (is_globals)
        return get_candidate_list_for_symbol(ctx, global_this_symbol, global_this_symbol, ignore_qualification);
    return nullptr;
}

int compare_symbol_chains_worker(Slice<Ast::Symbol*> a, Slice<Ast::Symbol*> b) {
    if (len(a) != len(b)) return len(a) - len(b);
    for (int i = 0; i < len(a); ++i)
        if (auto c = compare_symbols(a[i], b[i]); c != 0) return c;
    return 0;
}

Slice<Ast::Symbol*> get_candidate_list_for_symbol(AccessibleSymbolChainContext ctx,
                                                  Ast::Symbol* symbol_from_symbol_table,
                                                  Ast::Symbol* resolved_imported_symbol, bool ignore_qualification) {
    if (is_accessible(ctx, symbol_from_symbol_table, resolved_imported_symbol, ignore_qualification))
        return slice_of<Ast::Symbol*>(symbol_from_symbol_table);
    auto candidate_table = get_exports_of_symbol(resolved_imported_symbol);
    if (!candidate_table) return nullptr;
    auto candidate_table_id = symbol_table_id_from_symbol(StKindResolvedExports, resolved_imported_symbol);
    auto accessible_symbols_from_exports =
        get_accessible_symbol_chain_from_symbol_table(ctx, candidate_table, candidate_table_id, true, false);
    if (len(accessible_symbols_from_exports) == 0) return nullptr;
    if (!can_qualify_symbol(ctx, symbol_from_symbol_table, get_qualified_left_meaning(ctx.meaning))) return nullptr;
    return concat(slice_of<Ast::Symbol*>(symbol_from_symbol_table), accessible_symbols_from_exports);
}

bool is_accessible(AccessibleSymbolChainContext ctx, Ast::Symbol* symbol_from_symbol_table,
                   Ast::Symbol* resolved_alias_symbol, bool ignore_qualification) {
    auto symbol = get_merged_symbol(ctx.symbol);
    bool like_symbols =
        symbol == get_merged_symbol(resolved_alias_symbol) || symbol == get_merged_symbol(symbol_from_symbol_table);
    if (!like_symbols && resolved_alias_symbol && (resolved_alias_symbol->flags() & Ast::SymbolFlagsAlias)) {
        Collections::Set<Ast::Symbol*> seen_aliases{};
        while ((resolved_alias_symbol->flags() & Ast::SymbolFlagsAlias) && !seen_aliases.has(resolved_alias_symbol)) {
            seen_aliases.add(resolved_alias_symbol);
            resolved_alias_symbol = get_merged_symbol(resolve_alias(resolved_alias_symbol));
            if (symbol == resolved_alias_symbol) {
                like_symbols = true;
                break;
            }
        }
    }
    if (!like_symbols) return false;
    return !Core::some(symbol_from_symbol_table->declarations(), has_non_global_augmentation_external_module_symbol)
        && (ignore_qualification || can_qualify_symbol(ctx, get_merged_symbol(symbol_from_symbol_table), ctx.meaning));
}

bool can_qualify_symbol(AccessibleSymbolChainContext ctx, Ast::Symbol* symbol_from_symbol_table,
                        Ast::SymbolFlags meaning) {
    return !needs_qualification(symbol_from_symbol_table, ctx.enclosing_declaration, meaning)
        || len(get_accessible_symbol_chain_ex(
               AccessibleSymbolChainContext{.symbol = symbol_from_symbol_table->parent(),
                                            .enclosing_declaration = ctx.enclosing_declaration,
                                            .meaning = get_qualified_left_meaning(meaning),
                                            .visited_symbol_tables_map = ctx.visited_symbol_tables_map}))
        > 0;
}

bool needs_qualification(Ast::Symbol* symbol, Ast::Node* enclosing_declaration, Ast::SymbolFlags meaning) {
    bool qualify = false;
    some_symbol_table_in_scope(
        enclosing_declaration, [&](Ast::SymbolMap* symbol_table, SymbolTableID, bool, bool, Ast::Node*) -> bool {
            auto [res, ok] = symbol_table->lookup(symbol->name());
            if (!ok || !res) return false;
            auto symbol_from_symbol_table = get_merged_symbol(res);
            if (!symbol_from_symbol_table) return false;
            if (symbol_from_symbol_table == symbol) return true;
            auto should_resolve_alias = (symbol_from_symbol_table->flags() & Ast::SymbolFlagsAlias)
                && !Ast::get_declaration_of_kind(symbol_from_symbol_table, Ast::KindExportSpecifier);
            if (should_resolve_alias) symbol_from_symbol_table = resolve_alias(symbol_from_symbol_table);
            auto flags = symbol_from_symbol_table->flags();
            if (should_resolve_alias) flags = get_symbol_flags(symbol_from_symbol_table);
            if (flags & meaning) {
                qualify = true;
                return true;
            }
            return false;
        });
    return qualify;
}

bool some_symbol_table_in_scope(Ast::Node* enclosing_declaration,
                                Func<bool(Ast::SymbolMap*, SymbolTableID, bool, bool, Ast::Node*)> callback) {
    for (auto location = enclosing_declaration; location; location = location->parent) {
        if (can_have_locals(location) && location->locals() && !Ast::is_global_source_file(location)) {
            if (callback(location->locals(), symbol_table_id_from_locals(location->as_node()), false, true, location))
                return true;
        }
        switch (location->kind) {
            case Ast::KindSourceFile:
            case Ast::KindModuleDeclaration: {
                if (Ast::is_source_file(location) && !Ast::is_external_or_commonjs_module(location->as_source_file()))
                    break;
                auto sym = get_symbol_of_declaration(location);
                if (callback(sym->exports(), symbol_table_id_from_symbol(StKindExports, sym), false, true, location))
                    return true;
                break;
            }
            case Ast::KindClassDeclaration:
            case Ast::KindClassExpression:
            case Ast::KindInterfaceDeclaration: {
                Ast::SymbolMap* table{};
                auto sym = get_symbol_of_declaration(location);
                for (auto [key, member_symbol] : Ast::SymbolMap::all(sym->members())) {
                    if (member_symbol->flags() & (Ast::SymbolFlagsType & ~Ast::SymbolFlagsAssignment)) {
                        if (!table) table = Ast::new_symbol_table();
                        table->set(key, member_symbol);
                    }
                }
                if (table && callback(table, symbol_table_id_from_symbol(StKindMembers, sym), false, false, location))
                    return true;
                if (Ast::is_class_expression(location) && location->as_class_expression()->name()) {
                    auto name_table = get_class_expression_name_table(location);
                    if (name_table
                        && callback(name_table, symbol_table_id_from_locals(location->as_node()), false, true,
                                    location))
                        return true;
                }
                break;
            }
        }
    }
    return callback(globals, StKindGlobals, false, true, nullptr);
}

Ast::SymbolMap* get_class_expression_name_table(Ast::Node* location) {
    auto node_id = Ast::get_node_id(location);
    if (auto [table, ok] = class_expression_name_tables.find(node_id); ok) return table;
    auto class_symbol = get_symbol_of_declaration(location);
    auto name_text = location->as_class_expression()->name()->text();
    if (len(name_text) == 0 || !class_symbol) return nullptr;
    auto table = Ast::symbol_table_of(name_text, class_symbol);
    if (class_expression_name_tables == nullptr)
        class_expression_name_tables = make_map<Ast::NodeId, Ast::SymbolMap*>();
    class_expression_name_tables.set(node_id, table);
    return table;
}

Printer::SymbolAccessibilityResult is_symbol_accessible(Ast::Symbol* symbol, Ast::Node* enclosing_declaration,
                                                        Ast::SymbolFlags meaning,
                                                        bool should_compute_aliases_to_make_visible) {
    return is_symbol_accessible_worker(symbol, enclosing_declaration, meaning, should_compute_aliases_to_make_visible,
                                       true);
}

Printer::SymbolAccessibilityResult is_symbol_accessible_worker(Ast::Symbol* symbol, Ast::Node* enclosing_declaration,
                                                               Ast::SymbolFlags meaning,
                                                               bool should_compute_aliases_to_make_visible,
                                                               bool allow_modules) {
    if (symbol && enclosing_declaration) {
        auto result = is_any_symbol_accessible(slice_of<Ast::Symbol*>(symbol), enclosing_declaration, symbol, meaning,
                                               should_compute_aliases_to_make_visible, allow_modules);
        if (result) return *result;
        auto symbol_external_module = Core::first_non_nil<Ast::Node*, Ast::Symbol*>(
            symbol->declarations(),
            [this](Ast::Node* a0) -> Ast::Symbol* { return get_external_module_container(a0); });
        if (symbol_external_module) {
            auto enclosing_external_module = get_external_module_container(enclosing_declaration);
            if (symbol_external_module != enclosing_external_module) {
                return Printer::SymbolAccessibilityResult{
                    .accessibility = Printer::SymbolAccessibilityCannotBeNamed,
                    .error_symbol_name = symbol_to_string_ex(symbol, enclosing_declaration, meaning),
                    .error_node = Ast::is_in_js_file(enclosing_declaration) ? enclosing_declaration : nullptr,
                    .error_module_name = symbol_to_string(symbol_external_module)};
            }
        }
        return Printer::SymbolAccessibilityResult{
            .accessibility = Printer::SymbolAccessibilityNotAccessible,
            .error_symbol_name = symbol_to_string_ex(symbol, enclosing_declaration, meaning)};
    }
    return Printer::SymbolAccessibilityResult{.accessibility = Printer::SymbolAccessibilityAccessible};
}
