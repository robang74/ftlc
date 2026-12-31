// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
int count_global_symbols(Slice<Ast::SourceFile*> files) {
    int count = 0;
    for (auto file : files)
        if (!Ast::is_external_or_commonjs_module(file))
            count += Ast::SymbolMap::len(file->Ast::LocalsContainerBase::locals);
    return count;
}

Ast::Node* get_global_type_declaration(Ast::Symbol* symbol) {
    for (auto declaration : symbol->declarations())
        if (is_any<Ast::KindClassDeclaration, Ast::KindInterfaceDeclaration, Ast::KindEnumDeclaration,
                   Ast::KindTypeAliasDeclaration>(declaration->kind))
            return declaration;
    return nullptr;
}

extern Diagnostics::Message cannot_find_name;

bool is_primitive_type_name(Str s) {
    return s == "any" || s == "string" || s == "number" || s == "boolean" || s == "never" || s == "unknown";
}

bool is_es2015_or_later_constructor_name(Str s) {
    return s == "Promise" || s == "Symbol" || s == "Map" || s == "WeakMap" || s == "Set" || s == "WeakSet";
}

Iter::Seq<Ast::Symbol*> get_primitive_type_alias_suggestions(Ast::SymbolMap* symbols) {
    return own([=](Func<bool(Ast::Symbol*)> yield) mutable {
        for (auto [builtin_name, suggestion] : primitive_type_alias_suggestions()) {
            if (auto [_2, ok] = symbols->lookup(builtin_name); ok) {
                if (!yield(suggestion)) return;
            }
        }
    });
}

bool is_immediately_used_in_initializer_of_block_scoped_variable(Ast::Node* declaration, Ast::Node* usage,
                                                                 Ast::Node* decl_container) {
    if (is_any<Ast::KindVariableStatement, Ast::KindForStatement, Ast::KindForOfStatement>(
            declaration->parent->parent->kind))
        if (is_same_scope_descendent_of(usage, declaration, decl_container)) return true;
    auto grandparent = declaration->parent->parent;
    return Ast::is_for_in_or_of_statement(grandparent)
        && is_same_scope_descendent_of(usage, grandparent->expression(), decl_container);
}

bool is_same_scope_descendent_of(Ast::Node* initial, Ast::Node* parent, Ast::Node* stop_at) {
    if (!parent) return false;
    for (auto n = initial; n; n = n->parent) {
        if (n == parent) return true;
        if (n == stop_at
            || Ast::is_function_like(n)
                && (!Ast::get_immediately_invoked_function_expression(n)
                    || (Ast::get_function_flags(n) & Ast::FunctionFlagsAsyncGenerator))) {
            return false;
        }
    }
    return false;
}

bool is_property_immediately_referenced_within_declaration(Ast::Node* declaration, Ast::Node* usage,
                                                           bool stop_at_any_property_declaration) {
    if (usage->end() > declaration->end()) return false;
    for (auto node = usage; node && node != declaration; node = node->parent) {
        switch (node->kind) {
            case Ast::KindArrowFunction: return false;
            case Ast::KindPropertyDeclaration:
                return stop_at_any_property_declaration
                    && (Ast::is_property_declaration(declaration) && node->parent == declaration->parent
                        || Ast::is_parameter_property_declaration(declaration, declaration->parent)
                            && node->parent == declaration->parent->parent);
            case Ast::KindBlock:
                switch (node->parent->kind) {
                    case Ast::KindMethodDeclaration:
                    case Ast::KindGetAccessor:
                    case Ast::KindSetAccessor: return false;
                }
                break;
        }
    }
    return true;
}

bool is_instance_property_with_initializer_or_private_identifier_property(Ast::Node* n) {
    return Ast::is_private_identifier_class_element_declaration(n)
        || Ast::is_property_declaration(n) && !Ast::is_static(n) && n->initializer();
}

bool super_call_is_root_level_in_constructor(Ast::Node* super_call, Ast::Node* body) {
    auto super_call_parent = Ast::walk_up_parenthesized_expressions(super_call->parent);
    return Ast::is_expression_statement(super_call_parent) && super_call_parent->parent == body;
}

bool node_immediately_references_super_or_this(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindSuperKeyword:
        case Ast::KindThisKeyword: return true;
        case Ast::KindArrowFunction:
        case Ast::KindFunctionDeclaration:
        case Ast::KindFunctionExpression:
        case Ast::KindPropertyDeclaration: return false;
        case Ast::KindBlock:
            switch (node->parent->kind) {
                case Ast::KindConstructor:
                case Ast::KindMethodDeclaration:
                case Ast::KindGetAccessor:
                case Ast::KindSetAccessor: return false;
            }
            break;
    }
    return node->for_each_child(node_immediately_references_super_or_this);
}

