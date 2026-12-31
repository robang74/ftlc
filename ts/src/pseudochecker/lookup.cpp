// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace PseudoChecker {
PseudoChecker* new_pseudo_checker(bool strict_null_checks, bool exact_optional_property_types) {
    return create(PseudoChecker{.strict_null_checks = strict_null_checks,
                                .exact_optional_property_types = exact_optional_property_types});
}

static bool is_only_inferred(PseudoType* t) {
    return t->kind == PseudoTypeKindInferred && len(t->as<PseudoTypeInferred>()->error_nodes) == 0;
}

PseudoType* PseudoChecker::get_return_type_of_signature(Ast::Node* signature_node) {
    switch (signature_node->kind) {
        case Ast::KindGetAccessor: return get_type_of_accessor(signature_node);
        case Ast::KindMethodDeclaration:
        case Ast::KindFunctionDeclaration:
        case Ast::KindConstructor:
        case Ast::KindMethodSignature:
        case Ast::KindCallSignature:
        case Ast::KindConstructSignature:
        case Ast::KindSetAccessor:
        case Ast::KindIndexSignature:
        case Ast::KindFunctionType:
        case Ast::KindConstructorType:
        case Ast::KindFunctionExpression:
        case Ast::KindArrowFunction:
        case Ast::KindJSDocSignature: return create_return_from_signature(signature_node);
        default:
            Debug::fail_bad_syntax_kind(Any(signature_node), Args(Str("Node needs to be an inferrable node")));
            return nullptr;
    }
}

PseudoType* PseudoChecker::get_type_of_accessor(Ast::Node* accessor) { return type_from_accessor(accessor); }

PseudoType* PseudoChecker::get_type_of_declaration(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindParameter: return type_from_parameter(node->as_parameter_declaration());
        case Ast::KindVariableDeclaration: return type_from_variable(node->as_variable_declaration());
        case Ast::KindPropertySignature:
        case Ast::KindPropertyDeclaration:
        case Ast::KindJSDocPropertyTag: return type_from_property(node);
        case Ast::KindBindingElement:
        case Ast::KindCallExpression: return new_pseudo_type_no_result(node);
        case Ast::KindExportAssignment: return type_from_expression(node->as_export_assignment()->expression);
        case Ast::KindPropertyAccessExpression:
        case Ast::KindElementAccessExpression:
        case Ast::KindBinaryExpression: return type_from_expando_property(node);
        case Ast::KindPropertyAssignment:
        case Ast::KindShorthandPropertyAssignment: return type_from_property_assignment(node);
        default:
            Debug::fail_bad_syntax_kind(Any(node), Args(Str("node needs to be an inferrable node")));
            return nullptr;
    }
}

PseudoType* PseudoChecker::type_from_property_assignment(Ast::Node* node) {
    if (auto annotation = node->type()) return new_pseudo_type_direct(annotation);
    if (node->kind == Ast::KindPropertyAssignment && node->initializer())
        if (auto expr = type_from_expression(node->initializer()); !is_only_inferred(expr)) return expr;
    return new_pseudo_type_no_result(node);
}

PseudoType* PseudoChecker::type_from_expando_property(Ast::Node* node) {
    auto declared_type = node->type();
    return declared_type ? new_pseudo_type_direct(declared_type) : new_pseudo_type_no_result(node);
}

PseudoType* PseudoChecker::type_from_property(Ast::Node* node) {
    if (auto t = node->type()) return new_pseudo_type_direct(t);
    if (Ast::is_property_declaration(node)) {
        if (auto init = node->initializer(); init && !is_contextually_typed(node)) {
            if (Ast::has_syntactic_modifier(node, Ast::ModifierFlagsReadonly) && Ast::is_template_expression(init))
                return new_pseudo_type_no_result(node);
            auto expr = type_from_expression(init);
            if (!is_only_inferred(expr))
                return expr->kind != PseudoTypeKindDirect && node->question_token()
                    ? add_undefined_if_definitely_required(expr)
                    : expr;
        }
    }
    return new_pseudo_type_no_result(node);
}

