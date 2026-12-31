// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

bool is_declaration_visible(Ast::Node* node) {
    if (!node || !Ast::is_parse_tree_node(node)) return false;
    auto links = emit_resolver_links.declaration_links.get(node);
    if (links->is_visible == Core::TSUnknown)
        links->is_visible = determine_if_declaration_is_visible(node) ? Core::TSTrue : Core::TSFalse;
    return links->is_visible == Core::TSTrue;
}

bool determine_if_declaration_is_visible(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindJSDocCallbackTag:
        case Ast::KindJSDocTypedefTag:
            return node->parent && node->parent->parent && node->parent->parent->parent
                && Ast::is_source_file(node->parent->parent->parent);
        case Ast::KindBindingElement: return is_declaration_visible(node->parent->parent);
        case Ast::KindVariableDeclaration:
        case Ast::KindModuleDeclaration:
        case Ast::KindClassDeclaration:
        case Ast::KindInterfaceDeclaration:
        case Ast::KindTypeAliasDeclaration:
        case Ast::KindJSTypeAliasDeclaration:
        case Ast::KindFunctionDeclaration:
        case Ast::KindEnumDeclaration:
        case Ast::KindImportEqualsDeclaration: {
            if (Ast::is_variable_declaration(node)) {
                if (Ast::is_binding_pattern(node->name()) && len(node->name()->elements()) == 0) return false;
            }
            if (Ast::is_external_module_augmentation(node) || Ast::is_implicitly_exported_jsdoc_declaration(node))
                return true;
            auto parent = Ast::get_declaration_container(node);
            if (!(get_combined_modifier_flags_cached(node) & Ast::ModifierFlagsExport)
                && !(node->kind != Ast::KindImportEqualsDeclaration && parent->kind != Ast::KindSourceFile
                     && (parent->flags & Ast::NodeFlagsAmbient))) {
                return Ast::is_global_source_file(parent);
            }
            return is_declaration_visible(parent);
        }
        case Ast::KindPropertyDeclaration:
        case Ast::KindPropertySignature:
        case Ast::KindGetAccessor:
        case Ast::KindSetAccessor:
        case Ast::KindMethodDeclaration:
        case Ast::KindMethodSignature:
            return !get_effective_declaration_flags(node, Ast::ModifierFlagsPrivate | Ast::ModifierFlagsProtected)
                && is_declaration_visible(node->parent);
        case Ast::KindConstructor:
        case Ast::KindConstructSignature:
        case Ast::KindCallSignature:
        case Ast::KindIndexSignature:
        case Ast::KindParameter:
        case Ast::KindModuleBlock:
        case Ast::KindFunctionType:
        case Ast::KindConstructorType:
        case Ast::KindTypeLiteral:
        case Ast::KindTypeReference:
        case Ast::KindArrayType:
        case Ast::KindTupleType:
        case Ast::KindUnionType:
        case Ast::KindIntersectionType:
        case Ast::KindParenthesizedType:
        case Ast::KindNamedTupleMember: return is_declaration_visible(node->parent);
        case Ast::KindTypeParameter:
        case Ast::KindSourceFile:
        case Ast::KindNamespaceExportDeclaration: return true;
        case Ast::KindExportSpecifier: {
            auto export_decl = node->parent->parent;
            if (Ast::is_export_declaration(export_decl) && !export_decl->as_export_declaration()->module_specifier)
                return is_declaration_visible(export_decl->parent);
            return false;
        }
        default: return false;
    }
}

Printer::SymbolAccessibilityResult is_entity_name_visible(Ast::Node* entity_name, Ast::Node* enclosing_declaration,
                                                          bool should_compute_alias_to_make_visible) {
    if (!Ast::is_parse_tree_node(entity_name))
        return Printer::SymbolAccessibilityResult{.accessibility = Printer::SymbolAccessibilityNotAccessible};
    auto meaning = get_meaning_of_entity_name_reference(entity_name);
    auto first_identifier = Ast::get_first_identifier(entity_name);
    auto symbol = resolve_name(enclosing_declaration, first_identifier->text(), meaning, nullptr, false, false);
    if (symbol && (symbol->flags() & Ast::SymbolFlagsTypeParameter) && (meaning & Ast::SymbolFlagsType))
        return Printer::SymbolAccessibilityResult{.accessibility = Printer::SymbolAccessibilityAccessible};
    if (!symbol && Ast::is_this_identifier(first_identifier)) {
        auto sym = get_symbol_of_declaration(get_this_container(first_identifier, false, false));
        if (is_symbol_accessible(sym, enclosing_declaration, meaning, false).accessibility
            == Printer::SymbolAccessibilityAccessible)
            return Printer::SymbolAccessibilityResult{.accessibility = Printer::SymbolAccessibilityAccessible};
    }
    if (!symbol) {
        return Printer::SymbolAccessibilityResult{.accessibility = Printer::SymbolAccessibilityNotResolved,
                                                  .error_symbol_name = first_identifier->text(),
                                                  .error_node = first_identifier};
    }
    if (auto visible = has_visible_declarations(symbol, should_compute_alias_to_make_visible)) return *visible;
    return Printer::SymbolAccessibilityResult{.accessibility = Printer::SymbolAccessibilityNotAccessible,
                                              .error_symbol_name = first_identifier->text(),
                                              .error_node = first_identifier};
}

