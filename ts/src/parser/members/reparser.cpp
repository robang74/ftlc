// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

Ast::Node* finish_reparsed_node(Ast::Node* node, Ast::Node* location_node) {
    node->flags = context_flags | Ast::NodeFlagsReparsed;
    node->loc = location_node->loc;
    override_parent_in_immediate_children(node);
    return node;
}

void finish_mutated_node(Ast::Node* node) {
    override_parent_in_immediate_children(node);
    check_commonjs_module_indicator(node);
}

Ast::Node* add_transformed_reparse(Ast::Node* new_node, Ast::Node* old) {
    finish_reparsed_node(new_node, old);
    new_node->flags |= Ast::NodeFlagsReparserTransformedLiteral;
    return new_node;
}

Ast::Node* check_non_identifier_name(Ast::Node* name) {
    if (!name) return nullptr;
    if (Ast::is_identifier(name) && !Scanner::is_valid_identifier(name->as_identifier()->text)) {
        auto err_loc = name->loc;
        if (err_loc.len() == 0) err_loc = Core::new_text_range(name->loc.pos() - 1, name->loc.pos());
        parse_error_at_range(err_loc, Diagnostics::Identifier_expected, nullptr);
    }
    return name;
}

void reparse_tags(Ast::Node* parent, Slice<Ast::Node*> js_doc) {
    for (auto j : js_doc) {
        auto is_last = j == js_doc[len(js_doc) - 1];
        auto tags = j->as_jsdoc()->tags;
        if (!tags) continue;
        for (auto tag : tags->nodes) {
            reparse_unhosted(tag, parent, j);
            if (is_last) reparse_hosted(tag, parent, j);
        }
    }
}

void reparse_unhosted(Ast::Node* tag, Ast::Node* parent, Ast::Node* js_doc) {
    switch (tag->kind) {
        case Ast::KindJSDocTypedefTag:
        case Ast::KindJSDocCallbackTag: {
            auto type_expression = tag->type_expression();
            if (!type_expression) break;
            auto full_name = tag->name();
            auto is_namespace = full_name && Ast::is_module_declaration(full_name);
            Ast::ModifierList* modifiers = is_namespace ? create_export_modifier(tag) : nullptr;
            auto name = get_innermost_name_of_jsdoc_namespace(full_name);
            if (Ast::is_jsdoc_typedef_tag(tag)) check_non_identifier_name(name);
            name = factory.deep_clone_reparse(name);
            auto type_parameters = gather_type_parameters(js_doc, true);
            Ast::Node* t{};
            switch (type_expression->kind) {
                case Ast::KindJSDocTypeExpression: t = factory.deep_clone_reparse(type_expression->type()); break;
                case Ast::KindJSDocTypeLiteral: t = reparse_jsdoc_type_literal(type_expression); break;
                case Ast::KindJSDocSignature:
                    t = reparse_jsdoc_signature(type_expression, tag, js_doc, tag, nullptr);
                    break;
                default:
                    panic(Str("unexpected type of a typedef or callback tag: ")
                          + Ast::kind_string(type_expression->kind));
            }
            auto type_alias = factory.make_as<Ast::TypeAliasDeclaration>(Ast::KindJSTypeAliasDeclaration, modifiers,
                                                                         name, type_parameters, t);
            finish_reparsed_node(type_alias, tag);
            jsdoc_infos.push(JSDocInfo{.parent = type_alias, .js_docs = slice_of<Ast::Node*>(js_doc)});
            type_alias->flags |= Ast::NodeFlagsHasJSDoc;
            reparse_list.push(wrap_in_jsdoc_namespace(full_name, type_alias, false));
            break;
        }
        case Ast::KindJSDocImportTag: {
            auto import_tag = tag->as_jsdoc_import_tag();
            if (!import_tag->import_clause) break;
            auto import_clause = factory.deep_clone_reparse(import_tag->import_clause);
            import_clause->as_import_clause()->phase_modifier = Ast::KindTypeKeyword;
            Ast::ModifierList* import_modifiers = factory.deep_clone_reparse_modifiers(import_tag->modifiers());
            Ast::Node* module_specifier = factory.deep_clone_reparse(import_tag->module_specifier);
            Ast::Node* attributes = factory.deep_clone_reparse(import_tag->attributes);
            auto import_declaration = factory.make_as<Ast::ImportDeclaration>(
                Ast::KindJSImportDeclaration, import_modifiers, import_clause, module_specifier, attributes);
            finish_reparsed_node(import_declaration, tag);
            reparse_list.push(import_declaration);
            break;
        }
        case Ast::KindJSDocOverloadTag:
            if ((Ast::is_function_declaration(parent) || Ast::is_method_declaration(parent)
                 || Ast::is_constructor_declaration(parent))
                && !(parsing_contexts & (4096))) {
                reparse_list.push(reparse_jsdoc_signature(tag->as_jsdoc_overload_tag()->type_expression, parent, js_doc,
                                                          tag, parent->modifiers()));
            }
            break;
    }
}

