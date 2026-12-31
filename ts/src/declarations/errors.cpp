// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Declarations {
using Diagnostics::Message;

struct Wording {
    const Printer::SymbolAccessibilityResult& result;
    Message* operator()(Message* unnameable, Message* private_module, Message* private_name) const {
        if (result.error_module_name == "") return private_name;
        return result.accessibility == Printer::SymbolAccessibilityCannotBeNamed ? unnameable : private_module;
    }
    Message* operator()(Message* private_module, Message* private_name) const {
        return (*this)(private_module, private_module, private_name);
    }
};

Message* property_message(Ast::Node* node, const Wording& wording) {
    if (Ast::is_static(node)) {
        return wording(
            Diagnostics::
                Public_static_property_0_of_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
            Diagnostics::Public_static_property_0_of_exported_class_has_or_is_using_name_1_from_private_module_2,
            Diagnostics::Public_static_property_0_of_exported_class_has_or_is_using_private_name_1);
    } else if (Ast::is_class_declaration(node->parent) || Ast::is_parameter_declaration(node)) {
        return wording(
            Diagnostics::
                Public_property_0_of_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
            Diagnostics::Public_property_0_of_exported_class_has_or_is_using_name_1_from_private_module_2,
            Diagnostics::Public_property_0_of_exported_class_has_or_is_using_private_name_1);
    } else {
        return wording(Diagnostics::Property_0_of_exported_interface_has_or_is_using_name_1_from_private_module_2,
                       Diagnostics::Property_0_of_exported_interface_has_or_is_using_private_name_1);
    }
}

Message* method_name_message(Ast::Node* node, const Wording& wording) {
    if (Ast::is_static(node)) {
        return wording(
            Diagnostics::
                Public_static_method_0_of_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
            Diagnostics::Public_static_method_0_of_exported_class_has_or_is_using_name_1_from_private_module_2,
            Diagnostics::Public_static_method_0_of_exported_class_has_or_is_using_private_name_1);
    } else if (node->parent->kind == Ast::KindClassDeclaration) {
        return wording(
            Diagnostics::
                Public_method_0_of_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
            Diagnostics::Public_method_0_of_exported_class_has_or_is_using_name_1_from_private_module_2,
            Diagnostics::Public_method_0_of_exported_class_has_or_is_using_private_name_1);
    } else {
        return wording(Diagnostics::Method_0_of_exported_interface_has_or_is_using_name_1_from_private_module_2,
                       Diagnostics::Method_0_of_exported_interface_has_or_is_using_private_name_1);
    }
}

Message* variable_message(const Wording& wording) {
    return wording(Diagnostics::Exported_variable_0_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
                   Diagnostics::Exported_variable_0_has_or_is_using_name_1_from_private_module_2,
                   Diagnostics::Exported_variable_0_has_or_is_using_private_name_1);
}

Message* accessor_type_message(Ast::Node* node, const Wording& wording) {
    if (node->kind == Ast::KindSetAccessor) {
        if (Ast::is_static(node)) {
            return wording(
                Diagnostics::
                    Parameter_type_of_public_static_setter_0_from_exported_class_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::
                    Parameter_type_of_public_static_setter_0_from_exported_class_has_or_is_using_private_name_1);
        } else {
            return wording(
                Diagnostics::
                    Parameter_type_of_public_setter_0_from_exported_class_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::Parameter_type_of_public_setter_0_from_exported_class_has_or_is_using_private_name_1);
        }
    } else if (Ast::is_static(node)) {
        return wording(
            Diagnostics::
                Return_type_of_public_static_getter_0_from_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
            Diagnostics::
                Return_type_of_public_static_getter_0_from_exported_class_has_or_is_using_name_1_from_private_module_2,
            Diagnostics::Return_type_of_public_static_getter_0_from_exported_class_has_or_is_using_private_name_1);
    } else {
        return wording(
            Diagnostics::
                Return_type_of_public_getter_0_from_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
            Diagnostics::
                Return_type_of_public_getter_0_from_exported_class_has_or_is_using_name_1_from_private_module_2,
            Diagnostics::Return_type_of_public_getter_0_from_exported_class_has_or_is_using_private_name_1);
    }
}