PseudoType* PseudoChecker::type_from_variable(Ast::VariableDeclaration* declaration) {
    if (auto t = declaration->type) return new_pseudo_type_direct(t);
    auto init = declaration->initializer;
    auto symbol = declaration->Ast::DeclarationBase::symbol;
    if (init && symbol && Core::count_where(symbol->declarations(), Ast::is_variable_declaration) == 1) {
        if (!is_contextually_typed(declaration->as_node())) {
            if (Ast::is_var_const(declaration->as_node()) && Ast::is_template_expression(init))
                return new_pseudo_type_no_result(declaration->as_node());
            if (auto expr = type_from_expression(init); !is_only_inferred(expr)) return expr;
        }
    }
    return new_pseudo_type_no_result(declaration->as_node());
}

PseudoType* PseudoChecker::type_from_accessor(Ast::Node* accessor) {
    auto accessor_declarations = Ast::get_all_accessor_declarations_for_declaration(
        accessor, accessor->declaration_data()->symbol->declarations());
    auto accessor_type = get_type_annotation_from_all_accessor_declarations(accessor, accessor_declarations);
    if (accessor_type && !Ast::is_type_predicate_node(accessor_type)) return new_pseudo_type_direct(accessor_type);
    if (accessor_declarations.get_accessor) {
        auto res = create_return_from_signature(accessor_declarations.get_accessor->as_node());
        if (is_only_inferred(res)) {
            auto error_nodes = slice_of<Ast::Node*>(accessor_declarations.get_accessor->as_node());
            if (accessor_declarations.set_accessor) error_nodes.push(accessor_declarations.set_accessor->as_node());
            res = new_pseudo_type_inferred(res->as<PseudoTypeInferred>()->expression,
                                           res->as<PseudoTypeInferred>()->is_signature_return, error_nodes);
        }
        return res;
    }
    return new_pseudo_type_no_result(accessor);
}

Ast::Node* PseudoChecker::get_type_annotation_from_all_accessor_declarations(Ast::Node* node,
                                                                             Ast::AllAccessorDeclarations accessors) {
    auto accessor_type = get_type_annotation_from_accessor(node);
    if (!accessor_type && node != accessors.first_accessor)
        accessor_type = get_type_annotation_from_accessor(accessors.first_accessor);
    if (!accessor_type && accessors.second_accessor && node != accessors.second_accessor)
        accessor_type = get_type_annotation_from_accessor(accessors.second_accessor);
    return accessor_type;
}

Ast::Node* PseudoChecker::get_type_annotation_from_accessor(Ast::Node* node) {
    if (!node) return nullptr;
    if (node->kind == Ast::KindGetAccessor) return node->as_get_accessor_declaration()->Ast::FunctionLikeBase::type;
    auto set = node->as_set_accessor_declaration();
    if (!set->Ast::FunctionLikeBase::parameters || len(set->Ast::FunctionLikeBase::parameters->nodes) < 1)
        return nullptr;
    auto p = set->Ast::FunctionLikeBase::parameters->nodes[0];
    if (!Ast::is_parameter_declaration(p)) return nullptr;
    return p->as_parameter_declaration()->type;
}

bool is_value_signature_declaration(Ast::Node* node) {
    return Ast::is_function_expression(node) || Ast::is_arrow_function(node) || Ast::is_method_declaration(node)
        || Ast::is_accessor(node) || Ast::is_function_declaration(node) || Ast::is_constructor_declaration(node);
}

PseudoType* PseudoChecker::create_return_from_signature(Ast::Node* fn) {
    if (Ast::is_function_like(fn))
        if (auto return_type = fn->function_like_data()->type) return new_pseudo_type_direct(return_type);
    if (is_value_signature_declaration(fn)) return type_from_single_return_expression(fn);
    return new_pseudo_type_no_result(fn);
}