Ast::Node* get_first_non_ambient_class_or_function_declaration(Ast::Symbol* symbol) {
    for (auto declaration : symbol->declarations()) {
        if ((Ast::is_class_declaration(declaration)
             || Ast::is_function_declaration(declaration) && Ast::node_is_present(declaration->body()))
            && !(declaration->flags & Ast::NodeFlagsAmbient)) {
            return declaration;
        }
    }
    return nullptr;
}

bool has_type_json_import_attribute(Ast::Node* node) {
    auto attributes = node->as_import_declaration()->attributes;
    return attributes
        && Core::some<Ast::Node*>(attributes->as_import_attributes()->attributes->nodes, [&](Ast::Node* attr) -> bool {
               return attr->name()->text() == "type" && Ast::is_string_literal_like(attr->as_import_attribute()->value)
                   && attr->as_import_attribute()->value->text() == "json";
           });
}

bool is_contained_by_namespace(Ast::Node* node) {
    auto container = node->parent;
    if (!Ast::is_source_file(container)) container = container->parent;
    return Ast::is_module_declaration(container) && !Ast::is_ambient_module(container);
}

Diagnostics::Message* get_verbatim_module_syntax_error_message(Ast::Node* node) {
    auto source_file = Ast::get_source_file_of_node(node);
    auto file_name = source_file->file_name();
    if (file_name.extension_is_one_of(few<Str>(TsPath::extension_cts, TsPath::extension_cjs)))
        return Diagnostics::
            ECMAScript_imports_and_exports_cannot_be_written_in_a_CommonJS_file_under_verbatimModuleSyntax;
    return Diagnostics::
        ECMAScript_imports_and_exports_cannot_be_written_in_a_CommonJS_file_under_verbatimModuleSyntax_Adjust_the_type_field_in_the_nearest_package_json_to_make_this_file_an_ECMAScript_module_or_adjust_your_verbatimModuleSyntax_module_and_moduleResolution_settings_in_TypeScript;
}

bool is_not_overload(Ast::Node* node) {
    return !Ast::is_function_declaration(node) && !Ast::is_method_declaration(node) || node->body();
}

bool is_es2015_or_later_iterable(Str n) {
    return n == "Float32Array" || n == "Float64Array" || n == "Int16Array" || n == "Int32Array" || n == "Int8Array"
        || n == "NodeList" || n == "Uint16Array" || n == "Uint32Array" || n == "Uint8Array" || n == "Uint8ClampedArray";
}

bool is_identifier_that_starts_with_underscore(Ast::Node* node) {
    return Ast::is_identifier(node) && node->text() != "" && node->text()[0] == '_';
}

Ast::Node* import_clause_from_imported(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindImportClause: return node;
        case Ast::KindNamespaceImport: return node->parent;
        default: return node->parent->parent;
    }
}

bool has_type_parameter_by_name(Slice<Type*> type_parameters, Str name) {
    return Core::some(type_parameters, [&](Type* tp) { return tp->symbol_->name() == name; });
}

Str get_unique_type_parameter_name(Slice<Type*> type_parameters, Str base_name) {
    while (len(base_name) > 1 && base_name[len(base_name) - 1] >= '0' && base_name[len(base_name) - 1] <= '9')
        base_name = base_name.to(len(base_name) - 1);
    int index = 1;
    while (true) {
        auto augmented_name = base_name + Strconv::itoa(index);
        if (!has_type_parameter_by_name(type_parameters, augmented_name)) return augmented_name;
        ++index;
    }
}

bool is_spread_into_call_or_new(Ast::Node* node) {
    auto parent = Ast::walk_up_parenthesized_expressions(node->parent);
    return Ast::is_spread_element(parent) && Ast::is_call_or_new_expression(parent->parent);
}

bool some_signature(Slice<Signature*> signatures, Func<bool(Signature*)> f) {
    for (auto sig : signatures) {
        if (sig->get_composite() && sig->get_composite()->is_union && Core::some(sig->get_composite()->signatures, f)
            || !sig->get_composite() && f(sig)) {
            return true;
        }
    }
    return false;
}

bool signature_has_literal_types(Signature* s) {
    return (s->flags & SignatureFlagsHasLiteralTypes) != SignatureFlags(0);
}

bool accepts_void(Type* t) { return (t->flags_ & TypeFlagsVoid) != TypeFlags(0); }

Ast::Node* get_error_node_for_call_node(Ast::Node* node) {
    if (Ast::is_call_expression(node)) {
        node = node->expression();
        if (Ast::is_property_access_expression(node)) node = node->name();
    }
    return node;
}

