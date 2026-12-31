// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

COLD bool grammar_error_on_first_token(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args) {
    auto source_file = Ast::get_source_file_of_node(node);
    if (has_parse_diagnostics(source_file)) return false;
    auto span = Scanner::get_range_of_token_at_position(source_file, node->pos());
    add_diagnostic(Ast::new_diagnostic(source_file, span, message, args));
    return true;
}

COLD bool grammar_error_at_pos(Ast::Node* node_for_source_file, int start, int length, Diagnostics::Message* message,
                               Slice<Any> args) {
    auto source_file = Ast::get_source_file_of_node(node_for_source_file);
    if (has_parse_diagnostics(source_file)) return false;
    add_diagnostic(Ast::new_diagnostic(source_file, Core::new_text_range(start, start + length), message, args));
    return true;
}

COLD bool grammar_error_on_node(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args) {
    if (has_parse_diagnostics(Ast::get_source_file_of_node(node))) return false;
    error(node, message, args);
    return true;
}

bool grammar_error_on_node_skipped_on_no_emit(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args) {
    if (has_parse_diagnostics(Ast::get_source_file_of_node(node))) return false;
    auto d = new_diagnostic_for_node(node, message, args);
    d->set_skipped_on_no_emit();
    add_diagnostic(d);
    return true;
}

bool check_grammar_regular_expression_literal(Ast::RegularExpressionLiteral* node) {
    if (auto source_file = Ast::get_source_file_of_node(node->as_node()); !has_parse_diagnostics(source_file)) {
        Ast::Diagnostic*& last_error = *create<Ast::Diagnostic*>();
        if (!reg_exp_scanner) reg_exp_scanner = Scanner::new_scanner();
        reg_exp_scanner->set_script_target(language_version);
        reg_exp_scanner->set_language_variant(source_file->language_variant);
        reg_exp_scanner->set_on_error(
            own([=, &last_error, this](Diagnostics::Message* message, int start, int length, Slice<Any> args) mutable {
                if (message->category() == Diagnostics::CategoryMessage && last_error && start == last_error->pos()
                    && length == last_error->len()) {
                    auto err = Ast::new_diagnostic(nullptr, Core::new_text_range(start, start + length), message, args);
                    last_error->add_related_info(err);
                } else if (!last_error || start != last_error->pos()) {
                    last_error =
                        Ast::new_diagnostic(source_file, Core::new_text_range(start, start + length), message, args);
                    last_error = add_diagnostic(last_error);
                }
            }));
        reg_exp_scanner->set_text(source_file->text());
        reg_exp_scanner->reset_token_state(node->as_node()->pos());
        reg_exp_scanner->scan();
        auto token_is_regular_expression_literal =
            reg_exp_scanner->re_scan_slash_token(slice_of<bool>(true)) == Ast::KindRegularExpressionLiteral;
        reg_exp_scanner->set_text("");
        reg_exp_scanner->set_on_error(nullptr);
        Debug::assert(token_is_regular_expression_literal);
        return last_error != nullptr;
    }
    return false;
}

bool check_grammar_private_identifier_expression(Ast::PrivateIdentifier* priv_id) {
    auto priv_id_as_node = priv_id->as_node();
    if (!Ast::get_containing_class(priv_id_as_node))
        return grammar_error_on_node(priv_id_as_node,
                                     Diagnostics::Private_identifiers_are_not_allowed_outside_class_bodies, nullptr);
    if (!Ast::is_for_in_statement(priv_id->parent)) {
        if (!Ast::is_expression_node(priv_id_as_node)) {
            return grammar_error_on_node(
                priv_id_as_node,
                Diagnostics::
                    Private_identifiers_are_only_allowed_in_class_bodies_and_may_only_be_used_as_part_of_a_class_member_declaration_property_access_or_on_the_left_hand_side_of_an_in_expression,
                nullptr);
        }
        auto is_in_operation = Ast::is_binary_expression(priv_id->parent)
            && priv_id->parent->as_binary_expression()->operator_token->kind == Ast::KindInKeyword;
        if (!get_symbol_for_private_identifier_expression(priv_id_as_node) && !is_in_operation)
            return grammar_error_on_node(priv_id_as_node, Diagnostics::Cannot_find_name_0, Args(priv_id->text));
    }
    return false;
}

bool check_grammar_mapped_type(Ast::MappedTypeNode* node) {
    if (len(node->members->nodes) > 0)
        return grammar_error_on_node(node->members->nodes[0],
                                     Diagnostics::A_mapped_type_may_not_declare_properties_or_methods, nullptr);
    return false;
}

bool check_grammar_decorator(Ast::Decorator* decorator) {
    if (auto source_file = Ast::get_source_file_of_node(decorator->as_node()); !has_parse_diagnostics(source_file)) {
        auto node = decorator->expression;
        if (Ast::is_parenthesized_expression(node)) return false;
        bool can_have_call_expression = true;
        Ast::Node* error_node{};
        while (true) {
            if (Ast::is_expression_with_type_arguments(node) || Ast::is_non_null_expression(node)) {
                node = node->expression();
                continue;
            }
            if (Ast::is_call_expression(node)) {
                auto call_expr = node->as_call_expression();
                if (!can_have_call_expression) error_node = node;
                if (call_expr->question_dot_token) error_node = call_expr->question_dot_token;
                node = call_expr->expression;
                can_have_call_expression = false;
                continue;
            }
            if (Ast::is_property_access_expression(node)) {
                auto property_access_expr = node->as_property_access_expression();
                if (property_access_expr->question_dot_token) error_node = property_access_expr->question_dot_token;
                node = property_access_expr->expression;
                can_have_call_expression = false;
                continue;
            }
            if (!Ast::is_identifier(node)) error_node = node;
            break;
        }
        if (error_node) {
            auto err =
                error(decorator->expression,
                      Diagnostics::Expression_must_be_enclosed_in_parentheses_to_be_used_as_a_decorator, nullptr);
            err->add_related_info(
                new_diagnostic_for_node(error_node, Diagnostics::Invalid_syntax_in_decorator, nullptr));
            return true;
        }
    }
    return false;
}

bool check_grammar_export_declaration(Ast::ExportDeclaration* node) {
    if (node->is_type_only && node->export_clause && node->export_clause->kind == Ast::KindNamedExports)
        return check_grammar_type_only_named_imports_or_exports(node->export_clause);
    return false;
}

bool check_grammar_module_element_context(Ast::Node* node, Diagnostics::Message* error_message) {
    auto is_in_appropriate_context = node->parent->kind == Ast::KindSourceFile
        || node->parent->kind == Ast::KindModuleBlock || node->parent->kind == Ast::KindModuleDeclaration;
    if (!is_in_appropriate_context) grammar_error_on_first_token(node, error_message, nullptr);
    return !is_in_appropriate_context;
}

bool check_grammar_modifiers(Ast::Node* node) {
    if (!node->modifiers()) return false;
    if (report_obvious_decorator_errors(node) || report_obvious_modifier_errors(node)) return true;
    if (Ast::is_this_parameter(node))
        return grammar_error_on_first_token(
            node, Diagnostics::Neither_decorators_nor_modifiers_may_be_applied_to_this_parameters, nullptr);
    Ast::NodeFlags block_scope_kind = Ast::NodeFlagsNone;
    if (Ast::is_variable_statement(node))
        block_scope_kind = node->as_variable_statement()->declaration_list->flags & Ast::NodeFlagsBlockScoped;
    Ast::Node* last_static{};
    Ast::Node* last_declare{};
    Ast::Node* last_async{};
    Ast::Node* last_override{};
    Ast::Node* first_decorator{};
    Ast::ModifierFlags flags = Ast::ModifierFlagsNone;
    bool saw_export_before_decorators = false;
    bool has_leading_decorators = false;
    auto modifiers = node->modifier_nodes();
    for (auto modifier : modifiers) {
        if (Ast::is_decorator(modifier)) {
            if (!Ast::node_can_be_decorated(legacy_decorators, node, node->parent, node->parent->parent)) {
                auto is_overload = node->kind == Ast::KindMethodDeclaration && !Ast::node_is_present(node->body());
                return grammar_error_on_first_token(
                    node,
                    is_overload ? Diagnostics::A_decorator_can_only_decorate_a_method_implementation_not_an_overload
                                : Diagnostics::Decorators_are_not_valid_here,
                    nullptr);
            } else if (legacy_decorators
                       && (node->kind == Ast::KindGetAccessor || node->kind == Ast::KindSetAccessor)) {
                auto accessors = Ast::get_all_accessor_declarations_for_declaration(
                    node, get_symbol_of_declaration(node)->declarations());
                if (Ast::has_decorators(accessors.first_accessor) && node == accessors.second_accessor) {
                    return grammar_error_on_first_token(
                        node,
                        Diagnostics::Decorators_cannot_be_applied_to_multiple_get_Slashset_accessors_of_the_same_name,
                        nullptr);
                }
            }
            if (flags & ~(Ast::ModifierFlagsExportDefault | Ast::ModifierFlagsDecorator))
                return grammar_error_on_node(modifier, Diagnostics::Decorators_are_not_valid_here, nullptr);
            if (has_leading_decorators && (flags & Ast::ModifierFlagsModifier)) {
                if (!first_decorator) panic(Str("Expected firstDecorator to be set"));
                if (auto source_file = Ast::get_source_file_of_node(modifier); !has_parse_diagnostics(source_file)) {
                    auto err = error(
                        modifier,
                        Diagnostics::
                            Decorators_may_not_appear_after_export_or_export_default_if_they_also_appear_before_export,
                        nullptr);
                    err->add_related_info(new_diagnostic_for_node(
                        first_decorator, Diagnostics::Decorator_used_before_export_here, nullptr));
                    return true;
                }
                return false;
            }
            flags |= Ast::ModifierFlagsDecorator;
            if (!(flags & Ast::ModifierFlagsModifier)) has_leading_decorators = true;
            else if (flags & Ast::ModifierFlagsExport) saw_export_before_decorators = true;
            if (!first_decorator) first_decorator = modifier;
        } else {
            if (modifier->kind == Ast::KindConstKeyword && node->kind != Ast::KindEnumDeclaration
                && node->kind != Ast::KindTypeParameter && node->kind != Ast::KindPropertySignature
                && node->kind != Ast::KindMethodSignature && node->kind != Ast::KindIndexSignature) {
                return grammar_error_on_node(node, Diagnostics::A_class_member_cannot_have_the_0_keyword,
                                             Args(Str("const")));
            }
            if (modifier->kind == Ast::KindExportKeyword && compiler_options->verbatim_module_syntax == Core::TSTrue
                && !(node->flags & Ast::NodeFlagsAmbient) && node->kind != Ast::KindTypeAliasDeclaration
                && node->kind != Ast::KindInterfaceDeclaration && node->kind != Ast::KindModuleDeclaration
                && node->parent->kind == Ast::KindSourceFile
                && program->get_emit_module_format_of_file(Ast::get_source_file_of_node(node))
                    == Core::ModuleKindCommonJS) {
                return grammar_error_on_node(
                    modifier,
                    Diagnostics::
                        A_top_level_export_modifier_cannot_be_used_on_value_declarations_in_a_CommonJS_module_when_verbatimModuleSyntax_is_enabled,
                    nullptr);
            }
            if (auto problem = find_modifier_problem(node, modifier, flags, block_scope_kind); problem.message) {
                auto is_of_async = modifier->kind == Ast::KindAbstractKeyword && problem.first == "async";
                return grammar_error_on_node(is_of_async ? last_async : +modifier, problem.message,
                                             Args(problem.first, problem.second));
            }
            if (modifier->kind == Ast::KindDefaultKeyword && saw_export_before_decorators)
                return grammar_error_on_node(first_decorator, Diagnostics::Decorators_are_not_valid_here, nullptr);
            if (modifier->kind != Ast::KindConstKeyword) flags |= Ast::modifier_to_flag(modifier->kind);
            switch (modifier->kind) {
                case Ast::KindOverrideKeyword: last_override = modifier; break;
                case Ast::KindStaticKeyword: last_static = modifier; break;
                case Ast::KindDeclareKeyword: last_declare = modifier; break;
                case Ast::KindAsyncKeyword: last_async = modifier; break;
            }
        }
    }
    if (node->kind == Ast::KindConstructor) {
        if (flags & Ast::ModifierFlagsStatic)
            return grammar_error_on_node(
                last_static, Diagnostics::X_0_modifier_cannot_appear_on_a_constructor_declaration, Args(Str("static")));
        if (flags & Ast::ModifierFlagsOverride)
            return grammar_error_on_node(last_override,
                                         Diagnostics::X_0_modifier_cannot_appear_on_a_constructor_declaration,
                                         Args(Str("override")));
        if (flags & Ast::ModifierFlagsAsync)
            return grammar_error_on_node(
                last_async, Diagnostics::X_0_modifier_cannot_appear_on_a_constructor_declaration, Args(Str("async")));
        return false;
    } else if ((node->kind == Ast::KindImportDeclaration || node->kind == Ast::KindJSImportDeclaration
                || node->kind == Ast::KindImportEqualsDeclaration)
               && (flags & Ast::ModifierFlagsAmbient)) {
        return grammar_error_on_node(last_declare, Diagnostics::A_0_modifier_cannot_be_used_with_an_import_declaration,
                                     Args(Str("declare")));
    } else if (node->kind == Ast::KindParameter && (flags & Ast::ModifierFlagsParameterPropertyModifier)
               && Ast::is_binding_pattern(node->name())) {
        return grammar_error_on_node(
            node, Diagnostics::A_parameter_property_may_not_be_declared_using_a_binding_pattern, nullptr);
    } else if (node->kind == Ast::KindParameter && (flags & Ast::ModifierFlagsParameterPropertyModifier)
               && node->as_parameter_declaration()->dot_dot_dot_token) {
        return grammar_error_on_node(node, Diagnostics::A_parameter_property_cannot_be_declared_using_a_rest_parameter,
                                     nullptr);
    }
    if (flags & Ast::ModifierFlagsAsync) return check_grammar_async_modifier(node, last_async);
    return false;
}

