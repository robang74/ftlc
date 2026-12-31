// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
COLD Ast::Diagnostic* new_diagnostic_for_node(Ast::Node* node, Diagnostics::Message* message, Slice<Any> args) {
    Ast::SourceFile* file{};
    Core::TextRange loc{};
    if (node) {
        file = Ast::get_source_file_of_node(node);
        loc = Scanner::get_error_range_for_node(file, node);
    }
    return Ast::new_diagnostic(file, loc, message, args);
}

COLD Ast::Diagnostic* new_diagnostic_chain_for_node(Ast::Diagnostic* chain, Ast::Node* node,
                                                    Diagnostics::Message* message, Slice<Any> args) {
    if (chain) return Ast::new_diagnostic_chain(chain, message, args);
    return new_diagnostic_for_node(node, message, args);
}

bool has_override_modifier(Ast::Node* node) { return Ast::has_syntactic_modifier(node, Ast::ModifierFlagsOverride); }

bool has_async_modifier(Ast::Node* node) { return Ast::has_syntactic_modifier(node, Ast::ModifierFlagsAsync); }

Ast::ModifierFlags get_selected_modifier_flags(Ast::Node* node, Ast::ModifierFlags flags) {
    return node->modifier_flags() & flags;
}

bool has_readonly_modifier(Ast::Node* node) { return Ast::has_syntactic_modifier(node, Ast::ModifierFlagsReadonly); }

INLINE bool is_static_private_identifier_property(Ast::Symbol* s) {
    auto name = s->name();
    return name[0] == Ast::internal_symbol_name_prefix[0] && name.n > 1 && name[1] == '#'
        && is_static_private_identifier(s);
}

bool is_static_private_identifier(Ast::Symbol* s) {
    return s->value_declaration() && Ast::is_private_identifier_class_element_declaration(s->value_declaration())
        && Ast::is_static(s->value_declaration());
}

AssignmentKind get_assignment_target_kind(Ast::Node* node) {
    auto target = Ast::get_assignment_target(node);
    if (!target) return AssignmentKindNone;
    switch (target->kind) {
        case Ast::KindBinaryExpression: {
            auto binary_operator = target->as_binary_expression()->operator_token->kind;
            if (binary_operator == Ast::KindEqualsToken
                || Ast::is_logical_or_coalescing_assignment_operator(binary_operator))
                return AssignmentKindDefinite;
            return AssignmentKindCompound;
        }
        case Ast::KindPrefixUnaryExpression:
        case Ast::KindPostfixUnaryExpression: return AssignmentKindCompound;
        case Ast::KindForInStatement:
        case Ast::KindForOfStatement: return AssignmentKindDefinite;
    }
    panic(Str("Unhandled case in getAssignmentTargetKind"));
}

bool is_delete_target(Ast::Node* node) {
    if (!Ast::is_access_expression(node)) return false;
    node = Ast::walk_up_parenthesized_expressions(node->parent);
    return node && node->kind == Ast::KindDeleteExpression;
}

bool is_in_compound_like_assignment(Ast::Node* node) {
    auto target = Ast::get_assignment_target(node);
    return target && Ast::is_assignment_expression(target, true) && is_compound_like_assignment(target);
}

bool is_compound_like_assignment(Ast::Node* assignment) {
    auto right = Ast::skip_parentheses(assignment->as_binary_expression()->right);
    return right->kind == Ast::KindBinaryExpression
        && is_shift_operator_or_higher(right->as_binary_expression()->operator_token->kind);
}

bool is_const_type_reference_name(Ast::Node* node) {
    return node && Ast::is_identifier(node) && node->parent && Ast::is_const_type_reference(node->parent)
        && node->parent->parent && Ast::is_assertion_expression(node->parent->parent);
}

bool is_export_assignment_expression_name(Ast::Node* node) {
    if (!node) return false;
    auto current = node;
    while (current->parent && Ast::is_property_access_or_qualified_name(current->parent)) current = current->parent;
    return current->parent && Ast::is_export_assignment(current->parent) && current->parent->expression() == current;
}

bool is_type_reference_identifier(Ast::Node* node) {
    while (node->parent->kind == Ast::KindQualifiedName) node = node->parent;
    return Ast::is_type_reference_node(node->parent);
}

bool is_in_type_query(Ast::Node* node) {
    return Ast::find_ancestor_or_quit(node,
                                      [&](Ast::Node* n) -> Ast::FindAncestorResult {
                                          switch (n->kind) {
                                              case Ast::KindTypeQuery: return Ast::FindAncestorTrue;
                                              case Ast::KindIdentifier:
                                              case Ast::KindQualifiedName: return Ast::FindAncestorFalse;
                                          }
                                          return Ast::FindAncestorQuit;
                                      })
        != nullptr;
}