Ast::Node* reparse_jsdoc_signature(Ast::Node* js_signature, Ast::Node* fun, Ast::Node* js_doc, Ast::Node* tag,
                                   Ast::ModifierList* modifiers) {
    Ast::Node* signature{};
    auto cloned_modifiers = factory.deep_clone_reparse_modifiers(modifiers);
    switch (fun->kind) {
        case Ast::KindFunctionDeclaration:
            signature = factory.make<Ast::FunctionDeclaration>(
                cloned_modifiers, nullptr, factory.deep_clone_reparse(check_non_identifier_name(fun->name())), nullptr,
                nullptr, nullptr, nullptr, nullptr);
            break;
        case Ast::KindMethodDeclaration:
            signature = factory.make<Ast::MethodDeclaration>(
                cloned_modifiers, nullptr, factory.deep_clone_reparse(check_non_identifier_name(fun->name())), nullptr,
                nullptr, nullptr, nullptr, nullptr, nullptr);
            break;
        case Ast::KindConstructor:
            signature = factory.make<Ast::ConstructorDeclaration>(cloned_modifiers, nullptr, nullptr, nullptr, nullptr,
                                                                  nullptr);
            break;
        case Ast::KindJSDocCallbackTag:
            signature = factory.make<Ast::FunctionTypeNode>(nullptr, nullptr, factory.new_token(Ast::KindAnyKeyword));
            break;
        default: panic(Str("Unexpected kind ") + Ast::kind_string(fun->kind));
    }
    if (tag->kind != Ast::KindJSDocCallbackTag)
        signature->function_like_data()->type_parameters = gather_type_parameters(js_doc, false);
    auto parameters = node_slice_arena.new_slice(0);
    for (auto [pi, param] : enumerate(js_signature->as_jsdoc_signature()->parameters->nodes)) {
        Ast::Node* parameter{};
        if (param->kind == Ast::KindJSDocThisTag) {
            auto this_tag = param->as_jsdoc_this_tag();
            auto this_ident = finish_reparsed_node(factory.new_identifier("this"), this_tag);
            parameter =
                factory.make<Ast::ParameterDeclaration>(nullptr, nullptr, this_ident, nullptr, nullptr, nullptr);
            if (this_tag->type_expression)
                parameter->as_parameter_declaration()->type =
                    factory.deep_clone_reparse(this_tag->type_expression->type());
        } else if (param->kind == Ast::KindJSDocParameterTag || param->kind == Ast::KindJSDocPropertyTag) {
            auto jsparam = param->as_jsdoc_parameter_or_property_tag();
            if (Ast::is_qualified_name(jsparam->name())) continue;
            Ast::Node* dot_dot_dot_token{};
            Ast::Node* param_type{};
            if (jsparam->type_expression) {
                if (jsparam->type_expression->type()->kind == Ast::KindJSDocVariadicType) {
                    dot_dot_dot_token = finish_reparsed_node(factory.new_token(Ast::KindDotDotDotToken), jsparam);
                    auto variadic_type = jsparam->type_expression->type()->as_jsdoc_variadic_type();
                    param_type = reparse_jsdoc_type_literal(variadic_type->type);
                } else {
                    param_type = reparse_jsdoc_type_literal(jsparam->type_expression->type());
                }
            }
            auto name = jsparam->name();
            if (Ast::is_identifier(name) && !Scanner::is_valid_identifier(name->as_identifier()->text)) {
                auto result = Strings::Builder{};
                for (auto [i, ch] : Runes(name->as_identifier()->text))
                    result.write_rune(
                        (i == 0 ? Scanner::is_identifier_start(ch) : Scanner::is_identifier_part(ch)) ? ch : '_');
                if (result.len() == 0) {
                    result.write_rune('_');
                    result.write_string(Strconv::itoa(pi));
                }
                name = add_transformed_reparse(factory.new_identifier(result.string()), name);
            } else {
                name = factory.deep_clone_reparse(name);
            }
            parameter = factory.make<Ast::ParameterDeclaration>(
                nullptr, dot_dot_dot_token, name, make_question_if_optional(jsparam), param_type, nullptr);
        }
        finish_reparsed_node(parameter, param);
        parameters.push(parameter);
        reparse_jsdoc_comment(parameter, param);
    }
    signature->function_like_data()->parameters =
        new_node_list(js_signature->as_jsdoc_signature()->parameters->loc, parameters);
    if (auto return_tag = js_signature->as_jsdoc_signature()->type; return_tag && return_tag->type_expression())
        signature->function_like_data()->type = factory.deep_clone_reparse(return_tag->type_expression()->type());
    auto loc = js_signature;
    if (tag->kind == Ast::KindJSDocOverloadTag) loc = tag->tag_name();
    finish_reparsed_node(signature, loc);
    return signature;
}

