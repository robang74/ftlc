// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

bool is_optional_parameter(Ast::Node* node) {
    if (!Ast::is_parameter_declaration(node)) return false;
    if (node->question_token()) return true;
    if (node->initializer()) {
        auto signature = get_signature_from_declaration(node->parent);
        auto parameter_index = Slices::index(node->parent->parameters(), node);
        Debug::assert(parameter_index >= 0);
        return parameter_index >= get_min_argument_count_ex(
                   signature, MinArgumentCountFlagsStrongArityForUntypedJS | MinArgumentCountFlagsVoidIsNonOptional);
    }
    auto iife = Ast::get_immediately_invoked_function_expression(node->parent);
    return iife && !node->type() && !node->as_parameter_declaration()->dot_dot_dot_token
        && Slices::index(node->parent->parameters(), node) >= len(get_effective_call_arguments(iife));
}

void sort_symbols(Slice<Ast::Symbol*> symbols) {
    Ast::Node* last{};
    auto is_next = [&](Ast::Symbol* symbol) {
        auto before = std::exchange(last, symbol->first_declaration());
        return last && (!before || compare_nodes(before, last) < 0);
    };
    if (!Core::every(symbols, is_next)) Slices::sort_func(symbols, compare_symbols);
}

int compare_symbols_worker(Ast::Symbol* s1, Ast::Symbol* s2) {
    if (s1 == s2) return 0;
    if (!s1) return 1;
    if (!s2) return -1;
    if (auto d1 = s1->first_declaration(), d2 = s2->first_declaration(); d1 && d2) {
        if (auto r = compare_nodes(d1, d2); r != 0) return r;
    } else if (d1) {
        return -1;
    } else if (d2) {
        return 1;
    }
    return rarely([=] {
        int r = Strings::compare(s1->name(), s2->name());
        return r ? r : Cmp::compare(Ast::get_symbol_id(s1), Ast::get_symbol_id(s2));
    });
}

int compare_nodes(Ast::Node* n1, Ast::Node* n2) {
    if (n1 == n2) return 0;
    if (!n1) return 1;
    if (!n2) return -1;
    if (n1->parent && n1->parent == n2->parent) return n1->pos() - n2->pos();
    auto s1 = Ast::get_source_file_of_node(n1);
    auto s2 = Ast::get_source_file_of_node(n2);
    if (s1 == s2) return n1->pos() - n2->pos();
    return (s1 ? s1->index_in_program : 0) - (s2 ? s2->index_in_program : 0);
}

TemporaryTypeSet* get_temporary_type_set() {
    auto set = free_type_sets;
    if (!set) {
        set = create<TemporaryTypeSet>();
        set->values = set->inline_.to(0);
    } else {
        free_type_sets = set->next;
        set->next = nullptr;
    }
    return set;
}

void release_temporary_type_set(TemporaryTypeSet* set) {
    if (len(set->values_by_key) != 0) clear(set->values_by_key);
    if (cap(set->values) > 4096) {
        set->values = set->inline_.to(0);
        set->values_by_key = nullptr;
    } else {
        set->values = set->values.to(0);
    }
    set->next = free_type_sets;
    free_type_sets = set;
}

TemporaryPropertyCounts* get_temporary_property_counts() {
    auto counts = free_property_counts;
    if (!counts) return create<TemporaryPropertyCounts>();
    free_property_counts = counts->next;
    counts->next = nullptr;
    return counts;
}

void release_temporary_property_counts(TemporaryPropertyCounts* counts) {
    auto size = counts->size();
    counts->clear();
    if (size > 4096) return;
    counts->next = free_property_counts;
    free_property_counts = counts;
}

bool is_constant_variable(Ast::Symbol* symbol) {
    return (symbol->flags() & Ast::SymbolFlagsVariable)
        && (get_declaration_node_flags_from_symbol(symbol) & Ast::NodeFlagsConstant);
}

bool is_parameter_or_mutable_local_variable(Ast::Symbol* symbol) {
    if (symbol->value_declaration()) {
        auto declaration = Ast::get_root_declaration(symbol->value_declaration());
        return declaration
            && (Ast::is_parameter_declaration(declaration)
                || Ast::is_variable_declaration(declaration)
                    && (Ast::is_catch_clause(declaration->parent)
                        || is_mutable_local_variable_declaration(declaration)));
    }
    return false;
}

bool is_mutable_local_variable_declaration(Ast::Node* declaration) {
    return (declaration->parent->flags & Ast::NodeFlagsLet)
        && !((Ast::get_combined_modifier_flags(declaration) & Ast::ModifierFlagsExport)
             || declaration->parent->parent->kind == Ast::KindVariableStatement
                 && Ast::is_global_source_file(declaration->parent->parent->parent));
}

bool call_like_expression_may_have_type_arguments(Ast::Node* node) {
    return Ast::is_call_or_new_expression(node) || Ast::is_tagged_template_expression(node)
        || Ast::is_jsx_opening_like_element(node);
}

bool is_unchecked_js_suggestion(Ast::Node* node, Ast::Symbol* suggestion, bool exclude_classes) {
    if (auto file = Ast::get_source_file_of_node(node)) {
        if (compiler_options->check_js == Core::TSUnknown && !file->check_js_directive
            && (file->script_kind == Core::ScriptKindJS || file->script_kind == Core::ScriptKindJSX)) {
            Ast::SourceFile* declaration_file{};
            if (suggestion) {
                if (auto first_declaration = Core::first_or_nil(suggestion->declarations()); first_declaration)
                    declaration_file = Ast::get_source_file_of_node(first_declaration);
            }
            auto suggestion_has_no_extends_or_decorators = !suggestion || !suggestion->value_declaration()
                || !Ast::is_class_like(suggestion->value_declaration())
                || len(Ast::get_extends_heritage_clause_elements(suggestion->value_declaration())) != 0
                || Ast::class_or_constructor_parameter_is_decorated(false, suggestion->value_declaration());
            return !(file != declaration_file && declaration_file
                     && Ast::is_global_source_file(declaration_file->as_node()))
                && !(exclude_classes && suggestion && (suggestion->flags() & Ast::SymbolFlagsClass)
                     && suggestion_has_no_extends_or_decorators)
                && !(node && exclude_classes && Ast::is_property_access_expression(node)
                     && node->expression()->kind == Ast::KindThisKeyword && suggestion_has_no_extends_or_decorators);
        }
    }
    return false;
}

bool is_js_literal_type(Type* t) {
    if (no_implicit_any) return false;
    if (t->object_flags_ & ObjectFlagsJSLiteral) return true;
    if (t->flags_ & TypeFlagsUnion)
        return Core::every<Type*>(t->as_union_type()->types_,
                                  [this](Type* a0) -> bool { return is_js_literal_type(a0); });
    if (t->flags_ & TypeFlagsIntersection)
        return Core::some<Type*>(t->as_intersection_type()->types_,
                                 [this](Type* a0) -> bool { return is_js_literal_type(a0); });
    if (t->flags_ & TypeFlagsInstantiable) {
        auto constraint = get_resolved_base_constraint(t, nullptr);
        return constraint != t && is_js_literal_type(constraint);
    }
    return false;
}