Message* return_type_message(Ast::Node* node, const Wording& wording) {
    switch (node->kind) {
        case Ast::KindConstructSignature:
            return wording(
                Diagnostics::
                    Return_type_of_constructor_signature_from_exported_interface_has_or_is_using_name_0_from_private_module_1,
                Diagnostics::
                    Return_type_of_constructor_signature_from_exported_interface_has_or_is_using_private_name_0);
        case Ast::KindCallSignature:
            return wording(
                Diagnostics::
                    Return_type_of_call_signature_from_exported_interface_has_or_is_using_name_0_from_private_module_1,
                Diagnostics::Return_type_of_call_signature_from_exported_interface_has_or_is_using_private_name_0);
        case Ast::KindIndexSignature:
            return wording(
                Diagnostics::
                    Return_type_of_index_signature_from_exported_interface_has_or_is_using_name_0_from_private_module_1,
                Diagnostics::Return_type_of_index_signature_from_exported_interface_has_or_is_using_private_name_0);
        case Ast::KindMethodDeclaration:
        case Ast::KindMethodSignature:
            if (Ast::is_static(node)) {
                return wording(
                    Diagnostics::
                        Return_type_of_public_static_method_from_exported_class_has_or_is_using_name_0_from_external_module_1_but_cannot_be_named,
                    Diagnostics::
                        Return_type_of_public_static_method_from_exported_class_has_or_is_using_name_0_from_private_module_1,
                    Diagnostics::
                        Return_type_of_public_static_method_from_exported_class_has_or_is_using_private_name_0);
            } else if (node->parent->kind == Ast::KindClassDeclaration) {
                return wording(
                    Diagnostics::
                        Return_type_of_public_method_from_exported_class_has_or_is_using_name_0_from_external_module_1_but_cannot_be_named,
                    Diagnostics::
                        Return_type_of_public_method_from_exported_class_has_or_is_using_name_0_from_private_module_1,
                    Diagnostics::Return_type_of_public_method_from_exported_class_has_or_is_using_private_name_0);
            } else {
                return wording(
                    Diagnostics::
                        Return_type_of_method_from_exported_interface_has_or_is_using_name_0_from_private_module_1,
                    Diagnostics::Return_type_of_method_from_exported_interface_has_or_is_using_private_name_0);
            }
        case Ast::KindFunctionDeclaration:
            return wording(
                Diagnostics::
                    Return_type_of_exported_function_has_or_is_using_name_0_from_external_module_1_but_cannot_be_named,
                Diagnostics::Return_type_of_exported_function_has_or_is_using_name_0_from_private_module_1,
                Diagnostics::Return_type_of_exported_function_has_or_is_using_private_name_0);
        default: panic(Str("This is unknown kind for signature: ") + Ast::kind_string(node->kind));
    }
}

Message* parameter_type_message(Ast::Node* node, const Wording& wording) {
    switch (node->parent->kind) {
        case Ast::KindConstructor:
            return wording(
                Diagnostics::
                    Parameter_0_of_constructor_from_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
                Diagnostics::
                    Parameter_0_of_constructor_from_exported_class_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::Parameter_0_of_constructor_from_exported_class_has_or_is_using_private_name_1);
        case Ast::KindConstructSignature:
        case Ast::KindConstructorType:
            return wording(
                Diagnostics::
                    Parameter_0_of_constructor_signature_from_exported_interface_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::
                    Parameter_0_of_constructor_signature_from_exported_interface_has_or_is_using_private_name_1);
        case Ast::KindCallSignature:
            return wording(
                Diagnostics::
                    Parameter_0_of_call_signature_from_exported_interface_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::Parameter_0_of_call_signature_from_exported_interface_has_or_is_using_private_name_1);
        case Ast::KindIndexSignature:
            return wording(
                Diagnostics::
                    Parameter_0_of_index_signature_from_exported_interface_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::Parameter_0_of_index_signature_from_exported_interface_has_or_is_using_private_name_1);
        case Ast::KindMethodDeclaration:
        case Ast::KindMethodSignature:
            if (Ast::is_static(node->parent)) {
                return wording(
                    Diagnostics::
                        Parameter_0_of_public_static_method_from_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
                    Diagnostics::
                        Parameter_0_of_public_static_method_from_exported_class_has_or_is_using_name_1_from_private_module_2,
                    Diagnostics::
                        Parameter_0_of_public_static_method_from_exported_class_has_or_is_using_private_name_1);
            } else if (node->parent->parent->kind == Ast::KindClassDeclaration) {
                return wording(
                    Diagnostics::
                        Parameter_0_of_public_method_from_exported_class_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
                    Diagnostics::
                        Parameter_0_of_public_method_from_exported_class_has_or_is_using_name_1_from_private_module_2,
                    Diagnostics::Parameter_0_of_public_method_from_exported_class_has_or_is_using_private_name_1);
            } else {
                return wording(
                    Diagnostics::
                        Parameter_0_of_method_from_exported_interface_has_or_is_using_name_1_from_private_module_2,
                    Diagnostics::Parameter_0_of_method_from_exported_interface_has_or_is_using_private_name_1);
            }
        case Ast::KindFunctionDeclaration:
        case Ast::KindFunctionType:
        case Ast::KindArrowFunction:
        case Ast::KindFunctionExpression:
            return wording(
                Diagnostics::
                    Parameter_0_of_exported_function_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
                Diagnostics::Parameter_0_of_exported_function_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::Parameter_0_of_exported_function_has_or_is_using_private_name_1);
        case Ast::KindSetAccessor:
        case Ast::KindGetAccessor:
            return wording(
                Diagnostics::Parameter_0_of_accessor_has_or_is_using_name_1_from_external_module_2_but_cannot_be_named,
                Diagnostics::Parameter_0_of_accessor_has_or_is_using_name_1_from_private_module_2,
                Diagnostics::Parameter_0_of_accessor_has_or_is_using_private_name_1);
        default: panic(Str("Unknown parent for parameter: ") + Ast::kind_string(node->parent->kind));
    }
}

