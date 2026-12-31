// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Binder {
static const auto passes_names = [] {
    Array<bool, 354> r{};
    for (int k = 0; k < 354; ++k) r[k] = !Ast::locals_container_data_at[k];
    for (auto k : {Ast::KindSourceFile, Ast::KindModuleDeclaration, Ast::KindEnumDeclaration,
                   Ast::KindPropertyDeclaration, Ast::KindClassDeclaration, Ast::KindClassExpression,
                   Ast::KindInterfaceDeclaration, Ast::KindExpressionWithTypeArguments, Ast::KindComputedPropertyName,
                   Ast::KindDecorator, Ast::KindParameter, Ast::KindBindingElement, Ast::KindInferType,
                   Ast::KindExportSpecifier, Ast::KindTypeQuery, Ast::KindAsExpression,
                   Ast::KindTypeAssertionExpression, Ast::KindTypeAliasDeclaration, Ast::KindJSTypeAliasDeclaration})
        r[k] = false;
    return r;
}();
static const auto only_locals = [] {
    Array<bool, 354> r{};
    for (auto k : {Ast::KindBlock, Ast::KindCaseBlock, Ast::KindCatchClause, Ast::KindForStatement,
                   Ast::KindForInStatement, Ast::KindForOfStatement, Ast::KindConditionalType, Ast::KindMappedType,
                   Ast::KindFunctionType, Ast::KindConstructorType, Ast::KindCallSignature, Ast::KindConstructSignature,
                   Ast::KindMethodSignature, Ast::KindIndexSignature})
        r[k] = true;
    return r;
}();