bool can_have_locals(Ast::Node* node) {
    return is_any<Ast::KindArrowFunction, Ast::KindBlock, Ast::KindCallSignature, Ast::KindCaseBlock,
                  Ast::KindCatchClause, Ast::KindClassStaticBlockDeclaration, Ast::KindConditionalType,
                  Ast::KindConstructor, Ast::KindConstructorType, Ast::KindConstructSignature, Ast::KindForStatement,
                  Ast::KindForInStatement, Ast::KindForOfStatement, Ast::KindFunctionDeclaration,
                  Ast::KindFunctionExpression, Ast::KindFunctionType, Ast::KindGetAccessor, Ast::KindIndexSignature,
                  Ast::KindJSDocSignature, Ast::KindMappedType, Ast::KindMethodDeclaration, Ast::KindMethodSignature,
                  Ast::KindModuleDeclaration, Ast::KindSetAccessor, Ast::KindSourceFile, Ast::KindTypeAliasDeclaration,
                  Ast::KindJSTypeAliasDeclaration>(node->kind);
}

bool is_shorthand_ambient_module_symbol(Ast::Symbol* module_symbol) {
    return is_shorthand_ambient_module(module_symbol->value_declaration());
}

bool is_shorthand_ambient_module(Ast::Node* node) {
    return node && node->kind == Ast::KindModuleDeclaration && !node->body();
}

Ast::Node* get_alias_declaration_from_name(Ast::Node* node) {
    switch (node->parent->kind) {
        case Ast::KindImportClause:
        case Ast::KindImportSpecifier:
        case Ast::KindNamespaceImport:
        case Ast::KindExportSpecifier:
        case Ast::KindExportAssignment:
        case Ast::KindImportEqualsDeclaration:
        case Ast::KindNamespaceExport: return node->parent;
        case Ast::KindQualifiedName: return get_alias_declaration_from_name(node->parent);
    }
    return nullptr;
}

Str entity_name_to_string(Ast::Node* name) { return Ast::entity_name_to_string(name, Scanner::get_text_of_node); }

Ast::Node* get_containing_qualified_name_node(Ast::Node* node) {
    while (Ast::is_qualified_name(node->parent)) node = node->parent;
    return node;
}

bool is_side_effect_import(Ast::Node* node) {
    auto ancestor = Ast::find_ancestor(node, Ast::is_import_declaration);
    return ancestor && !ancestor->import_clause();
}

Ast::Node* get_external_module_require_argument(Ast::Node* node) {
    if (Ast::is_variable_declaration_initialized_to_require(node)) return node->initializer()->arguments()[0];
    return nullptr;
}

bool is_top_level_in_external_module_augmentation(Ast::Node* node) {
    return node && node->parent && Ast::is_module_block(node->parent)
        && Ast::is_external_module_augmentation(node->parent->parent);
}

bool is_syntactic_default(Ast::Node* node) {
    return Ast::is_export_assignment(node) && !node->as_export_assignment()->is_export_equals
        || Ast::has_syntactic_modifier(node, Ast::ModifierFlagsDefault) || Ast::is_export_specifier(node)
        || Ast::is_namespace_export(node);
}

bool has_export_assignment_symbol(Ast::Symbol* module_symbol) {
    return module_symbol->exports()->get(Ast::internal_symbol_name_export_equals) != nullptr;
}

bool is_type_alias(Ast::Node* node) { return Ast::is_type_or_js_type_alias_declaration(node); }

bool has_only_expression_initializer(Ast::Node* node) {
    return is_any<Ast::KindVariableDeclaration, Ast::KindParameter, Ast::KindBindingElement,
                  Ast::KindPropertyDeclaration, Ast::KindPropertyAssignment, Ast::KindEnumMember>(node->kind);
}

bool has_dot_dot_dot_token(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindParameter: return node->as_parameter_declaration()->dot_dot_dot_token != nullptr;
        case Ast::KindBindingElement: return node->as_binding_element()->dot_dot_dot_token != nullptr;
        case Ast::KindNamedTupleMember: return node->as_named_tuple_member()->dot_dot_dot_token != nullptr;
        case Ast::KindJsxExpression: return node->as_jsx_expression()->dot_dot_dot_token != nullptr;
    }
    return false;
}

bool is_type_any(Type* t) { return t && (t->flags_ & TypeFlagsAny); }

bool is_exclamation_token(Ast::Node* node) { return node && node->kind == Ast::KindExclamationToken; }

bool is_optional_declaration(Ast::Node* declaration) { return Ast::has_question_token(declaration); }

bool is_empty_array_literal(Ast::Node* expression) {
    return Ast::is_array_literal_expression(expression) && len(expression->elements()) == 0;
}

bool declaration_belongs_to_private_ambient_member(Ast::Node* declaration) {
    auto root = Ast::get_root_declaration(declaration);
    return is_private_within_ambient(root->kind == Ast::KindParameter ? +root->parent : root);
}

bool is_private_within_ambient(Ast::Node* node) {
    return (Ast::has_syntactic_modifier(node, Ast::ModifierFlagsPrivate)
            || Ast::is_private_identifier_class_element_declaration(node))
        && (node->flags & Ast::NodeFlagsAmbient);
}

bool is_type_assertion(Ast::Node* node) { return Ast::is_assertion_expression(Ast::skip_parentheses(node)); }