bool has_common_dom_type_name(Type* t) {
    if (!t->symbol_) return false;
    auto name = t->symbol_->name();
    return name == "EventTarget" || name == "Node" || name == "Element"
        || Strings::has_prefix(name, "HTML") && Strings::has_suffix(name, "Element");
}

Ast::Node* get_adjusted_node_for_error(Ast::Node* node) {
    if (auto name = Ast::get_name_of_declaration(node)) return name;
    return node;
}

Ast::Node* get_first_declaration(Ast::Symbol* symbol) {
    if (len(symbol->declarations()) > 0) return symbol->declarations()[0];
    return nullptr;
}

Ast::SymbolFlags get_excluded_symbol_flags(Ast::SymbolFlags flags) {
    Ast::SymbolFlags result{};
    if (flags & Ast::SymbolFlagsBlockScopedVariable) result |= Ast::SymbolFlagsBlockScopedVariableExcludes;
    if (flags & Ast::SymbolFlagsFunctionScopedVariable) result |= Ast::SymbolFlagsFunctionScopedVariableExcludes;
    if (flags & Ast::SymbolFlagsProperty) result |= Ast::SymbolFlagsPropertyExcludes;
    if (flags & Ast::SymbolFlagsEnumMember) result |= Ast::SymbolFlagsEnumMemberExcludes;
    if (flags & Ast::SymbolFlagsFunction) result |= Ast::SymbolFlagsFunctionExcludes;
    if (flags & Ast::SymbolFlagsClass) result |= Ast::SymbolFlagsClassExcludes;
    if (flags & Ast::SymbolFlagsInterface) result |= Ast::SymbolFlagsInterfaceExcludes;
    if (flags & Ast::SymbolFlagsRegularEnum) result |= Ast::SymbolFlagsRegularEnumExcludes;
    if (flags & Ast::SymbolFlagsConstEnum) result |= Ast::SymbolFlagsConstEnumExcludes;
    if (flags & Ast::SymbolFlagsValueModule) result |= Ast::SymbolFlagsValueModuleExcludes;
    if (flags & Ast::SymbolFlagsMethod) result |= Ast::SymbolFlagsMethodExcludes;
    if (flags & Ast::SymbolFlagsGetAccessor) result |= Ast::SymbolFlagsGetAccessorExcludes;
    if (flags & Ast::SymbolFlagsSetAccessor) result |= Ast::SymbolFlagsSetAccessorExcludes;
    if (flags & Ast::SymbolFlagsTypeParameter) result |= Ast::SymbolFlagsTypeParameterExcludes;
    if (flags & Ast::SymbolFlagsTypeAlias) result |= Ast::SymbolFlagsTypeAliasExcludes;
    if (flags & Ast::SymbolFlagsAlias) result |= Ast::SymbolFlagsAliasExcludes;
    if (flags & Ast::SymbolFlagsReplaceableByMethod) result &= ~Ast::SymbolFlagsMethod;
    return result;
}

Ast::Node* get_module_specifier_from_node(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindImportDeclaration:
        case Ast::KindJSImportDeclaration: return node->module_specifier();
        case Ast::KindExportDeclaration: return node->module_specifier();
    }
    panic(Str("Unhandled case in getModuleSpecifierFromNode: ") + Ast::kind_string(node->kind));
}

bool resolution_extension_is_ts_or_json(Str ext) {
    return TsPath::extension_is_ts(ext) || ext == TsPath::extension_json;
}

bool is_esm_format_import_importing_commonjs_format_file(Core::ModuleKind usage_mode, Core::ModuleKind target_mode) {
    return usage_mode == Core::ModuleKindESNext && target_mode == Core::ModuleKindCommonJS;
}

bool is_module_wrapper_symbol(Ast::Symbol* symbol) {
    auto d = symbol->declarations()[0];
    return Ast::is_source_file(d) || Ast::is_module_declaration(d);
}

static Ast::Node* get_late_bound_name(Ast::Node* declaration) {
    if (Ast::is_binary_expression(declaration)) return declaration->as_binary_expression()->left;
    return declaration->name();
}

bool is_not_replacable_by_method(Ast::Node* decl) {
    return (decl->symbol()->flags() & Ast::SymbolFlagsReplaceableByMethod) == Ast::SymbolFlags(0);
}

bool signature_has_rest_parameter(Signature* sig) {
    return (sig->flags & SignatureFlagsHasRestParameter) != SignatureFlags(0);
}

INLINE CacheHashKey get_type_list_key(Slice<Type*> types) {
    KeyBuilder b{};
    b.write_types(types);
    return b.hash();
}