PseudoType* PseudoChecker::type_from_single_return_expression(Ast::Node* fn) {
    Ast::Node* candidate_expr{};
    if (fn && !Ast::node_is_missing(fn->body())) {
        auto flags = Ast::get_function_flags(fn);
        if (flags & Ast::FunctionFlagsAsyncGenerator) return new_pseudo_type_inferred(fn, true);
        auto body = fn->body();
        if (Ast::is_block(body)) {
            Ast::for_each_return_statement(body, [&](Ast::Node* stmt) -> bool {
                auto is_second = candidate_expr || stmt->parent != body;
                candidate_expr = is_second ? nullptr : +stmt->as_return_statement()->expression;
                return is_second;
            });
        } else {
            candidate_expr = body;
        }
    }
    if (candidate_expr) {
        if (is_contextually_typed(candidate_expr)) {
            Ast::Node* t{};
            if (candidate_expr->kind == Ast::KindTypeAssertionExpression) t = candidate_expr->as_type_assertion()->type;
            else if (candidate_expr->kind == Ast::KindAsExpression) t = candidate_expr->as_as_expression()->type;
            if (t && !Ast::is_const_type_reference(t)) return new_pseudo_type_direct(t);
        } else {
            return type_from_expression(candidate_expr);
        }
    }
    return new_pseudo_type_inferred(fn, true);
}

PseudoType* PseudoChecker::type_from_expression(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindOmittedExpression: return pseudo_type_undefined;
        case Ast::KindParenthesizedExpression:
            return type_from_expression(node->as_parenthesized_expression()->expression);
        case Ast::KindIdentifier:
            if (node->as_identifier()->text == "undefined") return pseudo_type_undefined;
            break;
        case Ast::KindNullKeyword: return pseudo_type_null;
        case Ast::KindArrowFunction:
        case Ast::KindFunctionExpression: return type_from_function_like_expression(node);
        case Ast::KindTypeAssertionExpression:
            return type_from_type_assertion(node->as_type_assertion()->expression, node->as_type_assertion()->type);
        case Ast::KindAsExpression:
            return type_from_type_assertion(node->as_as_expression()->expression, node->as_as_expression()->type);
        case Ast::KindPrefixUnaryExpression:
            if (Ast::is_primitive_literal_value(node, true))
                return type_from_primitive_literal_prefix(node->as_prefix_unary_expression());
            break;
        case Ast::KindArrayLiteralExpression: return type_from_array_literal(node->as_array_literal_expression());
        case Ast::KindObjectLiteralExpression: return type_from_object_literal(node->as_object_literal_expression());
        case Ast::KindClassExpression: return new_pseudo_type_inferred(node, false, slice_of<Ast::Node*>(node));
        case Ast::KindTemplateExpression:
            if (is_in_const_context(node)) return new_pseudo_type_inferred(node, false);
            return new_pseudo_type_maybe_const_location(node, new_pseudo_type_inferred(node, false),
                                                        pseudo_type_string);
        case Ast::KindNumericLiteral:
            return new_pseudo_type_maybe_const_location(
                node, new_pseudo_type_literal(PseudoTypeKindNumericLiteral, node), pseudo_type_number);
        case Ast::KindNoSubstitutionTemplateLiteral:
        case Ast::KindStringLiteral:
            return new_pseudo_type_maybe_const_location(
                node, new_pseudo_type_literal(PseudoTypeKindStringLiteral, node), pseudo_type_string);
        case Ast::KindBigIntLiteral:
            return new_pseudo_type_maybe_const_location(
                node, new_pseudo_type_literal(PseudoTypeKindBigIntLiteral, node), pseudo_type_big_int);
        case Ast::KindTrueKeyword:
            return new_pseudo_type_maybe_const_location(node, pseudo_type_true, pseudo_type_boolean);
        case Ast::KindFalseKeyword:
            return new_pseudo_type_maybe_const_location(node, pseudo_type_false, pseudo_type_boolean);
    }
    return new_pseudo_type_inferred(node, false);
}

