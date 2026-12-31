// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Binder {
void bind_source_file(Ast::SourceFile* file) {
    if (!file->is_bound()) bind_now(file);
}

Str get_symbol_name_for_private_identifier(Ast::Symbol* containing_class_symbol, Str description) {
    return Ast::internal_symbol_name_prefix + "#" + Strconv::itoa(int(Ast::get_symbol_id(containing_class_symbol)))
        + "@" + description;
}

void set_flow_node_referenced(Ast::FlowNode* flow) {
    if (!(flow->flags & Ast::FlowFlagsReferenced)) flow->flags |= Ast::FlowFlagsReferenced;
    else flow->flags |= Ast::FlowFlagsShared;
}

static constexpr auto can_be_container = [] {
    Array<bool, 354> r{};
    for (auto k : {Ast::KindClassExpression,
                   Ast::KindClassDeclaration,
                   Ast::KindEnumDeclaration,
                   Ast::KindObjectLiteralExpression,
                   Ast::KindTypeLiteral,
                   Ast::KindJsxAttributes,
                   Ast::KindInterfaceDeclaration,
                   Ast::KindModuleDeclaration,
                   Ast::KindTypeAliasDeclaration,
                   Ast::KindJSTypeAliasDeclaration,
                   Ast::KindMappedType,
                   Ast::KindIndexSignature,
                   Ast::KindSourceFile,
                   Ast::KindGetAccessor,
                   Ast::KindSetAccessor,
                   Ast::KindMethodDeclaration,
                   Ast::KindConstructor,
                   Ast::KindFunctionDeclaration,
                   Ast::KindClassStaticBlockDeclaration,
                   Ast::KindMethodSignature,
                   Ast::KindCallSignature,
                   Ast::KindFunctionType,
                   Ast::KindConstructSignature,
                   Ast::KindConstructorType,
                   Ast::KindFunctionExpression,
                   Ast::KindArrowFunction,
                   Ast::KindModuleBlock,
                   Ast::KindPropertyDeclaration,
                   Ast::KindCatchClause,
                   Ast::KindForStatement,
                   Ast::KindForInStatement,
                   Ast::KindForOfStatement,
                   Ast::KindCaseBlock,
                   Ast::KindBlock})
        r[k] = true;
    return r;
}();

Ast::Node* get_parent_of_property_assignment(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindBinaryExpression: return node->as_binary_expression()->left->expression();
        case Ast::KindCallExpression: return node->arguments()[0];
    }
    panic(Str("Unhandled case in getParentOfPropertyAssignment"));
}

Ast::Symbol* get_initializer_symbol(Ast::Symbol* symbol) {
    if (!symbol || !symbol->value_declaration()) return nullptr;
    auto declaration = symbol->value_declaration();
    if (Ast::is_function_declaration(declaration)
        || Ast::is_in_js_file(declaration) && Ast::is_class_declaration(declaration)) {
        return symbol;
    } else if (Ast::is_variable_declaration(declaration)
               && ((declaration->parent->flags & Ast::NodeFlagsConst) || Ast::is_in_js_file(declaration))) {
        auto initializer = declaration->initializer();
        if (Ast::is_expando_initializer(declaration, initializer)) return initializer->symbol();
    } else if (Ast::is_binary_expression(declaration) && Ast::is_in_js_file(declaration)) {
        auto initializer = declaration->as_binary_expression()->right;
        if (Ast::is_expando_initializer(declaration, initializer)) return initializer->symbol();
    }
    return nullptr;
}

bool is_use_strict_prologue_directive(Ast::SourceFile* source_file, Ast::Node* node) {
    auto node_text = Scanner::get_source_text_of_node_from_source_file(source_file, node->expression(), false);
    return node_text == "\"use strict\"" || node_text == "'use strict'";
}

Ast::Node* find_use_strict_prologue(Ast::SourceFile* source_file, Slice<Ast::Node*> statements) {
    for (auto statement : statements) {
        if (Ast::is_prologue_directive(statement)) {
            if (is_use_strict_prologue_directive(source_file, statement)) return statement;
        } else {
            return nullptr;
        }
    }
    return nullptr;
}

bool is_eval_or_arguments_identifier(Ast::Node* node) {
    if (Ast::is_identifier(node)) {
        auto text = node->text();
        return text == "eval" || text == "arguments";
    }
    return false;
}

bool is_logical_assignment_expression(Ast::Node* node) {
    return Ast::is_logical_or_coalescing_assignment_expression(Ast::skip_parentheses(node));
}

void set_flow_node(Ast::Node* node, Ast::FlowNode* flow_node) {
    if (auto data = node->flow_node_data()) data->flow_node = flow_node;
}

void set_return_flow_node(Ast::Node* node, Ast::FlowNode* return_flow_node) {
    switch (node->kind) {
        case Ast::KindConstructor: node->as_constructor_declaration()->return_flow_node = return_flow_node; break;
        case Ast::KindFunctionDeclaration: node->as_function_declaration()->return_flow_node = return_flow_node; break;
        case Ast::KindFunctionExpression: node->as_function_expression()->return_flow_node = return_flow_node; break;
        case Ast::KindClassStaticBlockDeclaration:
            node->as_class_static_block_declaration()->return_flow_node = return_flow_node;
            break;
    }
}

bool is_generator_function_expression(Ast::Node* node) {
    return Ast::is_function_expression(node) && node->as_function_expression()->asterisk_token;
}

INLINE void set_value_declaration(Ast::Symbol* symbol, Ast::Node* node) {
    auto value_declaration = symbol->known_value_declaration();
    if (!value_declaration || is_assignment_declaration(value_declaration) && !is_assignment_declaration(node)
        || value_declaration->kind != node->kind && is_effective_module_declaration(value_declaration)) {
        symbol->set_value_declaration(node);
    }
}

ContainerFlags get_container_flags(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindClassExpression:
        case Ast::KindClassDeclaration:
        case Ast::KindEnumDeclaration:
        case Ast::KindObjectLiteralExpression:
        case Ast::KindTypeLiteral:
        case Ast::KindJsxAttributes: return ContainerFlagsIsContainer;
        case Ast::KindInterfaceDeclaration: return ContainerFlagsIsContainer | ContainerFlagsIsInterface;
        case Ast::KindModuleDeclaration:
        case Ast::KindTypeAliasDeclaration:
        case Ast::KindJSTypeAliasDeclaration:
        case Ast::KindMappedType:
        case Ast::KindIndexSignature: return ContainerFlagsIsContainer;
        case Ast::KindSourceFile: return (ContainerFlagsIsContainer | ContainerFlagsIsControlFlowContainer);
        case Ast::KindGetAccessor:
        case Ast::KindSetAccessor:
        case Ast::KindMethodDeclaration:
            if (Ast::is_object_literal_or_class_expression_method_or_accessor(node)) {
                return (ContainerFlagsIsContainer | ContainerFlagsIsControlFlowContainer) | ContainerFlagsIsFunctionLike
                    | ContainerFlagsIsObjectLiteralOrClassExpressionMethodOrAccessor | ContainerFlagsIsThisContainer;
            }
            [[fallthrough]];
        case Ast::KindConstructor:
        case Ast::KindFunctionDeclaration:
        case Ast::KindClassStaticBlockDeclaration:
            return (ContainerFlagsIsContainer | ContainerFlagsIsControlFlowContainer) | ContainerFlagsIsFunctionLike
                | ContainerFlagsIsThisContainer;
        case Ast::KindMethodSignature:
        case Ast::KindCallSignature:
        case Ast::KindFunctionType:
        case Ast::KindConstructSignature:
        case Ast::KindConstructorType:
            return (ContainerFlagsIsContainer | ContainerFlagsIsControlFlowContainer) | ContainerFlagsIsFunctionLike
                | ContainerFlagsPropagatesThisKeyword;
        case Ast::KindFunctionExpression:
            return (ContainerFlagsIsContainer | ContainerFlagsIsControlFlowContainer) | ContainerFlagsIsFunctionLike
                | ContainerFlagsIsFunctionExpression | ContainerFlagsIsThisContainer;
        case Ast::KindArrowFunction:
            return (ContainerFlagsIsContainer | ContainerFlagsIsControlFlowContainer) | ContainerFlagsIsFunctionLike
                | ContainerFlagsIsFunctionExpression | ContainerFlagsPropagatesThisKeyword;
        case Ast::KindModuleBlock: return ContainerFlagsIsControlFlowContainer;
        case Ast::KindPropertyDeclaration:
            if (node->initializer()) return ContainerFlagsIsControlFlowContainer | ContainerFlagsIsThisContainer;
            else return ContainerFlagsNone;
        case Ast::KindCatchClause:
        case Ast::KindForStatement:
        case Ast::KindForInStatement:
        case Ast::KindForOfStatement:
        case Ast::KindCaseBlock: return ContainerFlagsIsBlockScopedContainer;
        case Ast::KindBlock:
            if (Ast::is_function_like(node->parent) || Ast::is_class_static_block_declaration(node->parent))
                return ContainerFlagsNone;
            else return ContainerFlagsIsBlockScopedContainer;
    }
    return ContainerFlagsNone;
}

bool is_narrowing_expression(Ast::Node* expr) {
    switch (expr->kind) {
        case Ast::KindIdentifier:
        case Ast::KindThisKeyword: return true;
        case Ast::KindPropertyAccessExpression:
        case Ast::KindElementAccessExpression: return contains_narrowable_reference(expr);
        case Ast::KindCallExpression: return has_narrowable_argument(expr);
        case Ast::KindParenthesizedExpression:
        case Ast::KindNonNullExpression:
        case Ast::KindTypeOfExpression: return is_narrowing_expression(expr->expression());
        case Ast::KindBinaryExpression: return is_narrowing_binary_expression(expr->as_binary_expression());
        case Ast::KindPrefixUnaryExpression:
            return expr->as_prefix_unary_expression()->operator_ == Ast::KindExclamationToken
                && is_narrowing_expression(expr->as_prefix_unary_expression()->operand);
    }
    return false;
}

bool contains_narrowable_reference(Ast::Node* expr) {
    if (is_narrowable_reference(expr)) return true;
    if (expr->flags & Ast::NodeFlagsOptionalChain) {
        if (is_any<Ast::KindPropertyAccessExpression, Ast::KindElementAccessExpression, Ast::KindCallExpression,
                   Ast::KindNonNullExpression>(expr->kind))
            return contains_narrowable_reference(expr->expression());
    }
    return false;
}

bool is_narrowable_reference(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindIdentifier:
        case Ast::KindThisKeyword:
        case Ast::KindSuperKeyword:
        case Ast::KindMetaProperty: return true;
        case Ast::KindPropertyAccessExpression:
        case Ast::KindParenthesizedExpression:
        case Ast::KindNonNullExpression: return is_narrowable_reference(node->expression());
        case Ast::KindElementAccessExpression: {
            auto expr = node->as_element_access_expression();
            return Ast::is_string_or_numeric_literal_like(expr->argument_expression)
                || Ast::is_entity_name_expression(expr->argument_expression)
                && is_narrowable_reference(expr->expression);
        }
        case Ast::KindBinaryExpression: {
            auto expr = node->as_binary_expression();
            return expr->operator_token->kind == Ast::KindCommaToken && is_narrowable_reference(expr->right)
                || Ast::is_assignment_operator(expr->operator_token->kind)
                && Ast::is_left_hand_side_expression(expr->left);
        }
    }
    return false;
}

bool has_narrowable_argument(Ast::Node* expr) {
    auto call = expr->as_call_expression();
    for (auto argument : call->arguments->nodes)
        if (contains_narrowable_reference(argument)) return true;
    if (Ast::is_property_access_expression(call->expression)) {
        if (contains_narrowable_reference(call->expression->expression())) return true;
    }
    return false;
}

bool is_narrowing_binary_expression(Ast::BinaryExpression* expr) {
    switch (expr->operator_token->kind) {
        case Ast::KindEqualsToken:
        case Ast::KindBarBarEqualsToken:
        case Ast::KindAmpersandAmpersandEqualsToken:
        case Ast::KindQuestionQuestionEqualsToken: return contains_narrowable_reference(expr->left);
        case Ast::KindEqualsEqualsToken:
        case Ast::KindExclamationEqualsToken:
        case Ast::KindEqualsEqualsEqualsToken:
        case Ast::KindExclamationEqualsEqualsToken: {
            auto left = Ast::skip_parentheses(expr->left);
            auto right = Ast::skip_parentheses(expr->right);
            return is_narrowable_operand(left) || is_narrowable_operand(right)
                || is_narrowing_type_of_operands(right, left) || is_narrowing_type_of_operands(left, right)
                || (Ast::is_boolean_literal(right) && is_narrowing_expression(left)
                    || Ast::is_boolean_literal(left) && is_narrowing_expression(right));
        }
        case Ast::KindInstanceOfKeyword: return is_narrowable_operand(expr->left);
        case Ast::KindInKeyword: return is_narrowing_expression(expr->right);
        case Ast::KindCommaToken: return is_narrowing_expression(expr->right);
    }
    return false;
}

bool is_narrowable_operand(Ast::Node* expr) {
    switch (expr->kind) {
        case Ast::KindParenthesizedExpression: return is_narrowable_operand(expr->expression());
        case Ast::KindBinaryExpression: {
            auto binary = expr->as_binary_expression();
            switch (binary->operator_token->kind) {
                case Ast::KindEqualsToken: return is_narrowable_operand(binary->left);
                case Ast::KindCommaToken: return is_narrowable_operand(binary->right);
            }
            break;
        }
    }
    return contains_narrowable_reference(expr);
}

bool is_narrowing_type_of_operands(Ast::Node* expr1, Ast::Node* expr2) {
    return Ast::is_type_of_expression(expr1) && is_narrowable_operand(expr1->expression())
        && Ast::is_string_literal_like(expr2);
}

INLINE Ast::SymbolFlags get_optional_symbol_flag_for_node(Ast::Node* node) {
    auto postfix_token = node->postfix_token();
    return postfix_token && postfix_token->kind == Ast::KindQuestionToken ? Ast::SymbolFlagsOptional
                                                                          : Ast::SymbolFlagsNone;
}