Ast::Node* reparse_jsdoc_type_literal(Ast::Node* t) {
    if (!t) return nullptr;
    if (t->kind == Ast::KindJSDocTypeLiteral) {
        auto jstypeliteral = t->as_jsdoc_type_literal();
        auto is_array_type = jstypeliteral->is_array_type;
        auto properties = node_slice_arena.new_slice(0);
        for (auto prop : jstypeliteral->jsdoc_property_tags) {
            if (prop->kind != Ast::KindJSDocPropertyTag && prop->kind != Ast::KindJSDocParameterTag) continue;
            auto jsprop = prop->as_jsdoc_parameter_or_property_tag();
            auto name = prop->name();
            if (name->kind == Ast::KindQualifiedName) name = name->as_qualified_name()->right;
            if (Ast::is_identifier(name) && !Scanner::is_valid_identifier(name->as_identifier()->text))
                name = add_transformed_reparse(
                    factory.new_string_literal(name->as_identifier()->text, Ast::TokenFlagsNone), name);
            else name = factory.deep_clone_reparse(name);
            auto property = factory.make<Ast::PropertySignatureDeclaration>(
                nullptr, name, make_question_if_optional(jsprop), nullptr, nullptr);
            if (jsprop->type_expression)
                property->as_property_signature_declaration()->type =
                    reparse_jsdoc_type_literal(jsprop->type_expression->type());
            finish_reparsed_node(property, prop);
            properties.push(property);
            reparse_jsdoc_comment(property, prop);
        }
        t = factory.make<Ast::TypeLiteralNode>(new_node_list(jstypeliteral->loc, properties));
        if (is_array_type) {
            finish_reparsed_node(t, jstypeliteral->as_node());
            t = factory.make<Ast::ArrayTypeNode>(t);
        }
        finish_reparsed_node(t, jstypeliteral->as_node());
        return t;
    }
    return factory.deep_clone_reparse(t);
}

void reparse_jsdoc_comment(Ast::Node* node, Ast::Node* tag) {
    if (auto comment = tag->comment_list(); comment) {
        auto new_comment = factory.new_node_list(Core::map<Ast::Node*, Ast::Node*>(
            comment->nodes, [=](Ast::Node* a0) -> Ast::Node* { return factory.deep_clone_reparse(a0); }));
        new_comment->loc = comment->loc;
        auto prop_jsdoc = factory.make<Ast::JSDoc>(new_comment, nullptr);
        finish_reparsed_node(prop_jsdoc, tag);
        prop_jsdoc->parent = node;
        jsdoc_infos.push(JSDocInfo{.parent = node, .js_docs = slice_of<Ast::Node*>(prop_jsdoc)});
        node->flags |= Ast::NodeFlagsHasJSDoc;
    }
}