CacheHashKey get_alias_key(TypeAlias* alias) {
    KeyBuilder b{};
    b.write_alias(alias);
    return b.hash();
}

static CacheHashKey get_union_of_list_key(Slice<Type*> types, UnionReduction union_reduction, TypeAlias* alias) {
    KeyBuilder b{};
    b.write_byte(char('0' + union_reduction));
    b.write_types(types);
    b.write_alias(alias);
    return b.hash();
}

CacheHashKey get_union_key(Slice<Type*> types, Type* origin, TypeAlias* alias) {
    KeyBuilder b{};
    if (!origin) {
        b.write_types(types);
    } else if (origin->flags_ & TypeFlagsUnion) {
        b.write_byte('|');
        b.write_types(origin->types());
    } else if (origin->flags_ & TypeFlagsIntersection) {
        b.write_byte('&');
        b.write_types(origin->types());
    } else if (origin->flags_ & TypeFlagsIndex) {
        b.write_byte('#');
        b.write_type(origin);
        b.write_byte('|');
        b.write_types(types);
    } else {
        panic(Str("Unhandled case in getUnionKey"));
    }
    b.write_alias(alias);
    return b.hash();
}

CacheHashKey get_intersection_key(Slice<Type*> types, IntersectionFlags flags, TypeAlias* alias) {
    KeyBuilder b{};
    b.write_types(types);
    if (!(flags & IntersectionFlagsNoConstraintReduction)) b.write_alias(alias);
    else b.write_byte('*');
    return b.hash();
}

CacheHashKey get_tuple_key(Slice<TupleElementInfo> element_infos, bool readonly) {
    KeyBuilder b{};
    for (auto e : element_infos) {
        if (e.flags & ElementFlagsRequired) b.write_byte('#');
        else if (e.flags & ElementFlagsOptional) b.write_byte('?');
        else if (e.flags & ElementFlagsRest) b.write_byte('.');
        else b.write_byte('*');
        if (e.labeled_declaration) b.write_node(e.labeled_declaration);
    }
    if (readonly) b.write_byte('!');
    return b.hash();
}

CacheHashKey get_type_instantiation_key(Slice<Type*> type_arguments, TypeAlias* alias, bool variant) {
    KeyBuilder b{};
    b.write_types(type_arguments);
    b.write_alias(alias);
    if (variant) b.write_byte('!');
    return b.hash();
}

CacheHashKey get_indexed_access_key(Type* object_type, Type* index_type, AccessFlags access_flags, TypeAlias* alias) {
    KeyBuilder b{};
    b.write_type(object_type);
    b.write_type(index_type);
    b.write_uint32(u32(access_flags));
    b.write_alias(alias);
    return b.hash();
}

CacheHashKey get_template_type_key(Slice<Str> texts, Slice<Type*> types) {
    KeyBuilder b{};
    b.write_types(types);
    b.write_byte('|');
    for (auto s : texts) b.write_int(len(s));
    b.write_byte('|');
    for (auto s : texts) b.write_string(s);
    return b.hash();
}

Tup2<CacheHashKey, bool> get_relation_key(Type* source, Type* target, IntersectionState intersection_state,
                                          bool is_identity, bool ignore_constraints) {
    if (is_identity && source->id > target->id) std::swap(source, target);
    bool constrained = false;
    KeyBuilder b{};
    if (is_type_reference_with_generic_arguments(source, 4, ignore_constraints, &constrained)
        && is_type_reference_with_generic_arguments(target, 4, ignore_constraints, &constrained) && !constrained) {
        b.write_byte('g');
        b.write_generic_type_references(source, target);
    } else {
        b.write_byte('s');
        b.write_type(source);
        b.write_type(target);
    }
    b.write_uint32(u32(intersection_state));
    return {b.hash(), constrained};
}

bool is_non_deferred_type_reference(Type* t) {
    return (t->object_flags_ & ObjectFlagsReference) && !t->as_type_reference()->node;
}

INLINE static bool is_known_object_type(Type* t) {
    return (t->flags_ & TypeFlagsObject) && (t->object_flags_ & ObjectFlagsMembersResolved)
        && (!(t->object_flags_ & ObjectFlagsMapped) || t->as_mapped_type()->resolved_apparent_type == t);
}

static bool hides_members(Type* t) { return t->symbol_ && (t->symbol_->flags_ & Ast::SymbolFlagsValueModule); }

static bool has_member_table(Type* t) { return is_known_object_type(t) && !hides_members(t); }