bool report_obvious_modifier_errors(Ast::Node* node) {
    auto modifier = find_first_illegal_modifier(node);
    return modifier && grammar_error_on_first_token(modifier, Diagnostics::Modifiers_cannot_appear_here, nullptr);
}

Ast::Node* find_first_modifier_except(Ast::Node* node, Ast::Kind allowed_modifier) {
    auto modifier = Core::find(node->modifier_nodes(), Ast::is_modifier);
    return modifier && modifier->kind != allowed_modifier ? modifier : nullptr;
}

Ast::Node* find_first_illegal_modifier(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindGetAccessor:
        case Ast::KindSetAccessor:
        case Ast::KindConstructor:
        case Ast::KindPropertyDeclaration:
        case Ast::KindPropertySignature:
        case Ast::KindMethodDeclaration:
        case Ast::KindMethodSignature:
        case Ast::KindIndexSignature:
        case Ast::KindModuleDeclaration:
        case Ast::KindImportDeclaration:
        case Ast::KindJSImportDeclaration:
        case Ast::KindImportEqualsDeclaration:
        case Ast::KindExportDeclaration:
        case Ast::KindExportAssignment:
        case Ast::KindFunctionExpression:
        case Ast::KindArrowFunction:
        case Ast::KindParameter:
        case Ast::KindTypeParameter:
        case Ast::KindJSTypeAliasDeclaration: return nullptr;
        case Ast::KindClassStaticBlockDeclaration:
        case Ast::KindPropertyAssignment:
        case Ast::KindShorthandPropertyAssignment:
        case Ast::KindNamespaceExportDeclaration:
        case Ast::KindMissingDeclaration: return Core::find(node->modifier_nodes(), Ast::is_modifier);
        default:
            if (node->parent->kind == Ast::KindModuleBlock || node->parent->kind == Ast::KindSourceFile) return nullptr;
            switch (node->kind) {
                case Ast::KindFunctionDeclaration: return find_first_modifier_except(node, Ast::KindAsyncKeyword);
                case Ast::KindClassDeclaration:
                case Ast::KindConstructorType: return find_first_modifier_except(node, Ast::KindAbstractKeyword);
                case Ast::KindClassExpression:
                case Ast::KindInterfaceDeclaration:
                case Ast::KindTypeAliasDeclaration: return Core::find(node->modifier_nodes(), Ast::is_modifier);
                case Ast::KindVariableStatement:
                    if (node->as_variable_statement()->declaration_list->flags & Ast::NodeFlagsUsing)
                        return find_first_modifier_except(node, Ast::KindAwaitKeyword);
                    return Core::find(node->modifier_nodes(), Ast::is_modifier);
                case Ast::KindEnumDeclaration: return find_first_modifier_except(node, Ast::KindConstKeyword);
                default: panic(Str("Unhandled case in findFirstIllegalModifier."));
            }
    }
}

bool report_obvious_decorator_errors(Ast::Node* node) {
    if (!Ast::can_have_illegal_decorators(node)) return false;
    auto decorator = Core::find(node->modifier_nodes(), Ast::is_decorator);
    return decorator && grammar_error_on_first_token(decorator, Diagnostics::Decorators_are_not_valid_here, nullptr);
}

bool check_grammar_async_modifier(Ast::Node* node, Ast::Node* async_modifier) {
    if (is_any<Ast::KindMethodDeclaration, Ast::KindFunctionDeclaration, Ast::KindFunctionExpression,
               Ast::KindArrowFunction>(node->kind))
        return false;
    return grammar_error_on_node(async_modifier, Diagnostics::X_0_modifier_cannot_be_used_here, Args(Str("async")));
}

bool check_grammar_for_disallowed_trailing_comma(Ast::NodeList* list, Diagnostics::Message* diag) {
    if (list && list->has_trailing_comma())
        return grammar_error_at_pos(list->nodes[0], list->end() - 1, 1, diag, nullptr);
    return false;
}

bool check_grammar_empty_list(Ast::NodeList* list, Ast::Node* node, Diagnostics::Message* message) {
    if (!list || len(list->nodes) != 0) return false;
    auto file = Ast::get_source_file_of_node(node);
    auto start = list->pos() - 1;
    auto end = Scanner::skip_trivia(file->text(), list->end()) + 1;
    return grammar_error_at_pos(file->as_node(), start, end - start, message, nullptr);
}

bool check_grammar_type_parameter_list(Ast::NodeList* type_parameters, Ast::SourceFile* file) {
    return check_grammar_empty_list(type_parameters, file->as_node(), Diagnostics::Type_parameter_list_cannot_be_empty);
}

bool check_grammar_parameter_list(Ast::NodeList* parameters) {
    bool seen_optional_parameter = false;
    auto parameter_count = len(parameters->nodes);
    for (int i = 0; i < parameter_count; ++i) {
        if (auto parameter = parameters->nodes[i]->as_parameter_declaration(); parameter->dot_dot_dot_token) {
            if (i != parameter_count - 1)
                return grammar_error_on_node(parameter->dot_dot_dot_token,
                                             Diagnostics::A_rest_parameter_must_be_last_in_a_parameter_list, nullptr);
            if (!(parameter->flags & Ast::NodeFlagsAmbient))
                check_grammar_for_disallowed_trailing_comma(
                    parameters, Diagnostics::A_rest_parameter_or_binding_pattern_may_not_have_a_trailing_comma);
            if (parameter->question_token)
                return grammar_error_on_node(parameter->question_token,
                                             Diagnostics::A_rest_parameter_cannot_be_optional, nullptr);
            if (parameter->initializer)
                return grammar_error_on_node(parameter->name(),
                                             Diagnostics::A_rest_parameter_cannot_have_an_initializer, nullptr);
        } else if (is_optional_declaration(parameter->as_node())) {
            seen_optional_parameter = true;
            if (parameter->question_token && !(parameter->question_token->flags & Ast::NodeFlagsReparsed)
                && parameter->initializer)
                return grammar_error_on_node(parameter->name(),
                                             Diagnostics::Parameter_cannot_have_question_mark_and_initializer, nullptr);
        } else if (seen_optional_parameter && !parameter->initializer) {
            return grammar_error_on_node(
                parameter->name(), Diagnostics::A_required_parameter_cannot_follow_an_optional_parameter, nullptr);
        }
    }
    return false;
}

bool check_grammar_for_use_strict_simple_parameter_list(Ast::Node* node) {
    if (language_version >= Core::ScriptTargetES2016) {
        auto body = node->body();
        Ast::Node* use_strict_directive{};
        if (body && Ast::is_block(body))
            use_strict_directive =
                Binder::find_use_strict_prologue(Ast::get_source_file_of_node(node), body->statements());
        if (use_strict_directive) {
            auto non_simple_parameters = Core::filter(node->parameters(), [&](Ast::Node* n) -> bool {
                auto parameter = n->as_parameter_declaration();
                return parameter->initializer || Ast::is_binding_pattern(parameter->name())
                    || is_rest_parameter(parameter->as_node());
            });
            if (len(non_simple_parameters) != 0) {
                for (auto parameter : non_simple_parameters) {
                    auto err =
                        error(parameter, Diagnostics::This_parameter_is_not_allowed_with_use_strict_directive, nullptr);
                    err->add_related_info(new_diagnostic_for_node(
                        use_strict_directive, Diagnostics::X_use_strict_directive_used_here, nullptr));
                }
                auto err =
                    error(use_strict_directive,
                          Diagnostics::X_use_strict_directive_cannot_be_used_with_non_simple_parameter_list, nullptr);
                for (auto [index, parameter] : enumerate(non_simple_parameters)) {
                    auto related_message =
                        index == 0 ? Diagnostics::Non_simple_parameter_declared_here : Diagnostics::X_and_here;
                    err->add_related_info(new_diagnostic_for_node(parameter, related_message, nullptr));
                }
                return true;
            }
        }
    }
    return false;
}

