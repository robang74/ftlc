// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
Ast::Node* get_last_identifier_of_entity_name(Ast::Node* name) {
    return Ast::is_qualified_name(name) ? +name->as_qualified_name()->right : name;
}

Ast::Node* get_identifier_from_entity_name_expression(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindIdentifier: return node;
        case Ast::KindPropertyAccessExpression: return node->as_property_access_expression()->name();
        default: return nullptr;
    }
}

struct ModifierProblem {
    Diagnostics::Message* message{};
    Str first{}, second{};
};

static ModifierProblem find_modifier_problem(Ast::Node* node, Ast::Node* modifier, Ast::ModifierFlags flags,
                                             Ast::NodeFlags block_scope_kind) {
    auto kind = modifier->kind;
    auto text = Scanner::token_to_string(kind);
    auto parent = node->parent;
    auto is_parameter = node->kind == Ast::KindParameter;
    auto is_module_element = parent->kind == Ast::KindModuleBlock || parent->kind == Ast::KindSourceFile;
    auto has = [&](Ast::Kind other) { return (flags & Ast::modifier_to_flag(other)) != Ast::ModifierFlagsNone; };
    auto early = [&](std::initializer_list<Ast::Kind> later) -> Str {
        if (!(modifier->flags & Ast::NodeFlagsReparsed))
            for (auto other : later)
                if (has(other)) return Scanner::token_to_string(other);
        return "";
    };
    auto must_precede = [&](Str other) {
        return ModifierProblem{Diagnostics::X_0_modifier_must_precede_1_modifier, text, other};
    };
    auto not_with = [&](Ast::Kind other) {
        return ModifierProblem{Diagnostics::X_0_modifier_cannot_be_used_with_1_modifier, text,
                               Scanner::token_to_string(other)};
    };
    auto is_accessibility =
        kind == Ast::KindPublicKeyword || kind == Ast::KindProtectedKeyword || kind == Ast::KindPrivateKeyword;
    if (kind != Ast::KindReadonlyKeyword) {
        if (node->kind == Ast::KindPropertySignature || node->kind == Ast::KindMethodSignature)
            return {Diagnostics::X_0_modifier_cannot_appear_on_a_type_member, text};
        if (node->kind == Ast::KindIndexSignature && (kind != Ast::KindStaticKeyword || !Ast::is_class_like(parent)))
            return {Diagnostics::X_0_modifier_cannot_appear_on_an_index_signature, text};
    }
    if (node->kind == Ast::KindTypeParameter && kind != Ast::KindInKeyword && kind != Ast::KindOutKeyword
        && kind != Ast::KindConstKeyword)
        return {Diagnostics::X_0_modifier_cannot_appear_on_a_type_parameter, text};
    if (is_accessibility && (flags & Ast::ModifierFlagsAccessibilityModifier))
        return {Diagnostics::Accessibility_modifier_already_seen};
    if (has(kind) && kind != Ast::KindDefaultKeyword && kind != Ast::KindConstKeyword && kind != Ast::KindInKeyword
        && kind != Ast::KindOutKeyword) {
        return {Diagnostics::X_0_modifier_already_seen, text};
    }
    switch (kind) {
        case Ast::KindConstKeyword:
            if (node->kind == Ast::KindTypeParameter && !Ast::is_function_like_declaration(parent)
                && !Ast::is_class_like(parent) && !Ast::is_function_type_node(parent)
                && !Ast::is_constructor_type_node(parent) && !Ast::is_call_signature_declaration(parent)
                && !Ast::is_construct_signature_declaration(parent) && !Ast::is_method_signature_declaration(parent)) {
                return {Diagnostics::X_0_modifier_can_only_appear_on_a_type_parameter_of_a_function_method_or_class,
                        text};
            }
            break;
        case Ast::KindOverrideKeyword:
            if (has(Ast::KindDeclareKeyword)) return not_with(Ast::KindDeclareKeyword);
            if (auto other = early({Ast::KindReadonlyKeyword, Ast::KindAccessorKeyword, Ast::KindAsyncKeyword});
                other != "")
                return must_precede(other);
            break;
        case Ast::KindPublicKeyword:
        case Ast::KindProtectedKeyword:
        case Ast::KindPrivateKeyword:
            if (auto other = early({Ast::KindOverrideKeyword, Ast::KindStaticKeyword, Ast::KindAccessorKeyword,
                                    Ast::KindReadonlyKeyword, Ast::KindAsyncKeyword});
                other != "") {
                return must_precede(other);
            }
            if (is_module_element)
                return {Diagnostics::X_0_modifier_cannot_appear_on_a_module_or_namespace_element, text};
            if (has(Ast::KindAbstractKeyword)) {
                if (kind == Ast::KindPrivateKeyword) return not_with(Ast::KindAbstractKeyword);
                if (auto other = early({Ast::KindAbstractKeyword}); other != "") return must_precede(other);
            } else if (Ast::is_private_identifier_class_element_declaration(node)) {
                return {Diagnostics::An_accessibility_modifier_cannot_be_used_with_a_private_identifier};
            }
            break;
        case Ast::KindStaticKeyword:
            if (auto other = early({Ast::KindReadonlyKeyword, Ast::KindAsyncKeyword, Ast::KindAccessorKeyword});
                other != "")
                return must_precede(other);
            if (is_module_element)
                return {Diagnostics::X_0_modifier_cannot_appear_on_a_module_or_namespace_element, text};
            if (is_parameter) return {Diagnostics::X_0_modifier_cannot_appear_on_a_parameter, text};
            if (has(Ast::KindAbstractKeyword)) return not_with(Ast::KindAbstractKeyword);
            if (auto other = early({Ast::KindOverrideKeyword}); other != "") return must_precede(other);
            break;
        case Ast::KindAccessorKeyword:
            if (has(Ast::KindReadonlyKeyword)) return not_with(Ast::KindReadonlyKeyword);
            if (has(Ast::KindDeclareKeyword)) return not_with(Ast::KindDeclareKeyword);
            if (node->kind != Ast::KindPropertyDeclaration)
                return {Diagnostics::X_accessor_modifier_can_only_appear_on_a_property_declaration};
            break;
        case Ast::KindReadonlyKeyword:
            if (node->kind != Ast::KindPropertyDeclaration && node->kind != Ast::KindPropertySignature
                && node->kind != Ast::KindIndexSignature && !is_parameter) {
                return {Diagnostics::X_readonly_modifier_can_only_appear_on_a_property_declaration_or_index_signature};
            }
            if (has(Ast::KindAccessorKeyword)) return not_with(Ast::KindAccessorKeyword);
            break;
        case Ast::KindExportKeyword:
            if (auto other = early({Ast::KindDeclareKeyword, Ast::KindAbstractKeyword, Ast::KindAsyncKeyword});
                other != "")
                return must_precede(other);
            if (Ast::is_class_like(parent) && !Ast::is_js_type_alias_declaration(node))
                return {Diagnostics::X_0_modifier_cannot_appear_on_class_elements_of_this_kind, text};
            if (is_parameter) return {Diagnostics::X_0_modifier_cannot_appear_on_a_parameter, text};
            break;
        case Ast::KindDefaultKeyword: {
            auto container = parent->kind == Ast::KindSourceFile ? parent : parent->parent;
            if (container->kind == Ast::KindModuleDeclaration && !Ast::is_ambient_module(container))
                return {Diagnostics::A_default_export_can_only_be_used_in_an_ECMAScript_style_module};
            break;
        }
        case Ast::KindDeclareKeyword:
            if (auto other = early({Ast::KindAbstractKeyword}); other != "") return must_precede(other);
            for (auto other : {Ast::KindAsyncKeyword, Ast::KindOverrideKeyword})
                if (has(other))
                    return {Diagnostics::X_0_modifier_cannot_be_used_in_an_ambient_context,
                            Scanner::token_to_string(other)};
            if (Ast::is_class_like(parent) && !Ast::is_property_declaration(node))
                return {Diagnostics::X_0_modifier_cannot_appear_on_class_elements_of_this_kind, text};
            if (is_parameter) return {Diagnostics::X_0_modifier_cannot_appear_on_a_parameter, text};
            break;
        case Ast::KindAbstractKeyword:
            if (node->kind != Ast::KindClassDeclaration && node->kind != Ast::KindConstructorType) {
                if (node->kind != Ast::KindMethodDeclaration && node->kind != Ast::KindPropertyDeclaration
                    && node->kind != Ast::KindGetAccessor && node->kind != Ast::KindSetAccessor) {
                    return {Diagnostics::X_abstract_modifier_can_only_appear_on_a_class_method_or_property_declaration};
                }
                if (parent->kind != Ast::KindClassDeclaration
                    || !Ast::has_syntactic_modifier(parent, Ast::ModifierFlagsAbstract)) {
                    return {node->kind == Ast::KindPropertyDeclaration
                                ? Diagnostics::Abstract_properties_can_only_appear_within_an_abstract_class
                                : Diagnostics::Abstract_methods_can_only_appear_within_an_abstract_class};
                }
                for (auto other : {Ast::KindStaticKeyword, Ast::KindPrivateKeyword, Ast::KindAsyncKeyword})
                    if (has(other))
                        return {Diagnostics::X_0_modifier_cannot_be_used_with_1_modifier,
                                Scanner::token_to_string(other), text};
                if (auto other = early({Ast::KindOverrideKeyword, Ast::KindAccessorKeyword}); other != "")
                    return must_precede(other);
            }
            if (auto name = node->name(); name && name->kind == Ast::KindPrivateIdentifier)
                return {Diagnostics::X_0_modifier_cannot_be_used_with_a_private_identifier, text};
            break;
        case Ast::KindAsyncKeyword:
            if (has(Ast::KindDeclareKeyword) || (parent->flags & Ast::NodeFlagsAmbient))
                return {Diagnostics::X_0_modifier_cannot_be_used_in_an_ambient_context, text};
            if (is_parameter) return {Diagnostics::X_0_modifier_cannot_appear_on_a_parameter, text};
            if (has(Ast::KindAbstractKeyword)) return not_with(Ast::KindAbstractKeyword);
            break;
        case Ast::KindInKeyword:
        case Ast::KindOutKeyword:
            if (node->kind != Ast::KindTypeParameter
                || !Ast::is_interface_declaration(parent) && !Ast::is_class_like(parent)
                    && !Ast::is_type_or_js_type_alias_declaration(parent)) {
                return {
                    Diagnostics::X_0_modifier_can_only_appear_on_a_type_parameter_of_a_class_interface_or_type_alias,
                    text};
            }
            if (has(kind)) return {Diagnostics::X_0_modifier_already_seen, text};
            if (kind == Ast::KindInKeyword && has(Ast::KindOutKeyword)) return must_precede("out");
            break;
    }
    if (kind == Ast::KindExportKeyword || kind == Ast::KindDefaultKeyword || kind == Ast::KindDeclareKeyword) {
        if (block_scope_kind == Ast::NodeFlagsUsing)
            return {Diagnostics::X_0_modifier_cannot_appear_on_a_using_declaration, text};
        if (block_scope_kind == Ast::NodeFlagsAwaitUsing)
            return {Diagnostics::X_0_modifier_cannot_appear_on_an_await_using_declaration, text};
    }
    if (kind == Ast::KindDefaultKeyword && !has(Ast::KindExportKeyword) && !(modifier->flags & Ast::NodeFlagsReparsed))
        return {Diagnostics::X_0_modifier_must_precede_1_modifier, "export", text};
    if (kind == Ast::KindDeclareKeyword) {
        if ((parent->flags & Ast::NodeFlagsAmbient) && parent->kind == Ast::KindModuleBlock)
            return {Diagnostics::A_declare_modifier_cannot_be_used_in_an_already_ambient_context};
        if (Ast::is_private_identifier_class_element_declaration(node))
            return {Diagnostics::X_0_modifier_cannot_be_used_with_a_private_identifier, text};
        if (has(Ast::KindAccessorKeyword)) return not_with(Ast::KindAccessorKeyword);
    }
    return {};
}

static bool is_negated(Ast::Node* expr, Ast::Kind literal) {
    return expr->kind == Ast::KindPrefixUnaryExpression
        && expr->as_prefix_unary_expression()->operator_ == Ast::KindMinusToken
        && expr->as_prefix_unary_expression()->operand->kind == literal;
}

bool is_initializer_string_or_number_literal_expression(Ast::Node* expr) {
    return Ast::is_string_or_numeric_literal_like(expr) || is_negated(expr, Ast::KindNumericLiteral);
}

bool is_initializer_big_int_literal_expression(Ast::Node* expr) {
    return expr->kind == Ast::KindBigIntLiteral || is_negated(expr, Ast::KindBigIntLiteral);
}

}