int compare_types(Type* t1, Type* t2) {
    if (t1 == t2) return 0;
    if (!t1) return -1;
    if (!t2) return 1;
    if (t1->checker != t2->checker) panic(Str("Cannot compare types from different checkers"));
    if (auto c = get_sort_order_flags(t1) - get_sort_order_flags(t2); c != 0) return c;
    if (t1->flags_ == TypeFlagsStringLiteral && !t1->alias && !t2->alias) {
        if (auto c = Strings::compare(as<Str>(t1->as_literal_type()->value), as<Str>(t2->as_literal_type()->value));
            c != 0)
            return c;
        return int(t1->id) - int(t2->id);
    }
    return compare_types_with_equal_flags(t1, t2);
}

int get_sort_order_flags(Type* t) {
    if ((t->flags_ & (TypeFlagsEnumLiteral | TypeFlagsEnum)) && !(t->flags_ & TypeFlagsUnion))
        return int(TypeFlagsEnum);
    return int(t->flags_);
}

Ast::Symbol* get_type_name_symbol(Type* t) {
    if (t->alias) return t->alias->symbol_;
    if ((t->flags_ & (TypeFlagsTypeParameter | TypeFlagsStringMapping))
        || (t->object_flags_ & (ObjectFlagsClassOrInterface | ObjectFlagsReference))) {
        return t->symbol_;
    }
    return nullptr;
}

int compare_tuple_types(TupleType* t1, TupleType* t2) {
    if (t1 == t2) return 0;
    if (t1->readonly != t2->readonly) return t1->readonly ? 1 : -1;
    if (len(t1->element_infos) != len(t2->element_infos)) return len(t1->element_infos) - len(t2->element_infos);
    for (int i = 0; i < len(t1->element_infos); ++i)
        if (auto c = int(t1->element_infos[i].flags) - int(t2->element_infos[i].flags); c != 0) return c;
    for (int i = 0; i < len(t1->element_infos); ++i)
        if (auto c = compare_element_labels(t1->element_infos[i].labeled_declaration,
                                            t2->element_infos[i].labeled_declaration);
            c != 0)
            return c;
    return 0;
}

int compare_element_labels(Ast::Node* n1, Ast::Node* n2) {
    if (n1 == n2) return 0;
    if (!n1) return -1;
    if (!n2) return 1;
    return Strings::compare(n1->name()->text(), n2->name()->text());
}

INLINE int compare_type_lists(Slice<Type*> s1, Slice<Type*> s2) {
    if (len(s1) != len(s2)) return len(s1) - len(s2);
    for (auto [i, t1] : enumerate(s1))
        if (auto c = compare_types(t1, s2[i]); c != 0) return c;
    return 0;
}

int compare_type_mappers(TypeMapper* m1, TypeMapper* m2) {
    if (m1 == m2) return 0;
    if (!m1) return 1;
    if (!m2) return -1;
    auto kind1 = comparable_mapper_kind(m1->kind());
    if (auto kind2 = comparable_mapper_kind(m2->kind()); kind1 != kind2) return int(kind1) - int(kind2);
    switch (kind1) {
        case TypeMapperKindSimple: {
            auto m12 = cast_type_mapper<SimpleTypeMapper>(m1, TypeMapperKindSimple);
            auto m23 = cast_type_mapper<SimpleTypeMapper>(m2, TypeMapperKindSimple);
            if (auto c = compare_types(m12->source, m23->source); c != 0) return c;
            return compare_types(m12->target, m23->target);
        }
        case TypeMapperKindArray: {
            auto m14 = cast_type_mapper<ArrayTypeMapper>(m1, TypeMapperKindArray);
            auto m25 = cast_type_mapper<ArrayTypeMapper>(m2, TypeMapperKindArray);
            if (auto c = compare_type_lists(m14->sources, m25->sources); c != 0) return c;
            return compare_type_lists(m14->targets, m25->targets);
        }
        case TypeMapperKindMerged: {
            auto m16 = cast_type_mapper<MergedTypeMapper>(m1, TypeMapperKindMerged);
            auto m27 = cast_type_mapper<MergedTypeMapper>(m2, TypeMapperKindMerged);
            if (auto c = compare_type_mappers(m16->m1, m27->m1); c != 0) return c;
            return compare_type_mappers(m16->m2, m27->m2);
        }
    }
    return 0;
}

TypeMapperKind comparable_mapper_kind(TypeMapperKind kind) {
    if (is_any<TypeMapperKindSimple, TypeMapperKindArray, TypeMapperKindMerged>(kind)) return kind;
    return TypeMapperKindUnknown;
}

Ast::ModifierFlags get_declaration_modifier_flags_from_symbol(Ast::Symbol* s) {
    return get_declaration_modifier_flags_from_symbol_ex(s, false);
}

Ast::ModifierFlags get_declaration_modifier_flags_from_symbol_ex(Ast::Symbol* s, bool is_write) {
    auto is_plain = (s->check_flags() & Ast::CheckFlagsPlain) && !(s->flags() & Ast::SymbolFlagsVariable);
    if (is_plain) return Ast::ModifierFlagsNone;
    if (auto value = s->known_value_declaration();
        !value || (s->check_flags() & Ast::CheckFlagsSynthetic) || (s->flags() & Ast::SymbolFlagsAccessor))
        return other_modifier_flags_from_symbol(s, is_write);
    else return modifier_flags_of_member(s, value);
}