Message* type_parameter_message(Ast::Node* node) {
    switch (node->parent->kind) {
        case Ast::KindClassDeclaration:
            return Diagnostics::Type_parameter_0_of_exported_class_has_or_is_using_private_name_1;
        case Ast::KindInterfaceDeclaration:
            return Diagnostics::Type_parameter_0_of_exported_interface_has_or_is_using_private_name_1;
        case Ast::KindMappedType:
            return Diagnostics::Type_parameter_0_of_exported_mapped_object_type_is_using_private_name_1;
        case Ast::KindConstructorType:
        case Ast::KindConstructSignature:
            return Diagnostics::
                Type_parameter_0_of_constructor_signature_from_exported_interface_has_or_is_using_private_name_1;
        case Ast::KindCallSignature:
            return Diagnostics::
                Type_parameter_0_of_call_signature_from_exported_interface_has_or_is_using_private_name_1;
        case Ast::KindMethodDeclaration:
        case Ast::KindMethodSignature:
            if (Ast::is_static(node->parent))
                return Diagnostics::
                    Type_parameter_0_of_public_static_method_from_exported_class_has_or_is_using_private_name_1;
            else if (node->parent->parent->kind == Ast::KindClassDeclaration)
                return Diagnostics::
                    Type_parameter_0_of_public_method_from_exported_class_has_or_is_using_private_name_1;
            else return Diagnostics::Type_parameter_0_of_method_from_exported_interface_has_or_is_using_private_name_1;
        case Ast::KindFunctionType:
        case Ast::KindFunctionDeclaration:
            return Diagnostics::Type_parameter_0_of_exported_function_has_or_is_using_private_name_1;
        case Ast::KindInferType: return Diagnostics::Extends_clause_for_inferred_type_0_has_or_is_using_private_name_1;
        case Ast::KindTypeAliasDeclaration:
        case Ast::KindJSTypeAliasDeclaration:
            return Diagnostics::Type_parameter_0_of_exported_type_alias_has_or_is_using_private_name_1;
        default: panic(Str("This is unknown parent for type parameter: ") + Ast::kind_string(node->parent->kind));
    }
}