PseudoType* PseudoChecker::type_from_object_literal(Ast::ObjectLiteralExpression* node) {
    if (auto error_nodes = can_get_type_from_object_literal(node); error_nodes != nullptr)
        return new_pseudo_type_inferred(node->as_node(), false, error_nodes);
    if (!node->properties || len(node->properties->nodes) == 0)
        return create(PseudoTypeObjectLiteral{{PseudoTypeKindObjectLiteral}, nullptr});
    auto results = make_slice<PseudoObjectElement*>(0, len(node->properties->nodes));
    for (auto e : node->properties->nodes) {
        switch (e->kind) {
            case Ast::KindMethodDeclaration: {
                auto optional = e->question_token() != nullptr;
                if (e->function_like_data()->full_signature) {
                    results.push(create(
                        PseudoPropertyAssignment{{PseudoObjectElementKindPropertyAssignment, e->name(), optional},
                                                 false,
                                                 new_pseudo_type_direct(e->function_like_data()->full_signature)}));
                } else {
                    Slice<PseudoParameter*> parameters = clone_parameters(e->parameter_list());
                    PseudoType* return_type = create_return_from_signature(e);
                    results.push(create(PseudoObjectMethod{
                        {PseudoObjectElementKindMethod, e->name(), optional, e},
                        clone_type_parameters(e->as_method_declaration()->Ast::FunctionLikeBase::type_parameters),
                        parameters,
                        return_type}));
                }
                break;
            }
            case Ast::KindPropertyAssignment:
                results.push(create(PseudoPropertyAssignment{
                    {PseudoObjectElementKindPropertyAssignment, e->name(), e->question_token() != nullptr},
                    false,
                    type_from_expression(e->initializer())}));
                break;
            case Ast::KindSetAccessor:
            case Ast::KindGetAccessor:
                if (auto member = get_accessor_member(e, e->name())) results.push(member);
                break;
        }
    }
    return create(PseudoTypeObjectLiteral{{PseudoTypeKindObjectLiteral}, results});
}

PseudoObjectElement* PseudoChecker::get_accessor_member(Ast::Node* accessor, Ast::Node* name) {
    auto all_accessors =
        Ast::get_all_accessor_declarations_for_declaration(accessor, accessor->symbol()->declarations());
    if (all_accessors.get_accessor && all_accessors.get_accessor->Ast::FunctionLikeBase::type
        && all_accessors.set_accessor && len(all_accessors.set_accessor->Ast::FunctionLikeBase::parameters->nodes) > 0
        && all_accessors.set_accessor->Ast::FunctionLikeBase::parameters->nodes[0]->as_parameter_declaration()->type) {
        if (Ast::is_get_accessor_declaration(accessor)) {
            return create(PseudoGetAccessor{{PseudoObjectElementKindGetAccessor, name, false, accessor},
                                            type_from_accessor(accessor)});
        } else {
            return create(PseudoSetAccessor{
                {PseudoObjectElementKindSetAccessor, name, false, accessor},
                clone_parameters(accessor->as_set_accessor_declaration()->Ast::FunctionLikeBase::parameters)[0]});
        }
    }
    if (accessor == all_accessors.first_accessor) {
        auto accessor_type = type_from_accessor(accessor);
        auto readonly = Ast::is_get_accessor_declaration(accessor) && !all_accessors.second_accessor;
        return create(PseudoPropertyAssignment{
            {PseudoObjectElementKindPropertyAssignment, name, false}, readonly, accessor_type});
    }
    return nullptr;
}

Slice<Ast::Node*> PseudoChecker::can_get_type_from_object_literal(Ast::ObjectLiteralExpression* node) {
    if (!node->properties || len(node->properties->nodes) == 0) return nullptr;
    Slice<Ast::Node*> error_nodes{};
    for (auto e : node->properties->nodes)
        if ((e->flags & Ast::NodeFlagsThisNodeHasError) || e->kind == Ast::KindShorthandPropertyAssignment
            || e->kind == Ast::KindSpreadAssignment)
            error_nodes.push(e);
        else if ((e->name()->flags & Ast::NodeFlagsThisNodeHasError)
                 || Ast::is_computed_property_name(e->name())
                     && !Ast::is_primitive_literal_value(e->name()->expression(), false))
            error_nodes.push(e->name());
        else if (Ast::is_private_identifier(e->name())) error_nodes.push(e);
    return error_nodes;
}

PseudoType* PseudoChecker::type_from_array_literal(Ast::ArrayLiteralExpression* node) {
    if (auto error_nodes = can_get_type_from_array_literal(node); error_nodes != nullptr)
        return new_pseudo_type_inferred(node->as_node(), false, error_nodes);
    if (is_in_const_context(node->as_node()) && is_contextually_typed(node->as_node()))
        return new_pseudo_type_inferred(node->as_node(), false);
    auto results = make_slice<PseudoType*>(0, len(node->elements->nodes));
    for (auto e : node->elements->nodes) results.push(type_from_expression(e));
    return create(PseudoTypeTuple{{PseudoTypeKindTuple}, results});
}