Printer::SymbolAccessibilityResult* has_visible_declarations(Ast::Symbol* symbol,
                                                             bool should_compute_alias_to_make_visible) {
    HashMap<Ast::NodeId, Ast::Node*> aliases_to_make_visible_set{};
    auto add_visible_alias = [&](Ast::Node* declaration, Ast::Node* aliasing_statement) {
        if (!should_compute_alias_to_make_visible) return;
        emit_resolver_links.declaration_links.get(declaration)->is_visible = Core::TSTrue;
        if (aliases_to_make_visible_set == nullptr) aliases_to_make_visible_set = make_map<Ast::NodeId, Ast::Node*>();
        aliases_to_make_visible_set.set(Ast::get_node_id(declaration), aliasing_statement);
    };
    for (auto declaration : symbol->declarations()) {
        if (Ast::is_identifier(declaration)) continue;
        if (!is_declaration_visible(declaration)) {
            auto any_import_syntax = get_any_import_syntax(declaration);
            if (any_import_syntax && !Ast::has_syntactic_modifier(any_import_syntax, Ast::ModifierFlagsExport)
                && is_declaration_visible(any_import_syntax->parent)) {
                add_visible_alias(declaration, any_import_syntax);
                continue;
            }
            if (Ast::is_variable_declaration(declaration) && Ast::is_variable_statement(declaration->parent->parent)
                && !Ast::has_syntactic_modifier(declaration->parent->parent, Ast::ModifierFlagsExport)
                && is_declaration_visible(declaration->parent->parent->parent)) {
                add_visible_alias(declaration, declaration->parent->parent);
                continue;
            }
            if (Ast::is_late_visibility_painted_statement(declaration)
                && !Ast::has_syntactic_modifier(declaration, Ast::ModifierFlagsExport)
                && is_declaration_visible(declaration->parent)) {
                add_visible_alias(declaration, declaration);
                continue;
            }
            if (Ast::is_binding_element(declaration)) {
                if ((symbol->flags() & Ast::SymbolFlagsAlias) && Ast::is_in_js_file(declaration)
                    && Ast::is_variable_declaration(declaration->parent->parent)) {
                    auto statement = declaration->parent->parent->parent->parent;
                    if (Ast::is_variable_statement(statement)
                        && !Ast::has_syntactic_modifier(statement, Ast::ModifierFlagsExport)
                        && is_declaration_visible(statement->parent)) {
                        add_visible_alias(declaration, statement);
                        continue;
                    }
                }
                if (symbol->flags() & Ast::SymbolFlagsBlockScopedVariable) {
                    auto root_declaration = Ast::walk_up_binding_elements_and_patterns(declaration);
                    if (Ast::is_parameter_declaration(root_declaration)) return nullptr;
                    auto variable_statement = root_declaration->parent->parent;
                    if (!Ast::is_variable_statement(variable_statement)) return nullptr;
                    if (Ast::has_syntactic_modifier(variable_statement, Ast::ModifierFlagsExport)) continue;
                    if (!is_declaration_visible(variable_statement->parent)) return nullptr;
                    add_visible_alias(declaration, variable_statement);
                    continue;
                }
            }
            return nullptr;
        }
    }
    return create(Printer::SymbolAccessibilityResult{
        .accessibility = Printer::SymbolAccessibilityAccessible,
        .aliases_to_make_visible = Slices::collect(Maps::values(aliases_to_make_visible_set))});
}

bool requires_adding_implicit_undefined(Ast::Node* declaration, Ast::Symbol* symbol, Ast::Node* enclosing_declaration) {
    if (!Ast::is_parse_tree_node(declaration)) return false;
    switch (declaration->kind) {
        case Ast::KindPropertyDeclaration:
        case Ast::KindPropertySignature:
        case Ast::KindJSDocPropertyTag: {
            if (!symbol) symbol = get_symbol_of_declaration(declaration);
            auto t = get_type_of_symbol(symbol);
            return (symbol->flags() & Ast::SymbolFlagsProperty) && (symbol->flags() & Ast::SymbolFlagsOptional)
                && is_optional_declaration(declaration) && reverse_mapped_symbol_links.has(symbol)
                && reverse_mapped_symbol_links.get(symbol)->mapped_type && contains_non_missing_undefined_type(this, t);
        }
        case Ast::KindParameter:
        case Ast::KindJSDocParameterTag:
            return requires_adding_implicit_undefined_worker(declaration, enclosing_declaration);
        default: panic(Str("Node cannot possibly require adding undefined"));
    }
}

bool requires_adding_implicit_undefined_worker(Ast::Node* parameter, Ast::Node* enclosing_declaration) {
    return (is_required_initialized_parameter(parameter, enclosing_declaration)
            || is_optional_uninitialized_parameter_property(parameter))
        && !declared_parameter_type_contains_undefined(parameter);
}

bool declared_parameter_type_contains_undefined(Ast::Node* parameter) {
    auto type_node = parameter->type();
    if (!type_node) return false;
    auto t = get_type_from_type_node(type_node);
    return is_error_type(t) || contains_undefined_type(t);
}

bool is_optional_uninitialized_parameter_property(Ast::Node* parameter) {
    return strict_null_checks && is_optional_parameter(parameter) && !parameter->initializer()
        && Ast::has_syntactic_modifier(parameter, Ast::ModifierFlagsParameterPropertyModifier);
}

bool is_required_initialized_parameter(Ast::Node* parameter, Ast::Node* enclosing_declaration) {
    if (!strict_null_checks || is_optional_parameter(parameter) || !parameter->initializer()) return false;
    if (Ast::has_syntactic_modifier(parameter, Ast::ModifierFlagsParameterPropertyModifier))
        return enclosing_declaration && Ast::is_function_like_declaration(enclosing_declaration);
    return true;
}