Ast::NodeList* gather_type_parameters(Ast::Node* j, bool typedef_or_callback) {
    Slice<Ast::Node*> type_parameters{};
    int pos = -1;
    int end_pos = -1;
    bool first_template = true;
    for (auto tag : j->as_jsdoc()->tags->nodes) {
        if (!typedef_or_callback && (Ast::is_jsdoc_typedef_tag(tag) || Ast::is_jsdoc_callback_tag(tag))) return nullptr;
        if (!Ast::is_jsdoc_template_tag(tag)) continue;
        if (first_template) {
            pos = tag->pos();
            first_template = false;
        }
        end_pos = tag->end();
        auto constraint = tag->as_jsdoc_template_tag()->constraint;
        bool first_type_parameter = true;
        for (auto tp : tag->type_parameters()) {
            Ast::Node* reparse{};
            if (constraint && first_type_parameter) {
                Ast::ModifierList* modifiers = factory.deep_clone_reparse_modifiers(tp->modifiers());
                Ast::Node* name = factory.deep_clone_reparse(check_non_identifier_name(tp->name()));
                Ast::Node* type = factory.deep_clone_reparse(constraint->type());
                Ast::Node* default_type = factory.deep_clone_reparse(tp->as_type_parameter_declaration()->default_type);
                reparse = factory.make<Ast::TypeParameterDeclaration>(modifiers, name, type, nullptr, default_type);
                finish_reparsed_node(reparse, tp);
            } else {
                reparse = factory.deep_clone_reparse(tp);
            }
            if (type_parameters == nullptr) type_parameters = node_slice_arena.new_slice(0);
            type_parameters.push(reparse);
            first_type_parameter = false;
        }
    }
    if (len(type_parameters) == 0) return nullptr;
    else return new_node_list(Core::new_text_range(pos, end_pos), type_parameters);
}