Tup2<Ast::Symbol*, bool> get_value_member_of_resolved_object_type(Type* t, Str name,
                                                                  bool skip_object_function_property_augment) {
    if (!has_member_table(t)) return {nullptr, false};
    auto prop = t->as_structured_type()->get_member(name);
    if (!prop) return {nullptr, skip_object_function_property_augment};
    return {prop, (prop->flags() & Ast::SymbolFlagsValue) != Ast::SymbolFlags(0)};
}

IndexInfo* find_index_info(Slice<IndexInfo*> index_infos, Type* key_type) {
    for (auto info : index_infos)
        if (info->key_type == key_type) return info;
    return nullptr;
}

Ast::Node* get_base_type_node_of_class(Type* t) {
    if (auto decl = Ast::get_class_like_declaration_of_symbol(t->symbol_))
        return Ast::get_class_extends_heritage_element(decl);
    return nullptr;
}

Type* get_target_type(Type* t) {
    if (t->object_flags_ & ObjectFlagsReference) return t->target();
    return t;
}

bool is_inherited_member(Ast::SymbolMap* symbols, Ast::Symbol* base) {
    if (is_static_private_identifier_property(base)) return false;
    auto [s, ok] = symbols->lookup(base->name());
    return !ok || !(s->flags() & Ast::SymbolFlagsValue);
}

bool is_late_bindable_ast(Ast::Node* node) {
    Ast::Node* expr{};
    if (Ast::is_computed_property_name(node)) expr = node->expression();
    else if (Ast::is_element_access_expression(node)) expr = node->as_element_access_expression()->argument_expression;
    return expr && Ast::is_entity_name_expression(expr);
}

Ast::Node* get_effective_set_accessor_type_annotation_node(Ast::Node* node) {
    if (auto param = get_set_accessor_value_parameter(node)) return param->type();
    return nullptr;
}

bool may_return_never(Ast::Node* fn) {
    switch (fn->kind) {
        case Ast::KindFunctionExpression:
        case Ast::KindArrowFunction: return true;
        case Ast::KindMethodDeclaration: return Ast::is_object_literal_expression(fn->parent);
    }
    return false;
}

bool is_thisless(Ast::Symbol* symbol) {
    if (len(symbol->declarations()) == 1) {
        if (auto declaration = symbol->declarations()[0]) {
            switch (declaration->kind) {
                case Ast::KindParameter: return is_thisless_variable_like_declaration(declaration);
                case Ast::KindPropertyDeclaration:
                case Ast::KindPropertySignature: return is_thisless_variable_like_declaration(declaration);
                case Ast::KindMethodDeclaration:
                case Ast::KindMethodSignature:
                case Ast::KindConstructor:
                case Ast::KindGetAccessor:
                case Ast::KindSetAccessor: return is_thisless_function_like_declaration(declaration);
            }
        }
    }
    return false;
}

bool is_thisless_variable_like_declaration(Ast::Node* node) {
    if (auto type_node = node->type()) return is_thisless_type(type_node);
    return node->initializer() == nullptr;
}

bool is_thisless_type(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindAnyKeyword:
        case Ast::KindUnknownKeyword:
        case Ast::KindStringKeyword:
        case Ast::KindNumberKeyword:
        case Ast::KindBigIntKeyword:
        case Ast::KindBooleanKeyword:
        case Ast::KindSymbolKeyword:
        case Ast::KindObjectKeyword:
        case Ast::KindVoidKeyword:
        case Ast::KindUndefinedKeyword:
        case Ast::KindNeverKeyword:
        case Ast::KindLiteralType: return true;
        case Ast::KindArrayType: return is_thisless_type(node->as_array_type_node()->element_type);
        case Ast::KindTypeReference: return Core::every(node->type_arguments(), is_thisless_type);
    }
    return false;
}

bool is_thisless_function_like_declaration(Ast::Node* node) {
    auto return_type = node->type();
    return (Ast::is_constructor_declaration(node) || return_type && is_thisless_type(return_type))
        && Core::every(node->parameters(), is_thisless_variable_like_declaration)
        && Core::every(node->type_parameters(), is_thisless_type_parameter);
}

bool is_thisless_type_parameter(Ast::Node* node) {
    auto constraint = node->as_type_parameter_declaration()->constraint;
    return !constraint || is_thisless_type(constraint);
}

bool is_prototype_property(Ast::Symbol* symbol) {
    return (symbol->flags() & Ast::SymbolFlagsMethod) || (symbol->check_flags() & Ast::CheckFlagsSyntheticMethod);
}

bool is_conflicting_private_property(Ast::Symbol* prop) {
    return !prop->value_declaration() && (prop->check_flags() & Ast::CheckFlagsContainsPrivate);
}