bool check_grammar_function_like_declaration(Ast::Node* node) {
    auto file = Ast::get_source_file_of_node(node);
    auto func_data = node->function_like_data();
    return check_grammar_modifiers(node) || check_grammar_type_parameter_list(func_data->type_parameters, file)
        || check_grammar_parameter_list(func_data->parameters) || check_grammar_arrow_function(node, file)
        || Ast::is_function_like_declaration(node) && check_grammar_for_use_strict_simple_parameter_list(node);
}

bool check_grammar_class_like_declaration(Ast::Node* node) {
    auto file = Ast::get_source_file_of_node(node);
    return check_grammar_class_declaration_heritage_clauses(node, file)
        || check_grammar_type_parameter_list(node->type_parameter_list(), file);
}

bool check_grammar_arrow_function(Ast::Node* node, Ast::SourceFile* file) {
    if (!Ast::is_arrow_function(node)) return false;
    auto arrow_func = node->as_arrow_function();
    auto type_parameters = arrow_func->Ast::FunctionLikeBase::type_parameters;
    if (type_parameters) {
        auto type_param_nodes = type_parameters->nodes;
        auto has_constraint =
            len(type_param_nodes) > 0 && type_param_nodes[0]->as_type_parameter_declaration()->constraint;
        if (!(len(type_param_nodes) > 1 || type_parameters->has_trailing_comma() || has_constraint)) {
            if (file->file_name().extension_is_one_of(few<Str>(TsPath::extension_mts, TsPath::extension_cts))) {
                grammar_error_on_node(
                    type_parameters->nodes[0],
                    Diagnostics::
                        This_syntax_is_reserved_in_files_with_the_mts_or_cts_extension_Add_a_trailing_comma_or_explicit_constraint,
                    nullptr);
            }
        }
    }
    auto equals_greater_than_token = arrow_func->equals_greater_than_token;
    auto arrow_full_text = file->text().sub(equals_greater_than_token->pos(), equals_greater_than_token->end());
    return Strings::contains_func(arrow_full_text, StringUtil::is_line_break)
        && grammar_error_on_node(equals_greater_than_token, Diagnostics::Line_terminator_not_permitted_before_arrow,
                                 nullptr);
}

bool check_grammar_index_signature_parameters(Ast::IndexSignatureDeclaration* node) {
    auto param_nodes = node->Ast::FunctionLikeBase::parameters->nodes;
    if (len(param_nodes) == 0)
        return grammar_error_on_node(node->as_node(), Diagnostics::An_index_signature_must_have_exactly_one_parameter,
                                     nullptr);
    auto parameter = param_nodes[0]->as_parameter_declaration();
    if (len(param_nodes) != 1)
        return grammar_error_on_node(parameter->name(), Diagnostics::An_index_signature_must_have_exactly_one_parameter,
                                     nullptr);
    check_grammar_for_disallowed_trailing_comma(node->Ast::FunctionLikeBase::parameters,
                                                Diagnostics::An_index_signature_cannot_have_a_trailing_comma);
    if (parameter->dot_dot_dot_token)
        return grammar_error_on_node(parameter->dot_dot_dot_token,
                                     Diagnostics::An_index_signature_cannot_have_a_rest_parameter, nullptr);
    if (parameter->Ast::ModifiersBase::modifiers())
        return grammar_error_on_node(parameter->name(),
                                     Diagnostics::An_index_signature_parameter_cannot_have_an_accessibility_modifier,
                                     nullptr);
    if (parameter->question_token)
        return grammar_error_on_node(parameter->question_token,
                                     Diagnostics::An_index_signature_parameter_cannot_have_a_question_mark, nullptr);
    if (parameter->initializer)
        return grammar_error_on_node(parameter->name(),
                                     Diagnostics::An_index_signature_parameter_cannot_have_an_initializer, nullptr);
    auto type_node = parameter->type;
    if (!type_node)
        return grammar_error_on_node(parameter->name(),
                                     Diagnostics::An_index_signature_parameter_must_have_a_type_annotation, nullptr);
    auto t = get_type_from_type_node(type_node);
    if (some_type(t, [&](Type* t) { return (t->flags_ & TypeFlagsStringOrNumberLiteralOrUnique) != TypeFlags(0); })
        || is_generic_type(t)) {
        return grammar_error_on_node(
            parameter->name(),
            Diagnostics::
                An_index_signature_parameter_type_cannot_be_a_literal_type_or_generic_type_Consider_using_a_mapped_object_type_instead,
            nullptr);
    }
    if (!every_type(t, [this](Type* a0) { return is_valid_index_key_type(a0); })) {
        return grammar_error_on_node(
            parameter->name(),
            Diagnostics::An_index_signature_parameter_type_must_be_string_number_symbol_or_a_template_literal_type,
            nullptr);
    }
    return false;
}

bool check_grammar_index_signature(Ast::IndexSignatureDeclaration* node) {
    return check_grammar_modifiers(node->as_node()) || check_grammar_index_signature_parameters(node);
}

bool check_grammar_type_arguments(Ast::Node* node, Ast::NodeList* type_arguments) {
    return check_grammar_for_disallowed_trailing_comma(type_arguments, Diagnostics::Trailing_comma_not_allowed)
        || check_grammar_empty_list(type_arguments, node, Diagnostics::Type_argument_list_cannot_be_empty);
}

bool check_grammar_tagged_template_chain(Ast::TaggedTemplateExpression* node) {
    if (node->question_dot_token || (node->flags & Ast::NodeFlagsOptionalChain))
        return grammar_error_on_node(
            node->template_, Diagnostics::Tagged_template_expressions_are_not_permitted_in_an_optional_chain, nullptr);
    return false;
}

bool check_grammar_heritage_clause(Ast::HeritageClause* node) {
    auto types = node->types;
    if (check_grammar_for_disallowed_trailing_comma(types, Diagnostics::Trailing_comma_not_allowed)) return true;
    if (types && len(types->nodes) == 0) {
        auto list_type = Scanner::token_to_string(node->token);
        return grammar_error_at_pos(node->as_node(), types->pos(), 0, Diagnostics::X_0_list_cannot_be_empty,
                                    Args(list_type));
    }
    for (auto node : types->nodes)
        if (check_grammar_expression_with_type_arguments(node)) return true;
    return false;
}

bool check_grammar_expression_with_type_arguments(Ast::Node* node) {
    if (Ast::is_expression_with_type_arguments(node) && node->expression()->kind == Ast::KindImportKeyword
        && node->type_argument_list()) {
        return grammar_error_on_node(
            node,
            Diagnostics::
                This_use_of_import_is_invalid_import_calls_can_be_written_but_they_must_have_parentheses_and_cannot_have_type_arguments,
            nullptr);
    }
    return check_grammar_type_arguments(node, node->type_argument_list());
}

bool check_grammar_class_declaration_heritage_clauses(Ast::Node* node, Ast::SourceFile* file) {
    bool seen_extends_clause = false;
    bool seen_implements_clause = false;
    auto class_like_data = node->class_like_data();
    if (!check_grammar_modifiers(node) && class_like_data->heritage_clauses) {
        for (auto heritage_clause_node : class_like_data->heritage_clauses->nodes) {
            auto heritage_clause = heritage_clause_node->as_heritage_clause();
            if (heritage_clause->token == Ast::KindExtendsKeyword) {
                if (seen_extends_clause)
                    return grammar_error_on_first_token(heritage_clause_node,
                                                        Diagnostics::X_extends_clause_already_seen, nullptr);
                if (seen_implements_clause)
                    return grammar_error_on_first_token(
                        heritage_clause_node, Diagnostics::X_extends_clause_must_precede_implements_clause, nullptr);
                auto type_nodes = heritage_clause->types->nodes;
                if (len(type_nodes) > 1)
                    return grammar_error_on_first_token(type_nodes[1],
                                                        Diagnostics::Classes_can_only_extend_a_single_class, nullptr);
                seen_extends_clause = true;
            } else {
                if (heritage_clause->token != Ast::KindImplementsKeyword)
                    panic(Fmt::sprintf("Unexpected token %q", Args(heritage_clause->token)));
                if (seen_implements_clause)
                    return grammar_error_on_first_token(heritage_clause_node,
                                                        Diagnostics::X_implements_clause_already_seen, nullptr);
                seen_implements_clause = true;
            }
            check_grammar_heritage_clause(heritage_clause);
        }
    }
    return false;
}

bool check_grammar_interface_declaration(Ast::InterfaceDeclaration* node) {
    if (node->heritage_clauses) {
        bool seen_extends_clause = false;
        for (auto heritage_clause_node : node->heritage_clauses->nodes) {
            auto heritage_clause = heritage_clause_node->as_heritage_clause();
            switch (heritage_clause->token) {
                case Ast::KindExtendsKeyword:
                    if (seen_extends_clause)
                        return grammar_error_on_first_token(heritage_clause_node,
                                                            Diagnostics::X_extends_clause_already_seen, nullptr);
                    seen_extends_clause = true;
                    break;
                case Ast::KindImplementsKeyword:
                    return grammar_error_on_first_token(
                        heritage_clause_node, Diagnostics::Interface_declaration_cannot_have_implements_clause,
                        nullptr);
                default: panic(Fmt::sprintf("Unexpected token %q", Args(Ast::kind_string(heritage_clause->token))));
            }
            check_grammar_heritage_clause(heritage_clause);
        }
    }
    return false;
}

bool check_grammar_computed_property_name(Ast::Node* node) {
    if (node->kind != Ast::KindComputedPropertyName) return false;
    auto computed_property_name = node->as_computed_property_name();
    if (computed_property_name->expression->kind == Ast::KindBinaryExpression
        && computed_property_name->expression->as_binary_expression()->operator_token->kind == Ast::KindCommaToken) {
        return grammar_error_on_node(computed_property_name->expression,
                                     Diagnostics::A_comma_expression_is_not_allowed_in_a_computed_property_name,
                                     nullptr);
    }
    return false;
}

bool check_grammar_for_generator(Ast::Node* node) {
    if (auto body_data = node->body_data(); body_data && body_data->asterisk_token) {
        if (node->kind != Ast::KindFunctionDeclaration && node->kind != Ast::KindFunctionExpression
            && node->kind != Ast::KindMethodDeclaration)
            panic(Fmt::sprintf("Unexpected node kind %q", Args(node->kind)));
        if (node->flags & Ast::NodeFlagsAmbient)
            return grammar_error_on_node(body_data->asterisk_token,
                                         Diagnostics::Generators_are_not_allowed_in_an_ambient_context, nullptr);
        if (!body_data->body)
            return grammar_error_on_node(body_data->asterisk_token,
                                         Diagnostics::An_overload_signature_cannot_be_declared_as_a_generator, nullptr);
    }
    return false;
}

bool check_grammar_for_invalid_question_mark(Ast::Node* postfix_token, Diagnostics::Message* message) {
    return postfix_token && postfix_token->kind == Ast::KindQuestionToken
        && grammar_error_on_node(postfix_token, message, nullptr);
}