AccessError access_error(ErrorContext context, const Printer::SymbolAccessibilityResult& result) {
    auto node = context.node;
    auto name = Ast::get_name_of_declaration(node);
    Wording wording{result};
    if (context.kind == ErrorContextDefaultExport)
        return {node, Diagnostics::Default_export_of_the_module_has_or_is_using_private_name_0};
    if (context.kind == ErrorContextExtendsClause)
        return {node, Diagnostics::X_extends_clause_of_exported_class_0_has_or_is_using_private_name_1,
                node->parent->parent->name()};
    auto for_name = context.kind == ErrorContextName;
    switch (node->kind) {
        case Ast::KindVariableDeclaration:
        case Ast::KindBindingElement: return {node, variable_message(wording), name};
        case Ast::KindPropertyDeclaration:
        case Ast::KindPropertySignature:
        case Ast::KindPropertyAccessExpression:
        case Ast::KindElementAccessExpression:
        case Ast::KindBinaryExpression: return {node, property_message(node, wording), name};
        case Ast::KindConstructor: return {};
        case Ast::KindSetAccessor:
        case Ast::KindGetAccessor:
            if (for_name) return {node, property_message(node, wording), name};
            return {name, accessor_type_message(node, wording), name};
        case Ast::KindMethodDeclaration:
        case Ast::KindMethodSignature:
            if (for_name) return {node, method_name_message(node, wording), name};
            [[fallthrough]];
        case Ast::KindConstructSignature:
        case Ast::KindCallSignature:
        case Ast::KindFunctionDeclaration:
        case Ast::KindIndexSignature: return {name ? name : node, return_type_message(node, wording)};
        case Ast::KindParameter: {
            auto is_private_property = Ast::is_parameter_property_declaration(node, node->parent)
                && Ast::has_syntactic_modifier(node->parent, Ast::ModifierFlagsPrivate);
            return {node, is_private_property ? property_message(node, wording) : parameter_type_message(node, wording),
                    name};
        }
        case Ast::KindTypeParameter: return {node, type_parameter_message(node), name};
        case Ast::KindExpressionWithTypeArguments:
        case Ast::KindTypeReference: {
            auto owner = node->parent->parent;
            auto is_implements = Ast::is_heritage_clause(node->parent)
                && node->parent->as_heritage_clause()->token == Ast::KindImplementsKeyword;
            auto message = Diagnostics::X_extends_clause_of_exported_interface_0_has_or_is_using_private_name_1;
            if (Ast::is_class_declaration(owner)) {
                if (is_implements && owner->name())
                    message = Diagnostics::Implements_clause_of_exported_class_0_has_or_is_using_private_name_1;
                else if (is_implements)
                    message = Diagnostics::Default_export_of_the_module_has_or_is_using_private_name_0;
                else if (owner->name())
                    message = Diagnostics::X_extends_clause_of_exported_class_0_has_or_is_using_private_name_1;
                else message = Diagnostics::X_extends_clause_of_exported_class_has_or_is_using_private_name_0;
            }
            return {node, message, Ast::get_name_of_declaration(owner)};
        }
        case Ast::KindImportEqualsDeclaration:
            return {node, Diagnostics::Import_declaration_0_is_using_private_name_1, name};
        case Ast::KindTypeAliasDeclaration:
        case Ast::KindJSTypeAliasDeclaration:
            return {node->type(),
                    wording(Diagnostics::Exported_type_alias_0_has_or_is_using_private_name_1_from_module_2,
                            Diagnostics::Exported_type_alias_0_has_or_is_using_private_name_1),
                    node->name()};
        case Ast::KindCallExpression: return {node->arguments()[1], variable_message(wording), node->arguments()[1]};
        default: panic(Str("no wording for an inaccessible name in ") + Ast::kind_string(node->kind));
    }
}

Message* suggestion(Ast::Kind kind) {
    switch (kind) {
        case Ast::KindArrowFunction: return Diagnostics::Add_a_return_type_to_the_function_expression;
        case Ast::KindFunctionExpression: return Diagnostics::Add_a_return_type_to_the_function_expression;
        case Ast::KindMethodDeclaration: return Diagnostics::Add_a_return_type_to_the_method;
        case Ast::KindGetAccessor: return Diagnostics::Add_a_return_type_to_the_get_accessor_declaration;
        case Ast::KindSetAccessor: return Diagnostics::Add_a_type_to_parameter_of_the_set_accessor_declaration;
        case Ast::KindFunctionDeclaration: return Diagnostics::Add_a_return_type_to_the_function_declaration;
        case Ast::KindConstructSignature: return Diagnostics::Add_a_return_type_to_the_function_declaration;
        case Ast::KindParameter: return Diagnostics::Add_a_type_annotation_to_the_parameter_0;
        case Ast::KindVariableDeclaration: return Diagnostics::Add_a_type_annotation_to_the_variable_0;
        case Ast::KindPropertyDeclaration: return Diagnostics::Add_a_type_annotation_to_the_property_0;
        case Ast::KindPropertySignature: return Diagnostics::Add_a_type_annotation_to_the_property_0;
        case Ast::KindExportAssignment:
            return Diagnostics::Move_the_expression_in_default_export_to_a_variable_and_add_a_type_annotation_to_it;
        default: return nullptr;
    }
}