bool is_statement_condition(Ast::Node* node) {
    switch (node->parent->kind) {
        case Ast::KindIfStatement:
        case Ast::KindWhileStatement:
        case Ast::KindDoStatement: return node->parent->expression() == node;
        case Ast::KindForStatement: return node->parent->as_for_statement()->condition == node;
        case Ast::KindConditionalExpression: return node->parent->as_conditional_expression()->condition == node;
    }
    return false;
}

bool is_top_level_logical_expression(Ast::Node* node) {
    while (Ast::is_parenthesized_expression(node->parent)
           || Ast::is_prefix_unary_expression(node->parent)
               && node->parent->as_prefix_unary_expression()->operator_ == Ast::KindExclamationToken) {
        node = node->parent;
    }
    return !is_statement_condition(node) && !Ast::is_logical_expression(node->parent)
        && !(Ast::is_optional_chain(node->parent) && node->parent->expression() == node);
}

bool is_assignment_declaration(Ast::Node* decl) {
    return Ast::is_binary_expression(decl) || Ast::is_access_expression(decl) || Ast::is_identifier(decl)
        || Ast::is_call_expression(decl);
}

bool is_effective_module_declaration(Ast::Node* node) {
    return Ast::is_module_declaration(node) || Ast::is_identifier(node);
}
Binder* get_binder();

struct Binder {
    Ast::SourceFile* file{};
    Ast::FlowNode* unreachable_flow{};
    Ast::Node* container{};
    Ast::Node* this_container{};
    Ast::Node* block_scope_container{};
    Ast::FlowNode* current_flow{};
    Ast::FlowNode* current_break_target{};
    Ast::FlowNode* current_continue_target{};
    Ast::FlowNode* current_return_target{};
    Ast::FlowNode* current_true_target{};
    Ast::FlowNode* current_false_target{};
    Ast::FlowNode* current_nullish_target{};
    Ast::FlowNode* current_falsy_target{};
    Ast::FlowNode* current_exception_target{};
    Ast::FlowNode* pre_switch_case_flow{};
    ActiveLabel* active_label_list{};
    Ast::NodeFlags emit_flags{};
    bool seen_this_keyword{};
    bool has_explicit_return{};
    bool has_flow_effects{};
    Slice<Ast::FlowNode*> assignments{};
    bool in_assignment_pattern{};
    bool seen_parse_error{};
    int symbol_count{};
    Collections::Set<Ast::Symbol*> not_const_enum_only_modules{};
    Core::Arena<Ast::SymbolWithData> symbol_with_data_arena{};
    Ast::SymbolExtraArena symbol_extra_arena{};
    Core::Arena<Ast::FlowNode> flow_node_arena{};
    Core::Arena<Ast::FlowList> flow_list_arena{};
    Slice<ExpandoAssignmentInfo> expando_assignments{};
    bool seen_commonjs_module_indicator{};
    Ast::Symbol* new_symbol(Ast::SymbolFlags flags, Str name) {
        ++symbol_count;
        auto result = symbol_with_data_arena.create()->initialize();
        result->set_flags(flags);
        result->set_name(name);
        return result;
    }

    Ast::Symbol* declare_symbol(Ast::SymbolMap* symbol_table, Ast::Symbol* parent, Ast::Node* node,
                                Ast::SymbolFlags includes, Ast::SymbolFlags excludes) {
        return declare_symbol_ex(symbol_table, parent, node, includes, excludes, false, false);
    }

    Ast::Symbol* declare_export(Ast::Node* container, Ast::Node* node, Ast::SymbolFlags includes,
                                Ast::SymbolFlags excludes) {
        auto symbol = container->symbol();
        return declare_symbol(Ast::get_exports(symbol, &symbol_extra_arena), symbol, node, includes, excludes);
    }

    Ast::Symbol* declare_local(Ast::Node* container, Ast::Node* node, Ast::SymbolFlags includes,
                               Ast::SymbolFlags excludes) {
        return declare_symbol(Ast::get_locals(container), nullptr, node, includes, excludes);
    }

    Ast::Symbol* declare_symbol_ex(Ast::SymbolMap* symbol_table, Ast::Symbol* parent, Ast::Node* node,
                                   Ast::SymbolFlags includes, Ast::SymbolFlags excludes, bool is_replaceable_by_method,
                                   bool is_computed_name) {
        auto is_default_export = Ast::has_syntactic_modifier(node, Ast::ModifierFlagsDefault)
            || Ast::is_export_specifier(node)
                && Ast::module_export_name_is_default(node->as_export_specifier()->name());
        Str name{};
        if (is_computed_name) name = Ast::internal_symbol_name_computed;
        else if (is_default_export && parent) name = Ast::internal_symbol_name_default;
        else name = get_declaration_name(node);
        Ast::Symbol* symbol{};
        if (name == Ast::internal_symbol_name_missing) {
            symbol = new_symbol(Ast::SymbolFlagsNone, Ast::internal_symbol_name_missing);
        } else {
            symbol = symbol_table->get(name);
            if (!symbol) {
                symbol = new_symbol(Ast::SymbolFlagsNone, name);
                symbol_table->add(name, symbol);
                if (is_replaceable_by_method) symbol->set_flags(symbol->flags() | Ast::SymbolFlagsReplaceableByMethod);
            } else if (is_replaceable_by_method && !(symbol->flags() & Ast::SymbolFlagsReplaceableByMethod)) {
                return symbol;
            } else if (symbol->flags() & excludes) {
                if (symbol->flags() & Ast::SymbolFlagsReplaceableByMethod) {
                    symbol = new_symbol(Ast::SymbolFlagsNone, name);
                    symbol_table->set(name, symbol);
                } else if (!((includes & Ast::SymbolFlagsVariable) && (symbol->flags() & Ast::SymbolFlagsAssignment)
                             || (includes & Ast::SymbolFlagsAssignment)
                                 && (symbol->flags() & Ast::SymbolFlagsVariable))) {
                    auto message = symbol->flags() & Ast::SymbolFlagsBlockScopedVariable
                        ? Diagnostics::Cannot_redeclare_block_scoped_variable_0
                        : Diagnostics::Duplicate_identifier_0;
                    bool message_needs_name = true;
                    if ((symbol->flags() | includes) & Ast::SymbolFlagsEnum) {
                        message =
                            Diagnostics::Enum_declarations_can_only_merge_with_namespace_or_other_enum_declarations;
                        message_needs_name = false;
                    }
                    auto multiple_default_exports = len(symbol->declarations()) != 0
                        && (is_default_export
                            || Ast::is_export_assignment(node) && !node->as_export_assignment()->is_export_equals);
                    if (multiple_default_exports) {
                        message = Diagnostics::A_module_cannot_have_multiple_default_exports;
                        message_needs_name = false;
                    }
                    auto redeclared = [&](Ast::Node* at, Ast::Node* declaration) {
                        return message_needs_name
                            ? create_diagnostic_for_node(at, message, Args(get_display_name(declaration)))
                            : create_diagnostic_for_node(at, message, nullptr);
                    };
                    Ast::Node* declaration_name = Core::or_else(Ast::get_name_of_declaration(node), node);
                    auto diag = redeclared(declaration_name, node);
                    if (Ast::is_type_alias_declaration(node) && Ast::node_is_missing(node->type())
                        && Ast::has_syntactic_modifier(node, Ast::ModifierFlagsExport)
                        && (symbol->flags()
                            & ((Ast::SymbolFlagsAlias | Ast::SymbolFlagsType) | Ast::SymbolFlagsNamespace))) {
                        diag->add_related_info(create_diagnostic_for_node(
                            node, Diagnostics::Did_you_mean_0,
                            Args(Str("export type { ") + node->as_type_alias_declaration()->name()->text() + " }")));
                    }
                    for (auto [index, declaration] : enumerate(symbol->declarations())) {
                        Ast::Node* decl = Core::or_else(Ast::get_name_of_declaration(declaration), declaration);
                        auto d = redeclared(decl, declaration);
                        if (multiple_default_exports) {
                            d->add_related_info(create_diagnostic_for_node(
                                declaration_name,
                                index == 0 ? Diagnostics::Another_export_default_is_here : Diagnostics::X_and_here,
                                nullptr));
                        }
                        add_diagnostic(d);
                        if (multiple_default_exports)
                            diag->add_related_info(create_diagnostic_for_node(
                                decl, Diagnostics::The_first_export_default_is_here, nullptr));
                    }
                    add_diagnostic(diag);
                    if ((symbol->flags() & Ast::SymbolFlagsAccessor)
                        && (symbol->flags() & Ast::SymbolFlagsAccessor) != (includes & Ast::SymbolFlagsAccessor)) {
                        symbol->set_flags(symbol->flags() | Ast::SymbolFlagsAccessor);
                    }
                    symbol = new_symbol(Ast::SymbolFlagsNone, name);
                }
            }
        }
        add_declaration_to_symbol(symbol, node, includes);
        if (!symbol->parent()) symbol->set_parent(parent);
        else if (symbol->parent() != parent) panic(Str("Existing symbol parent should match new one"));
        return symbol;
    }

    Str get_declaration_name(Ast::Node* node) {
        if (Ast::is_export_assignment(node))
            return node->as_export_assignment()->is_export_equals ? Ast::internal_symbol_name_export_equals
                                                                  : Ast::internal_symbol_name_default;
        if (auto name = Ast::get_name_of_declaration(node)) {
            if (Ast::is_ambient_module(node)) {
                auto module_name = name->text();
                if (Ast::is_global_scope_augmentation(node)) return Ast::internal_symbol_name_global;
                if (auto pattern = Core::try_parse_pattern(module_name);
                    pattern.is_valid() && pattern.star_index >= 0) {
                    if (auto attributes = node->as_module_declaration()->attributes; attributes) {
                        return Ast::internal_symbol_name_prefix + "\"" + module_name + "\"pattern@"
                            + Strconv::format_uint(u64(Ast::get_node_id(attributes)), 10);
                    }
                }
                return Str("\"") + module_name + "\"";
            }
            if (Ast::is_private_identifier(name)) {
                auto containing_class = Ast::get_containing_class(node);
                if (!containing_class) return Ast::internal_symbol_name_missing;
                return get_symbol_name_for_private_identifier(containing_class->symbol(), name->text());
            }
            if (Ast::is_property_name_literal(name) || Ast::is_jsx_namespaced_name(name)) return name->text();
            if (Ast::is_computed_property_name(name)) {
                auto name_expression = name->expression();
                if (Ast::is_string_or_numeric_literal_like(name_expression)) return name_expression->text();
                if (Ast::is_signed_numeric_literal(name_expression)) {
                    auto unary_expression = name_expression->as_prefix_unary_expression();
                    return Scanner::token_to_string(unary_expression->operator_) + unary_expression->operand->text();
                }
                panic(Str("Only computed properties with literal names have declaration names"));
            }
            return Ast::internal_symbol_name_missing;
        }
        switch (node->kind) {
            case Ast::KindConstructor: return Ast::internal_symbol_name_constructor;
            case Ast::KindFunctionType:
            case Ast::KindCallSignature: return Ast::internal_symbol_name_call;
            case Ast::KindConstructorType:
            case Ast::KindConstructSignature: return Ast::internal_symbol_name_new;
            case Ast::KindIndexSignature: return Ast::internal_symbol_name_index;
            case Ast::KindExportDeclaration: return Ast::internal_symbol_name_export_star;
            case Ast::KindSourceFile:
            case Ast::KindBinaryExpression: return Ast::internal_symbol_name_export_equals;
        }
        return Ast::internal_symbol_name_missing;
    }

    Str get_display_name(Ast::Node* node) {
        if (auto name_node = node->name()) return Scanner::declaration_name_to_string(name_node);
        if (auto name = get_declaration_name(node); name != Ast::internal_symbol_name_missing) return name;
        return "(Missing)";
    }

    Ast::Symbol* declare_module_member(Ast::Node* node, Ast::SymbolFlags symbol_flags,
                                       Ast::SymbolFlags symbol_excludes) {
        auto container = this->container;
        auto has_export_modifier = (Ast::get_combined_modifier_flags(node) & Ast::ModifierFlagsExport)
            || Ast::is_implicitly_exported_jsdoc_declaration(node);
        if (symbol_flags & Ast::SymbolFlagsAlias) {
            if (node->kind == Ast::KindExportSpecifier
                || node->kind == Ast::KindImportEqualsDeclaration && has_export_modifier)
                return declare_export(container, node, symbol_flags, symbol_excludes);
            return declare_local(container, node, symbol_flags, symbol_excludes);
        }
        if (!Ast::is_ambient_module(node)
            && (has_export_modifier || (container->flags & Ast::NodeFlagsExportContext))) {
            if (!Ast::is_locals_container(container)
                || Ast::has_syntactic_modifier(node, Ast::ModifierFlagsDefault)
                    && get_declaration_name(node) == Ast::internal_symbol_name_missing) {
                return declare_export(container, node, symbol_flags, symbol_excludes);
            }
            Ast::SymbolFlags export_kind = Ast::SymbolFlagsNone;
            if (symbol_flags & Ast::SymbolFlagsValue) export_kind = Ast::SymbolFlagsExportValue;
            auto local = declare_local(container, node, export_kind, symbol_excludes);
            local->set_export_symbol(declare_export(container, node, symbol_flags, symbol_excludes),
                                     &symbol_extra_arena);
            node->exportable_data()->local_symbol = local;
            return local;
        }
        return declare_local(container, node, symbol_flags, symbol_excludes);
    }

    Ast::Symbol* declare_class_member(Ast::Node* node, Ast::SymbolFlags symbol_flags,
                                      Ast::SymbolFlags symbol_excludes) {
        if (Ast::is_static(node)) return declare_export(container, node, symbol_flags, symbol_excludes);
        return declare_symbol(Ast::get_members(container->symbol(), &symbol_extra_arena), container->symbol(), node,
                              symbol_flags, symbol_excludes);
    }

    Ast::Symbol* declare_source_file_member(Ast::Node* node, Ast::SymbolFlags symbol_flags,
                                            Ast::SymbolFlags symbol_excludes) {
        if (Ast::is_external_module(file)) return declare_module_member(node, symbol_flags, symbol_excludes);
        return declare_local(file->as_node(), node, symbol_flags, symbol_excludes);
    }