CacheHashKey get_active_mapper_cache_key(Type* t, TypeAlias* alias) {
    if (!alias) return CacheHashKey(Xxh3::Uint128{.lo = u64(t->id)});
    return rarely([=] {
        KeyBuilder b{};
        b.write_type(t);
        b.write_alias(alias);
        return b.hash();
    });
}

bool get_modified_readonly_state(bool state, MappedTypeModifiers modifiers) {
    if (modifiers & MappedTypeModifiersIncludeReadonly) return true;
    else if (modifiers & MappedTypeModifiersExcludeReadonly) return false;
    return state;
}

Type* get_non_distributed_type_parameter(Type* t) {
    if ((t->flags_ & TypeFlagsTypeParameter) && t->as_type_parameter()->is_distributed)
        return t->as_type_parameter()->constraint;
    return t;
}

bool is_simple_identifier_type_reference(Ast::Node* node) {
    return Ast::is_type_reference_node(node) && Ast::is_identifier(node->as_type_reference_node()->type_name)
        && !node->type_argument_list();
}

bool is_heritage_type_reference(Ast::Node* node) {
    return Ast::is_heritage_clause(node->parent) || Ast::is_jsdoc_augments_tag(node->parent)
        || Ast::is_jsdoc_implements_tag(node->parent);
}

Str get_symbol_path(Ast::Symbol* symbol) {
    if (symbol->parent()) return get_symbol_path(symbol->parent()) + "." + symbol->name();
    return symbol->name();
}

int get_start_element_count(TupleType* t, ElementFlags flags) {
    for (auto [i, info] : enumerate(t->element_infos))
        if (!(info.flags & flags)) return i;
    return len(t->element_infos);
}

int get_end_element_count(TupleType* t, ElementFlags flags) {
    for (auto i = len(t->element_infos); i > 0; --i)
        if (!(t->element_infos[i - 1].flags & flags)) return len(t->element_infos) - i;
    return len(t->element_infos);
}

int get_total_fixed_element_count(TupleType* t) {
    return t->fixed_length + get_end_element_count(t, ElementFlagsFixed);
}

bool is_tuple_type(Type* t) {
    return (t->object_flags_ & ObjectFlagsReference)
        && (t->as_type_reference()->target_->object_flags_ & ObjectFlagsTuple);
}

bool is_mutable_tuple_type(Type* t) { return is_tuple_type(t) && !t->target_tuple_type()->readonly; }

INLINE bool is_generic_tuple_type(Type* t) {
    return is_tuple_type(t) && (t->target_tuple_type()->combined_flags & ElementFlagsVariadic);
}

INLINE bool is_single_element_generic_tuple_type(Type* t) {
    return is_generic_tuple_type(t) && len(t->target_tuple_type()->element_infos) == 1;
}

bool is_local_type_alias(Ast::Symbol* symbol) {
    auto declaration = Core::find(symbol->declarations(), is_type_alias);
    return declaration && Ast::get_containing_function(declaration);
}

Ast::Node* get_type_reference_name(Ast::Node* node) {
    switch (node->kind) {
        case Ast::KindTypeReference: return node->as_type_reference_node()->type_name;
        case Ast::KindExpressionWithTypeArguments: {
            if (auto expr = node->expression(); Ast::is_entity_name_expression(expr)) return expr;
            break;
        }
    }
    return nullptr;
}

bool is_unary_tuple_type_node(Ast::Node* node) { return Ast::is_tuple_type_node(node) && len(node->elements()) == 1; }

bool is_fresh_literal_type(Type* t) {
    return (t->flags_ & TypeFlagsFreshable) && t->as_literal_type()->fresh_type == t;
}

Str get_string_literal_value(Type* t) { return as<Str>(t->as_literal_type()->value); }

JsNum::Number get_number_literal_value(Type* t) { return as<JsNum::Number>(t->as_literal_type()->value); }

JsNum::PseudoBigInt get_big_int_literal_value(Type* t) { return as<JsNum::PseudoBigInt>(t->as_literal_type()->value); }

bool get_boolean_literal_value(Type* t) { return as<bool>(t->as_literal_type()->value); }

bool is_literal_type(Type* t) {
    if (t->flags_ & TypeFlagsBoolean) return true;
    if (t->flags_ & TypeFlagsUnion) {
        if (t->flags_ & TypeFlagsEnumLiteral) return true;
        return Core::every(t->types(), is_unit_type);
    }
    return is_unit_type(t);
}

bool is_neither_unit_type_nor_never(Type* t) { return (t->flags_ & (TypeFlagsUnit | TypeFlagsNever)) == TypeFlags(0); }