Message* isolated_message(Ast::Kind kind) {
    switch (kind) {
        case Ast::KindFunctionExpression:
            return Diagnostics::Function_must_have_an_explicit_return_type_annotation_with_isolatedDeclarations;
        case Ast::KindFunctionDeclaration:
            return Diagnostics::Function_must_have_an_explicit_return_type_annotation_with_isolatedDeclarations;
        case Ast::KindArrowFunction:
            return Diagnostics::Function_must_have_an_explicit_return_type_annotation_with_isolatedDeclarations;
        case Ast::KindMethodDeclaration:
            return Diagnostics::Method_must_have_an_explicit_return_type_annotation_with_isolatedDeclarations;
        case Ast::KindConstructSignature:
            return Diagnostics::Method_must_have_an_explicit_return_type_annotation_with_isolatedDeclarations;
        case Ast::KindGetAccessor:
            return Diagnostics::At_least_one_accessor_must_have_an_explicit_type_annotation_with_isolatedDeclarations;
        case Ast::KindSetAccessor:
            return Diagnostics::At_least_one_accessor_must_have_an_explicit_type_annotation_with_isolatedDeclarations;
        case Ast::KindParameter:
            return Diagnostics::Parameter_must_have_an_explicit_type_annotation_with_isolatedDeclarations;
        case Ast::KindVariableDeclaration:
            return Diagnostics::Variable_must_have_an_explicit_type_annotation_with_isolatedDeclarations;
        case Ast::KindPropertyDeclaration:
            return Diagnostics::Property_must_have_an_explicit_type_annotation_with_isolatedDeclarations;
        case Ast::KindPropertySignature:
            return Diagnostics::Property_must_have_an_explicit_type_annotation_with_isolatedDeclarations;
        case Ast::KindComputedPropertyName:
            return Diagnostics::
                Computed_property_names_on_class_or_object_literals_cannot_be_inferred_with_isolatedDeclarations;
        case Ast::KindSpreadAssignment:
            return Diagnostics::Objects_that_contain_spread_assignments_can_t_be_inferred_with_isolatedDeclarations;
        case Ast::KindShorthandPropertyAssignment:
            return Diagnostics::Objects_that_contain_shorthand_properties_can_t_be_inferred_with_isolatedDeclarations;
        case Ast::KindArrayLiteralExpression:
            return Diagnostics::Only_const_arrays_can_be_inferred_with_isolatedDeclarations;
        case Ast::KindExportAssignment: return Diagnostics::Default_exports_can_t_be_inferred_with_isolatedDeclarations;
        case Ast::KindSpreadElement:
            return Diagnostics::Arrays_with_spread_elements_can_t_inferred_with_isolatedDeclarations;
        default: return nullptr;
    }
}

Ast::Node* nearest_declaration(Ast::Node* node) {
    auto result = Ast::find_ancestor(node, [](Ast::Node* n) {
        return Ast::is_export_assignment(n) || Ast::is_statement(n) || Ast::is_variable_declaration(n)
            || Ast::is_property_declaration(n) || Ast::is_parameter_declaration(n);
    });
    if (!result || Ast::is_export_assignment(result)) return result;
    if (Ast::is_return_statement(result))
        return Ast::find_ancestor(result, [](Ast::Node* n) {
            return Ast::is_function_like_declaration(n) && !Ast::is_constructor_declaration(n);
        });
    return Ast::is_statement(result) ? nullptr : result;
}

void add_suggestion(Ast::Diagnostic* diagnostic, Ast::Node* node) {
    if (!node || !suggestion(node->kind)) return;
    auto name = !Ast::is_export_assignment(node) && node->name() ? Scanner::get_text_of_node(node->name()) : Str("");
    diagnostic->add_related_info(Checker::new_diagnostic_for_node(node, suggestion(node->kind), Args(name)));
}