INLINE Ast::ModifierFlags modifier_flags_of_member(Ast::Symbol* s, Ast::Node* declaration) {
    auto flags = Ast::get_combined_modifier_flags(declaration);
    if (!flags && (s->flags() & (Ast::SymbolFlagsProperty | Ast::SymbolFlagsAccessor)) == Ast::SymbolFlagsProperty)
        s->add_check_flags(Ast::CheckFlagsPlain);
    return s->parent() && (s->parent()->flags() & Ast::SymbolFlagsClass)
        ? flags
        : flags & ~Ast::ModifierFlagsAccessibilityModifier;
}

Ast::ModifierFlags other_modifier_flags_from_symbol(Ast::Symbol* s, bool is_write) {
    if (s->check_flags() & Ast::CheckFlagsSynthetic) {
        Ast::ModifierFlags access_modifier{};
        if (!is_write && (s->check_flags() & Ast::CheckFlagsContainsPublic)
            || is_write && (s->check_flags() & Ast::CheckFlagsContainsWritePublic)) {
            access_modifier = Ast::ModifierFlagsPublic;
        } else if (!is_write && (s->check_flags() & Ast::CheckFlagsContainsProtected)
                   || is_write && (s->check_flags() & Ast::CheckFlagsContainsWriteProtected)) {
            access_modifier = Ast::ModifierFlagsProtected;
        } else if (!is_write && (s->check_flags() & Ast::CheckFlagsContainsPrivate)
                   || is_write && (s->check_flags() & Ast::CheckFlagsContainsWritePrivate)) {
            access_modifier = Ast::ModifierFlagsPrivate;
        }
        if (s->check_flags() & Ast::CheckFlagsContainsStatic) return access_modifier | Ast::ModifierFlagsStatic;
        return access_modifier;
    }
    if (auto value = s->known_value_declaration()) {
        Ast::Node* declaration{};
        if (is_write && (s->flags() & Ast::SymbolFlagsSetAccessor))
            declaration = Core::find(s->declarations(), Ast::is_set_accessor_declaration);
        if (!declaration && (s->flags() & Ast::SymbolFlagsGetAccessor))
            declaration = Core::find(s->declarations(), Ast::is_get_accessor_declaration);
        return modifier_flags_of_member(s, declaration ? declaration : value);
    }
    if (s->flags() & Ast::SymbolFlagsPrototype) return Ast::ModifierFlagsPublic | Ast::ModifierFlagsStatic;
    return Ast::ModifierFlagsNone;
}

bool is_exponentiation_operator(Ast::Kind kind) { return kind == Ast::KindAsteriskAsteriskToken; }

bool is_multiplicative_operator(Ast::Kind kind) {
    return kind == Ast::KindAsteriskToken || kind == Ast::KindSlashToken || kind == Ast::KindPercentToken;
}

bool is_multiplicative_operator_or_higher(Ast::Kind kind) {
    return is_exponentiation_operator(kind) || is_multiplicative_operator(kind);
}

bool is_additive_operator(Ast::Kind kind) { return kind == Ast::KindPlusToken || kind == Ast::KindMinusToken; }

bool is_additive_operator_or_higher(Ast::Kind kind) {
    return is_additive_operator(kind) || is_multiplicative_operator_or_higher(kind);
}

bool is_shift_operator(Ast::Kind kind) {
    return kind == Ast::KindLessThanLessThanToken || kind == Ast::KindGreaterThanGreaterThanToken
        || kind == Ast::KindGreaterThanGreaterThanGreaterThanToken;
}

bool is_shift_operator_or_higher(Ast::Kind kind) {
    return is_shift_operator(kind) || is_additive_operator_or_higher(kind);
}

bool is_object_literal_type(Type* t) { return (t->object_flags_ & ObjectFlagsObjectLiteral) != ObjectFlags(0); }

bool is_declaration_readonly(Ast::Node* declaration) {
    return (Ast::get_combined_modifier_flags(declaration) & Ast::ModifierFlagsReadonly)
        && !Ast::is_parameter_property_declaration(declaration, declaration->parent);
}

template <class T> bool OrderedSet<T>::contains(T value) {
    if (len(this->values_by_key) == 0) return Slices::contains(this->values, value);
    return this->values_by_key.has(value);
}

template <class T> void OrderedSet<T>::add(T value) {
    this->values.push(value);
    if (len(this->values_by_key) == 0) {
        if (len(this->values) <= ordered_set_map_threshold) return;
        if (this->values_by_key == nullptr) this->values_by_key = make_map<T, Unit>(len(this->values));
        for (auto v : this->values.to(len(this->values) - 1)) this->values_by_key.set(v, Unit{});
    }
    this->values_by_key.set(value, Unit{});
}

template <class T> bool OrderedSet<T>::replace(T old_value, T new_value) {
    if (!this->contains(old_value)) return false;
    this->values[Slices::index(this->values, old_value)] = new_value;
    if (len(this->values_by_key) != 0) {
        this->values_by_key.del(old_value);
        this->values_by_key.set(new_value, Unit{});
    }
    return true;
}