    Ast::Symbol* declare_symbol_and_add_to_symbol_table(Ast::Node* node, Ast::SymbolFlags symbol_flags,
                                                        Ast::SymbolFlags symbol_excludes) {
        switch (container->kind) {
            case Ast::KindModuleDeclaration: return declare_module_member(node, symbol_flags, symbol_excludes);
            case Ast::KindSourceFile: return declare_source_file_member(node, symbol_flags, symbol_excludes);
            case Ast::KindClassExpression:
            case Ast::KindClassDeclaration: return declare_class_member(node, symbol_flags, symbol_excludes);
            case Ast::KindEnumDeclaration: {
                return declare_export(container, node, symbol_flags, symbol_excludes);
            }
            case Ast::KindTypeLiteral:
            case Ast::KindObjectLiteralExpression:
            case Ast::KindInterfaceDeclaration:
            case Ast::KindJsxAttributes: {
                return declare_symbol(Ast::get_members(container->symbol(), &symbol_extra_arena), container->symbol(),
                                      node, symbol_flags, symbol_excludes);
            }
            case Ast::KindFunctionType:
            case Ast::KindConstructorType:
            case Ast::KindCallSignature:
            case Ast::KindConstructSignature:
            case Ast::KindIndexSignature:
            case Ast::KindMethodDeclaration:
            case Ast::KindMethodSignature:
            case Ast::KindConstructor:
            case Ast::KindGetAccessor:
            case Ast::KindSetAccessor:
            case Ast::KindFunctionDeclaration:
            case Ast::KindFunctionExpression:
            case Ast::KindArrowFunction:
            case Ast::KindClassStaticBlockDeclaration:
            case Ast::KindTypeAliasDeclaration:
            case Ast::KindJSTypeAliasDeclaration:
            case Ast::KindMappedType: return declare_local(container, node, symbol_flags, symbol_excludes);
        }
        panic(Str("Unhandled case in declareSymbolAndAddToSymbolTable"));
    }

    Ast::FlowNode* new_flow_node(Ast::FlowFlags flags) {
        auto result = flow_node_arena.create();
        result->flags = flags;
        return result;
    }

    Ast::FlowNode* new_flow_node_ex(Ast::FlowFlags flags, Ast::Node* node, Ast::FlowNode* antecedent) {
        auto result = new_flow_node(flags);
        result->node = node;
        result->antecedent = antecedent;
        return result;
    }

    Ast::FlowNode* create_loop_label() { return new_flow_node(Ast::FlowFlagsLoopLabel); }

    Ast::FlowNode* create_branch_label() { return new_flow_node(Ast::FlowFlagsBranchLabel); }

    Ast::FlowNode* create_reduce_label(Ast::FlowNode* target, Ast::FlowList* antecedents, Ast::FlowNode* antecedent) {
        return new_flow_node_ex(Ast::FlowFlagsReduceLabel, Ast::new_flow_reduce_label_data(target, antecedents),
                                antecedent);
    }

    Ast::FlowNode* create_flow_condition(Ast::FlowFlags flags, Ast::FlowNode* antecedent, Ast::Node* expression) {
        if (antecedent->flags & Ast::FlowFlagsUnreachable) return antecedent;
        if (!expression) {
            if (flags & Ast::FlowFlagsTrueCondition) return antecedent;
            return unreachable_flow;
        }
        if (flags & Ast::FlowFlagsNonNullish) {
            auto kind = Ast::skip_parentheses(expression)->kind;
            if (kind == Ast::KindTrueKeyword || kind == Ast::KindNullKeyword) return unreachable_flow;
        }
        if ((expression->kind == Ast::KindTrueKeyword && (flags & Ast::FlowFlagsFalseCondition)
             || expression->kind == Ast::KindFalseKeyword && (flags & Ast::FlowFlagsTrueCondition))
            && !Ast::is_expression_of_optional_chain_root(expression)
            && !Ast::is_nullish_coalesce(expression->parent)) {
            return unreachable_flow;
        }
        if (!is_narrowing_expression(expression)) return antecedent;
        set_flow_node_referenced(antecedent);
        return new_flow_node_ex(flags, expression, antecedent);
    }

    Ast::FlowNode* create_flow_mutation(Ast::FlowFlags flags, Ast::FlowNode* antecedent, Ast::Node* node) {
        set_flow_node_referenced(antecedent);
        has_flow_effects = true;
        auto result = new_flow_node_ex(flags, node, antecedent);
        if (current_exception_target) add_antecedent(current_exception_target, result);
        if (flags == Ast::FlowFlagsAssignment) {
            result->names = Ast::assigned_name(node, true);
            result->own = Ast::assigned_name(node, false);
            result->skip = antecedent;
            assignments.push(result);
        }
        return result;
    }

    bool is_declared_before(Ast::Node* target) {
        while (Ast::is_parenthesized_expression(target) || Ast::is_non_null_expression(target)
               || Ast::is_access_expression(target))
            target = target->expression();
        if (!Ast::is_identifier(target)) return true;
        auto symbol = lookup_name(target->as_identifier()->text, target);
        if (!symbol || (symbol->flags() & (Ast::SymbolFlagsClassMember | Ast::SymbolFlagsAlias))) return false;
        return !symbol->value_declaration() || symbol->value_declaration()->end() <= target->pos();
    }

    void link_assignments() {
        auto length = [](Ast::FlowNode* n) { return n->flags & Ast::FlowFlagsAssignment ? n->run : 0; };
        for (auto node : assignments) {
            if (!is_declared_before(node->node)) {
                if (node->own == node->names) node->own = ~u64(0);
                node->names = ~u64(0);
            }
            auto antecedent = node->antecedent.get();
            node->run = length(antecedent) + 1;
            if (!(antecedent->flags & Ast::FlowFlagsAssignment)) continue;
            auto next = antecedent->skip.get();
            if ((next->flags & Ast::FlowFlagsAssignment) && !((antecedent->flags | next->flags) & Ast::FlowFlagsShared)
                && antecedent->run - next->run == next->run - length(next->skip)) {
                node->names |= antecedent->names | next->names;
                node->skip = next->skip;
            }
        }
    }

    Ast::FlowNode* create_flow_switch_clause(Ast::FlowNode* antecedent, Ast::Node* switch_statement, int clause_start,
                                             int clause_end) {
        set_flow_node_referenced(antecedent);
        return new_flow_node_ex(Ast::FlowFlagsSwitchClause,
                                Ast::new_flow_switch_clause_data(switch_statement, clause_start, clause_end),
                                antecedent);
    }

    Ast::FlowNode* create_flow_call(Ast::FlowNode* antecedent, Ast::Node* node) {
        set_flow_node_referenced(antecedent);
        has_flow_effects = true;
        return new_flow_node_ex(Ast::FlowFlagsCall, node, antecedent);
    }

    Ast::FlowList* new_flow_list(Ast::FlowNode* head, Ast::FlowList* tail) {
        auto result = flow_list_arena.create();
        result->flow = head;
        result->next = tail;
        return result;
    }

    Ast::FlowList* combine_flow_lists(Ast::FlowList* head, Ast::FlowList* tail) {
        if (!head) return tail;
        return new_flow_list(head->flow, combine_flow_lists(head->next, tail));
    }

    void add_antecedent(Ast::FlowNode* label, Ast::FlowNode* antecedent) {
        if (antecedent->flags & Ast::FlowFlagsUnreachable) return;
        Ast::FlowList* last{};
        for (auto list = label->antecedents; list; list = list->next) {
            if (list->flow == antecedent) return;
            last = list;
        }
        if (!last) label->antecedents = new_flow_list(antecedent, nullptr);
        else last->next = new_flow_list(antecedent, nullptr);
        set_flow_node_referenced(antecedent);
    }

    Ast::FlowNode* finish_flow_label(Ast::FlowNode* label) {
        if (!label->antecedents) return unreachable_flow;
        if (!label->antecedents->next) return label->antecedents->flow;
        return label;
    }

    INLINE bool bind(Ast::Node* node) {
        if (!node) return false;
        if (node->kind != Ast::KindIdentifier) {
            auto is_plain_token = node->kind <= Ast::KindLastToken && node->kind != Ast::KindPrivateIdentifier
                && node->kind != Ast::KindThisKeyword && node->kind != Ast::KindSuperKeyword;
            return is_plain_token && !(node->flags & Ast::NodeFlagsThisNodeHasError) ? false : bind_other(node);
        }
        node->as_identifier()->flow_node = current_flow;
        if (!(node->flags & (Ast::NodeFlagsAmbient | Ast::NodeFlagsPlainName))) check_contextual_identifier(node);
        if (UNLIKELY((node->flags & Ast::NodeFlagsThisNodeHasError) != Ast::NodeFlags(0))) {
            node->flags |= Ast::NodeFlagsThisNodeOrAnySubNodesHasError;
            seen_parse_error = true;
        }
        return false;
    }