struct NameResolver {
    Core::CompilerOptions* compiler_options{};
    Func<Ast::Symbol*(Ast::Node*)> get_symbol_of_declaration{};
    Func<Ast::Diagnostic*(Ast::Node*, Diagnostics::Message*, Slice<Any>)> error{};
    Ast::SymbolMap* globals{};
    Ast::Symbol* arguments_symbol{};
    Ast::Symbol* require_symbol{};
    Func<Ast::Symbol*(Ast::SymbolMap*, Str, Ast::SymbolFlags)> lookup{};
    bool looks_up_similar{};
    Func<void(Ast::Symbol*, Ast::SymbolFlags)> symbol_referenced{};
    Func<void(Ast::Node*, Core::Tristate)> set_requires_scope_change_cache{};
    Func<Core::Tristate(Ast::Node*)> get_requires_scope_change_cache{};
    Func<bool(Ast::Node*, Str, Ast::Node*, Ast::Symbol*)> on_property_with_invalid_initializer{};
    Func<void(Ast::Node*, Str, Ast::SymbolFlags, Diagnostics::Message*)> on_failed_to_resolve_symbol{};
    Func<void(Ast::Node*, Ast::Symbol*, Ast::SymbolFlags, Ast::Node*, Ast::Node*, bool)>
        on_successfully_resolved_symbol{};
    Ast::Symbol* resolve(Ast::Node* location, Str name, Ast::SymbolFlags meaning,
                         Diagnostics::Message* name_not_found_message, bool is_use, bool exclude_globals) {
        Ast::Symbol* result{};
        Ast::Node* last_location{};
        Ast::Node* last_self_reference_location{};
        Ast::Node* property_with_invalid_initializer{};
        Ast::Node* associated_declaration_for_containing_initializer_or_binding_name{};
        bool within_deferred_context{};
        Ast::Node* grandparent{};
        auto original_location = location;
        auto name_is_const = name == "const";
        name = name.hashed();
        while (location) {
            if (passes_names[location->kind]) {
                last_location = location;
                location = location->parent;
                continue;
            }
            if (name_is_const && Ast::is_const_assertion(location)) return nullptr;
            if (Ast::is_module_or_enum_declaration(location) && last_location && location->name() == last_location) {
                last_location = location;
                location = location->parent;
            }
            auto is_module_attributes = Ast::is_module_declaration(location)
                && location->as_module_declaration()->attributes
                && last_location == location->as_module_declaration()->attributes;
            auto locals = location->locals();
            if (locals && (locals->may_have(name) || looks_up_similar) && !Ast::is_global_source_file(location)) {
                result = lookup(locals, name, meaning);
                if (result) {
                    bool use_result = true;
                    if (is_module_attributes) {
                        use_result = false;
                    } else if (Ast::is_function_like(location) && last_location && last_location != location->body()) {
                        if ((meaning & result->flags() & Ast::SymbolFlagsType)
                            && last_location->kind != Ast::KindJSDoc) {
                            use_result = (result->flags() & Ast::SymbolFlagsTypeParameter)
                                && ((last_location->flags & Ast::NodeFlagsSynthesized)
                                    || last_location == location->type() || last_location->kind == Ast::KindParameter
                                    || last_location->kind == Ast::KindJSDocParameterTag
                                    || last_location->kind == Ast::KindJSDocReturnTag
                                    || last_location->kind == Ast::KindTypeParameter);
                        }
                        if (meaning & result->flags() & (Ast::SymbolFlagsVariable | Ast::SymbolFlagsFunction)) {
                            if (use_outer_variable_scope_in_parameter(result, location, last_location)) {
                                use_result = false;
                            } else if (result->flags() & Ast::SymbolFlagsFunctionScopedVariable) {
                                use_result = last_location->kind == Ast::KindParameter
                                    || (last_location->flags & Ast::NodeFlagsSynthesized)
                                    || last_location == location->type()
                                        && Ast::find_ancestor(result->value_declaration(),
                                                              Ast::is_parameter_declaration);
                            }
                        }
                    } else if (location->kind == Ast::KindConditionalType) {
                        use_result = last_location == location->as_conditional_type_node()->true_type;
                    }
                    if (use_result) goto loop_break;
                    result = nullptr;
                }
            }
            if (only_locals[location->kind]) {
                last_location = location;
                location = location->parent;
                continue;
            }
            within_deferred_context = within_deferred_context || get_is_deferred_context(location, last_location);
            switch (location->kind) {
                case Ast::KindSourceFile:
                    if (!Ast::is_external_or_commonjs_module(location->as_source_file())) break;
                    [[fallthrough]];
                case Ast::KindModuleDeclaration: {
                    if (is_module_attributes) break;
                    auto module_symbol = get_symbol_of_declaration(location);
                    if (!module_symbol) break;
                    auto module_exports = module_symbol->exports();
                    if (Ast::is_source_file(location)
                        || Ast::is_module_declaration(location) && (location->flags & Ast::NodeFlagsAmbient)
                            && !Ast::is_global_scope_augmentation(location)) {
                        result = module_exports->get(Ast::internal_symbol_name_default);
                        if (result) {
                            auto local_symbol = get_local_symbol_for_export_default(result);
                            if (local_symbol && (result->flags() & meaning) && local_symbol->name() == name)
                                goto loop_break;
                            result = nullptr;
                        }
                        auto module_export = module_exports->get(name);
                        if (module_export && module_export->flags() == Ast::SymbolFlagsAlias
                            && (Ast::get_declaration_of_kind(module_export, Ast::KindExportSpecifier)
                                || Ast::get_declaration_of_kind(module_export, Ast::KindNamespaceExport))) {
                            break;
                        }
                    }
                    if (name != Ast::internal_symbol_name_default) {
                        if (result = lookup(module_exports, name, meaning & Ast::SymbolFlagsModuleMember); result) {
                            if (Ast::is_source_file(location) && location->as_source_file()->commonjs_module_indicator
                                && !(result->flags() & Ast::SymbolFlagsType))
                                result = nullptr;
                            else goto loop_break;
                        }
                    }
                    break;
                }
                case Ast::KindEnumDeclaration: {
                    auto enum_symbol = get_symbol_of_declaration(location);
                    if (!enum_symbol) break;
                    result = lookup(enum_symbol->exports(), name, meaning & Ast::SymbolFlagsEnumMember);
                    if (result) {
                        if (name_not_found_message && compiler_options->get_isolated_modules()
                            && !(location->flags & Ast::NodeFlagsAmbient)
                            && Ast::get_source_file_of_node(location)
                                != Ast::get_source_file_of_node(result->value_declaration())) {
                            auto isolated_modules_like_flag_name =
                                compiler_options->verbatim_module_syntax == Core::TSTrue ? Str("verbatimModuleSyntax")
                                                                                         : "isolatedModules";
                            error(
                                original_location,
                                Diagnostics::
                                    Cannot_access_0_from_another_file_without_qualification_when_1_is_enabled_Use_2_instead,
                                Args(name, isolated_modules_like_flag_name, enum_symbol->name() + "." + name));
                        }
                        goto loop_break;
                    }
                    break;
                }
                case Ast::KindPropertyDeclaration: {
                    if (!Ast::is_static(location)) {
                        if (auto ctor = Ast::find_constructor_declaration(location->parent); ctor && ctor->locals()) {
                            if (lookup(ctor->locals(), name, meaning & Ast::SymbolFlagsValue))
                                property_with_invalid_initializer = location;
                        }
                    }
                    break;
                }
                case Ast::KindClassDeclaration:
                case Ast::KindClassExpression:
                case Ast::KindInterfaceDeclaration: {
                    result =
                        lookup(get_symbol_of_declaration(location)->members(), name, meaning & Ast::SymbolFlagsType);
                    if (result) {
                        if (!is_type_parameter_symbol_declared_in_container(result, location)) {
                            result = nullptr;
                            break;
                        }
                        if (last_location && Ast::is_static(last_location)) {
                            if (name_not_found_message)
                                error(original_location,
                                      Diagnostics::Static_members_cannot_reference_class_type_parameters, nullptr);
                            return nullptr;
                        }
                        goto loop_break;
                    }
                    if (Ast::is_class_expression(location) && (meaning & Ast::SymbolFlagsClass)) {
                        if (auto class_name = location->name(); class_name && name == class_name->text()) {
                            result = location->symbol();
                            goto loop_break;
                        }
                    }
                    break;
                }
                case Ast::KindExpressionWithTypeArguments: {
                    if (last_location == location->expression() && Ast::is_heritage_clause(location->parent)
                        && location->parent->as_heritage_clause()->token == Ast::KindExtendsKeyword) {
                        if (auto container = location->parent->parent; Ast::is_class_like(container)) {
                            result = lookup(get_symbol_of_declaration(container)->members(), name,
                                            meaning & Ast::SymbolFlagsType);
                            if (result) {
                                if (name_not_found_message)
                                    error(original_location,
                                          Diagnostics::Base_class_expressions_cannot_reference_class_type_parameters,
                                          nullptr);
                                return nullptr;
                            }
                        }
                    }
                    break;
                }
                case Ast::KindComputedPropertyName:
                    grandparent = location->parent->parent;
                    if (Ast::is_class_like(grandparent) || Ast::is_interface_declaration(grandparent)) {
                        result = lookup(get_symbol_of_declaration(grandparent)->members(), name,
                                        meaning & Ast::SymbolFlagsType);
                        if (result) {
                            if (name_not_found_message) {
                                error(
                                    original_location,
                                    Diagnostics::
                                        A_computed_property_name_cannot_reference_a_type_parameter_from_its_containing_type,
                                    nullptr);
                            }
                            return nullptr;
                        }
                    }
                    break;
                case Ast::KindMethodDeclaration:
                case Ast::KindConstructor:
                case Ast::KindGetAccessor:
                case Ast::KindSetAccessor:
                case Ast::KindFunctionDeclaration:
                    if ((meaning & Ast::SymbolFlagsVariable) && name == "arguments") {
                        result = arguments_symbol;
                        goto loop_break;
                    }
                    break;
                case Ast::KindFunctionExpression: {
                    if ((meaning & Ast::SymbolFlagsVariable) && name == "arguments") {
                        result = arguments_symbol;
                        goto loop_break;
                    }
                    if (meaning & Ast::SymbolFlagsFunction) {
                        auto function_name = location->as_function_expression()->name();
                        if (function_name && name == function_name->text()) {
                            result = location->symbol();
                            goto loop_break;
                        }
                    }
                    break;
                }
                case Ast::KindDecorator:
                    if (location->parent && location->parent->kind == Ast::KindParameter) location = location->parent;
                    if (location->parent
                        && (Ast::is_class_element(location->parent)
                            || location->parent->kind == Ast::KindClassDeclaration))
                        location = location->parent;
                    break;
                case Ast::KindParameter: {
                    auto parameter_declaration = location->as_parameter_declaration();
                    if (last_location
                        && (last_location == parameter_declaration->initializer
                            || last_location == parameter_declaration->name()
                                && Ast::is_binding_pattern(last_location))) {
                        if (!associated_declaration_for_containing_initializer_or_binding_name)
                            associated_declaration_for_containing_initializer_or_binding_name = location;
                    }
                    break;
                }
                case Ast::KindBindingElement: {
                    auto binding_element = location->as_binding_element();
                    if (last_location
                        && (last_location == binding_element->initializer
                            || last_location == binding_element->name() && Ast::is_binding_pattern(last_location))) {
                        if (Ast::is_part_of_parameter_declaration(location)
                            && !associated_declaration_for_containing_initializer_or_binding_name)
                            associated_declaration_for_containing_initializer_or_binding_name = location;
                    }
                    break;
                }
                case Ast::KindInferType: {
                    if (meaning & Ast::SymbolFlagsTypeParameter) {
                        auto parameter_name =
                            location->as_infer_type_node()->type_parameter->as_type_parameter_declaration()->name();
                        if (parameter_name && name == parameter_name->text()) {
                            result = location->as_infer_type_node()->type_parameter->symbol();
                            goto loop_break;
                        }
                    }
                    break;
                }
                case Ast::KindExportSpecifier: {
                    auto export_specifier = location->as_export_specifier();
                    if (last_location && last_location == export_specifier->property_name
                        && location->parent->parent->module_specifier())
                        location = location->parent->parent->parent;
                    break;
                }
            }
            if (is_self_reference_location(location, last_location)) last_self_reference_location = location;
            last_location = location;
            location = location->parent;
        }
    loop_break:;
        if (is_use && result && (!last_self_reference_location || result != last_self_reference_location->symbol())) {
            if (symbol_referenced != nullptr) symbol_referenced(result, meaning);
        }
        if (!result && !exclude_globals) result = lookup(globals, name, meaning | Ast::SymbolFlagsGlobalLookup);
        if (!result) {
            if (original_location && Ast::is_in_js_file(original_location) && original_location->parent) {
                if (Ast::is_require_call(original_location->parent, false)) return require_symbol;
            }
        }
        if (name_not_found_message) {
            if (property_with_invalid_initializer && on_property_with_invalid_initializer != nullptr
                && on_property_with_invalid_initializer(original_location, name, property_with_invalid_initializer,
                                                        result)) {
                return nullptr;
            }
            if (!result) {
                if (on_failed_to_resolve_symbol != nullptr)
                    on_failed_to_resolve_symbol(original_location, name, meaning, name_not_found_message);
            } else if (on_successfully_resolved_symbol != nullptr) {
                on_successfully_resolved_symbol(original_location, result, meaning, last_location,
                                                associated_declaration_for_containing_initializer_or_binding_name,
                                                within_deferred_context);
            }
        }
        return result;
    }

