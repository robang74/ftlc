// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
Ast::SymbolFlags get_meaning_of_entity_name_reference(Ast::Node* entity_name) {
    if (entity_name->parent->kind == Ast::KindTypeQuery
        || entity_name->parent->kind == Ast::KindExpressionWithTypeArguments
            && !Ast::is_part_of_type_node(entity_name->parent)
        || entity_name->parent->kind == Ast::KindComputedPropertyName
        || entity_name->parent->kind == Ast::KindTypePredicate
            && entity_name->parent->as_type_predicate_node()->parameter_name == entity_name
        || entity_name->parent->kind == Ast::KindBinaryExpression) {
        return Ast::SymbolFlagsValue | Ast::SymbolFlagsExportValue;
    }
    if (entity_name->kind == Ast::KindQualifiedName || entity_name->kind == Ast::KindPropertyAccessExpression
        || entity_name->parent->kind == Ast::KindImportEqualsDeclaration
        || entity_name->parent->kind == Ast::KindQualifiedName
            && entity_name->parent->as_qualified_name()->left == entity_name
        || entity_name->parent->kind == Ast::KindPropertyAccessExpression
            && entity_name->parent->expression() == entity_name
        || entity_name->parent->kind == Ast::KindElementAccessExpression
            && entity_name->parent->expression() == entity_name) {
        return Ast::SymbolFlagsNamespace;
    }
    return Ast::SymbolFlagsType;
}

}