Ast::Node* get_containing_function_or_class_static_block(Ast::Node* node) {
    return Ast::find_ancestor(node->parent, Ast::is_function_like_or_class_static_block_declaration);
}

bool is_type_usable_as_property_name(Type* t) {
    return (t->flags_ & TypeFlagsStringOrNumberLiteralOrUnique) != TypeFlags(0);
}

Str get_property_name_from_type(Type* t) {
    if (t->flags_ & TypeFlagsStringLiteral) return as<Str>(t->as_literal_type()->value);
    else if (t->flags_ & TypeFlagsNumberLiteral)
        return rarely([=] { return JsNum::number_string(as<JsNum::Number>(t->as_literal_type()->value)); });
    else if (t->flags_ & TypeFlagsUniqueESSymbol) return t->as_unique_es_symbol_type()->name;
    panic(Str("Unhandled case in getPropertyNameFromType"));
}

bool is_this_property(Ast::Node* node) {
    return (Ast::is_property_access_expression(node) || Ast::is_element_access_expression(node))
        && node->expression()->kind == Ast::KindThisKeyword;
}

bool is_valid_number_string(Str s, bool round_trip_only) {
    if (s == "") return false;
    auto n = JsNum::from_string(s);
    return !JsNum::number_is_na_n(n) && !JsNum::number_is_inf(n) && (!round_trip_only || JsNum::number_string(n) == s);
}

bool is_valid_big_int_string(Str s, bool round_trip_only) {
    if (s == "") return false;
    auto scanner2 = Scanner::new_scanner();
    scanner2->set_skip_trivia(false);
    bool& success = *alloc<bool>(true);
    scanner2->set_on_error(own([=, &success](Diagnostics::Message* diagnostic, int start, int length,
                                             Slice<Any> args) mutable { success = false; }));
    scanner2->set_text(s + "n");
    auto result = scanner2->scan();
    auto negative = result == Ast::KindMinusToken;
    if (negative) result = scanner2->scan();
    auto flags = scanner2->token_flags();
    return success && result == Ast::KindBigIntLiteral && scanner2->token_end() == len(s) + 1
        && !(flags & Ast::TokenFlagsContainsSeparator)
        && (!round_trip_only
            || s
                == pseudo_big_int_to_string(
                    JsNum::new_pseudo_big_int(JsNum::parse_pseudo_big_int(scanner2->token_value()), negative)));
}

bool is_valid_es_symbol_declaration(Ast::Node* node) {
    if (Ast::is_variable_declaration(node)) {
        return Ast::is_var_const(node) && Ast::is_identifier(node->as_variable_declaration()->name())
            && is_variable_declaration_in_variable_statement(node);
    }
    if (Ast::is_property_declaration(node)) return has_readonly_modifier(node) && Ast::has_static_modifier(node);
    return Ast::is_property_signature_declaration(node) && has_readonly_modifier(node);
}

bool is_variable_declaration_in_variable_statement(Ast::Node* node) {
    return Ast::is_variable_declaration_list(node->parent) && Ast::is_variable_statement(node->parent->parent);
}

bool is_known_symbol(Ast::Symbol* symbol) { return is_late_bound_name(symbol->name()); }

bool is_private_identifier_symbol(Ast::Symbol* symbol) {
    if (!symbol) return false;
    return Strings::has_prefix(symbol->name(), Ast::internal_symbol_name_prefix + "#");
}

bool is_late_bound_name(Str name) { return len(name) >= 2 && name[0] == 0xfe && name[1] == '@'; }

bool is_object_or_array_literal_type(Type* t) {
    return (t->object_flags_ & (ObjectFlagsObjectLiteral | ObjectFlagsArrayLiteral)) != ObjectFlags(0);
}

Ast::Node* get_containing_class_excluding_class_decorators(Ast::Node* node) {
    auto decorator = Ast::find_ancestor_or_quit(node->parent, [&](Ast::Node* n) -> Ast::FindAncestorResult {
        if (Ast::is_class_like(n)) return Ast::FindAncestorQuit;
        if (Ast::is_decorator(n)) return Ast::FindAncestorTrue;
        return Ast::FindAncestorFalse;
    });
    if (decorator && Ast::is_class_like(decorator->parent)) return Ast::get_containing_class(decorator->parent);
    if (decorator) return Ast::get_containing_class(decorator);
    return Ast::get_containing_class(node);
}

bool is_this_type_parameter(Type* t) {
    return (t->flags_ & TypeFlagsTypeParameter) && t->as_type_parameter()->is_this_type;
}

bool is_class_instance_property(Ast::Node* node) {
    if (Ast::is_in_js_file(node) && Ast::is_expando_property_declaration(node)) {
        auto left = node->as_binary_expression()->left;
        return (!Ast::is_bindable_static_access_expression(left, false)
                || !Ast::is_prototype_access(left->expression()))
            && !Ast::is_bindable_static_name_expression(left, true);
    }
    return node->parent && Ast::is_class_like(node->parent) && Ast::is_property_declaration(node)
        && !Ast::has_accessor_modifier(node);
}

