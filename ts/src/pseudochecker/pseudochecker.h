// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace PseudoChecker {
struct PseudoType {
    PseudoTypeKind kind{};
    template <class T> T* as() { return static_cast<T*>(this); }
};

struct PseudoTypeDirect : PseudoType {
    Ast::Node* type_node{};
};

struct PseudoTypeInferred : PseudoType {
    Ast::Node* expression{};
    bool is_signature_return{};
    Slice<Ast::Node*> error_nodes{};
};

struct PseudoTypeNoResult : PseudoType {
    Ast::Node* declaration{};
};

struct PseudoTypeMaybeConstLocation : PseudoType {
    Ast::Node* node{};
    PseudoType* const_type{};
    PseudoType* regular_type{};
};

struct PseudoTypeUnion : PseudoType {
    Slice<PseudoType*> types{};
};

struct PseudoParameter {
    bool rest{};
    Ast::Node* name{};
    bool optional{};
    PseudoType* type{};
};

struct PseudoTypeSingleCallSignature : PseudoType {
    Ast::Node* signature{};
    Slice<PseudoParameter*> parameters{};
    Slice<Ast::TypeParameterDeclaration*> type_parameters{};
    PseudoType* return_type{};
};

struct PseudoTypeTuple : PseudoType {
    Slice<PseudoType*> elements{};
};

struct PseudoTypeLiteral : PseudoType {
    Ast::Node* node{};
};

struct PseudoObjectElement {
    PseudoObjectElementKind kind{};
    Ast::Node* name{};
    bool optional{};
    Ast::Node* signature{};
    template <class T> T* as() { return static_cast<T*>(this); }
};

struct PseudoObjectMethod : PseudoObjectElement {
    Slice<Ast::TypeParameterDeclaration*> type_parameters{};
    Slice<PseudoParameter*> parameters{};
    PseudoType* return_type{};
};

struct PseudoPropertyAssignment : PseudoObjectElement {
    bool readonly{};
    PseudoType* type{};
};

struct PseudoSetAccessor : PseudoObjectElement {
    PseudoParameter* parameter{};
};

struct PseudoGetAccessor : PseudoObjectElement {
    PseudoType* type{};
};

struct PseudoTypeObjectLiteral : PseudoType {
    Slice<PseudoObjectElement*> elements{};
};

struct PseudoChecker {
    bool strict_null_checks{};
    bool exact_optional_property_types{};
    PseudoType* get_return_type_of_signature(Ast::Node* signature_node);
    PseudoType* get_type_of_accessor(Ast::Node* accessor);
    PseudoType* get_type_of_declaration(Ast::Node* node);
    PseudoType* type_from_property_assignment(Ast::Node* node);
    PseudoType* type_from_expando_property(Ast::Node* node);
    PseudoType* type_from_property(Ast::Node* node);
    PseudoType* type_from_variable(Ast::VariableDeclaration* declaration);
    PseudoType* type_from_accessor(Ast::Node* accessor);
    Ast::Node* get_type_annotation_from_all_accessor_declarations(Ast::Node* node,
                                                                  Ast::AllAccessorDeclarations accessors);
    Ast::Node* get_type_annotation_from_accessor(Ast::Node* node);
    PseudoType* create_return_from_signature(Ast::Node* fn);
    PseudoType* type_from_single_return_expression(Ast::Node* fn);
    PseudoType* type_from_expression(Ast::Node* node);
    PseudoType* type_from_object_literal(Ast::ObjectLiteralExpression* node);
    PseudoObjectElement* get_accessor_member(Ast::Node* accessor, Ast::Node* name);
    Slice<Ast::Node*> can_get_type_from_object_literal(Ast::ObjectLiteralExpression* node);
    PseudoType* type_from_array_literal(Ast::ArrayLiteralExpression* node);
    Slice<Ast::Node*> can_get_type_from_array_literal(Ast::ArrayLiteralExpression* node);
    PseudoType* type_from_primitive_literal_prefix(Ast::PrefixUnaryExpression* node);
    PseudoType* type_from_type_assertion(Ast::Node* expression, Ast::Node* type_node);
    PseudoType* type_from_function_like_expression(Ast::Node* node);
    Slice<Ast::TypeParameterDeclaration*> clone_type_parameters(Ast::NodeList* nodes);
    PseudoType* type_from_parameter(Ast::ParameterDeclaration* node);
    PseudoType* type_from_parameter_worker(Ast::ParameterDeclaration* node, int self_idx, int last_required);
    Slice<PseudoParameter*> clone_parameters(Ast::NodeList* nodes);
};

inline PseudoType* new_pseudo_type(PseudoTypeKind kind) { return create(PseudoType{kind}); }
inline PseudoType* pseudo_type_undefined = new_pseudo_type(PseudoTypeKindUndefined);
inline PseudoType* pseudo_type_null = new_pseudo_type(PseudoTypeKindNull);
inline PseudoType* pseudo_type_string = new_pseudo_type(PseudoTypeKindString);
inline PseudoType* pseudo_type_number = new_pseudo_type(PseudoTypeKindNumber);
inline PseudoType* pseudo_type_big_int = new_pseudo_type(PseudoTypeKindBigInt);
inline PseudoType* pseudo_type_boolean = new_pseudo_type(PseudoTypeKindBoolean);
inline PseudoType* pseudo_type_false = new_pseudo_type(PseudoTypeKindFalse);
inline PseudoType* pseudo_type_true = new_pseudo_type(PseudoTypeKindTrue);

inline PseudoType* new_pseudo_type_direct(Ast::Node* type_node) {
    return create(PseudoTypeDirect{{PseudoTypeKindDirect}, type_node});
}

inline PseudoType* new_pseudo_type_inferred(Ast::Node* expr, bool is_signature_return,
                                            Slice<Ast::Node*> error_nodes = nullptr) {
    return create(PseudoTypeInferred{{PseudoTypeKindInferred}, expr, is_signature_return, error_nodes});
}

inline PseudoType* new_pseudo_type_no_result(Ast::Node* decl) {
    return create(PseudoTypeNoResult{{PseudoTypeKindNoResult}, decl});
}

inline PseudoType* new_pseudo_type_maybe_const_location(Ast::Node* loc, PseudoType* ct, PseudoType* reg) {
    return create(PseudoTypeMaybeConstLocation{{PseudoTypeKindMaybeConstLocation}, loc, ct, reg});
}

inline PseudoType* new_pseudo_type_union(Slice<PseudoType*> types) {
    return create(PseudoTypeUnion{{PseudoTypeKindUnion}, types});
}

inline PseudoType* new_pseudo_type_literal(PseudoTypeKind kind, Ast::Node* node) {
    return create(PseudoTypeLiteral{{kind}, node});
}

bool is_in_const_context(Ast::Node* node);
PseudoType* add_undefined_if_definitely_required(PseudoType* expr);
bool is_contextually_typed(Ast::Node* node);

}