bool is_unit_type(Type* t) { return (t->flags_ & TypeFlagsUnit) != TypeFlags(0); }

static Tup2<Type*, Type*> constrained_type_variable(Type* t) {
    if (!(t->flags_ & TypeFlagsIntersection) || !(t->object_flags_ & ObjectFlagsIsConstrainedTypeVariable)) return {};
    auto types = t->types();
    int index = types[0]->flags_ & TypeFlagsTypeVariable ? 0 : 1;
    return {types[index], types[1 - index]};
}

bool is_union_with_undefined(Type* t) {
    return (t->flags_ & TypeFlagsUnion) && (t->types()[0]->flags_ & TypeFlagsUndefined);
}

bool is_union_with_null(Type* t) {
    return (t->flags_ & TypeFlagsUnion)
        && ((t->types()[0]->flags_ & TypeFlagsNull) || (t->types()[1]->flags_ & TypeFlagsNull));
}

bool is_intersection_type(Type* t) { return (t->flags_ & TypeFlagsIntersection) != TypeFlags(0); }

bool is_primitive_union(Type* t) { return (t->object_flags_ & ObjectFlagsPrimitiveUnion) != ObjectFlags(0); }

bool is_not_undefined_type(Type* t) { return (t->flags_ & TypeFlagsUndefined) == TypeFlags(0); }

bool is_not_null_type(Type* t) { return (t->flags_ & TypeFlagsNull) == TypeFlags(0); }

int get_constituent_count(Type* t) {
    if (!(t->flags_ & TypeFlagsUnionOrIntersection) || t->alias) return 1;
    else if ((t->flags_ & TypeFlagsUnion) && t->as_union_type()->origin)
        return get_constituent_count(t->as_union_type()->origin);
    return get_constituent_count_of_types(t->types());
}

int get_constituent_count_of_types(Slice<Type*> types) {
    int n = 0;
    for (auto t : types) n += get_constituent_count(t);
    return n;
}

void for_each_type(Type* t, Func<void(Type*)> f) {
    if (t->flags_ & TypeFlagsUnion)
        for (auto u : t->types()) f(u);
    else f(t);
}

bool contains_type(Slice<Type*> types, Type* t) {
    if (len(types) <= 32)
        return Slices::contains(types, t);
    auto [_1, ok] = Slices::binary_search_func(types, t, compare_types);
    return ok;
}

Tup2<Slice<Type*>, bool> insert_type(Slice<Type*> types, Type* t) {
    if (auto [i, ok] = Slices::binary_search_func(types, t, compare_types); !ok)
        return {Slices::insert(types, i, Slice<Type*>(few<Type*>(t))), true};
    return {types, false};
}

int count_types(Type* t) {
    if (t->flags_ & TypeFlagsUnion) return len(t->types());
    else if (t->flags_ & TypeFlagsNever) return 0;
    return 1;
}

bool is_invalid_computed_property_name(Ast::Node* node) {
    return (Ast::is_type_literal_node(node->parent->parent) || Ast::is_class_like(node->parent->parent)
            || Ast::is_interface_declaration(node->parent->parent))
        && Ast::is_binary_expression(node->expression())
        && node->expression()->as_binary_expression()->operator_token->kind == Ast::KindInKeyword
        && !Ast::is_accessor(node->parent);
}

Ast::Node* get_index_node_for_access_expression(Ast::Node* access_node) {
    switch (access_node->kind) {
        case Ast::KindElementAccessExpression: return access_node->as_element_access_expression()->argument_expression;
        case Ast::KindIndexedAccessType: return access_node->as_indexed_access_type_node()->index_type;
        case Ast::KindComputedPropertyName: return access_node->expression();
    }
    return access_node;
}

bool index_type_less_than(Type* index_type, int limit) {
    return every_type(index_type, [&](Type* t) -> bool {
        if (t->flags_ & TypeFlagsStringOrNumberLiteral) {
            if (auto prop_name = get_property_name_from_type(t); JsNum::is_numeric_literal_name(prop_name)) {
                auto index = JsNum::from_string(prop_name);
                return index >= 0 && index < JsNum::Number(limit);
            }
        }
        return false;
    });
}

bool repeats_in_base_constraint_walk(RecursionId identity, TypeId id, Slice<BaseConstraintFrame> stack) {
    for (auto f : stack)
        if (f.identity == identity && id >= f.id) return true;
    return false;
}

bool is_const_enum_object_type(Type* t) {
    return (t->object_flags_ & ObjectFlagsAnonymous) && t->symbol_ && is_const_enum_symbol(t->symbol_);
}

bool is_const_enum_symbol(Ast::Symbol* symbol) {
    return (symbol->flags() & Ast::SymbolFlagsConstEnum) != Ast::SymbolFlags(0);
}