bool is_this_initialized_object_binding_expression(Ast::Node* node) {
    return node && (Ast::is_shorthand_property_assignment(node) || Ast::is_property_assignment(node))
        && Ast::is_binary_expression(node->parent->parent)
        && node->parent->parent->as_binary_expression()->operator_token->kind == Ast::KindEqualsToken
        && node->parent->parent->as_binary_expression()->right->kind == Ast::KindThisKeyword;
}

bool is_this_initialized_declaration(Ast::Node* node) {
    return node && Ast::is_variable_declaration(node) && node->initializer()
        && node->initializer()->kind == Ast::KindThisKeyword;
}

bool is_in_ambient_or_type_node(Ast::Node* node) {
    return (node->flags & Ast::NodeFlagsAmbient) || Ast::find_ancestor(node, [&](Ast::Node* n) {
               return Ast::is_interface_declaration(n) || Ast::is_type_or_js_type_alias_declaration(n)
                   || Ast::is_type_literal_node(n);
           });
}

bool is_literal_expression_of_object(Ast::Node* node) {
    return is_any<Ast::KindObjectLiteralExpression, Ast::KindArrayLiteralExpression, Ast::KindRegularExpressionLiteral,
                  Ast::KindFunctionExpression, Ast::KindClassExpression>(node->kind);
}

bool is_non_null_access(Ast::Node* node) {
    return Ast::is_access_expression(node) && Ast::is_non_null_expression(node->expression());
}

Ast::Node* get_binding_element_property_name(Ast::Node* node) { return node->property_name_or_name(); }

bool is_call_chain(Ast::Node* node) {
    return Ast::is_call_expression(node) && (node->flags & Ast::NodeFlagsOptionalChain);
}

bool is_super_call(Ast::Node* n) {
    return Ast::is_call_expression(n) && n->expression()->kind == Ast::KindSuperKeyword;
}

Slice<Ast::Node*> get_members_of_declaration(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindInterfaceDeclaration:
        case Ast::KindClassDeclaration:
        case Ast::KindClassExpression:
        case Ast::KindTypeLiteral: return node->members();
        case Ast::KindObjectLiteralExpression: return node->properties();
    }
    return nullptr;
}

bool is_in_right_side_of_import_or_export_assignment(Ast::Node* node) {
    while (node->parent->kind == Ast::KindQualifiedName) node = node->parent;
    return node->parent->kind == Ast::KindImportEqualsDeclaration
        && node->parent->as_import_equals_declaration()->module_reference == node
        || node->parent->kind == Ast::KindExportAssignment && node->parent->expression() == node;
}

bool is_jsx_intrinsic_tag_name(Ast::Node* tag_name) {
    return Ast::is_identifier(tag_name) && Scanner::is_intrinsic_jsx_name(tag_name->text())
        || Ast::is_jsx_namespaced_name(tag_name);
}

Ast::Node* get_containing_object_literal(Ast::Node* f) {
    if ((f->kind == Ast::KindMethodDeclaration || f->kind == Ast::KindGetAccessor || f->kind == Ast::KindSetAccessor)
        && f->parent->kind == Ast::KindObjectLiteralExpression) {
        return f->parent;
    } else if (f->kind == Ast::KindFunctionExpression && f->parent->kind == Ast::KindPropertyAssignment) {
        return f->parent->parent;
    }
    return nullptr;
}

Ast::Node* is_import_type_qualifier_part(Ast::Node* node) {
    auto parent = node->parent;
    while (Ast::is_qualified_name(parent)) {
        node = parent;
        parent = parent->parent;
    }
    if (parent && parent->kind == Ast::KindImportType && parent->as_import_type_node()->qualifier == node)
        return parent;
    return nullptr;
}

bool is_in_name_of_expression_with_type_arguments_or_heritage_type_reference(Ast::Node* node) {
    while (node->parent->kind == Ast::KindPropertyAccessExpression || node->parent->kind == Ast::KindQualifiedName)
        node = node->parent;
    return node->parent->kind == Ast::KindExpressionWithTypeArguments
        || Ast::is_name_of_heritage_clause_type_reference(node);
}

bool expression_result_is_unused(Ast::Node* node) {
    while (true) {
        auto parent = node->parent;
        if (Ast::is_parenthesized_expression(parent)) {
            node = parent;
            continue;
        }
        if (Ast::is_expression_statement(parent) || Ast::is_void_expression(parent)
            || Ast::is_for_statement(parent)
                && (parent->initializer() == node || parent->as_for_statement()->incrementor == node)) {
            return true;
        }
        if (Ast::is_binary_expression(parent)
            && parent->as_binary_expression()->operator_token->kind == Ast::KindCommaToken) {
            if (node == parent->as_binary_expression()->left) return true;
            node = parent;
            continue;
        }
        return false;
    }
}

Str pseudo_big_int_to_string(JsNum::PseudoBigInt value) { return value.string(); }