Slice<Ast::Node*> PseudoChecker::can_get_type_from_array_literal(Ast::ArrayLiteralExpression* node) {
    if (!is_in_const_context(node->as_node())) return slice_of<Ast::Node*>(node->as_node());
    for (auto e : node->elements->nodes)
        if (e->kind == Ast::KindSpreadElement) return slice_of<Ast::Node*>(e);
    return nullptr;
}

bool is_const_context_propagating_kind(Ast::Kind kind) {
    return is_any<Ast::KindArrayLiteralExpression, Ast::KindObjectLiteralExpression, Ast::KindParenthesizedExpression,
                  Ast::KindSpreadElement, Ast::KindPropertyAssignment, Ast::KindShorthandPropertyAssignment,
                  Ast::KindTemplateSpan, Ast::KindPrefixUnaryExpression>(kind);
}

bool is_in_const_context(Ast::Node* node) {
    auto maybe_assertion = Ast::find_ancestor(node->parent, [&](Ast::Node* n) {
        return Ast::is_assertion_expression(n) || !is_const_context_propagating_kind(n->kind);
    });
    return Ast::is_const_assertion(maybe_assertion);
}

PseudoType* PseudoChecker::type_from_primitive_literal_prefix(Ast::PrefixUnaryExpression* node) {
    auto expr = node->as_node();
    if (node->operator_ == Ast::KindPlusToken) expr = node->operand;
    auto inner = node->operand;
    if (inner->kind == Ast::KindBigIntLiteral)
        return new_pseudo_type_maybe_const_location(
            node->as_node(), new_pseudo_type_literal(PseudoTypeKindBigIntLiteral, expr->as_node()),
            pseudo_type_big_int);
    if (inner->kind == Ast::KindNumericLiteral)
        return new_pseudo_type_maybe_const_location(
            node->as_node(), new_pseudo_type_literal(PseudoTypeKindNumericLiteral, expr->as_node()),
            pseudo_type_number);
    Debug::fail_bad_syntax_kind(Any(inner), nullptr);
    return nullptr;
}

PseudoType* PseudoChecker::type_from_type_assertion(Ast::Node* expression, Ast::Node* type_node) {
    if (Ast::is_const_type_reference(type_node)) return type_from_expression(expression);
    return new_pseudo_type_direct(type_node);
}

PseudoType* PseudoChecker::type_from_function_like_expression(Ast::Node* node) {
    if (node->function_like_data()->full_signature)
        return new_pseudo_type_direct(node->function_like_data()->full_signature);
    auto return_type = create_return_from_signature(node);
    auto type_parameters = clone_type_parameters(node->function_like_data()->type_parameters);
    auto parameters = clone_parameters(node->function_like_data()->parameters);
    return create(PseudoTypeSingleCallSignature{
        {PseudoTypeKindSingleCallSignature}, node, parameters, type_parameters, return_type});
}

Slice<Ast::TypeParameterDeclaration*> PseudoChecker::clone_type_parameters(Ast::NodeList* nodes) {
    if (!nodes || len(nodes->nodes) == 0) return nullptr;
    auto result = make_slice<Ast::TypeParameterDeclaration*>(0, len(nodes->nodes));
    for (auto e : nodes->nodes) result.push(e->as_type_parameter_declaration());
    return result;
}

bool is_undefined_pseudo_type(PseudoType* t) {
    return t->kind == PseudoTypeKindUndefined
        || t->kind == PseudoTypeKindMaybeConstLocation
        && is_undefined_pseudo_type(t->as<PseudoTypeMaybeConstLocation>()->const_type);
}

bool type_node_could_refer_to_undefined(Ast::Node* node) {
    while (node->kind == Ast::KindParenthesizedType) node = node->as_parenthesized_type_node()->type;
    switch (node->kind) {
        case Ast::KindTypeReference:
        case Ast::KindIndexedAccessType:
        case Ast::KindTypeQuery:
        case Ast::KindOptionalType:
        case Ast::KindRestType:
        case Ast::KindImportType:
        case Ast::KindConditionalType:
        case Ast::KindTypeOperator:
        case Ast::KindTypePredicate:
        case Ast::KindUndefinedKeyword: return true;
        case Ast::KindIntersectionType:
            return Core::every<Ast::Node*>(node->as_intersection_type_node()->types->nodes,
                                           type_node_could_refer_to_undefined);
        case Ast::KindUnionType:
            return Core::some<Ast::Node*>(node->as_union_type_node()->types->nodes, type_node_could_refer_to_undefined);
        default: return false;
    }
}

