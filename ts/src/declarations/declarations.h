// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Declarations {
enum ErrorContextKind : u8 {
    ErrorContextDeclaration,
    ErrorContextName,
    ErrorContextDefaultExport,
    ErrorContextExtendsClause
};

struct ErrorContext {
    Ast::Node* node{};
    ErrorContextKind kind{};
};

struct AccessError {
    Ast::Node* node{};
    Diagnostics::Message* message{};
    Ast::Node* name{};
};

struct ThisPropertyKey {
    Str name{};
    Ast::Node* node{};
    bool is_static{};
    bool is_private{};
    bool operator==(const ThisPropertyKey&) const = default;
    u64 hash() const { return mix_in(mix_in(mix_in(mix_in(u64(0), name), node), is_static), is_private); }
};

struct Expando {
    Str name, type;
    bool is_alias;
    bool is_reserved;
};

struct Findings {
    HashMap<Ast::Node*, Str> types = make_map<Ast::Node*, Str>();
    HashMap<Ast::Node*, Str> properties = make_map<Ast::Node*, Str>();
    HashMap<Ast::Node*, Str> values = make_map<Ast::Node*, Str>();
    HashMap<Ast::Node*, Slice<Str>> signatures = make_map<Ast::Node*, Slice<Str>>();
    HashMap<Ast::Node*, Slice<Expando>> expandos =
        make_map<Ast::Node*, Slice<Expando>>();
    Collections::Set<Ast::Node*> dropped;
};

struct DeclarationChecker : Nodebuilder::SymbolTracker {
    Checker::Checker* c{};
    Checker::NodeBuilder* node_builder{};
    Ast::SourceFile* file{};
    bool isolated_declarations{};
    bool strip_internal{};
    Slice<Ast::Diagnostic*> diagnostics{};
    Findings* findings{};
    Str written{};
    ErrorContext context{};
    bool keep_context{};
    Ast::Node* error_name_node{};
    Slice<Ast::Node*> fallback_stack{};
    Ast::Node* enclosing_declaration{};
    bool in_class_expression{};
    Ast::Symbol* watched_class_symbol{};
    Slice<Ast::Node*> late_marked_statements{};
    Collections::Set<Ast::Node*> checked_statements{};
    Collections::Set<Str> common_js_exports{};
    Collections::Set<Ast::Node*> expando_hosts{};
    HashMap<Ast::Node*, Slice<Ast::Node*>> deferred_expando_assignments{};
    Collections::Set<ThisPropertyKey> this_properties{};
    DeclarationChecker(Checker::Checker* c, Ast::SourceFile* file);
    void check_source_file();
    void report(Nodebuilder::Problem problem, Str name, Str symbol_name);
    void report_inference_fallback(Ast::Node* node);
    bool track_symbol(Ast::Symbol* symbol, Ast::Node* enclosing_declaration, Ast::SymbolFlags meaning);
    void error(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args = nullptr);
    Ast::Node* error_location();
    Str error_declaration_name();
    bool check_accessibility(const Printer::SymbolAccessibilityResult& result);
    void check_entity_name(Ast::Node* name);
    void check_dynamic_name(Ast::Node* node);
    bool is_visible(Ast::Node* node) { return c->is_declaration_visible(node); }
    bool is_binding_visible(Ast::Node* node);
    bool is_invisible_declaration(Ast::Node* node);
    bool is_private(Ast::Node* node);
    bool is_internal(Ast::Node* node);
    bool is_implementation_of_overload(Ast::Node* node);
    bool is_global_symbol_object(Ast::Node* node);
    bool is_import_required_by_augmentation(Ast::ImportDeclaration* node);
    void mark_aliases(Ast::Node* node);
    void mark_linked_aliases(Ast::Node* node);
    template <class F> bool write(const F& f);
    void visit(Ast::Node* node);
    void visit_children(Ast::Node* node);
    void visit_all(Ast::NodeList* nodes);
    void check_member(Ast::Node* node);
    void drop(Ast::Node* node) {
        if (findings) findings->dropped.add(node);
    }
    bool check_member_kind(Ast::Node* node);
    void check_type(Ast::Node* node, bool ignore_private = false);
    void find_type(Ast::Node* node);
    void check_initializer(Ast::Node* node);
    bool is_written_with_initializer(Ast::Node* node);
    bool check_literal_value(Ast::Node* node);
    void check_type_parameters(Ast::Node* node);
    void check_parameters(Ast::Node* node);
    void check_parameter(Ast::Node* node);
    void check_accessor_parameters(Ast::Node* node);
    void check_signature(Ast::Node* node);
    void check_binding_name(Ast::Node* node);
    void check_binding_element(Ast::Node* node);
    void check_variable(Ast::Node* node);
    void check_index_signatures(Ast::Node* class_node);
    bool check_statement(Ast::Node* node);
    void check_late_marked_statements();
    bool check_import(Ast::Node* node);
    void check_module(Ast::ModuleDeclaration* node);
    void check_class(Ast::Node* node);
    void check_class_members(Ast::Node* node);
    void check_class_expression(Ast::Node* node);
    void check_enum(Ast::EnumDeclaration* node);
    void check_export_assignment(Ast::Node* node, Ast::Node* assignment, Ast::Node* expression);
    void check_commonjs_export(Ast::Node* node, Ast::Node* name);
    void check_commonjs_exports(Ast::Node* node, bool module_exports);
    void check_exported_value(Ast::Node* node);
    Ast::Node* referenced_declaration(Ast::Node* name);
    Slice<Ast::Symbol*> expando_properties(Ast::Node* function);
    void report_expandos(Ast::Node* function);
    bool is_child_of_expando(Ast::Node* node);
    void check_expando_assignment(Ast::Node* node);
    void check_expando_host(Ast::Node* declaration);
    void check_deferred_expandos(Ast::Node* host);
    void check_this_properties(Ast::Node* class_node);
    void check_this_property(Ast::Node* node, Ast::Node* class_node);
};

}