void reparse_hosted(Ast::Node* tag, Ast::Node* parent, Ast::Node* js_doc) {
    switch (tag->kind) {
        case Ast::KindJSDocTypeTag: {
            switch (parent->kind) {
                case Ast::KindVariableStatement:
                    if (parent->as_variable_statement()->declaration_list) {
                        for (auto declaration : parent->as_variable_statement()
                                                    ->declaration_list->as_variable_declaration_list()
                                                    ->declarations->nodes) {
                            if (!declaration->type() && tag->type_expression()) {
                                declaration->as_mutable()->set_type(
                                    factory.deep_clone_reparse(tag->type_expression()->type()));
                                finish_mutated_node(declaration);
                                return;
                            }
                        }
                    }
                    break;
                case Ast::KindVariableDeclaration:
                case Ast::KindExportAssignment:
                case Ast::KindPropertyDeclaration:
                case Ast::KindPropertyAssignment:
                case Ast::KindShorthandPropertyAssignment:
                case Ast::KindGetAccessor:
                    if (!parent->type() && tag->type_expression()) {
                        parent->as_mutable()->set_type(factory.deep_clone_reparse(tag->type_expression()->type()));
                        finish_mutated_node(parent);
                        return;
                    }
                    break;
                case Ast::KindParameter:
                    if (!parent->type() && tag->type_expression()) {
                        parent->as_mutable()->set_type(reparse_jsdoc_type_literal(tag->type_expression()->type()));
                        finish_mutated_node(parent);
                        return;
                    }
                    break;
                case Ast::KindExpressionStatement: {
                    if (parent->expression()->kind == Ast::KindBinaryExpression) {
                        auto bin = parent->expression()->as_binary_expression();
                        if (auto kind = Ast::get_assignment_declaration_kind(bin->as_node());
                            kind != Ast::JSDeclarationKindNone && tag->type_expression()) {
                            bin->as_mutable()->set_type(factory.deep_clone_reparse(tag->type_expression()->type()));
                            finish_mutated_node(bin->as_node());
                            return;
                        }
                    }
                    break;
                }
                case Ast::KindReturnStatement:
                case Ast::KindParenthesizedExpression:
                    if (parent->expression() && tag->type_expression()) {
                        parent->as_mutable()->set_expression(make_new_cast(
                            factory.deep_clone_reparse(tag->type_expression()->type()), parent->expression(), true));
                        finish_mutated_node(parent);
                        return;
                    }
                    break;
            }
            if (auto fun = get_function_like_host(parent); fun) {
                auto no_typed_params =
                    Core::every(fun->parameters(), [&](Ast::Node* param) { return param->type() == nullptr; });
                if (!fun->type_parameter_list() && !fun->type() && no_typed_params && tag->type_expression()) {
                    fun->function_like_data()->full_signature =
                        factory.deep_clone_reparse(tag->type_expression()->type());
                    finish_mutated_node(fun);
                }
            }
            break;
        }
        case Ast::KindJSDocSatisfiesTag: {
            switch (parent->kind) {
                case Ast::KindVariableStatement:
                    if (parent->as_variable_statement()->declaration_list) {
                        for (auto declaration : parent->as_variable_statement()
                                                    ->declaration_list->as_variable_declaration_list()
                                                    ->declarations->nodes) {
                            if (declaration->initializer() && tag->type_expression()) {
                                declaration->as_mutable()->set_initializer(
                                    make_new_cast(factory.deep_clone_reparse(tag->type_expression()->type()),
                                                  declaration->initializer(), false));
                                finish_mutated_node(declaration);
                                break;
                            }
                        }
                    }
                    break;
                case Ast::KindVariableDeclaration:
                case Ast::KindPropertyDeclaration:
                case Ast::KindPropertyAssignment:
                    if (parent->initializer() && tag->type_expression()) {
                        parent->as_mutable()->set_initializer(make_new_cast(
                            factory.deep_clone_reparse(tag->type_expression()->type()), parent->initializer(), false));
                        finish_mutated_node(parent);
                    }
                    break;
                case Ast::KindShorthandPropertyAssignment: {
                    auto shorthand = parent->as_shorthand_property_assignment();
                    if (shorthand->object_assignment_initializer && tag->as_jsdoc_satisfies_tag()->type_expression) {
                        shorthand->object_assignment_initializer = make_new_cast(
                            factory.deep_clone_reparse(tag->as_jsdoc_satisfies_tag()->type_expression->type()),
                            shorthand->object_assignment_initializer, false);
                        finish_mutated_node(parent);
                    }
                    break;
                }
                case Ast::KindReturnStatement:
                case Ast::KindParenthesizedExpression:
                case Ast::KindExportAssignment:
                    if (parent->expression() && tag->type_expression()) {
                        parent->as_mutable()->set_expression(make_new_cast(
                            factory.deep_clone_reparse(tag->type_expression()->type()), parent->expression(), false));
                        finish_mutated_node(parent);
                    }
                    break;
                case Ast::KindExpressionStatement: {
                    if (parent->expression()->kind == Ast::KindBinaryExpression) {
                        auto bin = parent->expression()->as_binary_expression();
                        if (auto kind = Ast::get_assignment_declaration_kind(bin->as_node());
                            kind != Ast::JSDeclarationKindNone && tag->type_expression()) {
                            bin->right = make_new_cast(factory.deep_clone_reparse(tag->type_expression()->type()),
                                                       bin->right, false);
                            finish_mutated_node(bin->as_node());
                        }
                    }
                    break;
                }
            }
            break;
        }
        case Ast::KindJSDocTemplateTag: {
            if (auto fun = get_function_like_host(parent); fun) {
                if (fun->type_parameters() == nullptr && !fun->function_like_data()->full_signature) {
                    fun->function_like_data()->type_parameters = gather_type_parameters(js_doc, false);
                    finish_mutated_node(fun);
                }
            } else if (auto class_ = get_class_like_data(parent); class_ && !class_->type_parameters) {
                class_->type_parameters = gather_type_parameters(js_doc, false);
                finish_mutated_node(parent);
            }
            break;
        }
        case Ast::KindJSDocParameterTag: {
            if (auto fun = get_function_like_host(parent); fun && !fun->function_like_data()->full_signature) {
                auto parameter_tag = tag->as_jsdoc_parameter_or_property_tag();
                if (auto [param, ok] = find_matching_parameter(fun, parameter_tag, js_doc); ok) {
                    if (!param->type && parameter_tag->type_expression)
                        param->as_parameter_declaration()->type =
                            reparse_jsdoc_type_literal(parameter_tag->type_expression->type());
                    if (!param->question_token) {
                        if (auto question = make_question_if_optional(parameter_tag); question)
                            param->question_token = question;
                    }
                    finish_mutated_node(param->as_node());
                }
            }
            break;
        }
        case Ast::KindJSDocThisTag: {
            if (auto fun = get_function_like_host(parent); fun) {
                auto params = fun->parameters();
                if (len(params) == 0
                    || params[0]->name()->kind != Ast::KindThisKeyword && !Ast::is_this_identifier(params[0]->name())) {
                    auto this_param = factory.make<Ast::ParameterDeclaration>(
                        nullptr, nullptr, factory.new_identifier("this"), nullptr, nullptr, nullptr);
                    if (tag->as_jsdoc_this_tag()->type_expression)
                        this_param->as_parameter_declaration()->type =
                            factory.deep_clone_reparse(tag->as_jsdoc_this_tag()->type_expression->type());
                    finish_reparsed_node(this_param, tag->tag_name());
                    auto new_params = node_slice_arena.new_slice(len(params) + 1).to(0);
                    new_params.push(this_param);
                    new_params.push_all(params);
                    fun->function_like_data()->parameters = new_node_list(fun->parameter_list()->loc, new_params);
                    finish_mutated_node(fun);
                }
            }
            break;
        }
        case Ast::KindJSDocReturnTag:
            if (auto fun = get_function_like_host(parent); fun && !fun->function_like_data()->full_signature) {
                if (!fun->type() && tag->type_expression()) {
                    fun->function_like_data()->type = factory.deep_clone_reparse(tag->type_expression()->type());
                    finish_mutated_node(fun);
                }
            }
            break;
        case Ast::KindJSDocReadonlyTag:
        case Ast::KindJSDocPrivateTag:
        case Ast::KindJSDocPublicTag:
        case Ast::KindJSDocProtectedTag:
        case Ast::KindJSDocOverrideTag: {
            if (parent->kind == Ast::KindExpressionStatement) parent = parent->expression();
            switch (parent->kind) {
                case Ast::KindMethodDeclaration:
                case Ast::KindGetAccessor:
                case Ast::KindSetAccessor:
                    if (parsing_contexts & (4096)) return;
                    [[fallthrough]];
                case Ast::KindPropertyDeclaration:
                case Ast::KindConstructor:
                case Ast::KindBinaryExpression: {
                    Ast::Kind keyword{};
                    switch (tag->kind) {
                        case Ast::KindJSDocReadonlyTag: keyword = Ast::KindReadonlyKeyword; break;
                        case Ast::KindJSDocPrivateTag: keyword = Ast::KindPrivateKeyword; break;
                        case Ast::KindJSDocPublicTag: keyword = Ast::KindPublicKeyword; break;
                        case Ast::KindJSDocProtectedTag: keyword = Ast::KindProtectedKeyword; break;
                        case Ast::KindJSDocOverrideTag: keyword = Ast::KindOverrideKeyword; break;
                    }
                    auto modifier = finish_reparsed_node(factory.new_token(keyword), tag);
                    auto nodes = append(parent->modifier_nodes(), modifier);
                    auto loc = parent->modifiers() ? parent->modifiers()->loc : tag->loc;
                    parent->as_mutable()->set_modifiers(new_modifier_list(loc, nodes));
                    finish_mutated_node(parent);
                    break;
                }
            }
            break;
        }
        case Ast::KindJSDocImplementsTag: {
            if (auto class_ = get_class_like_data(parent); class_) {
                auto implements_tag = tag->as_jsdoc_implements_tag();
                if (class_->heritage_clauses) {
                    auto implements_clause =
                        Core::find<Ast::Node*>(class_->heritage_clauses->nodes, [&](Ast::Node* node) {
                            return node->as_heritage_clause()->token == Ast::KindImplementsKeyword;
                        });
                    if (implements_clause) {
                        implements_clause->as_heritage_clause()->types->nodes.push(
                            factory.deep_clone_reparse(implements_tag->class_name));
                        finish_mutated_node(implements_clause);
                        return;
                    }
                }
                auto types_list =
                    new_node_list(implements_tag->class_name->loc,
                                  node_slice_arena.new_slice1(factory.deep_clone_reparse(implements_tag->class_name)));
                auto heritage_clause = factory.make<Ast::HeritageClause>(Ast::KindImplementsKeyword, types_list);
                finish_reparsed_node(heritage_clause, implements_tag->class_name);
                if (!class_->heritage_clauses) {
                    auto heritage_clauses =
                        new_node_list(implements_tag->class_name->loc, node_slice_arena.new_slice1(heritage_clause));
                    class_->heritage_clauses = heritage_clauses;
                } else {
                    class_->heritage_clauses->nodes.push(heritage_clause);
                }
                finish_mutated_node(parent);
            }
            break;
        }
        case Ast::KindJSDocAugmentsTag: {
            if (auto class_ = get_class_like_data(parent); class_ && class_->heritage_clauses) {
                auto extends_clause = Core::find<Ast::Node*>(class_->heritage_clauses->nodes, [&](Ast::Node* node) {
                    return node->as_heritage_clause()->token == Ast::KindExtendsKeyword;
                });
                if (extends_clause && len(extends_clause->as_heritage_clause()->types->nodes) == 1) {
                    auto target =
                        extends_clause->as_heritage_clause()->types->nodes[0]->as_expression_with_type_arguments();
                    auto source = tag->class_name()->as_type_reference_node();
                    if (!target->type_arguments && source->Ast::NodeWithTypeArgumentsBase::type_arguments
                        && target->expression->kind != Ast::KindNullKeyword
                        && (!Ast::is_entity_name_expression(target->expression)
                            || is_same_entity_name(target->expression, source->type_name))) {
                        set_reparsed_type_arguments(target, source->Ast::NodeWithTypeArgumentsBase::type_arguments);
                    }
                }
            }
            break;
        }
    }
}

