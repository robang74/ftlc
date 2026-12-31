// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Binder {
struct ExpandoAssignmentInfo {
    Ast::Node* node{};
    Ast::Node* container{};
    Ast::Node* block_scope_container{};
};

struct ActiveLabel {
    ActiveLabel* next{};
    Ast::FlowNode* break_target{};
    Ast::FlowNode* continue_target{};
    Str name{};
    bool referenced{};
};

void bind_now(Ast::SourceFile* file);
Str get_symbol_name_for_private_identifier(Ast::Symbol* containing_class_symbol, Str description);
void set_flow_node_referenced(Ast::FlowNode* flow);
Ast::Node* get_parent_of_property_assignment(Ast::Node* node);
Ast::Symbol* get_initializer_symbol(Ast::Symbol* symbol);
bool is_logical_assignment_expression(Ast::Node* node);
void set_flow_node(Ast::Node* node, Ast::FlowNode* flow_node);
void set_return_flow_node(Ast::Node* node, Ast::FlowNode* return_flow_node);
bool is_generator_function_expression(Ast::Node* node);
void set_value_declaration(Ast::Symbol* symbol, Ast::Node* node);
ContainerFlags get_container_flags(Ast::Node* node);
bool is_narrowing_expression(Ast::Node* expr);
bool contains_narrowable_reference(Ast::Node* expr);
bool is_narrowable_reference(Ast::Node* node);
bool has_narrowable_argument(Ast::Node* expr);
bool is_narrowing_binary_expression(Ast::BinaryExpression* expr);
bool is_narrowable_operand(Ast::Node* expr);
bool is_narrowing_type_of_operands(Ast::Node* expr1, Ast::Node* expr2);
Ast::SymbolFlags get_optional_symbol_flag_for_node(Ast::Node* node);
bool is_top_level_logical_expression(Ast::Node* node);
bool is_assignment_declaration(Ast::Node* decl);
bool is_effective_module_declaration(Ast::Node* node);
Ast::Symbol* get_local_symbol_for_export_default(Ast::Symbol* symbol);
bool is_export_default_symbol(Ast::Symbol* symbol);
bool get_is_deferred_context(Ast::Node* location, Ast::Node* last_location);
bool is_type_parameter_symbol_declared_in_container(Ast::Symbol* symbol, Ast::Node* container);
bool is_self_reference_location(Ast::Node* node, Ast::Node* last_location);

}