bool could_already_refer_to_undefined_type(PseudoType* t) {
    if (t->kind == PseudoTypeKindNoResult || t->kind == PseudoTypeKindInferred || is_undefined_pseudo_type(t))
        return true;
    if (t->kind == PseudoTypeKindMaybeConstLocation)
        return could_already_refer_to_undefined_type(t->as<PseudoTypeMaybeConstLocation>()->regular_type);
    if (t->kind == PseudoTypeKindDirect)
        return type_node_could_refer_to_undefined(t->as<PseudoTypeDirect>()->type_node);
    if (t->kind == PseudoTypeKindUnion)
        return Core::some(t->as<PseudoTypeUnion>()->types, could_already_refer_to_undefined_type);
    return false;
}

int last_required_param_index(Slice<Ast::Node*> params) {
    return 1 + Core::find_last_index(params, [](Ast::Node* node) {
               auto p = node->as_parameter_declaration();
               return !p->dot_dot_dot_token && !p->initializer && !p->question_token;
           });
}

PseudoType* add_undefined_if_definitely_required(PseudoType* expr) {
    if (could_already_refer_to_undefined_type(expr)) return expr;
    return new_pseudo_type_union(slice_of<PseudoType*>(expr, pseudo_type_undefined));
}

PseudoType* PseudoChecker::type_from_parameter(Ast::ParameterDeclaration* node) {
    auto parameters = node->parent->parameters();
    return type_from_parameter_worker(node, Slices::index(parameters, node->as_node()),
                                      last_required_param_index(parameters));
}

PseudoType* PseudoChecker::type_from_parameter_worker(Ast::ParameterDeclaration* node, int self_idx,
                                                      int last_required) {
    auto parent = node->parent;
    if (parent->kind == Ast::KindSetAccessor) return get_type_of_accessor(parent);
    auto has_required_after = self_idx < last_required - 1;
    if (auto declared_type = node->type) {
        auto result = new_pseudo_type_direct(declared_type);
        if (strict_null_checks && node->initializer && has_required_after)
            return add_undefined_if_definitely_required(result);
        return result;
    }
    if (node->initializer && Ast::is_identifier(node->name()) && !is_contextually_typed(node->as_node())) {
        auto expr = type_from_expression(node->initializer);
        if (is_only_inferred(expr))
            expr = new_pseudo_type_inferred(expr->as<PseudoTypeInferred>()->expression, false,
                                            slice_of<Ast::Node*>(node->as_node()));
        return strict_null_checks && has_required_after ? add_undefined_if_definitely_required(expr) : expr;
    }
    return new_pseudo_type_no_result(node->as_node());
}

Slice<PseudoParameter*> PseudoChecker::clone_parameters(Ast::NodeList* nodes) {
    if (!nodes || len(nodes->nodes) == 0) return nullptr;
    auto last_required = last_required_param_index(nodes->nodes);
    auto result = make_slice<PseudoParameter*>(0, len(nodes->nodes));
    for (auto [i, e] : enumerate(nodes->nodes)) {
        auto p = e->as_parameter_declaration();
        auto optional = p->question_token != nullptr;
        if (!optional && p->initializer) optional = i >= last_required - 1;
        result.push(create(PseudoParameter{p->dot_dot_dot_token != nullptr, e->name(), optional,
                                           type_from_parameter_worker(p, i, last_required)}));
    }
    return result;
}

bool is_contextually_typed(Ast::Node* node) {
    return Ast::find_ancestor(node->parent,
                              [&](Ast::Node* n) -> bool {
                                  return Ast::is_call_expression(n) || Ast::is_satisfies_expression(n)
                                      || Ast::is_jsx_element(n) || Ast::is_jsx_expression(n)
                                      || (Ast::is_variable_parameter_or_property(n) || Ast::is_assertion_expression(n))
                                      && n->type() && !Ast::is_const_assertion(n);
                              })
        != nullptr;
}

}