bool check_grammar_for_invalid_exclamation_token(Ast::Node* postfix_token, Diagnostics::Message* message) {
    return postfix_token && postfix_token->kind == Ast::KindExclamationToken
        && grammar_error_on_node(postfix_token, message, nullptr);
}

bool check_grammar_object_literal_expression(Ast::ObjectLiteralExpression* node, bool in_destructuring) {
    auto seen = make_map<Str, DeclarationMeaning>();
    Release seen_room(seen);
    Slice<Ast::Node*> properties{};
    if (node->properties) properties = node->properties->nodes;
    for (auto prop : properties) {
        if (prop->kind == Ast::KindSpreadAssignment) {
            auto spread_assignment = prop->as_spread_assignment();
            if (in_destructuring) {
                auto expression = Ast::skip_parentheses(spread_assignment->expression);
                if (Ast::is_array_literal_expression(expression) || Ast::is_object_literal_expression(expression))
                    return grammar_error_on_node(spread_assignment->expression,
                                                 Diagnostics::A_rest_element_cannot_contain_a_binding_pattern, nullptr);
            }
            continue;
        }
        auto name = prop->name();
        if (name->kind == Ast::KindComputedPropertyName) check_grammar_computed_property_name(name);
        if (prop->kind == Ast::KindShorthandPropertyAssignment && !in_destructuring) {
            auto shorthand_prop = prop->as_shorthand_property_assignment();
            if (shorthand_prop->object_assignment_initializer) {
                Ast::Node* last_node_before_initializer{};
                shorthand_prop->for_each_child([&](Ast::Node* child) -> bool {
                    if (child != shorthand_prop->object_assignment_initializer) {
                        last_node_before_initializer = child;
                        return false;
                    }
                    return true;
                });
                grammar_error_on_first_token(
                    last_node_before_initializer,
                    Diagnostics::
                        Did_you_mean_to_use_a_Colon_An_can_only_follow_a_property_name_when_the_containing_object_literal_is_part_of_a_destructuring_pattern,
                    nullptr);
            }
        }
        if (name->kind == Ast::KindPrivateIdentifier)
            grammar_error_on_node(name, Diagnostics::Private_identifiers_are_not_allowed_outside_class_bodies, nullptr);
        for (auto mod : prop->modifier_nodes())
            if (Ast::is_modifier(mod)
                && (mod->kind != Ast::KindAsyncKeyword || prop->kind != Ast::KindMethodDeclaration)
                && (Ast::can_have_modifiers(prop) || Ast::can_have_illegal_modifiers(prop)))
                grammar_error_on_node(mod, Diagnostics::X_0_modifier_cannot_be_used_here,
                                      Args(Scanner::get_text_of_node(mod)));
        DeclarationMeaning current_kind{};
        switch (prop->kind) {
            case Ast::KindShorthandPropertyAssignment:
            case Ast::KindPropertyAssignment: {
                check_grammar_for_invalid_exclamation_token(
                    prop->postfix_token(),
                    Diagnostics::A_definite_assignment_assertion_is_not_permitted_in_this_context);
                check_grammar_for_invalid_question_mark(prop->postfix_token(),
                                                        Diagnostics::An_object_member_cannot_be_declared_optional);
                if (name->kind == Ast::KindBigIntLiteral)
                    add_error_or_suggestion(
                        true,
                        new_diagnostic_for_node(name, Diagnostics::A_bigint_literal_cannot_be_used_as_a_property_name,
                                                nullptr));
                current_kind = DeclarationMeaningPropertyAssignment;
                break;
            }
            case Ast::KindMethodDeclaration: current_kind = DeclarationMeaningMethod; break;
            case Ast::KindGetAccessor: current_kind = DeclarationMeaningGetAccessor; break;
            case Ast::KindSetAccessor: current_kind = DeclarationMeaningSetAccessor; break;
            default: panic(Fmt::sprintf("Unexpected node kind %q", Args(prop->kind)));
        }
        if (!in_destructuring) {
            auto [effective_name, ok] = get_effective_property_name_for_property_name_node(name);
            if (!ok) continue;
            if (auto existing_kind = seen[effective_name]; existing_kind == DeclarationMeaning(0)) {
                seen.set(effective_name, current_kind);
            } else if ((current_kind & DeclarationMeaningMethod) && (existing_kind & DeclarationMeaningMethod)) {
                grammar_error_on_node(name, Diagnostics::Duplicate_identifier_0, Args(Scanner::get_text_of_node(name)));
            } else if ((current_kind & DeclarationMeaningPropertyAssignment)
                       && (existing_kind & DeclarationMeaningPropertyAssignment)) {
                grammar_error_on_node(name,
                                      Diagnostics::An_object_literal_cannot_have_multiple_properties_with_the_same_name,
                                      Args(Scanner::get_text_of_node(name)));
            } else if ((current_kind & DeclarationMeaningGetOrSetAccessor)
                       && (existing_kind & DeclarationMeaningGetOrSetAccessor)) {
                if (existing_kind != DeclarationMeaningGetOrSetAccessor && current_kind != existing_kind) {
                    seen.set(effective_name, current_kind | existing_kind);
                } else {
                    return grammar_error_on_node(
                        name,
                        Diagnostics::An_object_literal_cannot_have_multiple_get_Slashset_accessors_with_the_same_name,
                        nullptr);
                }
            } else {
                return grammar_error_on_node(
                    name, Diagnostics::An_object_literal_cannot_have_property_and_accessor_with_the_same_name, nullptr);
            }
        }
    }
    return false;
}

bool check_grammar_jsx_element(Ast::Node* node) {
    check_grammar_jsx_name(node->tag_name());
    check_grammar_type_arguments(node, node->type_argument_list());
    Collections::Set<Str> seen{};
    Release seen_room(seen);
    for (auto attr_node : node->attributes()->properties()) {
        if (attr_node->kind == Ast::KindJsxSpreadAttribute) continue;
        auto attr = attr_node->as_jsx_attribute();
        auto name = attr->name();
        auto initializer = attr->initializer;
        auto text_of_name = name->text();
        if (!seen.has(text_of_name)) seen.add(text_of_name);
        else
            return grammar_error_on_node(
                name, Diagnostics::JSX_elements_cannot_have_multiple_attributes_with_the_same_name, nullptr);
        if (initializer && initializer->kind == Ast::KindJsxExpression && !initializer->expression())
            return grammar_error_on_node(
                initializer, Diagnostics::JSX_attributes_must_only_be_assigned_a_non_empty_expression, nullptr);
    }
    return false;
}

bool check_grammar_jsx_name(Ast::Node* node) {
    if (Ast::is_property_access_expression(node) && Ast::is_jsx_namespaced_name(node->expression()))
        return grammar_error_on_node(node->expression(),
                                     Diagnostics::JSX_property_access_expressions_cannot_include_JSX_namespace_names,
                                     nullptr);
    if (Ast::is_jsx_namespaced_name(node) && compiler_options->get_jsx_transform_enabled()
        && !Scanner::is_intrinsic_jsx_name(node->as_jsx_namespaced_name()->namespace_->text())) {
        return grammar_error_on_node(node, Diagnostics::React_components_cannot_include_JSX_namespace_names, nullptr);
    }
    return false;
}

bool check_grammar_jsx_expression(Ast::JsxExpression* node) {
    if (node->expression && Ast::is_comma_sequence(node->expression)) {
        return grammar_error_on_node(
            node->expression,
            Diagnostics::JSX_expressions_may_not_use_the_comma_operator_Did_you_mean_to_write_an_array, nullptr);
    }
    return false;
}

Diagnostics::Message* top_level_await_problem(Ast::SourceFile* file, Diagnostics::Message* wrong_options) {
    switch (module_kind) {
        case Core::ModuleKindNode16:
        case Core::ModuleKindNode18:
        case Core::ModuleKindNode20:
        case Core::ModuleKindNodeNext:
            if (program->get_source_file_meta_data(file->path_key()).implied_node_format == Core::ModuleKindCommonJS)
                return Diagnostics::The_current_file_is_a_CommonJS_module_and_cannot_use_await_at_the_top_level;
            [[fallthrough]];
        case Core::ModuleKindES2022:
        case Core::ModuleKindESNext:
        case Core::ModuleKindPreserve:
        case Core::ModuleKindSystem: return language_version >= Core::ScriptTargetES2017 ? nullptr : wrong_options;
        default: return wrong_options;
    }
}

bool check_grammar_for_in_or_for_of_statement(Ast::ForInOrOfStatement* for_in_or_of_statement) {
    auto as_node = for_in_or_of_statement->as_node();
    if (check_grammar_statement_in_ambient_context(as_node)) return true;
    if (for_in_or_of_statement->kind == Ast::KindForOfStatement && for_in_or_of_statement->await_modifier) {
        if (!(for_in_or_of_statement->flags & Ast::NodeFlagsAwaitContext)) {
            auto source_file = Ast::get_source_file_of_node(as_node);
            if (Ast::is_in_top_level_context(as_node)) {
                if (!has_parse_diagnostics(source_file)) {
                    if (!Ast::is_effective_external_module(source_file, compiler_options)) {
                        add_diagnostic(new_diagnostic_for_node(
                            for_in_or_of_statement->await_modifier,
                            Diagnostics::
                                X_for_await_loops_are_only_allowed_at_the_top_level_of_a_file_when_that_file_is_a_module_but_this_file_has_no_imports_or_exports_Consider_adding_an_empty_export_to_make_this_file_a_module,
                            nullptr));
                    }
                    if (auto message = top_level_await_problem(
                            source_file,
                            Diagnostics::
                                Top_level_for_await_loops_are_only_allowed_when_the_module_option_is_set_to_es2022_esnext_system_node16_node18_node20_nodenext_or_preserve_and_the_target_option_is_set_to_es2017_or_higher))
                        add_diagnostic(
                            new_diagnostic_for_node(for_in_or_of_statement->await_modifier, message, nullptr));
                }
            } else if (!has_parse_diagnostics(source_file)) {
                auto diagnostic = new_diagnostic_for_node(
                    for_in_or_of_statement->await_modifier,
                    Diagnostics::
                        X_for_await_loops_are_only_allowed_within_async_functions_and_at_the_top_levels_of_modules,
                    nullptr);
                auto containing_func = Ast::get_containing_function(for_in_or_of_statement->as_node());
                if (containing_func && containing_func->kind != Ast::KindConstructor) {
                    Debug::assert(!(Ast::get_function_flags(containing_func) & Ast::FunctionFlagsAsync));
                    diagnostic->add_related_info(new_diagnostic_for_node(
                        containing_func, Diagnostics::Did_you_mean_to_mark_this_function_as_async, nullptr));
                }
                add_diagnostic(diagnostic);
                return true;
            }
        }
    }
    if (Ast::is_for_of_statement(as_node) && !(for_in_or_of_statement->flags & Ast::NodeFlagsAwaitContext)
        && Ast::is_identifier(for_in_or_of_statement->initializer)
        && for_in_or_of_statement->initializer->text() == "async") {
        grammar_error_on_node(for_in_or_of_statement->initializer,
                              Diagnostics::The_left_hand_side_of_a_for_of_statement_may_not_be_async, nullptr);
        return false;
    }
    if (for_in_or_of_statement->initializer->kind == Ast::KindVariableDeclarationList) {
        auto variable_list = for_in_or_of_statement->initializer->as_variable_declaration_list();
        auto is_for_in = for_in_or_of_statement->kind == Ast::KindForInStatement;
        if (!check_grammar_variable_declaration_list(variable_list)) {
            auto declarations = variable_list->declarations;
            if (len(declarations->nodes) == 0) return false;
            if (len(declarations->nodes) > 1) {
                auto diagnostic = is_for_in
                    ? Diagnostics::Only_a_single_variable_declaration_is_allowed_in_a_for_in_statement
                    : Diagnostics::Only_a_single_variable_declaration_is_allowed_in_a_for_of_statement;
                return grammar_error_on_first_token(declarations->nodes[1], diagnostic, nullptr);
            }
            auto first_variable_declaration = declarations->nodes[0]->as_variable_declaration();
            if (first_variable_declaration->initializer) {
                auto diagnostic = is_for_in
                    ? Diagnostics::The_variable_declaration_of_a_for_in_statement_cannot_have_an_initializer
                    : Diagnostics::The_variable_declaration_of_a_for_of_statement_cannot_have_an_initializer;
                return grammar_error_on_node(first_variable_declaration->name(), diagnostic, nullptr);
            }
            if (first_variable_declaration->type) {
                auto diagnostic = is_for_in
                    ? Diagnostics::The_left_hand_side_of_a_for_in_statement_cannot_use_a_type_annotation
                    : Diagnostics::The_left_hand_side_of_a_for_of_statement_cannot_use_a_type_annotation;
                return grammar_error_on_node(first_variable_declaration->as_node(), diagnostic, nullptr);
            }
        }
    }
    return false;
}