void set_reparsed_type_arguments(Ast::ExpressionWithTypeArguments* target, Ast::NodeList* source) {
    auto type_arguments = node_slice_arena.new_slice(len(source->nodes));
    for (auto [i, type_argument] : enumerate(source->nodes))
        type_arguments[i] = factory.deep_clone_reparse(type_argument);
    target->type_arguments = new_node_list(source->loc, type_arguments);
    finish_mutated_node(target->as_node());
}

Ast::Node* make_question_if_optional(Ast::JSDocParameterOrPropertyTag* parameter) {
    if (parameter->is_bracketed
        || parameter->type_expression && parameter->type_expression->type()->kind == Ast::KindJSDocOptionalType)
        return finish_reparsed_node(factory.new_token(Ast::KindQuestionToken), parameter);
    return nullptr;
}

Ast::Node* make_new_cast(Ast::Node* t, Ast::Node* e, bool is_assertion) {
    auto cast = is_assertion ? factory.make<Ast::AsExpression>(e, t) : factory.make<Ast::SatisfiesExpression>(e, t);
    return finish_node_with_end(cast, e->pos(), e->end());
}

Ast::ModifierList* create_export_modifier(Ast::Node* location_node) {
    auto export_modifier = finish_reparsed_node(factory.new_token(Ast::KindExportKeyword), location_node);
    return new_modifier_list(location_node->loc, node_slice_arena.new_slice1(export_modifier));
}

Ast::Node* get_innermost_name_of_jsdoc_namespace(Ast::Node* full_name) {
    if (!full_name) return nullptr;
    while (full_name->kind == Ast::KindModuleDeclaration) {
        auto body = full_name->as_module_declaration()->Ast::BodyBase::body;
        if (!body) return full_name->name();
        full_name = body;
    }
    return full_name;
}

Ast::Node* wrap_in_jsdoc_namespace(Ast::Node* full_name, Ast::Node* statement, bool nested) {
    if (!full_name || !Ast::is_module_declaration(full_name)) return statement;
    auto wrapped = wrap_in_jsdoc_namespace(full_name->body(), statement, true);
    auto block = factory.make<Ast::ModuleBlock>(new_node_list(full_name->loc, node_slice_arena.new_slice1(wrapped)));
    finish_reparsed_node(block, full_name);
    Ast::ModifierList* modifiers = nested ? create_export_modifier(full_name) : nullptr;
    auto result = factory.make<Ast::ModuleDeclaration>(modifiers, Ast::KindNamespaceKeyword,
                                                       factory.deep_clone_reparse(full_name->name()), nullptr, block);
    finish_reparsed_node(result, full_name);
    return result;
}