    bool use_outer_variable_scope_in_parameter(Ast::Symbol* result, Ast::Node* location, Ast::Node* last_location) {
        if (Ast::is_parameter_declaration(last_location)) {
            auto body = location->body();
            if (body && result->value_declaration() && result->value_declaration()->pos() >= body->pos()
                && result->value_declaration()->end() <= body->end()) {
                auto function_location = location;
                auto declaration_requires_scope_change = get_requires_scope_change_cache(function_location);
                if (declaration_requires_scope_change == Core::TSUnknown) {
                    declaration_requires_scope_change =
                        Core::some(function_location->parameters(),
                                   [this](Ast::Node* a0) { return requires_scope_change(a0); })
                        ? Core::TSTrue
                        : Core::TSFalse;
                    set_requires_scope_change_cache(function_location, declaration_requires_scope_change);
                }
                return declaration_requires_scope_change != Core::TSTrue;
            }
        }
        return false;
    }

    bool requires_scope_change(Ast::Node* node) {
        auto d = node->as_parameter_declaration();
        return requires_scope_change_worker(d->name())
            || d->initializer && requires_scope_change_worker(d->initializer);
    }

    bool requires_scope_change_worker(Ast::Node* node) {
        switch (node->kind) {
            case Ast::KindArrowFunction:
            case Ast::KindFunctionExpression:
            case Ast::KindFunctionDeclaration:
            case Ast::KindConstructor: return false;
            case Ast::KindMethodDeclaration:
            case Ast::KindGetAccessor:
            case Ast::KindSetAccessor:
            case Ast::KindPropertyAssignment: return requires_scope_change_worker(node->name());
            case Ast::KindPropertyDeclaration:
                if (Ast::has_static_modifier(node)) return !compiler_options->get_emit_standard_class_fields();
                return requires_scope_change_worker(node->as_property_declaration()->name());
            default:
                if (Ast::is_nullish_coalesce(node) || Ast::is_optional_chain(node))
                    return compiler_options->get_emit_script_target() < Core::ScriptTargetES2020;
                if (Ast::is_binding_element(node) && node->as_binding_element()->dot_dot_dot_token
                    && Ast::is_object_binding_pattern(node->parent))
                    return compiler_options->get_emit_script_target() < Core::ScriptTargetES2017;
                if (Ast::is_type_node(node)) return false;
                return node->for_each_child(
                    own([this](Ast::Node* a0) mutable { return requires_scope_change_worker(a0); }));
        }
    }
};