bool check_grammar_accessor(Ast::Node* accessor) {
    auto body = accessor->body();
    if (!(accessor->flags & Ast::NodeFlagsAmbient) && accessor->parent->kind != Ast::KindTypeLiteral
        && accessor->parent->kind != Ast::KindInterfaceDeclaration) {
        if (!body && !Ast::has_syntactic_modifier(accessor, Ast::ModifierFlagsAbstract))
            return grammar_error_at_pos(accessor, accessor->end() - 1, 1, Diagnostics::X_0_expected, Args(Str("{")));
    }
    if (body) {
        if (Ast::has_syntactic_modifier(accessor, Ast::ModifierFlagsAbstract))
            return grammar_error_on_node(accessor, Diagnostics::An_abstract_accessor_cannot_have_an_implementation,
                                         nullptr);
        if (accessor->parent->kind == Ast::KindTypeLiteral || accessor->parent->kind == Ast::KindInterfaceDeclaration)
            return grammar_error_on_node(body, Diagnostics::An_implementation_cannot_be_declared_in_ambient_contexts,
                                         nullptr);
    }
    auto func_data = accessor->function_like_data();
    if (func_data->type_parameters)
        return grammar_error_on_node(accessor->name(), Diagnostics::An_accessor_cannot_have_type_parameters, nullptr);
    if (!does_accessor_have_correct_parameter_count(accessor)) {
        return grammar_error_on_node(accessor->name(),
                                     accessor->kind == Ast::KindGetAccessor
                                         ? Diagnostics::A_get_accessor_cannot_have_parameters
                                         : Diagnostics::A_set_accessor_must_have_exactly_one_parameter,
                                     nullptr);
    }
    if (accessor->kind == Ast::KindSetAccessor) {
        if (func_data->type)
            return grammar_error_on_node(accessor->name(),
                                         Diagnostics::A_set_accessor_cannot_have_a_return_type_annotation, nullptr);
        auto parameter_node = get_set_accessor_value_parameter(accessor);
        if (!parameter_node) panic(Str("Return value does not match parameter count assertion."));
        auto parameter = parameter_node->as_parameter_declaration();
        if (parameter->dot_dot_dot_token)
            return grammar_error_on_node(parameter->dot_dot_dot_token,
                                         Diagnostics::A_set_accessor_cannot_have_rest_parameter, nullptr);
        if (parameter->question_token)
            return grammar_error_on_node(parameter->question_token,
                                         Diagnostics::A_set_accessor_cannot_have_an_optional_parameter, nullptr);
        if (parameter->initializer)
            return grammar_error_on_node(accessor->name(),
                                         Diagnostics::A_set_accessor_parameter_cannot_have_an_initializer, nullptr);
    }
    return false;
}

bool does_accessor_have_correct_parameter_count(Ast::Node* accessor) {
    return get_accessor_this_parameter(accessor)
        || len(accessor->parameters()) == (accessor->kind == Ast::KindGetAccessor ? 0 : 1);
}

bool check_grammar_type_operator_node(Ast::TypeOperatorNode* node) {
    if (node->operator_ == Ast::KindUniqueKeyword) {
        auto inner_type = node->type;
        if (inner_type->kind != Ast::KindSymbolKeyword)
            return grammar_error_on_node(inner_type, Diagnostics::X_0_expected,
                                         Args(Scanner::token_to_string(Ast::KindSymbolKeyword)));
        auto parent = Ast::walk_up_parenthesized_types(node->parent);
        switch (parent->kind) {
            case Ast::KindVariableDeclaration: {
                auto decl = parent->as_variable_declaration();
                if (decl->name()->kind != Ast::KindIdentifier) {
                    return grammar_error_on_node(
                        node->as_node(),
                        Diagnostics::
                            X_unique_symbol_types_may_not_be_used_on_a_variable_declaration_with_a_binding_name,
                        nullptr);
                }
                if (!is_variable_declaration_in_variable_statement(decl->as_node())) {
                    return grammar_error_on_node(
                        node->as_node(),
                        Diagnostics::X_unique_symbol_types_are_only_allowed_on_variables_in_a_variable_statement,
                        nullptr);
                }
                if (!(decl->parent->flags & Ast::NodeFlagsConst)) {
                    return grammar_error_on_node(
                        parent->as_variable_declaration()->name(),
                        Diagnostics::A_variable_whose_type_is_a_unique_symbol_type_must_be_const, nullptr);
                }
                break;
            }
            case Ast::KindPropertyDeclaration:
                if (!Ast::is_static(parent) || !has_readonly_modifier(parent)) {
                    return grammar_error_on_node(
                        parent->as_property_declaration()->name(),
                        Diagnostics::
                            A_property_of_a_class_whose_type_is_a_unique_symbol_type_must_be_both_static_and_readonly,
                        nullptr);
                }
                break;
            case Ast::KindPropertySignature:
                if (!Ast::has_syntactic_modifier(parent, Ast::ModifierFlagsReadonly)) {
                    return grammar_error_on_node(
                        parent->as_property_signature_declaration()->name(),
                        Diagnostics::
                            A_property_of_an_interface_or_type_literal_whose_type_is_a_unique_symbol_type_must_be_readonly,
                        nullptr);
                }
                break;
            default:
                return grammar_error_on_node(node->as_node(), Diagnostics::X_unique_symbol_types_are_not_allowed_here,
                                             nullptr);
        }
    } else if (node->operator_ == Ast::KindReadonlyKeyword) {
        auto inner_type = node->type;
        if (inner_type->kind != Ast::KindArrayType && inner_type->kind != Ast::KindTupleType) {
            return grammar_error_on_first_token(
                node->as_node(),
                Diagnostics::X_readonly_type_modifier_is_only_permitted_on_array_and_tuple_literal_types,
                Args(Scanner::token_to_string(Ast::KindSymbolKeyword)));
        }
    }
    return false;
}

bool check_grammar_for_invalid_dynamic_name(Ast::Node* node, Diagnostics::Message* message) {
    if (!is_non_bindable_dynamic_name(node)) return false;
    auto expression = Ast::is_element_access_expression(node)
        ? Ast::skip_parentheses(node->as_element_access_expression()->argument_expression)
        : node->expression();
    return !Ast::is_entity_name_expression(expression) && grammar_error_on_node(node, message, nullptr);
}

bool is_non_bindable_dynamic_name(Ast::Node* node) {
    return Ast::is_dynamic_name(node) && !is_late_bindable_name(node);
}

bool check_grammar_method(Ast::Node* node) {
    if (check_grammar_function_like_declaration(node)) return true;
    if (node->kind == Ast::KindMethodDeclaration) {
        if (node->parent->kind == Ast::KindObjectLiteralExpression) {
            if (auto modifiers = node->modifiers();
                modifiers && !(len(modifiers->nodes) == 1 && modifiers->nodes[0]->kind == Ast::KindAsyncKeyword)) {
                return grammar_error_on_first_token(node, Diagnostics::Modifiers_cannot_appear_here, nullptr);
            }
            auto method_decl = node->as_method_declaration();
            if (check_grammar_for_invalid_question_mark(method_decl->Ast::NamedMemberBase::postfix_token,
                                                        Diagnostics::An_object_member_cannot_be_declared_optional)) {
                return true;
            }
            if (check_grammar_for_invalid_exclamation_token(
                    method_decl->Ast::NamedMemberBase::postfix_token,
                    Diagnostics::A_definite_assignment_assertion_is_not_permitted_in_this_context)) {
                return true;
            }
            if (!node->body())
                return grammar_error_at_pos(node, node->end() - 1, 1, Diagnostics::X_0_expected, Args(Str("{")));
        }
        if (check_grammar_for_generator(node)) return true;
    }
    if (Ast::is_class_like(node->parent)) {
        if (node->flags & Ast::NodeFlagsAmbient) {
            return check_grammar_for_invalid_dynamic_name(
                node->name(),
                Diagnostics::
                    A_computed_property_name_in_an_ambient_context_must_refer_to_an_expression_whose_type_is_a_literal_type_or_a_unique_symbol_type);
        } else if (node->kind == Ast::KindMethodDeclaration && !node->body()) {
            return check_grammar_for_invalid_dynamic_name(
                node->name(),
                Diagnostics::
                    A_computed_property_name_in_a_method_overload_must_refer_to_an_expression_whose_type_is_a_literal_type_or_a_unique_symbol_type);
        }
    } else if (node->parent->kind == Ast::KindInterfaceDeclaration) {
        return check_grammar_for_invalid_dynamic_name(
            node->name(),
            Diagnostics::
                A_computed_property_name_in_an_interface_must_refer_to_an_expression_whose_type_is_a_literal_type_or_a_unique_symbol_type);
    } else if (node->parent->kind == Ast::KindTypeLiteral) {
        return check_grammar_for_invalid_dynamic_name(
            node->name(),
            Diagnostics::
                A_computed_property_name_in_a_type_literal_must_refer_to_an_expression_whose_type_is_a_literal_type_or_a_unique_symbol_type);
    }
    return false;
}

