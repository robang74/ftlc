// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
bool has_non_global_augmentation_external_module_symbol(Ast::Node* declaration) {
    return Ast::is_module_with_string_literal_name(declaration)
        || declaration->kind == Ast::KindSourceFile
        && Ast::is_external_or_commonjs_module(declaration->as_source_file());
}

Ast::SymbolFlags get_qualified_left_meaning(Ast::SymbolFlags right_meaning) {
    return right_meaning == Ast::SymbolFlagsValue ? Ast::SymbolFlagsValue : Ast::SymbolFlagsNamespace;
}

bool has_external_module_symbol(Ast::Node* declaration) {
    return Ast::is_ambient_module(declaration)
        || declaration->kind == Ast::KindSourceFile
        && Ast::is_external_or_commonjs_module(declaration->as_source_file());
}

bool is_identifier_export_name(Str name) { return Scanner::is_identifier_text(name, Core::LanguageVariantStandard); }

SymbolTableID symbol_table_id_from_locals(Ast::Node* node) {
    return StKindLocals | SymbolTableID(Ast::get_node_id(node));
}

SymbolTableID symbol_table_id_from_symbol(SymbolTableID kind, Ast::Symbol* sym) {
    return kind | SymbolTableID(Ast::get_symbol_id(sym));
}

bool is_umd_export_symbol(Ast::Symbol* symbol) {
    return symbol && len(symbol->declarations()) > 0 && symbol->declarations()[0]
        && Ast::is_namespace_export_declaration(symbol->declarations()[0]);
}

bool is_namespace_reexport_declaration(Ast::Node* node) {
    return Ast::is_namespace_export(node) && node->parent->module_specifier();
}

bool is_property_or_method_declaration_symbol(Ast::Symbol* symbol) {
    return len(symbol->declarations()) > 0 && Core::every(symbol->declarations(), [](Ast::Node* d) {
               return d->kind == Ast::KindPropertyDeclaration || d->kind == Ast::KindMethodDeclaration
                   || Ast::is_accessor(d);
           });
}

}