Ast::Node* get_super_container(Ast::Node* node, bool stop_on_functions) {
    while (true) {
        node = node->parent;
        if (!node) return nullptr;
        switch (node->kind) {
            case Ast::KindComputedPropertyName: node = node->parent; break;
            case Ast::KindFunctionDeclaration:
            case Ast::KindFunctionExpression:
            case Ast::KindArrowFunction:
                if (!stop_on_functions) continue;
                [[fallthrough]];
            case Ast::KindPropertyDeclaration:
            case Ast::KindPropertySignature:
            case Ast::KindMethodDeclaration:
            case Ast::KindMethodSignature:
            case Ast::KindConstructor:
            case Ast::KindGetAccessor:
            case Ast::KindSetAccessor:
            case Ast::KindClassStaticBlockDeclaration: return node;
            case Ast::KindDecorator:
                if (Ast::is_parameter_declaration(node->parent) && Ast::is_class_element(node->parent->parent))
                    node = node->parent->parent;
                else if (Ast::is_class_element(node->parent)) node = node->parent;
                break;
        }
    }
}

bool for_each_yield_expression(Ast::Node* body, Func<bool(Ast::Node*)> visitor) {
    auto traverse = [&](this auto& traverse, Ast::Node* node) -> bool {
        switch (node->kind) {
            case Ast::KindYieldExpression: {
                if (visitor(node)) return true;
                auto operand = node->expression();
                if (!operand) return false;
                return traverse(operand);
            }
            case Ast::KindEnumDeclaration:
            case Ast::KindInterfaceDeclaration:
            case Ast::KindModuleDeclaration:
            case Ast::KindTypeAliasDeclaration: break;
            default:
                if (Ast::is_function_like(node)) {
                    if (node->name() && Ast::is_computed_property_name(node->name()))
                        return traverse(node->name()->expression());
                } else if (!Ast::is_part_of_type_node(node)) {
                    return node->for_each_child(traverse);
                }
                break;
        }
        return false;
    };
    return traverse(body);
}

Ast::Node* get_enclosing_container(Ast::Node* node) {
    return Ast::find_ancestor(node->parent, [&](Ast::Node* n) {
        return (Binder::get_container_flags(n) & Binder::ContainerFlagsIsContainer) != Binder::ContainerFlags(0);
    });
}

Slice<Ast::Node*> get_declarations_of_kind(Ast::Symbol* symbol, Ast::Kind kind) {
    return Core::filter(symbol->declarations(), [&](Ast::Node* d) { return d->kind == kind; });
}

bool has_type(Ast::Node* node) { return node->type() != nullptr; }

int get_non_rest_parameter_count(Signature* sig) {
    return len(sig->parameters) - (signature_has_rest_parameter(sig) ? 1 : 0);
}

template <class T, class F1> Tup2<int, int> min_and_max(Slice<T> slice, const F1& get_value) {
    if (len(slice) == 0) return {0, 0};
    int smallest = get_value(slice[0]), largest = smallest;
    for (auto element : slice.from(1)) {
        int value = get_value(element);
        smallest = min(smallest, value);
        largest = max(largest, value);
    }
    return {smallest, largest};
}

Core::TextRange range_of_type_parameters(Ast::SourceFile* source_file, Ast::NodeList* type_parameters) {
    return Core::new_text_range(
        type_parameters->pos() - 1,
        min<int>(len(source_file->text()), Scanner::skip_trivia(source_file->text(), type_parameters->end()) + 1));
}

Str try_get_property_access_or_identifier_to_string(Ast::Node* expr) {
    if (Ast::is_property_access_expression(expr)) {
        auto base_str = try_get_property_access_or_identifier_to_string(expr->expression());
        if (base_str != "") return base_str + "." + entity_name_to_string(expr->name());
    } else if (Ast::is_element_access_expression(expr)) {
        auto base_str = try_get_property_access_or_identifier_to_string(expr->expression());
        if (base_str != "" && Ast::is_property_name(expr->as_element_access_expression()->argument_expression))
            return base_str + "."
                + Ast::get_property_name_for_property_name_node(
                       expr->as_element_access_expression()->argument_expression);
    } else if (Ast::is_identifier(expr)) {
        return expr->text();
    } else if (Ast::is_jsx_namespaced_name(expr)) {
        return entity_name_to_string(expr);
    }
    return "";
}

bool all_declarations_in_same_source_file(Ast::Symbol* symbol) {
    auto declarations = symbol->declarations();
    return len(declarations) < 2 || Core::every(declarations, [&](Ast::Node* d) {
               return Ast::get_source_file_of_node(d) == Ast::get_source_file_of_node(declarations[0]);
           });
}

Ast::Node* get_any_import_syntax(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindImportEqualsDeclaration: return node;
        case Ast::KindImportClause: return node->parent;
        case Ast::KindNamespaceImport: return node->parent->parent;
        case Ast::KindImportSpecifier: return node->parent->parent->parent;
        default: return nullptr;
    }
}

bool is_reserved_member_name(Str name) { return len(name) >= 2 && name[0] == 0xfe && name[1] != '@' && name[1] != '#'; }

bool is_external_module_symbol(Ast::Symbol* module_symbol) { return module_symbol->is_external_module(); }