bool check_grammar_break_or_continue_statement(Ast::Node* node) {
    auto target_label = node->label();
    for (Ast::Node* current = node; current; current = current->parent) {
        if (Ast::is_function_like_or_class_static_block_declaration(current))
            return grammar_error_on_node(node, Diagnostics::Jump_target_cannot_cross_function_boundary, nullptr);
        switch (current->kind) {
            case Ast::KindLabeledStatement: {
                if (target_label && current->label()->text() == target_label->text()) {
                    auto is_misplaced_continue_label = node->kind == Ast::KindContinueStatement
                        && !Ast::is_iteration_statement(current->statement(), true);
                    return is_misplaced_continue_label
                        && grammar_error_on_node(
                               node,
                               Diagnostics::
                                   A_continue_statement_can_only_jump_to_a_label_of_an_enclosing_iteration_statement,
                               nullptr);
                }
                break;
            }
            case Ast::KindSwitchStatement:
                if (node->kind == Ast::KindBreakStatement && !target_label) return false;
                break;
            default:
                if (Ast::is_iteration_statement(current, false) && !target_label) return false;
                break;
        }
    }
    auto is_break = node->kind == Ast::KindBreakStatement;
    auto message = target_label ? is_break
            ? Diagnostics::A_break_statement_can_only_jump_to_a_label_of_an_enclosing_statement
            : Diagnostics::A_continue_statement_can_only_jump_to_a_label_of_an_enclosing_iteration_statement
        : is_break ? Diagnostics::A_break_statement_can_only_be_used_within_an_enclosing_iteration_or_switch_statement
                   : Diagnostics::A_continue_statement_can_only_be_used_within_an_enclosing_iteration_statement;
    return grammar_error_on_node(node, message, nullptr);
}

bool check_grammar_binding_element(Ast::BindingElement* node) {
    if (node->dot_dot_dot_token) {
        auto elements = node->parent->element_list();
        if (node->as_node() != Core::last_or_nil<Ast::Node*>(elements->nodes)) {
            return grammar_error_on_node(node->as_node(),
                                         Diagnostics::A_rest_element_must_be_last_in_a_destructuring_pattern, nullptr);
        }
        check_grammar_for_disallowed_trailing_comma(
            elements, Diagnostics::A_rest_parameter_or_binding_pattern_may_not_have_a_trailing_comma);
        if (node->property_name)
            return grammar_error_on_node(node->name(), Diagnostics::A_rest_element_cannot_have_a_property_name,
                                         nullptr);
    }
    if (node->dot_dot_dot_token && node->initializer) {
        return grammar_error_at_pos(node->as_node(), node->initializer->pos() - 1, 1,
                                    Diagnostics::A_rest_element_cannot_have_an_initializer, nullptr);
    }
    return false;
}

bool check_grammar_variable_declaration(Ast::VariableDeclaration* node) {
    auto node_flags = get_combined_node_flags_cached(node->as_node());
    auto block_scope_kind = node_flags & Ast::NodeFlagsBlockScoped;
    auto is_using = block_scope_kind == Ast::NodeFlagsUsing || block_scope_kind == Ast::NodeFlagsAwaitUsing;
    auto keyword = block_scope_kind == Ast::NodeFlagsUsing ? Str("using")
        : is_using                                         ? Str("await using")
                                                           : Str("const");
    if (is_using && Ast::is_binding_pattern(node->name()))
        return grammar_error_on_node(node->as_node(), Diagnostics::X_0_declarations_may_not_have_binding_patterns,
                                     Args(keyword));
    if (node->parent->parent->kind != Ast::KindForInStatement
        && node->parent->parent->kind != Ast::KindForOfStatement) {
        if (node_flags & Ast::NodeFlagsAmbient) {
            check_ambient_initializer(node->as_node());
        } else if (!node->initializer) {
            if (Ast::is_binding_pattern(node->name()) && !Ast::is_binding_pattern(node->parent))
                return grammar_error_on_node(
                    node->as_node(), Diagnostics::A_destructuring_declaration_must_have_an_initializer, nullptr);
            if (is_using || block_scope_kind == Ast::NodeFlagsConst)
                return grammar_error_on_node(node->as_node(), Diagnostics::X_0_declarations_must_be_initialized,
                                             Args(keyword));
        }
    }
    if (node->exclamation_token
        && (node->parent->parent->kind != Ast::KindVariableStatement || !node->type || node->initializer
            || (node_flags & Ast::NodeFlagsAmbient))) {
        Diagnostics::Message* message{};
        if (node->initializer)
            message = Diagnostics::Declarations_with_initializers_cannot_also_have_definite_assignment_assertions;
        else if (!node->type)
            message = Diagnostics::Declarations_with_definite_assignment_assertions_must_also_have_type_annotations;
        else message = Diagnostics::A_definite_assignment_assertion_is_not_permitted_in_this_context;
        return grammar_error_on_node(node->exclamation_token, message, nullptr);
    }
    if (program->get_emit_module_format_of_file(Ast::get_source_file_of_node(node->as_node())) < Core::ModuleKindSystem
        && !(node->parent->parent->flags & Ast::NodeFlagsAmbient)
        && Ast::has_syntactic_modifier(node->parent->parent, Ast::ModifierFlagsExport)) {
        check_grammar_for_es_module_marker_in_binding_name(node->name());
    }
    return block_scope_kind != Ast::NodeFlags(0) && check_grammar_name_in_let_or_const_declarations(node->name());
}

bool check_grammar_for_es_module_marker_in_binding_name(Ast::Node* name) {
    if (Ast::is_identifier(name)) {
        if (name->text() == "__esModule") {
            return grammar_error_on_node_skipped_on_no_emit(
                name,
                Diagnostics::
                    Identifier_expected_esModule_is_reserved_as_an_exported_marker_when_transforming_ECMAScript_modules,
                nullptr);
        }
    } else {
        for (auto element : name->elements())
            if (element->name()) return check_grammar_for_es_module_marker_in_binding_name(element->name());
    }
    return false;
}

bool check_grammar_name_in_let_or_const_declarations(Ast::Node* name) {
    if (name->kind == Ast::KindIdentifier) {
        if (name->text() == "let")
            return grammar_error_on_node(
                name, Diagnostics::X_let_is_not_allowed_to_be_used_as_a_name_in_let_or_const_declarations, nullptr);
    } else {
        for (auto element : name->elements())
            if (element->name()) check_grammar_name_in_let_or_const_declarations(element->name());
    }
    return false;
}

bool check_grammar_variable_declaration_list(Ast::VariableDeclarationList* declaration_list) {
    auto declarations = declaration_list->declarations;
    if (check_grammar_for_disallowed_trailing_comma(declarations, Diagnostics::Trailing_comma_not_allowed)) return true;
    if (len(declarations->nodes) == 0) {
        return grammar_error_at_pos(declaration_list->as_node(), declarations->pos(),
                                    declarations->end() - declarations->pos(),
                                    Diagnostics::Variable_declaration_list_cannot_be_empty, nullptr);
    }
    auto block_scope_flags = declaration_list->flags & Ast::NodeFlagsBlockScoped;
    if (block_scope_flags == Ast::NodeFlagsUsing || block_scope_flags == Ast::NodeFlagsAwaitUsing) {
        if (Ast::is_for_in_statement(declaration_list->parent)) {
            return grammar_error_on_node(
                declaration_list->as_node(),
                block_scope_flags == Ast::NodeFlagsUsing
                    ? Diagnostics::The_left_hand_side_of_a_for_in_statement_cannot_be_a_using_declaration
                    : Diagnostics::The_left_hand_side_of_a_for_in_statement_cannot_be_an_await_using_declaration,
                nullptr);
        }
        if (declaration_list->flags & Ast::NodeFlagsAmbient) {
            return grammar_error_on_node(
                declaration_list->as_node(),
                block_scope_flags == Ast::NodeFlagsUsing
                    ? Diagnostics::X_using_declarations_are_not_allowed_in_ambient_contexts
                    : Diagnostics::X_await_using_declarations_are_not_allowed_in_ambient_contexts,
                nullptr);
        }
        if (Ast::is_variable_statement(declaration_list->parent)
            && (Ast::is_case_clause(declaration_list->parent->parent)
                || Ast::is_default_clause(declaration_list->parent->parent))) {
            return grammar_error_on_node(
                declaration_list->as_node(),
                block_scope_flags == Ast::NodeFlagsUsing
                    ? Diagnostics::
                          X_using_declarations_are_not_allowed_in_case_or_default_clauses_unless_contained_within_a_block
                    : Diagnostics::
                          X_await_using_declarations_are_not_allowed_in_case_or_default_clauses_unless_contained_within_a_block,
                nullptr);
        }
    }
    if (block_scope_flags == Ast::NodeFlagsAwaitUsing)
        return check_grammar_await_or_await_using(declaration_list->as_node());
    return false;
}

bool check_grammar_await_or_await_using(Ast::Node* node) {
    auto has_error = false;
    auto is_await = Ast::is_await_expression(node);
    auto container = get_containing_function_or_class_static_block(node);
    if (container && Ast::is_class_static_block_declaration(container)) {
        error(node,
              is_await ? Diagnostics::X_await_expression_cannot_be_used_inside_a_class_static_block
                       : Diagnostics::X_await_using_statements_cannot_be_used_inside_a_class_static_block,
              nullptr);
        has_error = true;
    } else if (auto source_file =
                   node->flags & Ast::NodeFlagsAwaitContext ? nullptr : Ast::get_source_file_of_node(node);
               source_file && !has_parse_diagnostics(source_file)) {
        auto report = [&](Diagnostics::Message* message, Ast::Diagnostic* related_info = nullptr) {
            auto span = Scanner::get_range_of_token_at_position(source_file, node->pos());
            auto diagnostic = Ast::new_diagnostic(source_file, span, message, nullptr);
            if (related_info) diagnostic->add_related_info(related_info);
            add_diagnostic(diagnostic);
            has_error = true;
        };
        if (Ast::is_in_top_level_context(node)) {
            if (!Ast::is_effective_external_module(source_file, compiler_options))
                report(
                    is_await
                        ? Diagnostics::
                              X_await_expressions_are_only_allowed_at_the_top_level_of_a_file_when_that_file_is_a_module_but_this_file_has_no_imports_or_exports_Consider_adding_an_empty_export_to_make_this_file_a_module
                        : Diagnostics::
                              X_await_using_statements_are_only_allowed_at_the_top_level_of_a_file_when_that_file_is_a_module_but_this_file_has_no_imports_or_exports_Consider_adding_an_empty_export_to_make_this_file_a_module);
            if (auto message = top_level_await_problem(
                    source_file,
                    is_await
                        ? Diagnostics::
                              Top_level_await_expressions_are_only_allowed_when_the_module_option_is_set_to_es2022_esnext_system_node16_node18_node20_nodenext_or_preserve_and_the_target_option_is_set_to_es2017_or_higher
                        : Diagnostics::
                              Top_level_await_using_statements_are_only_allowed_when_the_module_option_is_set_to_es2022_esnext_system_node16_node18_node20_nodenext_or_preserve_and_the_target_option_is_set_to_es2017_or_higher))
                report(message);
        } else {
            auto could_be_async =
                container && container->kind != Ast::KindConstructor && !has_async_modifier(container);
            report(
                is_await
                    ? Diagnostics::
                          X_await_expressions_are_only_allowed_within_async_functions_and_at_the_top_levels_of_modules
                    : Diagnostics::
                          X_await_using_statements_are_only_allowed_within_async_functions_and_at_the_top_levels_of_modules,
                could_be_async ? new_diagnostic_for_node(
                                     container, Diagnostics::Did_you_mean_to_mark_this_function_as_async, nullptr)
                               : nullptr);
        }
    }
    if (is_await && is_in_parameter_initializer_before_containing_function(node)) {
        error(node, Diagnostics::X_await_expressions_cannot_be_used_in_a_parameter_initializer, nullptr);
        has_error = true;
    }
    return has_error;
}