Ternary compare_types_equal(Type* s, Type* t) {
    if (s == t) return TernaryTrue;
    return TernaryFalse;
}

bool has_rest_parameter(Ast::Node* signature) {
    auto last = Core::last_or_nil(signature->parameters());
    return last && is_rest_parameter(last);
}

bool is_rest_parameter(Ast::Node* param) { return param->as_parameter_declaration()->dot_dot_dot_token != nullptr; }

Str get_name_from_index_info(IndexInfo* info) {
    if (info->declaration) return Scanner::declaration_name_to_string(info->declaration->parameters()[0]->name());
    return "x";
}

bool is_export_or_export_expression(Ast::Node* location) {
    return Ast::find_ancestor(location,
                              [&](Ast::Node* n) -> bool {
                                  auto parent = n->parent;
                                  if (parent) {
                                      if (Ast::is_any_export_assignment(parent))
                                          return parent->expression() == n && Ast::is_entity_name_expression(n);
                                      if (Ast::is_export_specifier(parent))
                                          return parent->as_export_specifier()->name() == n
                                              || parent->property_name() == n;
                                  }
                                  return false;
                              })
        != nullptr;
}

INLINE bool should_mark_identifier_alias_referenced(Ast::Node* node) {
    auto parent = node->parent;
    if (parent) {
        if (Ast::is_property_access_expression(parent) && parent->expression() == node) return false;
        if (Ast::is_export_specifier(parent) && parent->is_type_only()) return false;
        if (parent->parent) {
            auto great_grandparent = parent->parent->parent;
            if (great_grandparent && Ast::is_export_declaration(great_grandparent) && great_grandparent->is_type_only())
                return false;
        }
    }
    return true;
}

bool is_part_of_import_equals_module_reference(Ast::Node* location) {
    auto import_equals = Ast::find_ancestor_kind(location, Ast::KindImportEqualsDeclaration);
    if (!import_equals) return false;
    for (auto node = location; node && node != import_equals; node = node->parent)
        if (node == import_equals->as_import_equals_declaration()->module_reference) return true;
    return false;
}

MappedTypeModifiers get_mapped_type_modifiers(Type* t) {
    auto declaration = t->as_mapped_type()->declaration;
    MappedTypeModifiers modifiers{};
    if (declaration->readonly_token) {
        modifiers |= declaration->readonly_token->kind == Ast::KindMinusToken ? MappedTypeModifiersExcludeReadonly
                                                                              : MappedTypeModifiersIncludeReadonly;
    }
    if (declaration->question_token) {
        modifiers |= declaration->question_token->kind == Ast::KindMinusToken ? MappedTypeModifiersExcludeOptional
                                                                              : MappedTypeModifiersIncludeOptional;
    }
    return modifiers;
}

int get_mapped_type_optionality(Type* t) {
    if (auto modifiers = get_mapped_type_modifiers(t); modifiers & MappedTypeModifiersExcludeOptional) return -1;
    else if (modifiers & MappedTypeModifiersIncludeOptional) return 1;
    return 0;
}

INLINE bool is_partial_mapped_type(Type* t) {
    return (t->object_flags_ & ObjectFlagsMapped)
        && (get_mapped_type_modifiers(t) & MappedTypeModifiersIncludeOptional);
}

Str apply_string_mapping(Ast::Symbol* symbol, Str str) {
    switch (intrinsic_type_kinds[symbol->name()]) {
        case IntrinsicTypeKindUppercase: return StringUtil::to_upper_js(str);
        case IntrinsicTypeKindLowercase: return StringUtil::to_lower_js(str);
        case IntrinsicTypeKindCapitalize: {
            auto [_1, size] = StringUtil::decode_js_string_rune(str);
            return StringUtil::to_upper_js(str.to(size)) + str.from(size);
        }
        case IntrinsicTypeKindUncapitalize: {
            auto [_2, size] = StringUtil::decode_js_string_rune(str);
            return StringUtil::to_lower_js(str.to(size)) + str.from(size);
        }
    }
    return str;
}

bool is_spread_argument(Ast::Node* arg) {
    return Ast::is_spread_element(arg)
        || Ast::is_synthetic_expression(arg) && arg->as_synthetic_expression()->is_spread;
}

bool is_zero_big_int(Type* t) { return get_big_int_literal_value(t) == JsNum::PseudoBigInt{}; }

bool is_const_enum_or_const_enum_only_module(Ast::Symbol* s) {
    return is_const_enum_symbol(s) || (s->flags() & Ast::SymbolFlagsConstEnumOnlyModule);
}

}