Ast::Symbol* get_local_symbol_for_export_default(Ast::Symbol* symbol) {
    if (!is_export_default_symbol(symbol)) return nullptr;
    for (auto decl : symbol->declarations())
        if (auto local_symbol = decl->local_symbol()) return local_symbol;
    return nullptr;
}

bool is_export_default_symbol(Ast::Symbol* symbol) {
    return symbol && len(symbol->declarations()) > 0
        && Ast::has_syntactic_modifier(symbol->declarations()[0], Ast::ModifierFlagsDefault);
}

bool get_is_deferred_context(Ast::Node* location, Ast::Node* last_location) {
    if (location->kind != Ast::KindArrowFunction && location->kind != Ast::KindFunctionExpression) {
        return Ast::is_type_query_node(location)
            || (Ast::is_function_like_declaration(location)
                || location->kind == Ast::KindPropertyDeclaration && !Ast::is_static(location))
            && (!last_location || last_location != location->name());
    }
    if (last_location && last_location == location->name()) return false;
    if (location->body_data()->asterisk_token || Ast::has_syntactic_modifier(location, Ast::ModifierFlagsAsync))
        return true;
    return Ast::get_immediately_invoked_function_expression(location) == nullptr;
}

bool is_type_parameter_symbol_declared_in_container(Ast::Symbol* symbol, Ast::Node* container) {
    return Core::some(symbol->declarations(),
                      [&](Ast::Node* d) { return d->kind == Ast::KindTypeParameter && d->parent == container; });
}

bool is_self_reference_location(Ast::Node* node, Ast::Node* last_location) {
    switch (node->kind) {
        case Ast::KindParameter: return last_location && last_location == node->name();
        case Ast::KindFunctionDeclaration:
        case Ast::KindClassDeclaration:
        case Ast::KindInterfaceDeclaration:
        case Ast::KindEnumDeclaration:
        case Ast::KindTypeAliasDeclaration:
        case Ast::KindJSTypeAliasDeclaration:
        case Ast::KindModuleDeclaration: return true;
    }
    return false;
}

}