bool check_grammar_yield_expression(Ast::Node* node) {
    bool has_error = false;
    if (!(node->flags & Ast::NodeFlagsYieldContext)) {
        grammar_error_on_first_token(node, Diagnostics::A_yield_expression_is_only_allowed_in_a_generator_body,
                                     nullptr);
        has_error = true;
    }
    if (is_in_parameter_initializer_before_containing_function(node)) {
        error(node, Diagnostics::X_yield_expressions_cannot_be_used_in_a_parameter_initializer, nullptr);
        has_error = true;
    }
    return has_error;
}

bool check_grammar_for_disallowed_block_scoped_variable_statement(Ast::VariableStatement* node) {
    if (!container_allows_block_scoped_variable(node->parent)) {
        auto block_scope_kind = get_combined_node_flags_cached(node->declaration_list) & Ast::NodeFlagsBlockScoped;
        if (block_scope_kind != Ast::NodeFlags(0)) {
            Str keyword{};
            if (block_scope_kind == Ast::NodeFlagsLet) keyword = "let";
            else if (block_scope_kind == Ast::NodeFlagsConst) keyword = "const";
            else if (block_scope_kind == Ast::NodeFlagsUsing) keyword = "using";
            else if (block_scope_kind == Ast::NodeFlagsAwaitUsing) keyword = "await using";
            else panic(Str("Unknown BlockScope flag"));
            error(node->as_node(), Diagnostics::X_0_declarations_can_only_be_declared_inside_a_block, Args(keyword));
        }
    }
    return false;
}

bool container_allows_block_scoped_variable(Ast::Node* parent) {
    switch (parent->kind) {
        case Ast::KindIfStatement:
        case Ast::KindDoStatement:
        case Ast::KindWhileStatement:
        case Ast::KindWithStatement:
        case Ast::KindForStatement:
        case Ast::KindForInStatement:
        case Ast::KindForOfStatement: return false;
        case Ast::KindLabeledStatement: return container_allows_block_scoped_variable(parent->parent);
    }
    return true;
}

bool check_grammar_meta_property(Ast::MetaProperty* node) {
    auto node_name = node->name();
    auto name_text = node_name->text();
    switch (node->keyword_token) {
        case Ast::KindNewKeyword:
            if (name_text != "target") {
                return grammar_error_on_node(
                    node_name, Diagnostics::X_0_is_not_a_valid_meta_property_for_keyword_1_Did_you_mean_2,
                    Args(name_text, Scanner::token_to_string(node->keyword_token), Str("target")));
            }
            break;
        case Ast::KindImportKeyword: {
            if (name_text != "meta") {
                auto is_callee = Ast::is_call_expression(node->parent) && node->parent->expression() == node->as_node();
                if (Ast::is_import_phase_meta_property(node->as_node())) {
                    if (!is_callee)
                        return grammar_error_at_pos(node->as_node(), node->as_node()->end(), 0,
                                                    Diagnostics::X_0_expected, Args(Str("(")));
                } else {
                    if (is_callee) {
                        return grammar_error_on_node(
                            node_name,
                            Diagnostics::
                                X_0_is_not_a_valid_meta_property_for_keyword_import_Did_you_mean_meta_defer_or_source,
                            Args(name_text));
                    }
                    return grammar_error_on_node(
                        node_name, Diagnostics::X_0_is_not_a_valid_meta_property_for_keyword_1_Did_you_mean_2,
                        Args(name_text, Scanner::token_to_string(node->keyword_token), Str("meta")));
                }
            }
            break;
        }
    }
    return false;
}

bool check_grammar_constructor_type_parameters(Ast::ConstructorDeclaration* node) {
    if (auto range_ = node->Ast::FunctionLikeBase::type_parameters) {
        int pos = range_->pos() == range_->end()
            ? range_->pos()
            : Scanner::skip_trivia(Ast::get_source_file_of_node(node->as_node())->text(), range_->pos());
        return grammar_error_at_pos(node->as_node(), pos, range_->end() - pos,
                                    Diagnostics::Type_parameters_cannot_appear_on_a_constructor_declaration, nullptr);
    }
    return false;
}

bool check_grammar_constructor_type_annotation(Ast::ConstructorDeclaration* node) {
    if (auto t = node->Ast::FunctionLikeBase::type)
        return grammar_error_on_node(t, Diagnostics::Type_annotation_cannot_appear_on_a_constructor_declaration,
                                     nullptr);
    return false;
}

bool check_grammar_property(Ast::Node* node) {
    auto property_name = node->name();
    if (Ast::is_computed_property_name(property_name) && Ast::is_binary_expression(property_name->expression())
        && property_name->expression()->as_binary_expression()->operator_token->kind == Ast::KindInKeyword) {
        return grammar_error_on_node(node->parent->members()[0],
                                     Diagnostics::A_mapped_type_may_not_declare_properties_or_methods, nullptr);
    }
    if (Ast::is_class_like(node->parent)) {
        if (Ast::is_string_literal(property_name) && property_name->text() == "constructor")
            return grammar_error_on_node(property_name, Diagnostics::Classes_may_not_have_a_field_named_constructor,
                                         nullptr);
        if (check_grammar_for_invalid_dynamic_name(
                property_name,
                Diagnostics::
                    A_computed_property_name_in_a_class_property_declaration_must_have_a_simple_literal_type_or_a_unique_symbol_type)) {
            return true;
        }
        if (Ast::is_auto_accessor_property_declaration(node)
            && check_grammar_for_invalid_question_mark(node->postfix_token(),
                                                       Diagnostics::An_accessor_property_cannot_be_declared_optional)) {
            return true;
        }
    } else if (Ast::is_interface_declaration(node->parent)) {
        if (check_grammar_for_invalid_dynamic_name(
                property_name,
                Diagnostics::
                    A_computed_property_name_in_an_interface_must_refer_to_an_expression_whose_type_is_a_literal_type_or_a_unique_symbol_type)) {
            return true;
        }
        if (!Ast::is_property_signature_declaration(node))
            panic(Fmt::sprintf("Unexpected node kind %q", Args(node->kind)));
        if (auto initializer = node->initializer(); initializer)
            return grammar_error_on_node(initializer, Diagnostics::An_interface_property_cannot_have_an_initializer,
                                         nullptr);
    } else if (Ast::is_type_literal_node(node->parent)) {
        if (check_grammar_for_invalid_dynamic_name(
                node->name(),
                Diagnostics::
                    A_computed_property_name_in_a_type_literal_must_refer_to_an_expression_whose_type_is_a_literal_type_or_a_unique_symbol_type)) {
            return true;
        }
        if (!Ast::is_property_signature_declaration(node))
            panic(Fmt::sprintf("Unexpected node kind %q", Args(node->kind)));
        if (auto initializer = node->initializer(); initializer)
            return grammar_error_on_node(initializer, Diagnostics::A_type_literal_property_cannot_have_an_initializer,
                                         nullptr);
    }
    if (node->flags & Ast::NodeFlagsAmbient) check_ambient_initializer(node);
    if (Ast::is_property_declaration(node)) {
        auto prop_decl = node->as_property_declaration();
        auto postfix_token = prop_decl->Ast::NamedMemberBase::postfix_token;
        if (postfix_token && postfix_token->kind == Ast::KindExclamationToken) {
            if (prop_decl->initializer) {
                return grammar_error_on_node(
                    postfix_token,
                    Diagnostics::Declarations_with_initializers_cannot_also_have_definite_assignment_assertions,
                    nullptr);
            } else if (!prop_decl->type) {
                return grammar_error_on_node(
                    postfix_token,
                    Diagnostics::Declarations_with_definite_assignment_assertions_must_also_have_type_annotations,
                    nullptr);
            } else if (!Ast::is_class_like(node->parent) || (node->flags & Ast::NodeFlagsAmbient)
                       || Ast::is_static(node) || Ast::has_abstract_modifier(node)) {
                return grammar_error_on_node(
                    postfix_token, Diagnostics::A_definite_assignment_assertion_is_not_permitted_in_this_context,
                    nullptr);
            }
        }
    }
    return false;
}

bool check_ambient_initializer(Ast::Node* node) {
    auto initializer = node->initializer();
    if (!initializer) return false;
    auto is_valid_initializer = is_initializer_string_or_number_literal_expression(initializer)
        || is_initializer_simple_literal_enum_reference(initializer) || initializer->kind == Ast::KindTrueKeyword
        || initializer->kind == Ast::KindFalseKeyword || is_initializer_big_int_literal_expression(initializer);
    auto is_const_or_readonly =
        is_declaration_readonly(node) || Ast::is_variable_declaration(node) && is_var_const_like(node);
    if (!is_const_or_readonly || node->type())
        return grammar_error_on_node(initializer, Diagnostics::Initializers_are_not_allowed_in_ambient_contexts,
                                     nullptr);
    return !is_valid_initializer
        && grammar_error_on_node(
            initializer,
            Diagnostics::
                A_const_initializer_in_an_ambient_context_must_be_a_string_or_numeric_literal_or_literal_enum_reference,
            nullptr);
}

bool is_initializer_simple_literal_enum_reference(Ast::Node* expr) {
    if (Ast::is_property_access_expression(expr))
        return (check_expression_cached(expr)->flags_ & TypeFlagsEnumLike) != TypeFlags(0);
    if (Ast::is_element_access_expression(expr)) {
        auto element_access = expr->as_element_access_expression();
        return is_initializer_string_or_number_literal_expression(element_access->argument_expression)
            && Ast::is_entity_name_expression(element_access->expression)
            && (check_expression_cached(expr)->flags_ & TypeFlagsEnumLike);
    }
    return false;
}

bool check_grammar_top_level_element_for_required_declare_modifier(Ast::Node* node) {
    if (is_any<Ast::KindInterfaceDeclaration, Ast::KindTypeAliasDeclaration, Ast::KindImportDeclaration,
               Ast::KindJSImportDeclaration, Ast::KindImportEqualsDeclaration, Ast::KindExportDeclaration,
               Ast::KindExportAssignment, Ast::KindNamespaceExportDeclaration>(node->kind)
        || Ast::has_syntactic_modifier(
            node, (Ast::ModifierFlagsAmbient | Ast::ModifierFlagsExport) | Ast::ModifierFlagsDefault)) {
        return false;
    }
    return grammar_error_on_first_token(
        node, Diagnostics::Top_level_declarations_in_d_ts_files_must_start_with_either_a_declare_or_export_modifier,
        nullptr);
}

