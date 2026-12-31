// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
Type* ValueSymbolLinks::get_write_type() { return extra ? +extra->write_type : nullptr; }

Type* ValueSymbolLinks::get_name_type() { return extra ? +extra->name_type : nullptr; }

Type* ValueSymbolLinks::get_containing_type() { return extra ? +extra->containing_type : nullptr; }

ValueSymbolExtra* ValueSymbolLinks::ensure_extra(Checker* c) {
    if (!extra) extra = rarely([=] { return c->value_symbol_extra_arena.create(); });
    return extra;
}

void ValueSymbolLinks::set_write_type(Checker* c, Type* typ) {
    if (typ || extra) ensure_extra(c)->write_type = typ;
}

void ValueSymbolLinks::set_name_type(Checker* c, Type* typ) {
    if (typ || extra) ensure_extra(c)->name_type = typ;
}

void ValueSymbolLinks::set_containing_type(Checker* c, Type* typ) {
    if (typ || extra) ensure_extra(c)->containing_type = typ;
}

Slice<Type*> TypeNodeLinks::get_outer_type_parameters() {
    if (!outer_type_parameters) return nullptr;
    return *outer_type_parameters;
}

void TypeNodeLinks::set_outer_type_parameters(Checker* c, Slice<Type*> types) {
    if (types == nullptr) {
        outer_type_parameters = nullptr;
        return;
    }
    if (!outer_type_parameters) outer_type_parameters = c->outer_type_parameter_list_arena.create();
    *outer_type_parameters = types;
}

Ast::Symbol* TypeAlias::symbol(TypeAlias* a) { return a ? +a->symbol_ : nullptr; }

Slice<Type*> TypeAlias::type_arguments(TypeAlias* a) {
    if (!a) return nullptr;
    return a->type_arguments_;
}

IntrinsicType* Type::as_intrinsic_type() { return cast_type<IntrinsicType>(this, TypeKindIntrinsic); }

LiteralType* Type::as_literal_type() { return cast_type<LiteralType>(this, TypeKindLiteral); }

UniqueESSymbolType* Type::as_unique_es_symbol_type() {
    return cast_type<UniqueESSymbolType>(this, TypeKindUniqueESSymbol);
}

TupleType* Type::as_tuple_type() { return cast_type<TupleType>(this, TypeKindTuple); }

InstantiationExpressionType* Type::as_instantiation_expression_type() {
    return cast_type<InstantiationExpressionType>(this, TypeKindInstantiationExpression);
}

MappedType* Type::as_mapped_type() { return cast_type<MappedType>(this, TypeKindMapped); }

ReverseMappedType* Type::as_reverse_mapped_type() { return cast_type<ReverseMappedType>(this, TypeKindReverseMapped); }

EvolvingArrayType* Type::as_evolving_array_type() { return cast_type<EvolvingArrayType>(this, TypeKindEvolvingArray); }

TypeParameter* Type::as_type_parameter() { return cast_type<TypeParameter>(this, TypeKindTypeParameter); }

UnionType* Type::as_union_type() { return cast_type<UnionType>(this, TypeKindUnion); }

IntersectionType* Type::as_intersection_type() { return cast_type<IntersectionType>(this, TypeKindIntersection); }

IndexType* Type::as_index_type() { return cast_type<IndexType>(this, TypeKindIndex); }

IndexedAccessType* Type::as_indexed_access_type() { return cast_type<IndexedAccessType>(this, TypeKindIndexedAccess); }

TemplateLiteralType* Type::as_template_literal_type() {
    return cast_type<TemplateLiteralType>(this, TypeKindTemplateLiteral);
}

StringMappingType* Type::as_string_mapping_type() { return cast_type<StringMappingType>(this, TypeKindStringMapping); }

SubstitutionType* Type::as_substitution_type() { return cast_type<SubstitutionType>(this, TypeKindSubstitution); }

ConditionalType* Type::as_conditional_type() { return cast_type<ConditionalType>(this, TypeKindConditional); }

ConstrainedType* Type::as_constrained_type() {
    return kind >= TypeKindTypeParameter && kind <= TypeKindIntersection ? static_cast<ConstrainedType*>(this)
                                                                         : nullptr;
}

StructuredType* Type::as_structured_type() {
    EXPECT(kind >= TypeKindObject && kind <= TypeKindIntersection);
    return static_cast<StructuredType*>(this);
}

ObjectType* Type::as_object_type() {
    EXPECT(kind >= TypeKindObject && kind <= TypeKindEvolvingArray);
    return static_cast<ObjectType*>(this);
}

TypeReference* Type::as_type_reference() {
    EXPECT(kind >= TypeKindTypeReference && kind <= TypeKindTuple);
    return static_cast<TypeReference*>(this);
}

InterfaceType* Type::as_interface_type() {
    EXPECT(kind >= TypeKindInterface && kind <= TypeKindTuple);
    return static_cast<InterfaceType*>(this);
}

UnionOrIntersectionType* Type::as_union_or_intersection_type() {
    EXPECT(kind >= TypeKindUnion && kind <= TypeKindIntersection);
    return static_cast<UnionOrIntersectionType*>(this);
}

Slice<Type*> Type::distributed() {
    if (flags_ & TypeFlagsUnion) return as_union_type()->types_;
    else if (flags_ & TypeFlagsNever) return nullptr;
    return slice_of<Type*>(this);
}