    bool bind_other(Ast::Node* node) {
        switch (node->kind) {
            case Ast::KindThisKeyword:
            case Ast::KindSuperKeyword:
                if (node->kind == Ast::KindThisKeyword) seen_this_keyword = true;
                node->as_keyword_expression()->flow_node = current_flow;
                break;
            case Ast::KindQualifiedName:
                if (current_flow && Ast::is_part_of_type_query(node))
                    node->as_qualified_name()->flow_node = current_flow;
                break;
            case Ast::KindMetaProperty: node->as_meta_property()->flow_node = current_flow; break;
            case Ast::KindPrivateIdentifier: check_private_identifier(node); break;
            case Ast::KindPropertyAccessExpression:
            case Ast::KindElementAccessExpression:
                if (current_flow && is_narrowable_reference(node)) set_flow_node(node, current_flow);
                break;
            case Ast::KindBinaryExpression:
                switch (Ast::get_assignment_declaration_kind(node)) {
                    case Ast::JSDeclarationKindModuleExports: bind_module_exports_assignment(node); break;
                    case Ast::JSDeclarationKindExportsProperty: bind_exports_or_object_define_property(node); break;
                    case Ast::JSDeclarationKindProperty: bind_expando_property_assignment(node); break;
                    case Ast::JSDeclarationKindThisProperty: bind_this_property_assignment(node); break;
                }
                check_strict_mode_binary_expression(node);
                break;
            case Ast::KindCatchClause: check_strict_mode_catch_clause(node); break;
            case Ast::KindDeleteExpression: check_strict_mode_delete_expression(node); break;
            case Ast::KindPostfixUnaryExpression: check_strict_mode_postfix_unary_expression(node); break;
            case Ast::KindPrefixUnaryExpression: check_strict_mode_prefix_unary_expression(node); break;
            case Ast::KindForInStatement:
            case Ast::KindForOfStatement:
                if (!Ast::is_variable_declaration_list(node->initializer())) file->assignments.push(node);
                break;
            case Ast::KindWithStatement: check_strict_mode_with_statement(node); break;
            case Ast::KindLabeledStatement: check_strict_mode_labeled_statement(node); break;
            case Ast::KindThisType: seen_this_keyword = true; break;
            case Ast::KindTypeParameter: bind_type_parameter(node); break;
            case Ast::KindParameter: bind_parameter(node); break;
            case Ast::KindVariableDeclaration: bind_variable_declaration_or_binding_element(node); break;
            case Ast::KindBindingElement:
                node->as_binding_element()->flow_node = current_flow;
                bind_variable_declaration_or_binding_element(node);
                break;
            case Ast::KindPropertyDeclaration:
            case Ast::KindPropertySignature: bind_property_worker(node); break;
            case Ast::KindPropertyAssignment:
            case Ast::KindShorthandPropertyAssignment:
                bind_property_or_method_or_accessor(node, Ast::SymbolFlagsProperty, Ast::SymbolFlagsPropertyExcludes);
                break;
            case Ast::KindEnumMember:
                bind_property_or_method_or_accessor(node, Ast::SymbolFlagsEnumMember,
                                                    Ast::SymbolFlagsEnumMemberExcludes);
                break;
            case Ast::KindCallSignature:
            case Ast::KindConstructSignature:
            case Ast::KindIndexSignature:
                declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsSignature, Ast::SymbolFlagsNone);
                break;
            case Ast::KindMethodDeclaration:
            case Ast::KindMethodSignature:
                bind_property_or_method_or_accessor(
                    node, Ast::SymbolFlagsMethod | get_optional_symbol_flag_for_node(node),
                    Ast::is_object_literal_method(node) ? Ast::SymbolFlagsValue : Ast::SymbolFlagsMethodExcludes);
                break;
            case Ast::KindFunctionDeclaration: bind_function_declaration(node); break;
            case Ast::KindConstructor:
                declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsConstructor, Ast::SymbolFlagsNone);
                break;
            case Ast::KindGetAccessor:
                bind_property_or_method_or_accessor(node, Ast::SymbolFlagsGetAccessor,
                                                    Ast::SymbolFlagsGetAccessorExcludes);
                break;
            case Ast::KindSetAccessor:
                bind_property_or_method_or_accessor(node, Ast::SymbolFlagsSetAccessor,
                                                    Ast::SymbolFlagsSetAccessorExcludes);
                break;
            case Ast::KindFunctionType:
            case Ast::KindConstructorType: bind_function_or_constructor_type(node); break;
            case Ast::KindTypeLiteral:
            case Ast::KindMappedType:
                bind_anonymous_declaration(node, Ast::SymbolFlagsTypeLiteral, Ast::internal_symbol_name_type);
                break;
            case Ast::KindObjectLiteralExpression:
                bind_anonymous_declaration(node, Ast::SymbolFlagsObjectLiteral, Ast::internal_symbol_name_object);
                break;
            case Ast::KindFunctionExpression:
            case Ast::KindArrowFunction: bind_function_expression(node); break;
            case Ast::KindClassExpression:
            case Ast::KindClassDeclaration: bind_class_like_declaration(node); break;
            case Ast::KindInterfaceDeclaration:
                bind_block_scoped_declaration(node, Ast::SymbolFlagsInterface, Ast::SymbolFlagsInterfaceExcludes);
                break;
            case Ast::KindCallExpression:
                switch (Ast::get_assignment_declaration_kind(node)) {
                    case Ast::JSDeclarationKindObjectDefinePropertyValue: bind_expando_property_assignment(node); break;
                    case Ast::JSDeclarationKindObjectDefinePropertyExports:
                        bind_exports_or_object_define_property(node);
                        break;
                }
                if (Ast::is_in_js_file(node)) bind_call_expression(node);
                break;
            case Ast::KindTypeAliasDeclaration:
                bind_block_scoped_declaration(node, Ast::SymbolFlagsTypeAlias, Ast::SymbolFlagsTypeAliasExcludes);
                break;
            case Ast::KindJSTypeAliasDeclaration:
                if (!Ast::is_source_file(block_scope_container))
                    bind_block_scoped_declaration(node, Ast::SymbolFlagsTypeAlias, Ast::SymbolFlagsTypeAliasExcludes);
                break;
            case Ast::KindEnumDeclaration: bind_enum_declaration(node); break;
            case Ast::KindModuleDeclaration: bind_module_declaration(node); break;
            case Ast::KindImportEqualsDeclaration:
            case Ast::KindNamespaceImport:
            case Ast::KindImportSpecifier:
            case Ast::KindExportSpecifier:
                if (node->kind == Ast::KindExportSpecifier && !file->is_declaration_file)
                    file->exports.push(node), file->assignments.push(node);
                declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsAlias, Ast::SymbolFlagsAliasExcludes);
                break;
            case Ast::KindNamespaceExportDeclaration: bind_namespace_export_declaration(node); break;
            case Ast::KindImportClause: bind_import_clause(node); break;
            case Ast::KindExportDeclaration: bind_export_declaration(node); break;
            case Ast::KindExportAssignment:
                if (!file->is_declaration_file) file->exports.push(node);
                bind_export_assignment(node);
                break;
            case Ast::KindSourceFile: bind_source_file_if_external_module(); break;
            case Ast::KindJsxAttributes:
                bind_anonymous_declaration(node, Ast::SymbolFlagsObjectLiteral,
                                           Ast::internal_symbol_name_jsx_attributes);
                break;
            case Ast::KindJsxAttribute:
                declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsProperty,
                                                       Ast::SymbolFlagsPropertyExcludes);
                break;
        }
        if (node->flags & Ast::NodeFlagsLazy) return false;
        return bind_inside(node);
    }

    bool bind_inside(Ast::Node* node) {
        auto this_node_or_any_subnodes_has_error = (node->flags & Ast::NodeFlagsThisNodeHasError) != Ast::NodeFlags(0);
        if (node->kind > Ast::KindLastToken) {
            auto save_seen_parse_error = seen_parse_error;
            seen_parse_error = false;
            auto container_flags = can_be_container[node->kind] ? get_container_flags(node) : ContainerFlagsNone;
            if (container_flags == ContainerFlagsNone) bind_children(node);
            else bind_container(node, container_flags);
            if (seen_parse_error) this_node_or_any_subnodes_has_error = true;
            seen_parse_error = save_seen_parse_error;
        }
        if (this_node_or_any_subnodes_has_error) {
            node->flags |= Ast::NodeFlagsThisNodeOrAnySubNodesHasError;
            seen_parse_error = true;
        }
        return false;
    }

    void bind_property_worker(Ast::Node* node) {
        auto is_auto_accessor = Ast::is_auto_accessor_property_declaration(node);
        auto includes = is_auto_accessor ? Ast::SymbolFlagsAccessor : Ast::SymbolFlagsProperty;
        auto excludes = is_auto_accessor ? Ast::SymbolFlagsAccessorExcludes : Ast::SymbolFlagsPropertyExcludes;
        bind_property_or_method_or_accessor(node, includes | get_optional_symbol_flag_for_node(node), excludes);
    }

    void bind_source_file_if_external_module() {
        set_export_context_flag(file->as_node());
        if (is_external_or_commonjs_module()) {
            bind_source_file_as_external_module();
        } else if (Ast::is_json_source_file(file)) {
            bind_source_file_as_external_module();
            auto original_symbol = file->Ast::DeclarationBase::symbol;
            declare_symbol(Ast::get_exports(file->Ast::DeclarationBase::symbol, &symbol_extra_arena),
                           file->Ast::DeclarationBase::symbol, file->as_node(), Ast::SymbolFlagsProperty,
                           Ast::SymbolFlagsAll);
            file->Ast::DeclarationBase::symbol = original_symbol;
        }
    }

    void bind_source_file_as_external_module() {
        bind_anonymous_declaration(file->as_node(), Ast::SymbolFlagsValueModule,
                                   Str("\"") + file->file_name().remove_file_extension().as_string() + "\"");
    }

    void bind_module_declaration(Ast::Node* node) {
        set_export_context_flag(node);
        if (Ast::is_ambient_module(node)) {
            if (Ast::has_syntactic_modifier(node, Ast::ModifierFlagsExport)) {
                error_on_first_token(
                    node,
                    Diagnostics::
                        X_export_modifier_cannot_be_applied_to_ambient_modules_and_module_augmentations_since_they_are_always_visible,
                    nullptr);
            }
            if (Ast::is_module_augmentation_external(node)) {
                declare_module_symbol(node);
            } else {
                auto name = node->as_module_declaration()->name();
                auto symbol = declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsValueModule,
                                                                     Ast::SymbolFlagsValueModuleExcludes);
                if (Ast::is_string_literal(name)) {
                    auto attributes = node->as_module_declaration()->attributes;
                    if (auto pattern = Core::try_parse_pattern(name->text()); !pattern.is_valid()) {
                        error_on_first_token(name, Diagnostics::Pattern_0_can_have_at_most_one_Asterisk_character,
                                             Args(name->text()));
                    } else if (pattern.star_index >= 0) {
                        file->pattern_ambient_modules.push(
                            create(Ast::PatternAmbientModule{.pattern = pattern, .symbol = symbol}));
                    } else if (attributes) {
                        error_on_node(
                            name,
                            Diagnostics::
                                An_ambient_module_declaration_with_import_attributes_must_use_a_pattern_name_with_an_Asterisk_character,
                            nullptr);
                    }
                }
            }
        } else if (auto state = declare_module_symbol(node); state != Ast::ModuleInstanceStateNonInstantiated) {
            auto symbol = node->symbol();
            auto const_enum_only_module =
                !(symbol->flags() & ((Ast::SymbolFlagsFunction | Ast::SymbolFlagsClass) | Ast::SymbolFlagsRegularEnum))
                && state == Ast::ModuleInstanceStateConstEnumOnly && !not_const_enum_only_modules.has(symbol);
            if (const_enum_only_module) {
                symbol->set_flags(symbol->flags() | Ast::SymbolFlagsConstEnumOnlyModule);
            } else {
                symbol->set_flags(symbol->flags() & ~Ast::SymbolFlagsConstEnumOnlyModule);
                not_const_enum_only_modules.add(symbol);
            }
        }
    }

    Ast::ModuleInstanceState declare_module_symbol(Ast::Node* node) {
        auto state = Ast::get_module_instance_state(node);
        auto instantiated = state != Ast::ModuleInstanceStateNonInstantiated;
        declare_symbol_and_add_to_symbol_table(
            node, instantiated ? Ast::SymbolFlagsValueModule : Ast::SymbolFlagsNamespaceModule,
            instantiated ? Ast::SymbolFlagsValueModuleExcludes : Ast::SymbolFlagsNamespaceModuleExcludes);
        return state;
    }

    void bind_namespace_export_declaration(Ast::Node* node) {
        if (node->modifiers()) error_on_node(node, Diagnostics::Modifiers_cannot_appear_here, nullptr);
        if (!Ast::is_source_file(node->parent)) {
            error_on_node(node, Diagnostics::Global_module_exports_may_only_appear_at_top_level, nullptr);
        } else if (!Ast::is_external_module(node->parent->as_source_file())) {
            error_on_node(node, Diagnostics::Global_module_exports_may_only_appear_in_module_files, nullptr);
        } else if (!node->parent->as_source_file()->is_declaration_file) {
            error_on_node(node, Diagnostics::Global_module_exports_may_only_appear_in_declaration_files, nullptr);
        } else {
            declare_symbol(Ast::get_symbol_table(&file->global_exports), file->Ast::DeclarationBase::symbol, node,
                           Ast::SymbolFlagsAlias, Ast::SymbolFlagsAliasExcludes);
        }
    }

    void bind_import_clause(Ast::Node* node) {
        if (node->as_import_clause()->name())
            declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsAlias, Ast::SymbolFlagsAliasExcludes);
    }

    void bind_export_declaration(Ast::Node* node) {
        auto decl = node->as_export_declaration();
        if (!container->symbol())
            bind_anonymous_declaration(node, Ast::SymbolFlagsExportStar, get_declaration_name(node));
        else if (!decl->export_clause)
            declare_export(container, node, Ast::SymbolFlagsExportStar, Ast::SymbolFlagsNone);
        else if (Ast::is_namespace_export(decl->export_clause))
            declare_export(container, decl->export_clause, Ast::SymbolFlagsAlias, Ast::SymbolFlagsAliasExcludes);
    }

    void bind_export_assignment(Ast::Node* node) {
        auto container = this->container;
        if (!container->symbol() && Ast::is_export_assignment(node)) {
            bind_anonymous_declaration(node, Ast::SymbolFlagsValue, get_declaration_name(node));
        } else {
            auto flags =
                Ast::expression_is_alias(node->expression()) ? Ast::SymbolFlagsAlias : Ast::SymbolFlagsProperty;
            auto symbol = declare_export(container, node, flags, Ast::SymbolFlagsAll);
            if (node->as_export_assignment()->is_export_equals) set_value_declaration(symbol, node);
        }
    }

    void set_export_context_flag(Ast::Node* node) {
        if ((node->flags & Ast::NodeFlagsAmbient) && !has_export_declarations(node))
            node->flags |= Ast::NodeFlagsExportContext;
        else node->flags &= ~Ast::NodeFlagsExportContext;
    }

    bool has_export_declarations(Ast::Node* node) {
        Slice<Ast::Node*> statements{};
        switch (node->kind) {
            case Ast::KindSourceFile: statements = node->statements(); break;
            case Ast::KindModuleDeclaration: {
                auto body = node->body();
                if (body && Ast::is_module_block(body)) statements = body->statements();
                break;
            }
        }
        return Core::some(statements,
                          [&](Ast::Node* s) { return Ast::is_export_declaration(s) || Ast::is_export_assignment(s); });
    }

    void note_async_function(Ast::Node* node) {
        if (!file->is_declaration_file && !(node->flags & Ast::NodeFlagsAmbient) && Ast::is_async_function(node))
            emit_flags |= Ast::NodeFlagsHasAsyncFunctions;
    }

    void bind_function_expression(Ast::Node* node) {
        note_async_function(node);
        set_flow_node(node, current_flow);
        Str binding_name = Ast::internal_symbol_name_function;
        if (Ast::is_function_expression(node) && node->as_function_expression()->name()) {
            check_strict_mode_function_name(node);
            binding_name = node->as_function_expression()->name()->text();
        }
        bind_anonymous_declaration(node, Ast::SymbolFlagsFunction, binding_name);
    }

    void bind_call_expression(Ast::Node* node) {
        if (!seen_commonjs_module_indicator && Ast::is_require_call(node, false)) set_commonjs_module_indicator(node);
    }

    bool set_commonjs_module_indicator(Ast::Node* node) {
        if (!file->commonjs_module_indicator) {
            Debug::assert(file->external_module_indicator && file->external_module_indicator != file->as_node());
            return false;
        }
        if (!seen_commonjs_module_indicator) {
            seen_commonjs_module_indicator = true;
            if (!file->external_module_indicator) bind_source_file_as_external_module();
        }
        return true;
    }

    bool is_external_or_commonjs_module() { return file->external_module_indicator || seen_commonjs_module_indicator; }

    void bind_class_like_declaration(Ast::Node* node) {
        auto name = node->name();
        if (!(node->flags & Ast::NodeFlagsAmbient)) check_strict_mode_eval_or_arguments(node, name);
        switch (node->kind) {
            case Ast::KindClassDeclaration:
                bind_block_scoped_declaration(node, Ast::SymbolFlagsClass, Ast::SymbolFlagsClassExcludes);
                break;
            case Ast::KindClassExpression: {
                Str name_text = name ? name->text() : Ast::internal_symbol_name_class;
                bind_anonymous_declaration(node, Ast::SymbolFlagsClass, name_text);
                break;
            }
        }
        auto symbol = node->symbol();
        auto prototype_symbol = new_symbol(Ast::SymbolFlagsProperty | Ast::SymbolFlagsPrototype, "prototype");
        auto exports = Ast::get_exports(symbol, &symbol_extra_arena);
        if (auto symbol_export = exports->get(prototype_symbol->name()); symbol_export)
            error_on_node(symbol_export->declarations()[0], Diagnostics::Duplicate_identifier_0,
                          Args(Ast::symbol_name(prototype_symbol)));
        exports->set(prototype_symbol->name(), prototype_symbol);
        prototype_symbol->set_parent(symbol);
    }

    void bind_property_or_method_or_accessor(Ast::Node* node, Ast::SymbolFlags symbol_flags,
                                             Ast::SymbolFlags symbol_excludes) {
        note_async_function(node);
        if (current_flow && Ast::is_object_literal_or_class_expression_method_or_accessor(node))
            set_flow_node(node, current_flow);
        if (Ast::has_dynamic_name(node))
            bind_anonymous_declaration(node, symbol_flags, Ast::internal_symbol_name_computed);
        else declare_symbol_and_add_to_symbol_table(node, symbol_flags, symbol_excludes);
    }

    void bind_function_or_constructor_type(Ast::Node* node) {
        auto symbol = new_symbol(Ast::SymbolFlagsSignature, get_declaration_name(node));
        add_declaration_to_symbol(symbol, node, Ast::SymbolFlagsSignature);
        auto type_literal_symbol = new_symbol(Ast::SymbolFlagsTypeLiteral, Ast::internal_symbol_name_type);
        add_declaration_to_symbol(type_literal_symbol, node, Ast::SymbolFlagsTypeLiteral);
        type_literal_symbol->set_members(Ast::new_symbol_table(), &symbol_extra_arena);
        type_literal_symbol->members()->set(symbol->name(), symbol);
    }

    void add_late_bound_assignment_declaration_to_symbol(Ast::Node* node, Ast::Symbol* symbol) {
        auto exports = Ast::get_exports(symbol, &symbol_extra_arena);
        auto assignment_symbol = exports->get(Ast::internal_symbol_name_assignment_declaration);
        if (!assignment_symbol) {
            assignment_symbol = new_symbol(Ast::SymbolFlagsNone, Ast::internal_symbol_name_assignment_declaration);
            exports->set(Ast::internal_symbol_name_assignment_declaration, assignment_symbol);
        }
        assignment_symbol->set_declarations(append(assignment_symbol->declarations(), node));
    }

    void bind_module_exports_assignment(Ast::Node* node) {
        if (set_commonjs_module_indicator(node)) {
            auto container = file->as_node();
            auto flags = Ast::expression_is_alias(node->as_binary_expression()->right) ? Ast::SymbolFlagsAlias
                                                                                       : Ast::SymbolFlagsProperty;
            auto symbol = declare_export(container, node, flags, Ast::SymbolFlags(0));
            set_value_declaration(symbol, node);
        }
    }

    void bind_expando_property_assignment(Ast::Node* node) {
        expando_assignments.push(ExpandoAssignmentInfo{
            .node = node, .container = container, .block_scope_container = block_scope_container});
    }

    void bind_deferred_expando_assignments() {
        for (auto info : expando_assignments) {
            container = info.container;
            block_scope_container = info.block_scope_container;
            bind_deferred_expando_assignment(info.node);
        }
    }

    void bind_commonjs_type_exports(Ast::Symbol* module_symbol) {
        auto module_exports = module_symbol->exports();
        if (auto export_equals = module_exports->get(Ast::internal_symbol_name_export_equals); export_equals) {
            for (auto symbol : Ast::SymbolMap::values(module_exports)) {
                if (symbol->name() != Ast::internal_symbol_name_export_equals
                    && (symbol->flags() & (Ast::SymbolFlagsType | Ast::SymbolFlagsNamespace))) {
                    Ast::get_exports(export_equals, &symbol_extra_arena)->set(symbol->name(), symbol);
                    export_equals->set_flags(export_equals->flags() | Ast::SymbolFlagsNamespaceModule);
                }
            }
        }
    }

    void bind_deferred_expando_assignment(Ast::Node* node) {
        file->has_expandos = true;
        auto parent = get_parent_of_property_assignment(node);
        auto symbol = lookup_entity(parent, block_scope_container);
        if (symbol = get_initializer_symbol(symbol); symbol) {
            if (Ast::has_dynamic_name(node)) {
                bind_anonymous_declaration(node, Ast::SymbolFlagsProperty | Ast::SymbolFlagsAssignment,
                                           Ast::internal_symbol_name_computed);
                add_late_bound_assignment_declaration_to_symbol(node, symbol);
            } else {
                auto exports = Ast::get_exports(symbol, &symbol_extra_arena);
                if (auto existing = exports->get(get_declaration_name(node));
                    !existing || (existing->flags() & Ast::SymbolFlagsAssignment))
                    declare_symbol(exports, symbol, node, Ast::SymbolFlagsProperty | Ast::SymbolFlagsAssignment,
                                   Ast::SymbolFlagsPropertyExcludes);
            }
        }
    }

    void bind_exports_or_object_define_property(Ast::Node* node) {
        if (set_commonjs_module_indicator(node)) {
            auto container = file->as_node();
            auto flags =
                Ast::is_binary_expression(node) && Ast::expression_is_alias(node->as_binary_expression()->right)
                ? Ast::SymbolFlagsAlias
                : Ast::SymbolFlagsFunctionScopedVariable;
            declare_export(container, node, flags, Ast::SymbolFlagsFunctionScopedVariableExcludes);
        }
    }

    void bind_this_property_assignment(Ast::Node* node) {
        if (!Ast::is_in_js_file(node)) return;
        auto bin = node->as_binary_expression();
        if (Ast::is_property_access_expression(bin->left)
                && Ast::is_private_identifier(bin->left->as_property_access_expression()->name())
            || !this_container) {
            return;
        }
        if (auto [class_symbol, symbol_table] = get_this_class_and_symbol_table(); symbol_table) {
            if (Ast::has_dynamic_name(node)) {
                declare_symbol_ex(symbol_table, class_symbol, node, Ast::SymbolFlagsProperty, Ast::SymbolFlagsNone,
                                  true, true);
                add_late_bound_assignment_declaration_to_symbol(node, class_symbol);
            } else {
                declare_symbol_ex(symbol_table, class_symbol, node,
                                  Ast::SymbolFlagsProperty | Ast::SymbolFlagsAssignment, Ast::SymbolFlagsNone, true,
                                  false);
            }
        } else if (this_container->kind != Ast::KindFunctionDeclaration
                   && this_container->kind != Ast::KindFunctionExpression) {
            panic(Str("Unhandled case in bindThisPropertyAssignment: ") + Ast::kind_string(this_container->kind));
        }
    }

    Tup2<Ast::Symbol*, Ast::SymbolMap*> get_this_class_and_symbol_table() {
        Ast::Symbol* class_symbol{};
        Ast::SymbolMap* symbol_table{};
        if (!this_container) return {nullptr, nullptr};
        switch (this_container->kind) {
            case Ast::KindFunctionDeclaration:
            case Ast::KindFunctionExpression: break;
            case Ast::KindConstructor:
            case Ast::KindPropertyDeclaration:
            case Ast::KindMethodDeclaration:
            case Ast::KindGetAccessor:
            case Ast::KindSetAccessor:
            case Ast::KindClassStaticBlockDeclaration:
                class_symbol = this_container->parent->symbol();
                if (Ast::is_static(this_container)) symbol_table = Ast::get_exports(class_symbol, &symbol_extra_arena);
                else symbol_table = Ast::get_members(class_symbol, &symbol_extra_arena);
                break;
        }
        return {class_symbol, symbol_table};
    }

    void bind_enum_declaration(Ast::Node* node) {
        if (Ast::is_enum_const(node))
            bind_block_scoped_declaration(node, Ast::SymbolFlagsConstEnum, Ast::SymbolFlagsConstEnumExcludes);
        else bind_block_scoped_declaration(node, Ast::SymbolFlagsRegularEnum, Ast::SymbolFlagsRegularEnumExcludes);
    }

    void bind_variable_declaration_or_binding_element(Ast::Node* node) {
        check_strict_mode_eval_or_arguments(node, node->name());
        if (auto name = node->name(); name && !Ast::is_binding_pattern(name)) {
            if (Ast::is_variable_declaration_initialized_to_require(node))
                declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsAlias, Ast::SymbolFlagsAliasExcludes);
            else if (Ast::is_block_or_catch_scoped(node))
                bind_block_scoped_declaration(node, Ast::SymbolFlagsBlockScopedVariable,
                                              Ast::SymbolFlagsBlockScopedVariableExcludes);
            else if (Ast::is_part_of_parameter_declaration(node))
                declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsFunctionScopedVariable,
                                                       Ast::SymbolFlagsParameterExcludes);
            else
                declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsFunctionScopedVariable,
                                                       Ast::SymbolFlagsFunctionScopedVariableExcludes);
        }
    }

    void bind_parameter(Ast::Node* node) {
        auto decl = node->as_parameter_declaration();
        if (!(node->flags & Ast::NodeFlagsAmbient)) check_strict_mode_eval_or_arguments(node, decl->name());
        if (Ast::is_binding_pattern(decl->name())) {
            auto index = Slices::index(node->parent->parameters(), node);
            bind_anonymous_declaration(node, Ast::SymbolFlagsFunctionScopedVariable, Str("__") + Strconv::itoa(index));
        } else {
            declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsFunctionScopedVariable,
                                                   Ast::SymbolFlagsParameterExcludes);
        }
        if (Ast::is_parameter_property_declaration(node, node->parent)) {
            auto class_declaration = node->parent->parent;
            auto flags = Ast::SymbolFlagsProperty
                | (decl->question_token != nullptr ? Ast::SymbolFlagsOptional : Ast::SymbolFlagsNone);
            declare_symbol(Ast::get_members(class_declaration->symbol(), &symbol_extra_arena),
                           class_declaration->symbol(), node, flags, Ast::SymbolFlagsPropertyExcludes);
        }
    }

    void bind_function_declaration(Ast::Node* node) {
        note_async_function(node);
        check_strict_mode_function_name(node);
        bind_block_scoped_declaration(node, Ast::SymbolFlagsFunction, Ast::SymbolFlagsFunctionExcludes);
    }

    Ast::Node* get_infer_type_container(Ast::Node* node) {
        auto extends_type = Ast::find_ancestor(node, [&](Ast::Node* n) -> bool {
            auto parent = n->parent;
            return parent && Ast::is_conditional_type_node(parent)
                && parent->as_conditional_type_node()->extends_type == n;
        });
        if (extends_type) return extends_type->parent;
        return nullptr;
    }

    void bind_anonymous_declaration(Ast::Node* node, Ast::SymbolFlags symbol_flags, Str name) {
        auto symbol = new_symbol(symbol_flags, name);
        if (symbol_flags & (Ast::SymbolFlagsEnumMember | Ast::SymbolFlagsClassMember))
            symbol->set_parent(container->symbol());
        add_declaration_to_symbol(symbol, node, symbol_flags);
    }

    INLINE void bind_block_scoped_declaration(Ast::Node* node, Ast::SymbolFlags symbol_flags,
                                              Ast::SymbolFlags symbol_excludes) {
        if (block_scope_container->kind == Ast::KindModuleDeclaration
            || block_scope_container->kind == Ast::KindSourceFile && is_external_or_commonjs_module())
            declare_module_member(node, symbol_flags, symbol_excludes);
        else declare_local(block_scope_container, node, symbol_flags, symbol_excludes);
    }

    void bind_type_parameter(Ast::Node* node) {
        if (node->parent->kind == Ast::KindInferType)
            if (auto container = get_infer_type_container(node->parent))
                declare_local(container, node, Ast::SymbolFlagsTypeParameter, Ast::SymbolFlagsTypeParameterExcludes);
            else bind_anonymous_declaration(node, Ast::SymbolFlagsTypeParameter, get_declaration_name(node));
        else
            declare_symbol_and_add_to_symbol_table(node, Ast::SymbolFlagsTypeParameter,
                                                   Ast::SymbolFlagsTypeParameterExcludes);
    }

    Ast::Symbol* lookup_entity(Ast::Node* node, Ast::Node* container) {
        if (Ast::is_identifier(node)) return lookup_name(node->text(), container);
        if (node->expression()->kind == Ast::KindThisKeyword) {
            if (auto [_1, symbol_table] = get_this_class_and_symbol_table(); symbol_table) {
                if (auto name = Ast::get_element_or_property_access_name(node); name)
                    return symbol_table->get(name->text());
            }
            return nullptr;
        }
        if (auto symbol = get_initializer_symbol(lookup_entity(node->expression(), container));
            symbol && symbol->exports()) {
            if (auto name = Ast::get_element_or_property_access_name(node); name)
                return symbol->exports()->get(name->text());
        }
        return nullptr;
    }

    Ast::Symbol* lookup_name(Str name, Ast::Node* container) {
        for (; container; container = container->parent) {
            if (auto locals_container = container->locals_container_data(); locals_container) {
                if (auto local = locals_container->locals->get(name); local
                    && (local->flags()
                        & ((Ast::SymbolFlagsValue | Ast::SymbolFlagsExportValue) | Ast::SymbolFlagsAlias))) {
                    return Core::or_else(local->export_symbol(), local);
                }
            }
            if (auto declaration = container->declaration_data(); declaration && declaration->symbol) {
                if (auto symbol = declaration->symbol->exports()->get(name); symbol) return symbol;
            }
            if (container == this->container) break;
        }
        return nullptr;
    }

    void check_contextual_identifier(Ast::Node* node) {
        if (len(file->diagnostics()) == 0 && !(node->flags & Ast::NodeFlagsAmbient)
            && !(node->flags & Ast::NodeFlagsJSDoc) && !Ast::is_identifier_name(node)) {
            auto original_keyword_kind = Scanner::get_identifier_token(node->text());
            if (original_keyword_kind == Ast::KindIdentifier) return;
            if (original_keyword_kind >= Ast::KindFirstFutureReservedWord
                && original_keyword_kind <= Ast::KindLastFutureReservedWord) {
                error_on_node(node, get_strict_mode_identifier_message(node),
                              Args(Any(Scanner::declaration_name_to_string(node))));
            } else if (original_keyword_kind == Ast::KindAwaitKeyword) {
                if (Ast::is_external_module(file) && Ast::is_in_top_level_context(node)) {
                    error_on_node(node,
                                  Diagnostics::Identifier_expected_0_is_a_reserved_word_at_the_top_level_of_a_module,
                                  Args(Scanner::declaration_name_to_string(node)));
                } else if (node->flags & Ast::NodeFlagsAwaitContext) {
                    error_on_node(node, Diagnostics::Identifier_expected_0_is_a_reserved_word_that_cannot_be_used_here,
                                  Args(Scanner::declaration_name_to_string(node)));
                }
            } else if (original_keyword_kind == Ast::KindYieldKeyword && (node->flags & Ast::NodeFlagsYieldContext)) {
                error_on_node(node, Diagnostics::Identifier_expected_0_is_a_reserved_word_that_cannot_be_used_here,
                              Args(Scanner::declaration_name_to_string(node)));
            }
        }
    }

    void check_private_identifier(Ast::Node* node) {
        if (node->text() == "#constructor") {
            if (len(file->diagnostics()) == 0)
                error_on_node(node, Diagnostics::X_constructor_is_a_reserved_word,
                              Args(Scanner::declaration_name_to_string(node)));
        }
    }

    Diagnostics::Message* get_strict_mode_identifier_message(Ast::Node* node) {
        if (Ast::get_containing_class(node))
            return Diagnostics::
                Identifier_expected_0_is_a_reserved_word_in_strict_mode_Class_definitions_are_automatically_in_strict_mode;
        if (file->external_module_indicator)
            return Diagnostics::
                Identifier_expected_0_is_a_reserved_word_in_strict_mode_Modules_are_automatically_in_strict_mode;
        return Diagnostics::Identifier_expected_0_is_a_reserved_word_in_strict_mode;
    }

    void check_strict_mode_function_name(Ast::Node* node) {
        if (!(node->flags & Ast::NodeFlagsAmbient)) check_strict_mode_eval_or_arguments(node, node->name());
    }

    void check_strict_mode_binary_expression(Ast::Node* node) {
        auto expr = node->as_binary_expression();
        if (Ast::is_left_hand_side_expression(expr->left) && Ast::is_assignment_operator(expr->operator_token->kind))
            check_strict_mode_eval_or_arguments(node, expr->left);
        if (Ast::is_assignment_operator(expr->operator_token->kind)) file->assignments.push(node);
    }

    void check_strict_mode_catch_clause(Ast::Node* node) {
        auto clause = node->as_catch_clause();
        if (clause->variable_declaration)
            check_strict_mode_eval_or_arguments(node, clause->variable_declaration->as_variable_declaration()->name());
    }

    void check_strict_mode_delete_expression(Ast::Node* node) {
        auto expr = node->as_delete_expression();
        if (expr->expression->kind == Ast::KindIdentifier)
            error_on_node(expr->expression, Diagnostics::X_delete_cannot_be_called_on_an_identifier_in_strict_mode,
                          nullptr);
    }

    void check_strict_mode_postfix_unary_expression(Ast::Node* node) {
        check_strict_mode_eval_or_arguments(node, node->as_postfix_unary_expression()->operand);
        file->assignments.push(node);
    }

    void check_strict_mode_prefix_unary_expression(Ast::Node* node) {
        auto expr = node->as_prefix_unary_expression();
        if (expr->operator_ == Ast::KindPlusPlusToken || expr->operator_ == Ast::KindMinusMinusToken) {
            check_strict_mode_eval_or_arguments(node, expr->operand);
            file->assignments.push(node);
        }
    }

    void check_strict_mode_with_statement(Ast::Node* node) {
        error_on_first_token(node, Diagnostics::X_with_statements_are_not_allowed_in_strict_mode, nullptr);
    }

    void check_strict_mode_labeled_statement(Ast::Node* node) {
        auto data = node->as_labeled_statement();
        if (Ast::is_declaration_statement(data->statement) || Ast::is_variable_statement(data->statement))
            error_on_first_token(data->label, Diagnostics::A_label_is_not_allowed_here, nullptr);
    }

    void check_strict_mode_eval_or_arguments(Ast::Node* context_node, Ast::Node* name) {
        if (name && is_eval_or_arguments_identifier(name))
            error_on_node(name, get_strict_mode_eval_or_arguments_message(context_node), Args(name->text()));
    }

    Diagnostics::Message* get_strict_mode_eval_or_arguments_message(Ast::Node* node) {
        if (Ast::is_class_like(node) || Ast::get_containing_class(node)) {
            return Diagnostics::
                Code_contained_in_a_class_is_evaluated_in_JavaScript_s_strict_mode_which_does_not_allow_this_use_of_0_For_more_information_see_https_Colon_Slash_Slashdeveloper_mozilla_org_Slashen_US_Slashdocs_SlashWeb_SlashJavaScript_SlashReference_SlashStrict_mode;
        }
        if (file->external_module_indicator)
            return Diagnostics::Invalid_use_of_0_Modules_are_automatically_in_strict_mode;
        return Diagnostics::Invalid_use_of_0_in_strict_mode;
    }

    void bind_container(Ast::Node* node, ContainerFlags container_flags) {
        auto save_container = container;
        auto save_this_container = this_container;
        auto saved_block_scope_container = block_scope_container;
        if (container_flags & ContainerFlagsIsContainer) {
            container = node;
            block_scope_container = node;
        } else if (container_flags & ContainerFlagsIsBlockScopedContainer) {
            block_scope_container = node;
        }
        if (container_flags & ContainerFlagsIsThisContainer) this_container = node;
        if (container_flags & ContainerFlagsIsControlFlowContainer) {
            auto save_current_flow = current_flow;
            auto save_break_target = current_break_target;
            auto save_continue_target = current_continue_target;
            auto save_return_target = current_return_target;
            auto save_exception_target = current_exception_target;
            auto save_active_label_list = active_label_list;
            auto save_has_explicit_return = has_explicit_return;
            auto save_seen_this_keyword = seen_this_keyword;
            auto is_immediately_invoked = (container_flags & ContainerFlagsIsFunctionExpression)
                    && !Ast::has_syntactic_modifier(node, Ast::ModifierFlagsAsync)
                    && !is_generator_function_expression(node) && Ast::get_immediately_invoked_function_expression(node)
                || node->kind == Ast::KindClassStaticBlockDeclaration;
            if (!is_immediately_invoked) {
                auto flow_start = new_flow_node(Ast::FlowFlagsStart);
                current_flow = flow_start;
                if (container_flags
                    & (ContainerFlagsIsFunctionExpression
                       | ContainerFlagsIsObjectLiteralOrClassExpressionMethodOrAccessor))
                    flow_start->node = node;
            }
            if (is_immediately_invoked || node->kind == Ast::KindConstructor)
                current_return_target = new_flow_node(Ast::FlowFlagsBranchLabel);
            else current_return_target = nullptr;
            current_exception_target = nullptr;
            current_break_target = nullptr;
            current_continue_target = nullptr;
            active_label_list = nullptr;
            has_explicit_return = false;
            seen_this_keyword = false;
            bind_children(node);
            node->flags &= ~(Ast::NodeFlagsReachabilityAndEmitFlags | Ast::NodeFlagsContainsThis);
            if (!(current_flow->flags & Ast::FlowFlagsUnreachable)
                && (container_flags & ContainerFlagsIsFunctionLike)) {
                auto body_data = node->body_data();
                if (body_data && Ast::node_is_present(body_data->body)) {
                    node->flags |= Ast::NodeFlagsHasImplicitReturn;
                    if (has_explicit_return) node->flags |= Ast::NodeFlagsHasExplicitReturn;
                    body_data->end_flow_node = current_flow;
                }
            }
            if (seen_this_keyword) node->flags |= Ast::NodeFlagsContainsThis;
            if (node->kind == Ast::KindSourceFile) node->flags |= emit_flags;
            if (current_return_target) {
                add_antecedent(current_return_target, current_flow);
                current_flow = finish_flow_label(current_return_target);
                if (node->kind == Ast::KindConstructor || node->kind == Ast::KindClassStaticBlockDeclaration)
                    set_return_flow_node(node, current_flow);
            }
            if (!is_immediately_invoked) current_flow = save_current_flow;
            current_break_target = save_break_target;
            current_continue_target = save_continue_target;
            current_return_target = save_return_target;
            current_exception_target = save_exception_target;
            active_label_list = save_active_label_list;
            has_explicit_return = save_has_explicit_return;
            if (container_flags & ContainerFlagsPropagatesThisKeyword)
                seen_this_keyword = save_seen_this_keyword || seen_this_keyword;
            else seen_this_keyword = save_seen_this_keyword;
        } else if (container_flags & ContainerFlagsIsInterface) {
            auto save_seen_this_keyword = seen_this_keyword;
            seen_this_keyword = false;
            bind_children(node);
            if (seen_this_keyword) node->flags |= Ast::NodeFlagsContainsThis;
            else node->flags &= ~Ast::NodeFlagsContainsThis;
            seen_this_keyword = save_seen_this_keyword;
        } else {
            bind_children(node);
        }
        if (Ast::is_source_file(node) && Ast::is_in_js_file(node)) {
            for (auto statement : node->statements())
                if (Ast::is_js_type_alias_declaration(statement))
                    bind_block_scoped_declaration(statement, Ast::SymbolFlagsTypeAlias,
                                                  Ast::SymbolFlagsTypeAliasExcludes);
            Debug::assert(seen_commonjs_module_indicator == (file->commonjs_module_indicator != nullptr));
            if (seen_commonjs_module_indicator) {
                declare_commonjs_variable("module");
                declare_commonjs_variable("exports");
            }
        }
        if (Ast::is_source_file(node) && is_external_or_commonjs_module() || Ast::is_ambient_module(node))
            bind_commonjs_type_exports(node->symbol());
        container = save_container;
        this_container = save_this_container;
        block_scope_container = saved_block_scope_container;
    }

    void declare_commonjs_variable(Str name) {
        if (auto locals = Ast::get_locals(file->as_node()); !locals->get(name)) {
            auto symbol = new_symbol(Ast::SymbolFlagsFunctionScopedVariable | Ast::SymbolFlagsModuleExports, name);
            symbol->set_declarations(few<Ast::Node*>(file->as_node()));
            symbol->set_value_declaration(symbol->declarations()[0]);
            if (name == "module") {
                auto exports_property = new_symbol(Ast::SymbolFlagsModuleExports | Ast::SymbolFlagsProperty, "exports");
                exports_property->set_declarations(symbol->declarations());
                exports_property->set_value_declaration(symbol->value_declaration());
                exports_property->set_parent(symbol);
                symbol->set_members(Ast::new_symbol_table_with_capacity(1), &symbol_extra_arena);
                symbol->members()->set("exports", exports_property);
            }
            locals->set(name, symbol);
        }
    }

    void bind_children(Ast::Node* node) {
        auto save_in_assignment_pattern = in_assignment_pattern;
        in_assignment_pattern = false;
        if (current_flow == unreachable_flow) {
            if (auto flow_node_data = node->flow_node_data(); flow_node_data) flow_node_data->flow_node = nullptr;
            if (Ast::is_potentially_executable_node(node)) node->flags |= Ast::NodeFlagsUnreachable;
            bind_each_child(node);
            in_assignment_pattern = save_in_assignment_pattern;
            return;
        }
        if (Ast::KindFirstStatement <= node->kind && node->kind <= Ast::KindLastStatement) {
            if (auto flow_node_data = node->flow_node_data(); flow_node_data) flow_node_data->flow_node = current_flow;
        }
        switch (node->kind) {
            case Ast::KindWhileStatement: bind_while_statement(node); break;
            case Ast::KindDoStatement: bind_do_statement(node); break;
            case Ast::KindForStatement: bind_for_statement(node); break;
            case Ast::KindForInStatement:
            case Ast::KindForOfStatement: bind_for_in_or_for_of_statement(node); break;
            case Ast::KindIfStatement: bind_if_statement(node); break;
            case Ast::KindReturnStatement: bind_return_statement(node); break;
            case Ast::KindThrowStatement: bind_throw_statement(node); break;
            case Ast::KindBreakStatement:
                bind_break_or_continue_statement(node->label(), current_break_target, &ActiveLabel::break_target);
                break;
            case Ast::KindContinueStatement:
                bind_break_or_continue_statement(node->label(), current_continue_target, &ActiveLabel::continue_target);
                break;
            case Ast::KindTryStatement: bind_try_statement(node); break;
            case Ast::KindSwitchStatement: bind_switch_statement(node); break;
            case Ast::KindCaseBlock: bind_case_block(node); break;
            case Ast::KindCaseClause:
            case Ast::KindDefaultClause: bind_case_or_default_clause(node); break;
            case Ast::KindExpressionStatement: bind_expression_statement(node); break;
            case Ast::KindLabeledStatement: bind_labeled_statement(node); break;
            case Ast::KindPrefixUnaryExpression: bind_prefix_unary_expression_flow(node); break;
            case Ast::KindPostfixUnaryExpression: bind_postfix_unary_expression_flow(node); break;
            case Ast::KindBinaryExpression:
                if (Ast::is_destructuring_assignment(node)) {
                    in_assignment_pattern = save_in_assignment_pattern;
                    bind_destructuring_assignment_flow(node);
                    return;
                }
                bind_binary_expression_flow(node);
                break;
            case Ast::KindDeleteExpression: bind_delete_expression_flow(node); break;
            case Ast::KindConditionalExpression: bind_conditional_expression_flow(node); break;
            case Ast::KindVariableDeclaration: bind_variable_declaration_flow(node); break;
            case Ast::KindPropertyAccessExpression:
            case Ast::KindElementAccessExpression:
            case Ast::KindNonNullExpression: bind_chainable_expression_flow(node); break;
            case Ast::KindCallExpression: bind_call_expression_flow(node); break;
            case Ast::KindSourceFile: {
                auto source_file = node->as_source_file();
                bind_each_statement_functions_first(source_file->statements);
                bind(source_file->end_of_file_token);
                break;
            }
            case Ast::KindBlock:
            case Ast::KindModuleBlock: bind_each_statement_functions_first(node->statement_list()); break;
            case Ast::KindBindingElement: bind_binding_element_flow(node); break;
            case Ast::KindParameter: bind_parameter_flow(node); break;
            case Ast::KindObjectLiteralExpression:
            case Ast::KindArrayLiteralExpression:
            case Ast::KindPropertyAssignment:
            case Ast::KindSpreadElement:
                in_assignment_pattern = save_in_assignment_pattern;
                bind_each_child(node);
                break;
            default: bind_each_child(node); break;
        }
        in_assignment_pattern = save_in_assignment_pattern;
    }

    void bind_each_child(Ast::Node* node) {
        Ast::each_child_of_node(node, [this](Ast::Node* child) { return bind(child); });
    }

    void bind_each(Slice<Ast::Node*> nodes) {
        for (auto node : nodes) bind(node);
    }

    void bind_node_list(Ast::NodeList* node_list) {
        if (node_list) bind_each(node_list->nodes);
    }

    void bind_each_statement_functions_first(Ast::NodeList* statements) {
        for (auto node : statements->nodes)
            if (node->kind == Ast::KindFunctionDeclaration) bind(node);
        for (auto node : statements->nodes)
            if (node->kind != Ast::KindFunctionDeclaration) bind(node);
    }

    Ast::FlowNode* set_continue_target(Ast::Node* node, Ast::FlowNode* target) {
        auto label = active_label_list;
        while (label && node->parent->kind == Ast::KindLabeledStatement) {
            label->continue_target = target;
            label = label->next;
            node = node->parent;
        }
        return target;
    }

    template <class F>
    void with_conditional_branches(Ast::FlowNode* true_target, Ast::FlowNode* false_target, const F& bind_part) {
        auto saved_true_target = current_true_target;
        auto saved_false_target = current_false_target;
        current_true_target = true_target;
        current_false_target = false_target;
        bind_part();
        current_true_target = saved_true_target;
        current_false_target = saved_false_target;
    }

    void add_condition_flow(Ast::Node* node, Ast::FlowNode* true_target, Ast::FlowNode* false_target) {
        add_antecedent(true_target, create_flow_condition(Ast::FlowFlagsTrueCondition, current_flow, node));
        add_antecedent(false_target, create_flow_condition(Ast::FlowFlagsFalseCondition, current_flow, node));
    }

    void bind_condition(Ast::Node* node, Ast::FlowNode* true_target, Ast::FlowNode* false_target) {
        with_conditional_branches(true_target, false_target, [&] { bind(node); });
        if (!node
            || !is_logical_assignment_expression(node) && !Ast::is_logical_expression(node)
                && !(Ast::is_optional_chain(node) && Ast::is_outermost_optional_chain(node))) {
            add_condition_flow(node, true_target, false_target);
        }
    }

    void bind_iterative_statement(Ast::Node* node, Ast::FlowNode* break_target, Ast::FlowNode* continue_target) {
        auto save_break_target = current_break_target;
        auto save_continue_target = current_continue_target;
        current_break_target = break_target;
        current_continue_target = continue_target;
        bind(node);
        current_break_target = save_break_target;
        current_continue_target = save_continue_target;
    }

    void bind_assignment_target_flow(Ast::Node* node) {
        switch (node->kind) {
            case Ast::KindArrayLiteralExpression:
                for (auto e : node->elements())
                    if (e->kind == Ast::KindSpreadElement) bind_assignment_target_flow(e->expression());
                    else bind_destructuring_target_flow(e);
                break;
            case Ast::KindObjectLiteralExpression:
                for (auto p : node->properties()) {
                    switch (p->kind) {
                        case Ast::KindPropertyAssignment: bind_destructuring_target_flow(p->initializer()); break;
                        case Ast::KindShorthandPropertyAssignment:
                            bind_assignment_target_flow(p->as_shorthand_property_assignment()->name());
                            break;
                        case Ast::KindSpreadAssignment: bind_assignment_target_flow(p->expression()); break;
                    }
                }
                break;
            default:
                if (is_narrowable_reference(node))
                    current_flow = create_flow_mutation(Ast::FlowFlagsAssignment, current_flow, node);
                break;
        }
    }

    void bind_destructuring_target_flow(Ast::Node* node) {
        if (Ast::is_binary_expression(node)
            && node->as_binary_expression()->operator_token->kind == Ast::KindEqualsToken)
            bind_assignment_target_flow(node->as_binary_expression()->left);
        else bind_assignment_target_flow(node);
    }

    void bind_while_statement(Ast::Node* node) {
        auto stmt = node->as_while_statement();
        auto pre_while_label = set_continue_target(node, create_loop_label());
        auto pre_body_label = create_branch_label();
        auto post_while_label = create_branch_label();
        add_antecedent(pre_while_label, current_flow);
        current_flow = pre_while_label;
        bind_condition(stmt->expression, pre_body_label, post_while_label);
        current_flow = finish_flow_label(pre_body_label);
        bind_iterative_statement(stmt->Ast::IterationStatementBase::statement, post_while_label, pre_while_label);
        add_antecedent(pre_while_label, current_flow);
        current_flow = finish_flow_label(post_while_label);
    }

    void bind_do_statement(Ast::Node* node) {
        auto stmt = node->as_do_statement();
        auto pre_do_label = create_loop_label();
        auto pre_condition_label = set_continue_target(node, create_branch_label());
        auto post_do_label = create_branch_label();
        add_antecedent(pre_do_label, current_flow);
        current_flow = pre_do_label;
        bind_iterative_statement(stmt->Ast::IterationStatementBase::statement, post_do_label, pre_condition_label);
        add_antecedent(pre_condition_label, current_flow);
        current_flow = finish_flow_label(pre_condition_label);
        bind_condition(stmt->expression, pre_do_label, post_do_label);
        current_flow = finish_flow_label(post_do_label);
    }

    void bind_for_statement(Ast::Node* node) {
        auto stmt = node->as_for_statement();
        bind(stmt->initializer);
        if (current_flow == unreachable_flow) {
            bind(stmt->condition);
            bind(stmt->Ast::IterationStatementBase::statement);
            bind(stmt->incrementor);
            return;
        }
        auto pre_loop_label = set_continue_target(node, create_loop_label());
        auto pre_body_label = create_branch_label();
        auto pre_incrementor_label = create_branch_label();
        auto post_loop_label = create_branch_label();
        add_antecedent(pre_loop_label, current_flow);
        current_flow = pre_loop_label;
        bind_condition(stmt->condition, pre_body_label, post_loop_label);
        current_flow = finish_flow_label(pre_body_label);
        bind_iterative_statement(stmt->Ast::IterationStatementBase::statement, post_loop_label, pre_incrementor_label);
        add_antecedent(pre_incrementor_label, current_flow);
        current_flow = finish_flow_label(pre_incrementor_label);
        bind(stmt->incrementor);
        add_antecedent(pre_loop_label, current_flow);
        current_flow = finish_flow_label(post_loop_label);
    }

    void bind_for_in_or_for_of_statement(Ast::Node* node) {
        auto stmt = node->as_for_in_or_of_statement();
        bind(stmt->expression);
        if (current_flow == unreachable_flow) {
            bind(stmt->initializer);
            bind(stmt->statement);
            return;
        }
        auto pre_loop_label = set_continue_target(node, create_loop_label());
        auto post_loop_label = create_branch_label();
        add_antecedent(pre_loop_label, current_flow);
        current_flow = pre_loop_label;
        if (node->kind == Ast::KindForOfStatement) bind(stmt->await_modifier);
        add_antecedent(post_loop_label, current_flow);
        bind(stmt->initializer);
        if (stmt->initializer->kind != Ast::KindVariableDeclarationList) bind_assignment_target_flow(stmt->initializer);
        bind_iterative_statement(stmt->statement, post_loop_label, pre_loop_label);
        add_antecedent(pre_loop_label, current_flow);
        current_flow = finish_flow_label(post_loop_label);
    }

    void bind_if_statement(Ast::Node* node) {
        auto stmt = node->as_if_statement();
        auto then_label = create_branch_label();
        auto else_label = create_branch_label();
        auto post_if_label = create_branch_label();
        bind_condition(stmt->expression, then_label, else_label);
        current_flow = finish_flow_label(then_label);
        bind(stmt->then_statement);
        add_antecedent(post_if_label, current_flow);
        current_flow = finish_flow_label(else_label);
        bind(stmt->else_statement);
        add_antecedent(post_if_label, current_flow);
        current_flow = finish_flow_label(post_if_label);
    }

    void bind_return_statement(Ast::Node* node) {
        bind(node->expression());
        if (current_return_target) add_antecedent(current_return_target, current_flow);
        current_flow = unreachable_flow;
        has_explicit_return = true;
        has_flow_effects = true;
    }

    void bind_throw_statement(Ast::Node* node) {
        bind(node->expression());
        current_flow = unreachable_flow;
        has_flow_effects = true;
    }

    void bind_break_or_continue_statement(Ast::Node* label, Ast::FlowNode* target,
                                          Ast::FlowNode* ActiveLabel::*target_of_label) {
        bind(label);
        if (label) {
            auto active_label = find_active_label(label->text());
            if (!active_label) return;
            active_label->referenced = true;
            target = active_label->*target_of_label;
        }
        if (target) {
            add_antecedent(target, current_flow);
            current_flow = unreachable_flow;
            has_flow_effects = true;
        }
    }

    ActiveLabel* find_active_label(Str name) {
        for (auto label = active_label_list; label; label = label->next)
            if (label->name == name) return label;
        return nullptr;
    }

    void bind_try_statement(Ast::Node* node) {
        auto stmt = node->as_try_statement();
        auto save_return_target = current_return_target;
        auto save_exception_target = current_exception_target;
        auto normal_exit_label = create_branch_label();
        auto return_label = create_branch_label();
        auto exception_label = create_branch_label();
        if (stmt->finally_block) current_return_target = return_label;
        add_antecedent(exception_label, current_flow);
        current_exception_target = exception_label;
        bind(stmt->try_block);
        add_antecedent(normal_exit_label, current_flow);
        if (stmt->catch_clause) {
            current_flow = finish_flow_label(exception_label);
            exception_label = create_branch_label();
            add_antecedent(exception_label, current_flow);
            current_exception_target = exception_label;
            bind(stmt->catch_clause);
            add_antecedent(normal_exit_label, current_flow);
        }
        current_return_target = save_return_target;
        current_exception_target = save_exception_target;
        if (stmt->finally_block) {
            auto finally_label = create_branch_label();
            finally_label->antecedents =
                combine_flow_lists(normal_exit_label->antecedents,
                                   combine_flow_lists(exception_label->antecedents, return_label->antecedents));
            current_flow = finally_label;
            bind(stmt->finally_block);
            if (current_flow->flags & Ast::FlowFlagsUnreachable) {
                current_flow = unreachable_flow;
            } else {
                if (current_return_target && return_label->antecedents)
                    add_antecedent(current_return_target,
                                   create_reduce_label(finally_label, return_label->antecedents, current_flow));
                if (current_exception_target && exception_label->antecedents)
                    add_antecedent(current_exception_target,
                                   create_reduce_label(finally_label, exception_label->antecedents, current_flow));
                if (normal_exit_label->antecedents)
                    current_flow = create_reduce_label(finally_label, normal_exit_label->antecedents, current_flow);
                else current_flow = unreachable_flow;
            }
        } else {
            current_flow = finish_flow_label(normal_exit_label);
        }
    }

    void bind_switch_statement(Ast::Node* node) {
        auto stmt = node->as_switch_statement();
        auto post_switch_label = create_branch_label();
        bind(stmt->expression);
        auto save_break_target = current_break_target;
        auto save_pre_switch_case_flow = pre_switch_case_flow;
        current_break_target = post_switch_label;
        pre_switch_case_flow = current_flow;
        bind(stmt->case_block);
        add_antecedent(post_switch_label, current_flow);
        auto has_default = Core::some<Ast::Node*>(stmt->case_block->as_case_block()->clauses->nodes,
                                                  [&](Ast::Node* c) { return c->kind == Ast::KindDefaultClause; });
        if (!has_default)
            add_antecedent(post_switch_label, create_flow_switch_clause(pre_switch_case_flow, node, 0, 0));
        current_break_target = save_break_target;
        pre_switch_case_flow = save_pre_switch_case_flow;
        current_flow = finish_flow_label(post_switch_label);
    }

    void bind_case_block(Ast::Node* node) {
        auto switch_statement = node->parent;
        auto clauses = node->as_case_block()->clauses->nodes;
        auto is_narrowing_switch = switch_statement->expression()->kind == Ast::KindTrueKeyword
            || is_narrowing_expression(switch_statement->expression());
        Ast::FlowNode* fallthrough_flow = unreachable_flow;
        for (int i = 0; i < len(clauses); ++i) {
            auto clause_start = i;
            while (len(clauses[i]->statements()) == 0 && i + 1 < len(clauses)) {
                if (fallthrough_flow == unreachable_flow) current_flow = pre_switch_case_flow;
                bind(clauses[i]);
                ++i;
            }
            auto pre_case_label = create_branch_label();
            auto pre_case_flow = pre_switch_case_flow;
            if (is_narrowing_switch)
                pre_case_flow = create_flow_switch_clause(pre_switch_case_flow, switch_statement, clause_start, i + 1);
            add_antecedent(pre_case_label, pre_case_flow);
            add_antecedent(pre_case_label, fallthrough_flow);
            current_flow = finish_flow_label(pre_case_label);
            auto clause = clauses[i];
            bind(clause);
            fallthrough_flow = current_flow;
            if (!(current_flow->flags & Ast::FlowFlagsUnreachable) && i != len(clauses) - 1)
                clause->case_or_default_clause_data()->fallthrough_flow_node = current_flow;
        }
    }

    void bind_case_or_default_clause(Ast::Node* node) {
        auto clause = node->case_or_default_clause_data();
        if (node->kind == Ast::KindCaseClause) {
            auto save_current_flow = current_flow;
            current_flow = pre_switch_case_flow;
            bind(node->expression());
            current_flow = save_current_flow;
        }
        bind_each(clause->statements->nodes);
    }

    void bind_expression_statement(Ast::Node* node) {
        auto stmt = node->as_expression_statement();
        bind(stmt->expression);
        maybe_bind_expression_flow_if_call(stmt->expression);
    }

    void maybe_bind_expression_flow_if_call(Ast::Node* node) {
        if (Ast::is_call_expression(node)) {
            if (node->expression()->kind != Ast::KindSuperKeyword && Ast::is_dotted_name(node->expression()))
                current_flow = create_flow_call(current_flow, node);
        }
    }

    void bind_labeled_statement(Ast::Node* node) {
        auto stmt = node->as_labeled_statement();
        auto post_statement_label = create_branch_label();
        active_label_list = create(ActiveLabel{.next = active_label_list,
                                               .break_target = post_statement_label,
                                               .continue_target = nullptr,
                                               .name = stmt->label->text(),
                                               .referenced = false});
        bind(stmt->label);
        bind(stmt->statement);
        if (!active_label_list->referenced) stmt->label->flags |= Ast::NodeFlagsUnreachable;
        active_label_list = active_label_list->next;
        add_antecedent(post_statement_label, current_flow);
        current_flow = finish_flow_label(post_statement_label);
    }

    void bind_prefix_unary_expression_flow(Ast::Node* node) {
        if (auto expr = node->as_prefix_unary_expression(); expr->operator_ == Ast::KindExclamationToken) {
            auto save_true_target = current_true_target;
            current_true_target = current_false_target;
            current_false_target = save_true_target;
            bind_each_child(node);
            current_false_target = current_true_target;
            current_true_target = save_true_target;
        } else {
            bind_each_child(node);
            if (expr->operator_ == Ast::KindPlusPlusToken || expr->operator_ == Ast::KindMinusMinusToken)
                bind_assignment_target_flow(expr->operand);
        }
    }

    void bind_postfix_unary_expression_flow(Ast::Node* node) {
        auto expr = node->as_postfix_unary_expression();
        bind_each_child(node);
        if (expr->operator_ == Ast::KindPlusPlusToken || expr->operator_ == Ast::KindMinusMinusToken)
            bind_assignment_target_flow(expr->operand);
    }

    void bind_destructuring_assignment_flow(Ast::Node* node) {
        auto expr = node->as_binary_expression();
        if (in_assignment_pattern) {
            in_assignment_pattern = false;
            bind(expr->operator_token);
            bind(expr->right);
            in_assignment_pattern = true;
            bind(expr->left);
            bind(expr->type);
        } else {
            in_assignment_pattern = true;
            bind(expr->left);
            bind(expr->type);
            in_assignment_pattern = false;
            bind(expr->operator_token);
            bind(expr->right);
        }
        bind_assignment_target_flow(expr->left);
    }

    void bind_binary_expression_flow(Ast::Node* node) {
        auto expr = node->as_binary_expression();
        auto operator_ = expr->operator_token->kind;
        if (Ast::is_logical_or_coalescing_binary_operator(operator_)
            || Ast::is_logical_or_coalescing_assignment_operator(operator_)) {
            if (is_top_level_logical_expression(node)) {
                auto post_expression_label = create_branch_label();
                auto save_current_flow = current_flow;
                auto save_has_flow_effects = has_flow_effects;
                has_flow_effects = false;
                bind_logical_like_expression(node, post_expression_label, post_expression_label);
                current_flow = has_flow_effects ? finish_flow_label(post_expression_label) : save_current_flow;
                has_flow_effects = has_flow_effects || save_has_flow_effects;
            } else {
                bind_logical_like_expression(node, current_true_target, current_false_target);
            }
        } else {
            bind(expr->left);
            bind(expr->type);
            if (operator_ == Ast::KindCommaToken) maybe_bind_expression_flow_if_call(expr->left);
            bind(expr->operator_token);
            bind(expr->right);
            if (operator_ == Ast::KindCommaToken) maybe_bind_expression_flow_if_call(expr->right);
            if (Ast::is_assignment_operator(operator_) && !Ast::is_assignment_target(node)) {
                bind_assignment_target_flow(expr->left);
                if (operator_ == Ast::KindEqualsToken && expr->left->kind == Ast::KindElementAccessExpression) {
                    auto element_access = expr->left->as_element_access_expression();
                    if (is_narrowable_operand(element_access->expression))
                        current_flow = create_flow_mutation(Ast::FlowFlagsArrayMutation, current_flow, node);
                }
            }
        }
    }

    void bind_logical_like_expression(Ast::Node* node, Ast::FlowNode* true_target, Ast::FlowNode* false_target) {
        auto expr = node->as_binary_expression();
        auto pre_right_label = create_branch_label();
        if (expr->operator_token->kind == Ast::KindAmpersandAmpersandToken
            || expr->operator_token->kind == Ast::KindAmpersandAmpersandEqualsToken)
            bind_condition(expr->left, pre_right_label, false_target);
        else if (expr->operator_token->kind == Ast::KindQuestionQuestionToken
                 || expr->operator_token->kind == Ast::KindQuestionQuestionEqualsToken)
            bind_nullish_coalescing_left(node, true_target, false_target, pre_right_label);
        else bind_condition(expr->left, true_target, pre_right_label);
        current_flow = finish_flow_label(pre_right_label);
        bind(expr->operator_token);
        if (Ast::is_logical_or_coalescing_assignment_operator(expr->operator_token->kind)) {
            with_conditional_branches(true_target, false_target, [&] { bind(expr->right); });
            bind_assignment_target_flow(expr->left);
            add_condition_flow(node, true_target, false_target);
        } else {
            bind_condition(expr->right, true_target, false_target);
        }
    }

    void bind_nullish_coalescing_left(Ast::Node* node, Ast::FlowNode* true_target, Ast::FlowNode* false_target,
                                      Ast::FlowNode* pre_right_label) {
        auto left = node->as_binary_expression()->left;
        auto falsy_target = false_target;
        if (auto parent = Ast::walk_up_parenthesized_expressions(node->parent);
            Ast::is_optional_chain_root(parent) && Ast::skip_parentheses(parent->expression()) == node) {
            falsy_target = true_target;
        } else if (false_target == current_nullish_target) {
            falsy_target = current_falsy_target;
        }
        auto save_nullish_target = current_nullish_target;
        auto save_falsy_target = current_falsy_target;
        current_nullish_target = pre_right_label;
        current_falsy_target = falsy_target;
        bind_condition(left, true_target, pre_right_label);
        current_nullish_target = save_nullish_target;
        current_falsy_target = save_falsy_target;
        if (is_logical_assignment_expression(left) || Ast::is_logical_expression(left))
            add_antecedent(falsy_target, finish_flow_label(pre_right_label));
        else if (falsy_target != true_target)
            add_antecedent(
                falsy_target,
                create_flow_condition(Ast::FlowFlagsFalseCondition | Ast::FlowFlagsNonNullish, current_flow, left));
    }

    void bind_delete_expression_flow(Ast::Node* node) {
        auto expr = node->as_delete_expression();
        bind_each_child(node);
        if (expr->expression->kind == Ast::KindPropertyAccessExpression) bind_assignment_target_flow(expr->expression);
    }

    void bind_conditional_expression_flow(Ast::Node* node) {
        auto expr = node->as_conditional_expression();
        auto true_label = create_branch_label();
        auto false_label = create_branch_label();
        auto post_expression_label = create_branch_label();
        auto save_current_flow = current_flow;
        auto save_has_flow_effects = has_flow_effects;
        has_flow_effects = false;
        bind_condition(expr->condition, true_label, false_label);
        current_flow = finish_flow_label(true_label);
        bind(expr->question_token);
        bind(expr->when_true);
        add_antecedent(post_expression_label, current_flow);
        current_flow = finish_flow_label(false_label);
        bind(expr->colon_token);
        bind(expr->when_false);
        add_antecedent(post_expression_label, current_flow);
        current_flow = has_flow_effects ? finish_flow_label(post_expression_label) : save_current_flow;
        has_flow_effects = has_flow_effects || save_has_flow_effects;
    }

    void bind_variable_declaration_flow(Ast::Node* node) {
        bind_each_child(node);
        if (node->initializer() || Ast::is_for_in_or_of_statement(node->parent->parent))
            bind_initialized_variable_flow(node);
    }

    void bind_initialized_variable_flow(Ast::Node* node) {
        auto name = node->name();
        if (name && Ast::is_binding_pattern(name))
            for (auto child : name->elements()) bind_initialized_variable_flow(child);
        else current_flow = create_flow_mutation(Ast::FlowFlagsAssignment, current_flow, node);
    }

    void bind_chainable_expression_flow(Ast::Node* node) {
        if (Ast::is_optional_chain(node)) bind_optional_chain_flow(node);
        else bind_each_child(node);
    }

    void bind_optional_chain_flow(Ast::Node* node) {
        if (is_top_level_logical_expression(node)) {
            auto post_expression_label = create_branch_label();
            auto save_current_flow = current_flow;
            auto save_has_flow_effects = has_flow_effects;
            bind_optional_chain(node, post_expression_label, post_expression_label);
            current_flow = has_flow_effects ? finish_flow_label(post_expression_label) : save_current_flow;
            has_flow_effects = has_flow_effects || save_has_flow_effects;
        } else {
            bind_optional_chain(node, current_true_target, current_false_target);
        }
    }

    void bind_optional_chain(Ast::Node* node, Ast::FlowNode* true_target, Ast::FlowNode* false_target) {
        Ast::FlowNode* pre_chain_label = Ast::is_optional_chain_root(node) ? create_branch_label() : nullptr;
        bind_optional_expression(node->expression(), pre_chain_label != nullptr ? pre_chain_label : true_target,
                                 false_target);
        if (pre_chain_label) current_flow = finish_flow_label(pre_chain_label);
        with_conditional_branches(true_target, false_target, [&] { bind_optional_chain_rest(node); });
        if (Ast::is_outermost_optional_chain(node)) add_condition_flow(node, true_target, false_target);
    }

    void bind_optional_expression(Ast::Node* node, Ast::FlowNode* true_target, Ast::FlowNode* false_target) {
        with_conditional_branches(true_target, false_target, [&] { bind(node); });
        if (!Ast::is_optional_chain(node) || Ast::is_outermost_optional_chain(node))
            add_condition_flow(node, true_target, false_target);
    }

    void bind_optional_chain_rest(Ast::Node* node) {
        switch (node->kind) {
            case Ast::KindPropertyAccessExpression:
                bind(node->question_dot_token());
                bind(node->name());
                break;
            case Ast::KindElementAccessExpression:
                bind(node->question_dot_token());
                bind(node->as_element_access_expression()->argument_expression);
                break;
            case Ast::KindCallExpression:
                bind(node->question_dot_token());
                bind_node_list(node->type_argument_list());
                bind_each(node->arguments());
                break;
        }
    }

    void bind_call_expression_flow(Ast::Node* node) {
        auto call = node->as_call_expression();
        if (Ast::is_optional_chain(node)) {
            bind_optional_chain_flow(node);
        } else {
            auto expr = Ast::skip_parentheses(call->expression);
            if (expr->kind == Ast::KindFunctionExpression || expr->kind == Ast::KindArrowFunction) {
                bind_node_list(call->type_arguments);
                bind_each(call->arguments->nodes);
                bind(call->expression);
            } else {
                bind_each_child(node);
                if (call->expression->kind == Ast::KindSuperKeyword)
                    current_flow = create_flow_call(current_flow, node);
            }
        }
        if (Ast::is_property_access_expression(call->expression)) {
            auto access = call->expression->as_property_access_expression();
            if (Ast::is_identifier(access->name()) && is_narrowable_operand(access->expression)
                && Ast::is_push_or_unshift_identifier(access->name()))
                current_flow = create_flow_mutation(Ast::FlowFlagsArrayMutation, current_flow, node);
        }
    }

    void bind_binding_element_flow(Ast::Node* node) {
        auto elem = node->as_binding_element();
        bind(elem->dot_dot_dot_token);
        bind(elem->property_name);
        bind_initializer(elem->initializer);
        bind(elem->name());
    }

    INLINE void bind_parameter_flow(Ast::Node* node) {
        auto param = node->as_parameter_declaration();
        bind_node_list(param->Ast::ModifiersBase::modifiers());
        bind(param->dot_dot_dot_token);
        bind(param->question_token);
        bind(param->type);
        bind_initializer(param->initializer);
        bind(param->name());
    }

    void bind_initializer(Ast::Node* node) {
        if (!node) return;
        auto entry_flow = current_flow;
        bind(node);
        if (entry_flow == unreachable_flow || entry_flow == current_flow) return;
        auto exit_flow = create_branch_label();
        add_antecedent(exit_flow, entry_flow);
        add_antecedent(exit_flow, current_flow);
        current_flow = finish_flow_label(exit_flow);
    }

    void add_declaration_to_symbol(Ast::Symbol* symbol, Ast::Node* node, Ast::SymbolFlags symbol_flags) {
        symbol->set_flags(symbol->flags() | symbol_flags);
        node->declaration_data()->symbol = symbol;
        bool lazy = symbol->is_lazy() || (node->flags & Ast::NodeFlagsLazy);
        if (len(symbol->declarations()) == 0) symbol->set_declarations(few<Ast::Node*>(node));
        else symbol->set_declarations(Core::append_if_unique(symbol->declarations(), node));
        if (lazy) symbol->set_lazy();
        if ((symbol->flags() & Ast::SymbolFlagsConstEnumOnlyModule)
            && (symbol->flags() & ((Ast::SymbolFlagsFunction | Ast::SymbolFlagsClass) | Ast::SymbolFlagsRegularEnum))) {
            symbol->set_flags(symbol->flags() & ~Ast::SymbolFlagsConstEnumOnlyModule);
            not_const_enum_only_modules.add(symbol);
        }
        if (symbol_flags & Ast::SymbolFlagsValue) set_value_declaration(symbol, node);
    }

    COLD void error_on_node(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args) {
        add_diagnostic(create_diagnostic_for_node(node, message, args));
    }

    COLD void error_on_first_token(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args) {
        auto span = Scanner::get_range_of_token_at_position(file, node->pos());
        add_diagnostic(Ast::new_diagnostic(file, span, message, args));
    }

    COLD Ast::Diagnostic* create_diagnostic_for_node(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args) {
        return Ast::new_diagnostic(file, Scanner::get_error_range_for_node(file, node), message, args);
    }

    COLD void add_diagnostic(Ast::Diagnostic* diagnostic) {
        file->set_bind_diagnostics(append(file->bind_diagnostics(), diagnostic));
    }
};

Sync_::Pool binder_pool = Sync_::Pool{.create = own([]() mutable -> Any { return Any(create<Binder>()); })};

Binder* get_binder() { return as<Binder*>(binder_pool.get()); }

void put_binder(Binder* b) {
    *b = Binder{.assignments = b->assignments.to(0)};
    binder_pool.put(Any(b));
}

void bind_now(Ast::SourceFile* file) {
    file->bind_once([&]() {
        auto b = get_binder();
        auto taken = b;
        Defer give_back([&] { put_binder(taken); });
        b->file = file;
        Ast::building = true;
        Defer not_building([] { Ast::building = false; });
        b->unreachable_flow = b->new_flow_node(Ast::FlowFlagsUnreachable);
        b->bind(file->as_node());
        b->bind_deferred_expando_assignments();
        b->link_assignments();
        Slices::sort_stable_func(file->assignments,
                                 [](Ast::Node* a, Ast::Node* b) -> int { return a->pos() - b->pos(); });
        file->symbol_count = b->symbol_count;
    });
}

}