Str value_to_string(Any value) {
    if (is<Str>(value)) return Str("\"") + Printer::escape_string(as<Str>(value), '"') + "\"";
    return Evaluator::any_to_string(value) + (is<JsNum::PseudoBigInt>(value) ? Str("n") : "");
}

bool node_starts_new_lexical_environment(Ast::Node* node) {
    return is_any<Ast::KindConstructor, Ast::KindFunctionExpression, Ast::KindFunctionDeclaration,
                  Ast::KindArrowFunction, Ast::KindMethodDeclaration, Ast::KindGetAccessor, Ast::KindSetAccessor,
                  Ast::KindModuleDeclaration, Ast::KindSourceFile>(node->kind);
}

DiagnosticDetails create_module_not_found_chain(Compiler::Program* program, Ast::SourceFile* file, Str module_reference,
                                                Core::ModuleKind mode, Str package_name) {
    auto resolved_module = program->get_resolved_module(file, module_reference, mode);
    if (resolved_module && resolved_module->alternate_result != "") {
        if (resolved_module->alternate_result.contains_lowercase_directory_sequence("/node_modules/@types/"))
            package_name = Str("@types/") + Module::mangle_scoped_package_name(package_name);
        return DiagnosticDetails{
            .message = Diagnostics::
                There_are_types_at_0_but_this_result_could_not_be_resolved_when_respecting_package_json_exports_The_1_library_may_need_to_update_its_package_json_or_typings,
            .args = slice_of<Any>(Any(resolved_module->alternate_result), Any(package_name))};
    }
    auto packages_map = program->get_packages_map();
    if (packages_map.has(Module::get_types_package_name(package_name))) {
        return DiagnosticDetails{
            .message = Diagnostics::
                If_the_0_package_actually_exposes_this_module_consider_sending_a_pull_request_to_amend_https_Colon_Slash_Slashgithub_com_SlashDefinitelyTyped_SlashDefinitelyTyped_Slashtree_Slashmaster_Slashtypes_Slash_1,
            .args = slice_of<Any>(Any(package_name), Any(Module::mangle_scoped_package_name(package_name)))};
    }
    if (packages_map[package_name]) {
        return DiagnosticDetails{
            .message = Diagnostics::
                If_the_0_package_actually_exposes_this_module_try_adding_a_new_declaration_d_ts_file_containing_declare_module_1,
            .args = slice_of<Any>(Any(package_name), Any(module_reference))};
    }
    return DiagnosticDetails{
        .message = Diagnostics::
            Try_npm_i_save_dev_types_Slash_1_if_it_exists_or_add_a_new_declaration_d_ts_file_containing_declare_module_0,
        .args = slice_of<Any>(Any(module_reference), Any(Module::mangle_scoped_package_name(package_name)))};
}

DiagnosticDetails create_mode_mismatch_details(Compiler::Program* program, Ast::SourceFile* file) {
    auto ext = file->file_name().extension();
    auto target_ext = ext == TsPath::extension_ts ? TsPath::extension_mts
                                                  : (ext == TsPath::extension_js ? TsPath::extension_mjs : "");
    auto meta = program->get_source_file_meta_data(file->path_key());
    auto package_json_type = meta.package_json_type;
    auto package_json_directory = meta.package_json_directory;
    if (package_json_directory != "" && package_json_type == "") {
        if (target_ext != "") {
            return DiagnosticDetails{
                .message = Diagnostics::
                    To_convert_this_file_to_an_ECMAScript_module_change_its_file_extension_to_0_or_add_the_field_type_Colon_module_to_1,
                .args = slice_of<Any>(Any(target_ext),
                                      Any(package_json_directory.resolve_file("package.json").as_string()))};
        }
        return DiagnosticDetails{
            .message = Diagnostics::To_convert_this_file_to_an_ECMAScript_module_add_the_field_type_Colon_module_to_0,
            .args = slice_of<Any>(Any(package_json_directory.resolve_file("package.json").as_string()))};
    }
    if (target_ext != "") {
        return DiagnosticDetails{
            .message = Diagnostics::
                To_convert_this_file_to_an_ECMAScript_module_change_its_file_extension_to_0_or_create_a_local_package_json_file_with_type_Colon_module,
            .args = slice_of<Any>(Any(target_ext))};
    }
    return DiagnosticDetails{
        .message = Diagnostics::
            To_convert_this_file_to_an_ECMAScript_module_create_a_local_package_json_file_with_type_Colon_module,
        .args = nullptr};
}

Ast::Node* walk_up_outer_expressions(Ast::Node* node) {
    auto parent = node->parent;
    while (parent && Ast::is_outer_expression(parent, Ast::OEKAll)) parent = parent->parent;
    return parent;
}

Ast::Node* get_set_accessor_value_parameter(Ast::Node* accessor) {
    auto parameters = accessor->parameters();
    if (len(parameters) == 0) return nullptr;
    return parameters[len(parameters) == 2 && Ast::is_this_parameter(parameters[0]) ? 1 : 0];
}

COLD Str quoted_and_comma_separated(Slice<Str> items) {
    return Strings::join(Core::map<Str, Str>(items, [&](Str item) -> Str { return Str("'") + item + "'"; }), ", ");
}

}