INLINE Type* Type::target() { return flags_ & TypeFlagsObject ? as_object_type()->target_.get() : other_target(); }

Type* Type::other_target() {
    if (flags_ & TypeFlagsTypeParameter) return as_type_parameter()->target_;
    else if (flags_ & TypeFlagsIndex) return as_index_type()->target_;
    else if (flags_ & TypeFlagsStringMapping) return as_string_mapping_type()->target_;
    panic(Str("Unhandled case in Type.Target"));
}

INLINE TypeMapper* Type::mapper() {
    return flags_ & TypeFlagsObject ? as_object_type()->mapper_.get() : other_mapper();
}

TypeMapper* Type::other_mapper() {
    if (flags_ & TypeFlagsTypeParameter) return as_type_parameter()->mapper_;
    else if (flags_ & TypeFlagsConditional) return as_conditional_type()->mapper_;
    panic(Str("Unhandled case in Type.Mapper"));
}

Slice<Type*> Type::types() {
    if (flags_ & TypeFlagsUnionOrIntersection) return as_union_or_intersection_type()->types_;
    else if (flags_ & TypeFlagsTemplateLiteral) return as_template_literal_type()->types_;
    panic(Str("Unhandled case in Type.Types"));
}

InterfaceType* Type::target_interface_type() { return as_type_reference()->target_->as_interface_type(); }

TupleType* Type::target_tuple_type() { return as_type_reference()->target_->as_tuple_type(); }

Type* TypeBase::as_type() { return &static_cast<Type&>(*this); }

Ast::Symbol* StructuredType::get_property_at(int index) {
    auto lazy = get_lazy_state();
    if (!lazy) return properties[index];
    if (properties == nullptr)
        rarely([=, this] { properties = make_slice<Ast::Symbol*>(Ast::SymbolMap::len(lazy->layout->members)); });
    if (auto member = properties[index]; member) return member;
    return rarely([=, this] {
        auto symbol = lazy->layout->members->symbol_at(index);
        auto from = lazy->layout->bases[index];
        auto member = from.base < 0 ? checker->instantiate_symbol(symbol, lazy->mapper)
                                    : checker->get_inherited_property(lazy->base_types[from.base], symbol, from.index);
        properties[index] = member;
        return member;
    });
}

MappedSymbolLinks* MappedSymbolLinkStore::get(Checker* c, Ast::Symbol* symbol) {
    auto extra = c->value_symbol_links.get(symbol)->ensure_extra(c);
    if (!extra->mapped) extra->mapped = create<MappedSymbolLinks>();
    return extra->mapped;
}

bool MappedSymbolLinkStore::has(Checker* c, Ast::Symbol* symbol) {
    auto links = c->value_symbol_links.try_get(symbol);
    return links && links->extra && links->extra->mapped;
}

StructuredTypeExtra* StructuredType::ensure_extra() {
    if (!extra) extra = checker->structured_type_extra_arena.create();
    return extra;
}

Slice<Type*> InterfaceType::outer_type_parameters() {
    if (len(all_type_parameters) == 0) return nullptr;
    return Slices::clip(all_type_parameters.to(outer_type_parameter_count));
}

Slice<Type*> InterfaceType::local_type_parameters() {
    if (len(all_type_parameters) == 0) return nullptr;
    return Slices::clip(all_type_parameters.sub(outer_type_parameter_count, len(all_type_parameters) - 1));
}

Slice<Type*> InterfaceType::type_parameters() {
    if (len(all_type_parameters) == 0) return nullptr;
    return Slices::clip(all_type_parameters.to(len(all_type_parameters) - 1));
}

SignatureExtra* Signature::ensure_extra(Checker* c) {
    if (!extra) extra = c->signature_extra_arena.create();
    return extra;
}

void Signature::set_type_parameters(Checker* c, Slice<Type*> types) {
    if (types != nullptr || extra) ensure_extra(c)->type_parameters = types;
}

INLINE void Signature::set_this_parameter(Checker* c, Ast::Symbol* parameter) {
    if (parameter || extra) ensure_extra(c)->this_parameter = parameter;
}

TypePredicate* Signature::get_resolved_type_predicate(Checker* c) {
    if (flags & SignatureFlagsNoTypePredicate) return c->no_type_predicate;
    if (!extra) return nullptr;
    return extra->resolved_type_predicate;
}

void Signature::set_resolved_type_predicate(Checker* c, TypePredicate* predicate) {
    flags &= ~SignatureFlagsNoTypePredicate;
    if (predicate && predicate == c->no_type_predicate) {
        flags |= SignatureFlagsNoTypePredicate;
        predicate = nullptr;
    }
    if (predicate || extra) ensure_extra(c)->resolved_type_predicate = predicate;
}

CompositeSignature* Signature::get_composite() { return extra ? +extra->composite : nullptr; }

void Signature::set_composite(Checker* c, CompositeSignature* composite) {
    if (composite || extra) ensure_extra(c)->composite = composite;
}

Type* Signature::get_isolated_signature_type() { return extra ? +extra->isolated_signature_type : nullptr; }

Slice<Type*> Signature::type_parameters() { return extra ? Slice<Type*>(extra->type_parameters) : nullptr; }

Ast::Symbol* Signature::this_parameter() { return extra ? +extra->this_parameter : nullptr; }

}