Ast::Diagnostic* accessor_type_error(Ast::Node* node) {
    auto accessors = Ast::get_all_accessor_declarations_for_declaration(node, node->symbol()->declarations());
    auto target = Ast::is_set_accessor_declaration(node) && len(node->parameters()) > 0 ? +node->parameters()[0] : node;
    auto diagnostic = Checker::new_diagnostic_for_node(target, isolated_message(node->kind), nullptr);
    if (accessors.set_accessor) add_suggestion(diagnostic, accessors.set_accessor->as_node());
    if (accessors.get_accessor) add_suggestion(diagnostic, accessors.get_accessor->as_node());
    return diagnostic;
}

Ast::Diagnostic* expression_error(Ast::Node* node, Message* message = nullptr) {
    auto declaration = nearest_declaration(node);
    auto parent = node->parent;
    while (!Ast::is_statement(parent)
           && (Ast::is_parenthesized_expression(parent) || Ast::is_assertion_expression(parent)))
        parent = parent->parent;
    auto is_whole_value = declaration && declaration == parent;
    if (!message && is_whole_value) message = isolated_message(declaration->kind);
    if (!message) message = Diagnostics::Expression_type_can_t_be_inferred_with_isolatedDeclarations;
    auto diagnostic = Checker::new_diagnostic_for_node(node, message, nullptr);
    add_suggestion(diagnostic, declaration);
    if (declaration && !is_whole_value) {
        diagnostic->add_related_info(Checker::new_diagnostic_for_node(
            node,
            Diagnostics::
                Add_satisfies_and_a_type_assertion_to_this_expression_satisfies_T_as_T_to_make_the_type_explicit,
            nullptr));
    }
    return diagnostic;
}

Ast::Diagnostic* isolated_declaration_error(Checker::Checker* c, Ast::Node* node) {
    auto error = [&](Message* message, Ast::Node* suggestion_for, Slice<Any> args = nullptr) {
        auto diagnostic = Checker::new_diagnostic_for_node(node, message, args);
        add_suggestion(diagnostic, suggestion_for);
        return diagnostic;
    };
    if (Ast::find_ancestor(node, Ast::is_heritage_clause))
        return error(Diagnostics::Extends_clause_can_t_contain_an_expression_with_isolatedDeclarations, nullptr);
    if (Ast::is_part_of_type_node(node) || Ast::is_type_query_node(node) || Ast::is_entity_name(node)
        || Ast::is_entity_name_expression(node)) {
        return error(Diagnostics::Type_containing_private_name_0_can_t_be_used_with_isolatedDeclarations,
                     nearest_declaration(node), Args(Scanner::get_text_of_node(node)));
    }
    switch (node->kind) {
        case Ast::KindGetAccessor:
        case Ast::KindSetAccessor: return accessor_type_error(node);
        case Ast::KindComputedPropertyName:
        case Ast::KindShorthandPropertyAssignment:
        case Ast::KindSpreadAssignment:
        case Ast::KindArrayLiteralExpression:
        case Ast::KindSpreadElement: return error(isolated_message(node->kind), nearest_declaration(node));
        case Ast::KindMethodDeclaration:
        case Ast::KindConstructSignature:
        case Ast::KindFunctionExpression:
        case Ast::KindArrowFunction:
        case Ast::KindFunctionDeclaration: {
            auto diagnostic = error(isolated_message(node->kind), nearest_declaration(node));
            add_suggestion(diagnostic, node);
            return diagnostic;
        }
        case Ast::KindBindingElement:
            return error(
                Diagnostics::Binding_elements_with_initializers_can_t_be_exported_directly_with_isolatedDeclarations,
                nullptr);
        case Ast::KindPropertyDeclaration:
        case Ast::KindVariableDeclaration: return error(isolated_message(node->kind), node);
        case Ast::KindParameter:
            if (Ast::is_set_accessor_declaration(node->parent)) return accessor_type_error(node->parent);
            if (Ast::is_parse_tree_node(node) && c->requires_adding_implicit_undefined(node, nullptr, nullptr)) {
                return error(
                    Diagnostics::
                        Declaration_emit_for_this_parameter_requires_implicitly_adding_undefined_to_its_type_This_is_not_supported_with_isolatedDeclarations,
                    node);
            }
            return node->initializer() ? expression_error(node->initializer())
                                       : error(isolated_message(node->kind), node);
        case Ast::KindPropertyAssignment: return expression_error(node->initializer());
        case Ast::KindClassExpression:
            return expression_error(
                node, Diagnostics::Inference_from_class_expressions_is_not_supported_with_isolatedDeclarations);
        default: return expression_error(node);
    }
}

}