bool check_grammar_top_level_elements_for_required_declare_modifier(Ast::SourceFile* file) {
    for (auto decl : file->statements->nodes)
        if ((Ast::is_declaration_node(decl) || decl->kind == Ast::KindVariableStatement)
            && check_grammar_top_level_element_for_required_declare_modifier(decl))
            return true;
    return false;
}

bool check_grammar_source_file(Ast::SourceFile* node) {
    return (node->flags & Ast::NodeFlagsAmbient)
        && check_grammar_top_level_elements_for_required_declare_modifier(node);
}

COLD bool check_grammar_statement_in_ambient_context(Ast::Node* node) {
    if (node->flags & Ast::NodeFlagsAmbient) {
        auto links = node_links.get(node);
        if (!links->has_reported_statement_in_ambient_context && Ast::is_function_like(node->parent)) {
            links->has_reported_statement_in_ambient_context = grammar_error_on_first_token(
                node, Diagnostics::An_implementation_cannot_be_declared_in_ambient_contexts, nullptr);
            return links->has_reported_statement_in_ambient_context;
        }
        if (node->parent->kind == Ast::KindBlock || node->parent->kind == Ast::KindModuleBlock
            || node->parent->kind == Ast::KindSourceFile) {
            if (auto links = node_links.get(node->parent); !links->has_reported_statement_in_ambient_context) {
                links->has_reported_statement_in_ambient_context = grammar_error_on_first_token(
                    node, Diagnostics::Statements_are_not_allowed_in_ambient_contexts, nullptr);
                return links->has_reported_statement_in_ambient_context;
            }
        }
    }
    return false;
}

bool check_grammar_big_int_literal(Ast::BigIntLiteral* node) {
    auto literal_type = Ast::is_literal_type_node(node->parent)
        || Ast::is_prefix_unary_expression(node->parent) && Ast::is_literal_type_node(node->parent->parent);
    return !literal_type && !(node->flags & Ast::NodeFlagsAmbient) && language_version < Core::ScriptTargetES2020
        && grammar_error_on_node(
            node->as_node(), Diagnostics::BigInt_literals_are_not_available_when_targeting_lower_than_ES2020, nullptr);
}

bool check_grammar_import_clause(Ast::ImportClause* node) {
    switch (node->phase_modifier) {
        case Ast::KindTypeKeyword:
            if (!(node->flags & Ast::NodeFlagsJSDoc) && node->name() && node->named_bindings) {
                return grammar_error_on_node(
                    node->as_node(),
                    Diagnostics::A_type_only_import_can_specify_a_default_import_or_named_bindings_but_not_both,
                    nullptr);
            }
            if (node->named_bindings && node->named_bindings->kind == Ast::KindNamedImports)
                return check_grammar_type_only_named_imports_or_exports(node->named_bindings);
            break;
        case Ast::KindDeferKeyword:
            if (node->name()) {
                return grammar_error_on_node(
                    node->as_node(), Diagnostics::Default_imports_are_not_allowed_in_a_deferred_import, nullptr);
            }
            if (!node->named_bindings) {
                return grammar_error_on_node(node->as_node(),
                                             Diagnostics::A_deferred_import_must_specify_a_namespace_binding, nullptr);
            }
            if (node->named_bindings->kind == Ast::KindNamedImports) {
                return grammar_error_on_node(node->as_node(),
                                             Diagnostics::Named_imports_are_not_allowed_in_a_deferred_import, nullptr);
            }
            if (Core::module_kind_supports_deferred_imports(module_kind)) break;
            return grammar_error_on_node(
                node->as_node(),
                Diagnostics::Deferred_imports_are_only_supported_when_the_module_flag_is_set_to_esnext_or_preserve,
                nullptr);
        case Ast::KindSourceKeyword: {
            if (node->named_bindings) {
                return grammar_error_on_node(
                    node->as_node(), Diagnostics::Named_and_namespace_imports_are_not_allowed_in_a_source_phase_import,
                    nullptr);
            }
            if (!node->name()) {
                return grammar_error_on_node(node->as_node(),
                                             Diagnostics::A_source_phase_import_must_specify_a_local_binding, nullptr);
            }
            if (Core::module_kind_supports_source_phase_imports(module_kind)) {
                auto module_specifier = get_module_specifier_from_node(node->parent);
                if (get_emit_syntax_for_module_specifier_expression(module_specifier) == Core::ModuleKindCommonJS) {
                    return grammar_error_on_node(
                        node->as_node(),
                        Diagnostics::
                            Source_phase_imports_are_not_allowed_on_statements_that_compile_to_CommonJS_require_calls,
                        nullptr);
                }
                break;
            }
            return grammar_error_on_node(
                node->as_node(),
                Diagnostics::
                    Source_phase_imports_are_only_supported_when_the_module_option_is_set_to_esnext_nodenext_or_preserve,
                nullptr);
        }
    }
    return false;
}

bool check_grammar_import_attribute_values(Ast::ImportAttributes* node) {
    bool has_error = false;
    for (auto attribute : node->attributes->nodes) {
        auto value = attribute->as_import_attribute()->value;
        if (Ast::is_string_literal(value)) continue;
        has_error = true;
        error(value, Diagnostics::Import_attribute_values_must_be_string_literal_expressions, nullptr);
    }
    return has_error;
}

bool check_grammar_type_only_named_imports_or_exports(Ast::Node* named_bindings) {
    auto specifier = Core::find<Ast::Node*>(named_bindings->elements(), [](Ast::Node* n) { return n->is_type_only(); });
    if (!specifier) return false;
    return grammar_error_on_first_token(
        specifier,
        Ast::is_import_specifier(specifier)
            ? Diagnostics::
                  The_type_modifier_cannot_be_used_on_a_named_import_when_import_type_is_used_on_its_import_statement
            : Diagnostics::
                  The_type_modifier_cannot_be_used_on_a_named_export_when_export_type_is_used_on_its_export_statement,
        nullptr);
}

bool check_grammar_import_call_expression(Ast::Node* node) {
    if (compiler_options->verbatim_module_syntax == Core::TSTrue && module_kind == Core::ModuleKindCommonJS)
        return grammar_error_on_node(node, get_verbatim_module_syntax_error_message(node), nullptr);
    if (Ast::is_import_source_meta_property(node->expression())) {
        if (!Core::module_kind_supports_source_phase_imports(module_kind))
            return grammar_error_on_node(
                node,
                Diagnostics::
                    Source_phase_imports_are_only_supported_when_the_module_option_is_set_to_esnext_nodenext_or_preserve,
                nullptr);
    } else if (Ast::is_import_defer_meta_property(node->expression())) {
        if (!Core::module_kind_supports_deferred_imports(module_kind))
            return grammar_error_on_node(
                node,
                Diagnostics::Deferred_imports_are_only_supported_when_the_module_flag_is_set_to_esnext_or_preserve,
                nullptr);
    } else if (module_kind == Core::ModuleKindES2015) {
        return grammar_error_on_node(
            node,
            Diagnostics::
                Dynamic_imports_are_only_supported_when_the_module_flag_is_set_to_es2020_es2022_esnext_commonjs_amd_system_umd_node16_node18_node20_or_nodenext,
            nullptr);
    }
    auto node_as_call = node->as_call_expression();
    if (Ast::is_source_phase_import_call(node) && node_as_call->question_dot_token)
        return grammar_error_on_node(node_as_call->question_dot_token,
                                     Diagnostics::Optional_chaining_cannot_be_used_with_import_source, nullptr);
    if (node_as_call->type_arguments) {
        return grammar_error_on_node(
            node,
            Diagnostics::
                This_use_of_import_is_invalid_import_calls_can_be_written_but_they_must_have_parentheses_and_cannot_have_type_arguments,
            nullptr);
    }
    auto node_arguments = node_as_call->arguments;
    auto argument_nodes = node_arguments->nodes;
    if (!(Core::ModuleKindNode16 <= module_kind && module_kind <= Core::ModuleKindNodeNext)
        && module_kind != Core::ModuleKindESNext && module_kind != Core::ModuleKindPreserve) {
        check_grammar_for_disallowed_trailing_comma(node_arguments, Diagnostics::Trailing_comma_not_allowed);
        if (len(argument_nodes) > 1) {
            return grammar_error_on_node(
                argument_nodes[1],
                Diagnostics::
                    Dynamic_imports_only_support_a_second_argument_when_the_module_option_is_set_to_esnext_node16_node18_node20_nodenext_or_preserve,
                nullptr);
        }
    }
    if (len(argument_nodes) == 0 || len(argument_nodes) > 2) {
        return grammar_error_on_node(
            node,
            Diagnostics::
                Dynamic_imports_can_only_accept_a_module_specifier_and_an_optional_set_of_attributes_as_arguments,
            nullptr);
    }
    auto spread_element = Core::find<Ast::Node*>(argument_nodes, Ast::is_spread_element);
    if (spread_element)
        return grammar_error_on_node(spread_element, Diagnostics::Argument_of_dynamic_import_cannot_be_spread_element,
                                     nullptr);
    return false;
}

bool check_grammar_import_attributes_type(Ast::TypeLiteralNode* attributes) {
    auto members = attributes->members;
    if (!members) return false;
    for (auto member : members->nodes) {
        if (member->kind != Ast::KindPropertySignature)
            return grammar_error_on_node(
                member, Diagnostics::An_import_attributes_type_may_only_contain_property_signatures, nullptr);
        auto property_signature = member->as_property_signature_declaration();
        if (auto modifiers = property_signature->Ast::NamedMemberBase::modifiers(); modifiers) {
            for (auto modifier : modifiers->nodes)
                if (modifier->kind == Ast::KindReadonlyKeyword)
                    return grammar_error_on_node(
                        modifier, Diagnostics::An_import_attributes_property_cannot_have_a_readonly_modifier, nullptr);
        }
        if (!property_signature->type)
            return grammar_error_on_node(member, Diagnostics::An_import_attributes_property_must_have_a_type_annotation,
                                         nullptr);
        if (property_signature->question_token())
            return grammar_error_on_node(member, Diagnostics::An_import_attributes_property_cannot_be_optional,
                                         nullptr);
        auto name = property_signature->name();
        if (!(Ast::is_string_literal_like(name) || Ast::is_identifier(name)))
            return grammar_error_on_node(
                name, Diagnostics::An_import_attributes_property_must_have_a_string_literal_or_identifier_name,
                nullptr);
        if (name->text() == "resolution-mode")
            return grammar_error_on_node(name, Diagnostics::X_0_is_not_a_valid_key_for_an_import_attributes_type,
                                         Args(name->text()));
        auto type_node = property_signature->type;
        if (!Ast::is_literal_type_node(type_node)
            || !Ast::is_string_literal(type_node->as_literal_type_node()->literal))
            return grammar_error_on_node(
                type_node, Diagnostics::An_import_attributes_property_must_have_a_string_literal_type_annotation,
                nullptr);
    }
    return false;
}
