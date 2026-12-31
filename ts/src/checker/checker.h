// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Checker {
struct RecursionId {
    P<const void> value{};
    bool operator==(const RecursionId&) const = default;
    u32 bit() const { return u32(1) << (value.v * 0x9e3779b1u >> 27); }
};

struct StackedType {
    P<Type> t{};
    RecursionId identity{};
    u32 parts = ~u32(0);
    StackedType() = default;
    StackedType(Type* t);
};

struct PropertyFilter {
    Ast::SymbolMap* members{};
    bool usable = false;
};

using MatchedProperties =
    List<Tup2<const char*, Ast::Symbol*>, 16>;
template <class T> struct OrderedSet {
    HashMap<T, Unit> values_by_key{};
    Slice<T> values{};
    bool contains(T value);
    void add(T value);
    bool replace(T old_value, T new_value);
};

struct TemporaryTypeSet : OrderedSet<Type*> {
    Array<Type*, 16> inline_{};
    P<TemporaryTypeSet> next{};
};

struct PropertyCount {
    Str name{};
    i32 count{};
    P<Ast::Symbol> property{};
};

struct FeatureMapEntry {
    Str lib{};
    Slice<Str> props{};
};

struct DiagnosticDetails {
    Diagnostics::Message* message{};
    Slice<Any> args{};
};

struct TypeResolution {
    Any target{};
    TypeSystemPropertyName property_name{};
    bool result{};
};

struct ContextualInfo {
    P<Ast::Node> node{};
    P<Type> t{};
    bool is_cache{};
    bool is_final{};
    bool has_apparent_type{};
    Core::Tristate is_const_context{};
    P<Type> apparent_type{};
    u64 open_work{};
};

struct InferenceContextInfo {
    P<Ast::Node> node{};
    P<InferenceContext> context{};
};

struct EnumLiteralKey {
    P<Ast::Symbol> enum_symbol{};
    Any value{};
    bool operator==(const EnumLiteralKey&) const = default;
    u64 hash() const { return hash_all(enum_symbol, value); }
};

struct EnumRelationKey {
    Ast::SymbolId source_id{};
    Ast::SymbolId target_id{};
    bool operator==(const EnumRelationKey&) const = default;
    u64 hash() const { return hash_all(source_id, target_id); }
};

struct SuggestionKey {
    Ast::SymbolMap* symbols{};
    Str name{};
    Ast::SymbolFlags meaning{};
    bool operator==(const SuggestionKey&) const = default;
    u64 hash() const { return mix_hash(mix_hash(hash_of(symbols), hash_of(name)), u64(meaning)); }
};

struct CachedTypeKey {
    CachedTypeKind kind{};
    TypeId type_id{};
    bool operator==(const CachedTypeKey&) const = default;
    u64 hash() const { return hash_all(kind, type_id); }
};

struct NarrowedTypeKey {
    P<Type> t{};
    P<Type> candidate{};
    bool assume_true{};
    bool check_derived{};
    bool operator==(const NarrowedTypeKey&) const = default;
    u64 hash() const { return hash_all(t, candidate, assume_true, check_derived); }
};

struct CacheHashKey {
    u32 a = 0, b = 0, c = 0;
    CacheHashKey() = default;
    CacheHashKey(const Xxh3::Uint128& k) : a(u32(k.lo)), b(u32(k.lo >> 32)), c(u32(k.hi)) {}
    bool operator==(const CacheHashKey&) const = default;
    u64 hash() const { return u64(b) << 32 | a; }
    bool is_zero();
};

}
template <class V> struct HashMap<Checker::CacheHashKey, V> : FlatMap<Checker::CacheHashKey, V> {
    using FlatMap<Checker::CacheHashKey, V>::FlatMap;
};

template <class V> struct HashMap<Checker::CachedTypeKey, V> : FlatMap<Checker::CachedTypeKey, V> {
    using FlatMap<Checker::CachedTypeKey, V>::FlatMap;
};

namespace Checker {
struct UnionOfUnionKey {
    TypeId id1{};
    TypeId id2{};
    UnionReduction r{};
    CacheHashKey a{};
    bool operator==(const UnionOfUnionKey&) const = default;
    u64 hash() const { return hash_all(id1, id2, r, a); }
};

struct CachedSignatureKey {
    P<Signature> sig{};
    CacheHashKey key{};
    bool operator==(const CachedSignatureKey&) const = default;
    u64 hash() const { return hash_all(sig, key); }
};

struct StringMappingKey {
    P<Ast::Symbol> s{};
    P<Type> t{};
    bool operator==(const StringMappingKey&) const = default;
    u64 hash() const { return hash_all(s, t); }
};

struct AssignmentReducedKey {
    TypeId id1{};
    TypeId id2{};
    bool operator==(const AssignmentReducedKey&) const = default;
    u64 hash() const { return hash_all(id1, id2); }
};

struct DiscriminatedContextualTypeKey {
    Ast::NodeId node_id{};
    TypeId type_id{};
    bool operator==(const DiscriminatedContextualTypeKey&) const = default;
    u64 hash() const { return hash_all(node_id, type_id); }
};

struct InstantiationExpressionKey {
    Ast::NodeId node_id{};
    TypeId type_id{};
    bool operator==(const InstantiationExpressionKey&) const = default;
    u64 hash() const { return hash_all(node_id, type_id); }
};

struct SubstitutionTypeKey {
    TypeId base_id{};
    TypeId constraint_id{};
    bool operator==(const SubstitutionTypeKey&) const = default;
    u64 hash() const { return hash_all(base_id, constraint_id); }
};

struct ReverseMappedTypeKey {
    TypeId source_id{};
    TypeId target_id{};
    TypeId constraint_id{};
    bool operator==(const ReverseMappedTypeKey&) const = default;
    u64 hash() const { return hash_all(source_id, target_id, constraint_id); }
};

struct IterationTypesKey {
    TypeId type_id{};
    IterationUse use{};
    bool operator==(const IterationTypesKey&) const = default;
    u64 hash() const { return hash_all(type_id, use); }
};

struct PropertiesTypesKey {
    TypeId type_id{};
    TypeFlags include{};
    bool include_origin{};
    bool operator==(const PropertiesTypesKey&) const = default;
    u64 hash() const { return hash_all(type_id, include, include_origin); }
};

struct NonExistentPropertyKey {
    P<Ast::Node> prop_node{};
    P<Type> containing_type{};
    bool is_unchecked_js{};
    bool operator==(const NonExistentPropertyKey&) const = default;
    u64 hash() const { return hash_all(prop_node, containing_type, is_unchecked_js); }
};

struct FlowLoopKey {
    P<Ast::FlowNode> flow_node{};
    CacheHashKey ref_key{};
    bool operator==(const FlowLoopKey&) const = default;
    u64 hash() const { return hash_all(flow_node, ref_key); }
};

struct FlowLoopInfo {
    FlowLoopKey key{};
    Slice<Type*> types{};
};

struct TypeMapper {
    TypeMapperKind kind_{};
    Type* map(Type* t);
    SLOW Type* map_with_parts(Type* t);
    SLOW Type* map_other(Type* t);
    TypeMapperKind kind() { return kind_; }
    bool maps_this_only();
};

struct TypeMapperBase : TypeMapper {};
struct CheckerRef {
    static inline Checker* all[256];
    u8 i = 0;
    operator Checker*() const { return all[i]; }
    Checker* operator->() const { return all[i]; }
};

struct alignas(8) InferenceTypeMapper : TypeMapperBase {
    bool fixing{};
    CheckerRef c{};
    P<InferenceContext> n{};
    Type* map(Type* t);
};

struct InferenceContext {
    Arr<InferenceInfo*> inferences{};
    P<Signature> signature{};
    InferenceFlags flags{};
    TypeComparer compare_types{};
    P<TypeMapper> mapper{};
    P<TypeMapper> non_fixing_mapper{};
    P<TypeMapper> return_mapper{};
    P<TypeMapper> outer_return_mapper{};
    Arr<Type*> inferred_type_parameters{};
    P<Slice<IntraExpressionInferenceSite>> intra_expression_inference_sites{};
    Array<InferenceTypeMapper, 2> mapper_storage{};
};

struct InferenceInfo {
    P<Type> type_parameter{};
    Arr<Type*> candidates{};
    Arr<Type*> contra_candidates{};
    P<Type> inferred_type{};
    InferencePriority priority{};
    bool top_level{};
    bool is_fixed{};
    int implied_arity{};
};

struct IntraExpressionInferenceSite {
    P<Ast::Node> node{};
    P<Type> t{};
};

struct IterationTypes {
    P<Type> yield_type{};
    P<Type> return_type{};
    P<Type> next_type{};
    bool has_types();
    Type* get_type(IterationTypeKind type_kind);
};

struct IterationTypesResolver {
    Str iterator_symbol_name{};
    Func<Type*()> get_global_iterator_type{};
    Func<Type*()> get_global_iterable_type{};
    Func<Type*()> get_global_iterable_type_checked{};
    Func<Type*()> get_global_iterable_iterator_type{};
    Func<Type*()> get_global_iterable_iterator_type_checked{};
    Func<Type*()> get_global_iterator_object_type{};
    Func<Type*()> get_global_generator_type{};
    Func<Slice<Type*>()> get_global_builtin_iterator_types{};
    Func<Type*(Type*, Ast::Node*)> resolve_iteration_type{};
    Diagnostics::Message* must_have_a_next_method_diagnostic{};
    Diagnostics::Message* must_be_a_method_diagnostic{};
    Diagnostics::Message* must_have_a_value_diagnostic{};
    IterationTypes get_resolved_iteration_types(Type* yield_type, Type* return_type, Type* next_type);
};

struct WideningContext {
    P<WideningContext> parent{};
    Str property_name{};
    Slice<Type*> siblings{};
    Slice<Ast::Symbol*> resolved_properties{};
    HashMap<Str, WideningContext*> child_contexts{};
    HashMap<Type*, Type*> widened_types{};
    WideningContext* get_child_context(Str property_name);
};

struct VarianceStackEntry {
    P<Ast::Symbol> symbol{};
    Slice<Type*> type_parameters{};
};

struct ResolvingObjectType {
    P<Type> t{};
    P<TypeMapper> mapper{};
    Slice<Type*> base_types{};
    P<Ast::SymbolMap> resolved_members{};
};

struct Signature {
    SignatureId id{};
    SignatureFlags flags{};
    i32 min_argument_count{};
    i32 resolved_min_argument_count{};
    P<Ast::Node> declaration_{};
    Arr<Ast::Symbol*> parameters{};
    P<Type> resolved_return_type{};
    P<Signature> target{};
    P<TypeMapper> mapper{};
    P<SignatureExtra> extra{};
    SignatureExtra* ensure_extra(Checker* c);
    void set_type_parameters(Checker* c, Slice<Type*> types);
    void set_this_parameter(Checker* c, Ast::Symbol* parameter);
    TypePredicate* get_resolved_type_predicate(Checker* c);
    void set_resolved_type_predicate(Checker* c, TypePredicate* predicate);
    CompositeSignature* get_composite();
    void set_composite(Checker* c, CompositeSignature* composite);
    Type* get_isolated_signature_type();
    Slice<Type*> type_parameters();
    Ast::Node* declaration() { return declaration_; }
    Ast::Symbol* this_parameter();
};

struct SignatureExtra {
    Arr<Type*> type_parameters{};
    P<Ast::Symbol> this_parameter{};
    P<TypePredicate> resolved_type_predicate{};
    P<Type> isolated_signature_type{};
    P<CompositeSignature> composite{};
};

struct IndexInfo {
    P<Type> key_type{};
    P<Type> value_type{};
    bool is_readonly{};
    P<Ast::Node> declaration{};
    P<Ast::Symbol> index_symbol{};
    Slice<Ast::Node*> components{};
};

struct Type {
    TypeFlags flags_{};
    ObjectFlags object_flags_{};
    TypeId id{};
    TypeKind kind{};
    bool long_inference{};
    bool kept_inference{};
    CheckerRef checker{};
    P<Ast::Symbol> symbol_{};
    P<TypeAlias> alias{};
    TypeFlags flags() { return flags_; }
    ObjectFlags object_flags() { return object_flags_; }
    IntrinsicType* as_intrinsic_type();
    LiteralType* as_literal_type();
    UniqueESSymbolType* as_unique_es_symbol_type();
    TupleType* as_tuple_type();
    InstantiationExpressionType* as_instantiation_expression_type();
    MappedType* as_mapped_type();
    ReverseMappedType* as_reverse_mapped_type();
    EvolvingArrayType* as_evolving_array_type();
    TypeParameter* as_type_parameter();
    UnionType* as_union_type();
    IntersectionType* as_intersection_type();
    IndexType* as_index_type();
    IndexedAccessType* as_indexed_access_type();
    TemplateLiteralType* as_template_literal_type();
    StringMappingType* as_string_mapping_type();
    SubstitutionType* as_substitution_type();
    ConditionalType* as_conditional_type();
    ConstrainedType* as_constrained_type();
    StructuredType* as_structured_type();
    ObjectType* as_object_type();
    TypeReference* as_type_reference();
    InterfaceType* as_interface_type();
    UnionOrIntersectionType* as_union_or_intersection_type();
    Slice<Type*> distributed();
    Type* target();
    SLOW Type* other_target();
    TypeMapper* mapper();
    SLOW TypeMapper* other_mapper();
    Slice<Type*> types();
    InterfaceType* target_interface_type();
    TupleType* target_tuple_type();
    Ast::Symbol* symbol() { return symbol_; }
};

struct TypeBase : Type {
    Type* as_type();
};

struct LiteralType : TypeBase {
    Any value{};
    P<Type> fresh_type{};
    P<Type> regular_type{};
};

struct ConstrainedType : TypeBase {
    P<Type> resolved_base_constraint{};
};

struct StructuredType : ConstrainedType {
    P<Ast::SymbolMap> members{};
    Arr<Ast::Symbol*> properties{};
    P<StructuredTypeExtra> extra{};
    StructuredType* as_structured_type() { return this; }
    Slice<Signature*> call_signatures();
    Slice<Signature*> construct_signatures();
    Ast::SymbolMap* member_names();
    Ast::Symbol* get_member(Str name);
    Ast::Symbol* get_member_at(int index);
    bool has_member(Str name);
    Ast::SymbolMap* get_members();
    Ast::Symbol* get_property_at(int index);
    Slice<Ast::Symbol*> get_properties();
    bool has_properties();
    LazyState* get_lazy_state();
    Slice<Signature*> get_signatures();
    Slice<IndexInfo*> get_index_infos();
    StructuredTypeExtra* ensure_extra();
};

struct ObjectType : StructuredType {
    P<Type> target_{};
    P<TypeMapper> mapper_{};
    HashMap<CacheHashKey, Type*> instantiations{};
};

struct TypeReference : ObjectType {
    P<Ast::Node> node{};
    Arr<Type*> resolved_type_arguments{};
    P<LazyState> lazy{};
};

struct InterfaceType : TypeReference {
    Arr<Type*> all_type_parameters{};
    int outer_type_parameter_count{};
    P<Type> this_type{};
    bool base_types_resolved{};
    bool declared_members_resolved{};
    P<Type> resolved_base_constructor_type{};
    Arr<Type*> resolved_base_types{};
    P<Ast::SymbolMap> declared_members{};
    Arr<Signature*> declared_call_signatures{};
    Arr<Signature*> declared_construct_signatures{};
    Arr<IndexInfo*> declared_index_infos{};
    Slice<Type*> outer_type_parameters();
    Slice<Type*> local_type_parameters();
    Slice<Type*> type_parameters();
};

struct MappedType : ObjectType {
    P<Ast::MappedTypeNode> declaration{};
    P<Type> type_parameter{};
    P<Type> constraint_type{};
    P<Type> name_type{};
    P<Type> template_type{};
    P<Type> modifiers_type{};
    P<Type> resolved_apparent_type{};
    bool contains_error{};
};

struct UnionOrIntersectionType : StructuredType {
    Arr<Type*> types_{};
    P<Ast::SymbolMap> property_cache{};
    P<Ast::SymbolMap> property_cache_without_function_property_augment{};
    Arr<Ast::Symbol*> resolved_properties{};
};

struct UnionType : UnionOrIntersectionType {
    P<Type> resolved_reduced_type{};
    P<Type> regular_type{};
    P<Type> origin{};
    Str key_property_name{};
    HashMap<Type*, Type*> constituent_map{};
};

struct IntersectionType : UnionOrIntersectionType {
    P<Type> resolved_apparent_type{};
    P<Type> unique_literal_filled_instantiation{};
};

struct TypeParameter : ConstrainedType {
    P<Type> constraint{};
    P<Type> target_{};
    P<TypeMapper> mapper_{};
    bool is_this_type{};
    bool is_distributed{};
    P<Type> resolved_default_type{};
    P<Type> distributed_type{};
};

struct IndexedAccessType : ConstrainedType {
    P<Type> object_type{};
    P<Type> index_type{};
    AccessFlags access_flags{};
    P<Type> resolved_constraint{};
};

struct ConditionalType : ConstrainedType {
    P<ConditionalRoot> root{};
    P<Type> check_type{};
    P<Type> extends_type{};
    P<Type> resolved_true_type{};
    P<Type> resolved_false_type{};
    P<Type> resolved_inferred_true_type{};
    P<Type> resolved_default_constraint{};
    P<Type> resolved_constraint_of_distributive{};
    P<TypeMapper> mapper_{};
    P<TypeMapper> combined_mapper{};
};

struct MappedSymbolLinks;

struct ValueSymbolExtra {
    P<MappedSymbolLinks> mapped{};
    P<Type> write_type{};
    P<Type> name_type{};
    P<Type> containing_type{};
};

struct StructuredTypeExtra {
    Arr<Signature*> signatures{};
    int call_signature_count{};
    Arr<IndexInfo*> index_infos{};
    P<Type> object_type_without_abstract_construct_signatures{};
};

struct LazyState {
    P<MemberLayout> layout{};
    P<TypeMapper> mapper{};
    Arr<Type*> base_types{};
    bool properties_resolved{};
};

struct BaseMember {
    i32 base{};
    i32 index{};
};

struct MemberLayout {
    u32 id{};
    P<Ast::SymbolMap> members{};
    Arr<BaseMember> bases{};
    Arr<Ast::Symbol*> layout_properties{};
};

struct MappedSymbolLinkStore {
    MappedSymbolLinks* get(Checker* c, Ast::Symbol* symbol);
    bool has(Checker* c, Ast::Symbol* symbol);
};

template <class V> struct SymbolLinkStore {
    using R = Stored<V>*;
    Ast::SymbolIdGenerator gen{};
    Core::LinkStore<u64, V> links{};
    Core::PagedLinkStore<V> pages{};
    R get(Ast::Symbol* symbol);
    COLD R first(Ast::Symbol* symbol);
    R known(Ast::Symbol* symbol);
    bool has(Ast::Symbol* symbol);
    R try_get(Ast::Symbol* symbol);
};

struct NodeLinks {
    NodeCheckFlags flags{};
    Core::Tristate declaration_requires_scope_change{};
    bool has_reported_statement_in_ambient_context{};
};

template <class V> struct NodeLinkStore {
    using R = Stored<V>*;
    Ast::NodeIdGenerator gen{};
    Core::LinkStore<u64, V> links{};
    Core::PagedLinkStore<V> pages{};
    R get(Ast::Node* node);
    COLD R first(Ast::Node* node);
    bool has(Ast::Node* node);
    R try_get(Ast::Node* node);
};

struct SignatureLinks {
    P<Signature> resolved_signature{};
    P<Signature> effects_signature{};
    P<Signature> decorator_signature{};
};

struct SymbolNodeLinks {
    P<Ast::Symbol> resolved_symbol{};
};

struct TypeNodeLinks {
    P<Type> resolved_type{};
    Slice<Type*>* outer_type_parameters{};
    Slice<Type*> get_outer_type_parameters();
    void set_outer_type_parameters(Checker* c, Slice<Type*> types);
};

struct EnumMemberLinks {
    Evaluator::Result value{};
};

struct AssertionLinks {
    P<Type> expr_type{};
};

struct ArrayLiteralLinks {
    bool indices_computed{};
    int first_spread_index{};
    int last_spread_index{};
};

struct SwitchStatementLinks {
    ExhaustiveState exhaustive_state{};
    bool switch_types_computed{};
    bool witnesses_computed{};
    Slice<Type*> switch_types{};
    Slice<Str> witnesses{};
};

struct JsxElementLinks {
    JsxFlags jsx_flags{};
    P<Type> resolved_jsx_element_attributes_type{};
    P<Ast::Symbol> jsx_namespace{};
    P<Ast::Symbol> jsx_implicit_import_container{};
    P<Ast::Node> first_jsx_tag_in_file{};
};

struct ComputedNameNodeLinks {
    Core::Tristate has_name{};
    Str name{};
};

struct ValueSymbolLinks {
    P<Type> resolved_type{};
    P<Ast::Symbol> target{};
    P<TypeMapper> mapper{};
    P<ValueSymbolExtra> extra{};
    ValueSymbolExtra* ensure_extra(Checker* c);
    Type* get_write_type();
    Type* get_name_type();
    Type* get_containing_type();
    void set_write_type(Checker* c, Type* typ);
    void set_name_type(Checker* c, Type* typ);
    void set_containing_type(Checker* c, Type* typ);
};

struct OwnSymbol : Ast::Symbol {
    ValueSymbolLinks links{};
};

struct OwnSymbolWithData : OwnSymbol {
    Ast::SymbolData own{};
};

struct MappedSymbolLinks {
    P<Type> key_type{};
    P<Ast::Symbol> synthetic_origin{};
};

struct DeferredSymbolLinks {
    P<Type> parent{};
    Arr<Type*> constituents{};
    Arr<Type*> write_constituents{};
};

struct AliasSymbolLinks {
    P<Ast::Symbol> immediate_target{};
    P<Ast::Symbol> alias_target{};
    bool referenced{};
    P<Ast::Node> type_only_declaration{};
};

struct ModuleSymbolLinks {
    P<Ast::SymbolMap> resolved_exports{};
    HashMap<Str, Ast::Node*> type_only_export_star_map{};
    bool exports_checked{};
};

struct LateBoundLinks {
    P<Ast::Symbol> late_symbol{};
};

struct ExportTypeLinks {
    P<Ast::Symbol> target{};
    P<Ast::Node> originating_import{};
};

struct TypeAliasLinks {
    P<Type> declared_type{};
    Slice<Type*> type_parameters{};
    HashMap<CacheHashKey, Type*> instantiations{};
};

struct DeclaredTypeLinks {
    P<Type> declared_type{};
    bool interface_checked{};
    bool index_signatures_checked{};
    bool type_parameters_checked{};
    bool enum_checked{};
};

struct VarianceLinks {
    Slice<VarianceFlags> variances{};
};

struct ReverseMappedSymbolLinks {
    P<Type> property_type{};
    P<Type> mapped_type{};
    P<Type> constraint_type{};
};

struct MarkedAssignmentSymbolLinks {
    i32 last_assignment_pos{};
    bool has_definite_assignment{};
};

struct ContainingSymbolLinks {
    HashMap<Ast::NodeId, Slice<Ast::Symbol*>> extended_containers_by_file{};
    Slice<Ast::Symbol*>* extended_containers{};
    HashMap<AccessibleChainCacheKey, Slice<Ast::Symbol*>> accessible_chain_cache{};
};

struct SourceFileLinks {
    bool type_checked{};
    bool unused_checked{};
    P<Ast::Symbol> external_helpers_module{};
    ExternalEmitHelpers requested_external_emit_helpers{};
    Collections::OrderedSet<Ast::Node*> deferred_nodes{};
    Slice<Ast::Node*> identifier_check_nodes{};
    Str local_jsx_namespace{};
    Str local_jsx_fragment_namespace{};
    P<Ast::Node> local_jsx_factory{};
    P<Ast::Node> local_jsx_fragment_factory{};
    P<Type> jsx_fragment_type{};
};

struct DeclarationLinks {
    Core::Tristate is_visible{};
};

struct DeclarationFileLinks {
    bool aliases_marked{};
};

struct EmitResolverLinks {
    Core::LinkStore<Ast::Node*, DeclarationLinks> declaration_links{};
    Core::LinkStore<Ast::Node*, DeclarationFileLinks> declaration_file_links{};
};

using EvaluationWork =
    Array<u32, 10>;
struct Evaluation {
    P<Type> result{};
    EvaluationWork work{};
    u32 replacements{};
    bool repeats{};
};

enum InferenceAction : u8 {
    InferenceActionAliasArguments,
    InferenceActionReferenceArguments,
    InferenceActionConditionalType,
    InferenceActionMappedTypes,
    InferenceActionObjectTypes,
};

struct InferenceCall {
    P<Type> source{}, target{};
    InferencePriority priority{};
    InferenceAction action{};
    bool contravariant{}, bivariant{};
};

enum class Reduces { No, Maybe, Yes };
struct Unfinished {
    Checker* c;
    Unfinished(Checker* c);
    ~Unfinished();
};

bool is_generic_tuple_type(Type* t);

struct SharedFile {
    struct Task {
        Ast::Node* node;
        bool is_deferred;
    };
    static inline std::atomic<int> idle{0};
    Ast::SourceFile* file{};
    std::atomic<bool> is_done{false}, had_help{false};
    std::atomic<int> task_count{0};
    Sync_::Mutex mu{};
    Slice<Task> tasks{}, taken{};
    Slice<Ast::Diagnostic*> found{}, found_globally{};
    Slice<Ast::Diagnostic*> sure{};
    bool left_out{};
    Slice<Ast::Node*> identifier_check_nodes{}, renamed_binding_elements{};
    void offer(Slice<Task> more);
    Task take(bool is_helper);
};

struct InheritanceInfo {
    P<Ast::Symbol> prop{};
    P<Type> containing_type{};
};

struct ConstructorAccessibilityError {
    Ast::ModifierFlags kind{};
    P<Type> declaring_class{};
};

struct CallState {
    P<Ast::Node> node{};
    Slice<Ast::Node*> type_arguments{};
    Slice<Ast::Node*> args{};
    Slice<Signature*> candidates{};
    CheckMode arg_check_mode{};
    bool is_single_non_generic_candidate{};
    bool signature_help_trailing_comma{};
    bool recursive_resolution{};
    Slice<Signature*> candidates_for_argument_error{};
    P<Signature> candidate_for_argument_arity_error{};
    P<Signature> candidate_for_type_argument_error{};
};

struct ExportCollision {
    Str specifier_text{};
    Slice<Ast::Node*> exports_with_duplicate{};
};

struct KeyBuilder {
    u64 a = 0x2d358dccaa6c78a5ull, b = 0x8bb84b93962eacc9ull;
    INLINE void write(u64 v) {
        a = mix64(a ^ v, 0xa0761d6478bd642full);
        b = mix64(b ^ (v << 32 | v >> 32), 0xe7037ed1a0b428dbull);
    }
    INLINE CacheHashKey hash() {
        return CacheHashKey(
            Xxh3::Uint128{.hi = mix64(a, b ^ 0x589965cc75374cc3ull) | 1, .lo = mix64(b, a ^ 0x1d8e4e27c47d124full)});
    }
    INLINE void write_byte(u8 c) {
        write(u64(1) << 63 | c);
    }
    void write_string(Str s) {
        write(u64(s.n) << 32);
        int i = 0;
        for (; i + 8 <= s.n; i += 8) write(load64(s.p + i));
        if (i < s.n) {
            u64 v = 0;
            memcpy(&v, s.p + i, usize(s.n - i));
            write(v);
        }
    }
    INLINE void write_uint32(u32 v) { write(v); }
    INLINE void write_int(int v) { write(u64(v)); }
    void write_symbol(Ast::Symbol* s) { write(u64(Ast::get_symbol_id(s))); }
    INLINE void write_type(Type* t) { write(u64(t->id)); }
    void write_types(Slice<Type*> types) {
        write(u64(types.n) << 32 | (types.n ? types[0]->id : 0));
        int i = 1;
        for (; i + 1 < types.n; i += 2) write(u64(types[i]->id) << 32 | u64(types[i + 1]->id));
        if (i < types.n) write(u64(types[i]->id));
    }
    void write_alias(TypeAlias* alias);
    void write_generic_type_references(Type* source, Type* target);
    void write_node_id(Ast::NodeId id) { write(u64(id)); }
    void write_node(Ast::Node* node) {
        if (node) write_node_id(Ast::get_node_id(node));
    }
};

struct BaseConstraintFrame {
    RecursionId identity{};
    TypeId id{};
};

struct FlowType {
    P<Type> t{};
    bool incomplete{};
    bool is_nil() { return t == nullptr; }
};

struct SharedFlow {
    P<Ast::FlowNode> flow{};
    FlowType flow_type{};
};

struct FlowState {
    P<Ast::Node> reference{};
    u64 root = ~u64(0), names = ~u64(0);
    P<Type> declared_type{};
    P<Type> initial_type{};
    P<Ast::Node> flow_container{};
    CacheHashKey ref_key{};
    int depth{};
    int shared_flow_start{};
    Slice<Ast::FlowReduceLabelData*> reduce_labels{};
    P<FlowState> next{};
};

template <class V> struct ClearableMap {
    Slice<ClearableMapEntry<V>> entries{};
    u32 generation{};
    int count{};
    u8 shift{};
    int slot(CacheHashKey key);
    Tup2<V, bool> get(CacheHashKey key);
    void set(CacheHashKey key, V value);
    COLD void grow();
    void clear_();
};

struct InferenceState {
    Slice<InferenceInfo*> inferences{};
    P<Type> original_source{};
    P<Type> original_target{};
    InferencePriority priority{};
    InferencePriority inference_priority{};
    bool contravariant{};
    bool bivariant{};
    ExpandingFlags expanding_flags{};
    P<Type> propagation_type{};
    ClearableMap<InferencePriority> visited{};
    Slice<StackedType> source_stack{};
    Slice<StackedType> target_stack{};
    Slice<InferenceCall> calls{};
    u64 work_of_calls{};
    P<InferenceState> next{};
};

struct CompositeSymbolIdentity {
    bool is_constructor_node{};
    Ast::SymbolId symbol_id{};
    Ast::NodeId node_id{};
    bool operator==(const CompositeSymbolIdentity&) const = default;
    u64 hash() const { return hash_all(is_constructor_node, symbol_id, node_id); }
};

struct TrackedSymbolArgs {
    P<Ast::Symbol> symbol{};
    P<Ast::Node> enclosing_declaration{};
    Ast::SymbolFlags meaning{};
};

struct SerializedTypeEntry {
    P<Ast::Node> node{};
    bool truncating{};
    int added_length{};
    Slice<TrackedSymbolArgs*> tracked_symbols{};
};

struct CompositeTypeCacheIdentity {
    TypeId type_id{};
    Nodebuilder::Flags flags{};
    Nodebuilder::InternalFlags internal_flags{};
    CacheHashKey infer_type_parameters{};
    bool operator==(const CompositeTypeCacheIdentity&) const = default;
    u64 hash() const { return hash_all(type_id, flags, internal_flags, infer_type_parameters); }
};

struct NodeBuilderLinks {
    HashMap<CompositeTypeCacheIdentity, SerializedTypeEntry*> serialized_types{};
    P<Str> fake_scope_for_signature_declaration{};
};

struct ModuleSpecifierResult {
    TsPath::ModuleSpecifier specifier{};
    P<Type> import_attributes_type{};
};

struct NodeBuilderSymbolLinks {
    Module::ModeAwareCache<ModuleSpecifierResult> specifier_cache{};
};

struct NodeBuilderContext {
    P<Compiler::Program> host{};
    P<Nodebuilder::SymbolTracker> tracker{};
    int approximate_length{};
    bool encountered_error{};
    bool truncating{};
    bool reported_diagnostic{};
    Nodebuilder::Flags flags{};
    Nodebuilder::InternalFlags internal_flags{};
    P<Ast::Node> enclosing_declaration{};
    P<Ast::SourceFile> enclosing_file{};
    Slice<Type*> infer_type_parameters{};
    Collections::Set<TypeId> visited_types{};
    HashMap<CompositeSymbolIdentity, int> symbol_depth{};
    Slice<TrackedSymbolArgs*> tracked_symbols{};
    P<TypeMapper> mapper{};
    Slice<Ast::Symbol*> reverse_mapped_stack{};
    HashMap<Ast::SymbolId, Type*> enclosing_symbol_types{};
    bool suppress_report_inference_fallback{};
    HashMap<Ast::SymbolId, Ast::Symbol*> remapped_symbol_references{};
    Collections::CopyOnWriteMap<TypeId, Ast::Identifier*> type_parameter_names{};
    Collections::CopyOnWriteSet<Str> type_parameter_names_by_text{};
    Collections::CopyOnWriteMap<Str, int> type_parameter_names_by_text_next_name_count{};
    Collections::CopyOnWriteSet<Ast::SymbolId> type_parameter_symbol_list{};
};

struct NodeBuilderImpl {
    P<Ast::NodeFactory> f{};
    P<Checker> ch{};
    P<Printer::EmitContext> e{};
    P<PseudoChecker::PseudoChecker> pc{};
    Core::LinkStore<Ast::Node*, NodeBuilderLinks> links{};
    Core::LinkStore<Ast::Symbol*, NodeBuilderSymbolLinks> symbol_links{};
    P<NodeBuilderContext> ctx{};
    P<Ast::NodeVisitor> clone_binding_name_visitor{};
    Func<void()> save_restore_flags();
    bool check_truncation_length();
    Ast::Node* append_reference_to_type(Ast::Node* root, Ast::Node* ref);
    Ast::Node* create_elided_information_placeholder();
    Ast::Node* create_elided_types(int count);
    Ast::NodeList* map_to_type_nodes(Slice<Type*> list, bool is_bare_list);
    Ast::Node* serialize_type_name(Ast::Node* node, bool is_type_of, Ast::NodeList* type_arguments);
    bool type_node_is_equivalent_to_type(Ast::Node* annotated_declaration, Type* t, Type* type_from_type_node);
    bool can_reuse_existing_js_type_node(Ast::Node* existing, Type* t);
    Ast::Symbol* try_get_resolved_symbol_from_type_node(Ast::Node* node);
    bool existing_type_node_is_not_reference_or_is_reference_with_compatible_type_argument_count(Ast::Node* existing,
                                                                                                 Type* t);
    Ast::Node* try_reuse_existing_non_parameter_type_node(Ast::Node* existing, Type* t, Ast::Node* host,
                                                          Type* annotation_type);
    Type* get_resolved_type_without_abstract_construct_signatures(StructuredType* t);
    Ast::Node* create_entity_name_from_symbol_chain(Slice<Ast::Symbol*> chain, int index);
    Ast::Node* symbol_to_entity_name_node(Ast::Symbol* symbol);
    Ast::Node* symbol_to_type_node(Ast::Symbol* symbol, Ast::SymbolFlags mask, Ast::NodeList* type_arguments);
    Ast::Node* create_access_from_symbol_chain(Slice<Ast::Symbol*> chain, int index, int stopper,
                                               Ast::NodeList* override_type_arguments);
    Ast::Node* symbol_to_expression(Ast::Symbol* symbol, Ast::SymbolFlags mask);
    Ast::Node* symbol_to_expression_worker(Ast::Symbol* symbol, Ast::SymbolFlags mask);
    Ast::Node* create_expression_from_symbol_chain(Slice<Ast::Symbol*> chain, int index);
    Str get_name_of_symbol_from_name_type(Ast::Symbol* symbol);
    Str get_name_of_symbol_as_written(Ast::Symbol* symbol);
    Slice<Type*> get_type_parameters_of_class_or_interface(Ast::Symbol* symbol);
    Ast::NodeList* lookup_type_parameter_nodes(Slice<Ast::Symbol*> chain, int index);
    Slice<Ast::Symbol*> lookup_symbol_chain(Ast::Symbol* symbol, Ast::SymbolFlags meaning, bool yield_module_symbol);
    Slice<Ast::Symbol*> lookup_symbol_chain_worker(Ast::Symbol* symbol, Ast::SymbolFlags meaning,
                                                   bool yield_module_symbol);
    Slice<Ast::Symbol*> get_symbol_chain(Ast::Symbol* symbol, Ast::SymbolFlags meaning, bool end_of_chain,
                                         bool yield_module_symbol);
    int sort_by_best_name(SortedSymbolNamePair a, SortedSymbolNamePair b);
    ModuleSpecifierResult get_specifier_for_module_symbol(Ast::Symbol* symbol, Core::ModuleKind override_import_mode);
    ModuleSpecifierResult module_specifier_result_for_symbol(ModuleSpecifierResult result, Type* import_attributes_type,
                                                             Ast::Symbol* symbol);
    bool module_specifier_resolves_to_symbol(TsPath::ModuleSpecifier specifier, Type* import_attributes_type,
                                             Ast::Symbol* symbol);
    Ast::Node* create_import_attributes_for_module_specifier(ModuleSpecifierResult result,
                                                             Core::ModuleKind import_mode_override);
    Ast::Node* type_parameter_to_declaration_with_constraint(Type* type_parameter, Ast::Node* constraint_node);
    Ast::Node* set_text_range(Ast::Node* node, Ast::Node* location);
    bool type_parameter_shadows_other_type_parameter_in_scope(Str name, Type* type_parameter);
    Ast::Identifier* type_parameter_to_name(Type* type_parameter);
    bool is_mapped_type_homomorphic(Type* mapped);
    bool is_homomorphic_mapped_type_with_non_homomorphic_instantiation(MappedType* mapped);
    Ast::Node* create_mapped_type_node_from_type(Type* t);
    Ast::Node* type_predicate_to_type_predicate_node(TypePredicate* predicate);
    Ast::Node* type_to_type_node_helper_with_possible_reusable_type_node(Type* t, Ast::Node* type_node);
    Ast::Node* type_parameter_to_declaration(Type* parameter);
    Slice<Ast::Node*> type_parameters_to_type_parameter_declarations(Ast::Symbol* symbol);
    Ast::Node* symbol_to_parameter_declaration(Ast::Symbol* parameter_symbol);
    Ast::Node* parameter_to_parameter_declaration_name(Ast::Symbol* parameter_symbol, Ast::Node* parameter_declaration);
    Ast::Node* clone_binding_name(Ast::Node* node);
    Ast::Node* serialize_type_for_expression(Ast::Node* expr);
    Ast::Node* serialize_inferred_return_type_for_signature(Signature* signature, Type* return_type);
    Ast::Node* signature_to_signature_declaration_helper(Signature* signature, Ast::Kind kind,
                                                         SignatureToSignatureDeclarationOptions* options);
    Ast::Node* try_get_this_parameter_declaration(Signature* signature);
    Ast::Node* serialize_return_type_for_signature(Signature* signature, bool try_reuse);
    bool is_trivially_serializable_computed_name(Ast::Node* e);
    Slice<Ast::Node*> index_info_to_object_computed_names_or_signature_declaration(IndexInfo* index_info,
                                                                                   Ast::Node* type_node);
    Ast::Node* index_info_to_index_signature_declaration_helper(IndexInfo* index_info, Ast::Node* type_node);
    Ast::Node* serialize_type_for_declaration(Ast::Node* declaration, Type* t, Ast::Symbol* symbol, bool try_reuse);
    Ast::Node* type_to_type_node_without_reports(Type* t);
    bool should_use_placeholder_for_property(Ast::Symbol* property_symbol);
    void track_computed_name(Ast::Node* access_expression, Ast::Node* enclosing_declaration);
    Ast::Node* create_property_name_node_for_identifier_or_literal(Str name, bool single_quote, bool string_named,
                                                                   bool is_method, Ast::Symbol* symbol);
    bool is_string_named(Ast::Node* d);
    bool is_single_quoted_string_named(Ast::Node* d);
    Ast::Node* get_property_name_node_for_symbol(Ast::Symbol* symbol, Ast::Node* enclosing_declaration);
    Ast::Node* get_property_name_node_for_symbol_from_name_type(Ast::Symbol* symbol, Ast::Node* enclosing_declaration,
                                                                bool single_quote, bool string_named, bool is_method);
    Slice<Ast::Node*> add_property_to_element_list(Ast::Symbol* property_symbol, Slice<Ast::Node*> type_elements);
    Ast::NodeList* create_type_nodes_from_resolved_type(StructuredType* resolved_type);
    Ast::Node* create_type_node_from_object_type(Type* t);
    Tup2<bool, Ast::Symbol*> should_write_type_of_function_symbol(Ast::Symbol* symbol, TypeId type_id);
    Ast::Node* create_anonymous_type_node(Type* t);
    Tup2<bool, Ast::Symbol*> should_emit_type_of_symbol(Ast::SymbolFlags is_instance_type, Ast::Symbol* symbol,
                                                        TypeId type_id);
    Type* get_type_from_type_node(Ast::Node* node, bool no_mapped_types);
    Ast::Node* type_to_type_node_or_circularity_elision(Type* t);
    Ast::Node* conditional_type_to_type_node(Type* _t);
    Ast::Symbol* get_parent_symbol_of_type_parameter(TypeParameter* type_parameter);
    Ast::Node* array_or_tuple_type_to_node(Type* t);
    Ast::Node* type_reference_to_type_node(Type* t);
    Ast::Node* visit_and_transform_type(Type* t, Func<Ast::Node*(NodeBuilderImpl*, Type*)> transform);
    Ast::Node* type_to_type_node(Type* t);
    Ast::Node* new_string_literal(Str text);
    Ast::Node* new_string_literal_ex(Str text, bool is_single_quote);
    void set_display_type_arguments_if_any(Ast::Node* node, Ast::NodeList* type_arguments);
    Ast::NodeList* reference_type_arguments(Ast::Node* name, Ast::NodeList* type_arguments);
    Ast::NodeList* lookup_instantiated_type_argument_nodes(Slice<Ast::Symbol*> chain, int index);
    Ast::NodeList* lookup_expression_chain_type_argument_nodes(Slice<Ast::Symbol*> chain, int index);
    bool should_write_type_parameters_in_qualified_name(Slice<Ast::Symbol*> chain, int index);
    Func<void()> add_symbol_type_to_context(Ast::Symbol* symbol, Type* t);
    Tup2<Slice<Ast::Symbol*>, Func<void()>> enter_signature_scope(Signature* signature);
    Func<void()> enter_new_scope(Ast::Node* declaration, Slice<Ast::Symbol*> expanded_params,
                                 Slice<Type*> type_parameters, Slice<Ast::Symbol*> original_parameters,
                                 TypeMapper* mapper);
    Ast::Node* reuse_node(Ast::Node* node);
    Ast::Node* reuse_name(Ast::Node* node, bool is_method);
    Ast::Node* reuse_type_node(Ast::Node* node);
    RecoveryBoundary* create_recovery_boundary();
    bool finalize_boundary(RecoveryBoundary* bound);
    Ast::Node* try_reuse_existing_node_helper(Ast::Node* existing);
    Str get_module_specifier_override(Ast::Node* parent, Ast::Node* lit);
    Ast::Node* rewrite_module_specifier(Ast::Node* parent, Ast::Node* lit);
    Ast::Node* get_enclosing_declaration_ignoring_fake_scope();
    Ast::Node* pseudo_type_to_node_with_checker_fallback(PseudoChecker::PseudoType* t, Type* checker_type);
    Ast::Node* pseudo_type_to_node(PseudoChecker::PseudoType* t);
    Ast::NodeList* pseudo_type_parameters_to_node_list(Slice<Ast::TypeParameterDeclaration*> params);
    Ast::NodeList* pseudo_parameters_to_node_list(Slice<PseudoChecker::PseudoParameter*> params);
    Ast::Node* pseudo_parameter_to_node(PseudoChecker::PseudoParameter* p);
    bool pseudo_type_equivalent_to_type(PseudoChecker::PseudoType* t, Type* type_, bool is_optional_annotated,
                                        bool report_errors);
    bool pseudo_parameters_equivalent_to_parameters(Slice<PseudoChecker::PseudoParameter*> params,
                                                    Signature* target_sig, bool report_errors,
                                                    Ast::Node* non_param_error_location);
    bool pseudo_return_type_matches_predicate(PseudoChecker::PseudoType* rt, TypePredicate* predicate);
    Type* pseudo_type_to_type(PseudoChecker::PseudoType* t);
};

struct SortedSymbolNamePair {
    P<Ast::Symbol> sym{};
    Str name{};
};

struct SignatureToSignatureDeclarationOptions {
    Slice<Ast::Node*> modifiers{};
    P<Ast::Node> name{};
    P<Ast::Node> question_token{};
};

struct JsxElaborationElement {
    P<Ast::Node> error_node{};
    P<Ast::Node> inner_expression{};
    P<Type> name_type{};
    Func<Ast::Diagnostic*(Ast::Node*)> create_diagnostic{};
};

struct NodeBuilder {
    Slice<NodeBuilderContext*> ctx_stack{};
    P<NodeBuilderImpl> impl{};
    void enter_context(Ast::Node* enclosing_declaration, Nodebuilder::Flags flags,
                       Nodebuilder::InternalFlags internal_flags, Nodebuilder::SymbolTracker* tracker);
    bool exit_context();
    template <class F>
    auto build(Ast::Node* enclosing_declaration, Nodebuilder::Flags flags, Nodebuilder::InternalFlags internal_flags,
               Nodebuilder::SymbolTracker* tracker, const F& write) {
        enter_context(enclosing_declaration, flags, internal_flags, tracker);
        auto result = write(+impl);
        return exit_context() ? result : nullptr;
    }
    Str text(Ast::Node* node, Ast::Node* enclosing_declaration);
};

template <class V> struct ClearableMapEntry {
    CacheHashKey key{};
    V value{};
    u32 generation{};
};

struct LocalsRecord {
    Str name{};
    P<Ast::Symbol> old_symbol{};
};

struct OriginalRecoveryScopeState {
    int tracked_symbols_top{};
    int unreported_errors_top{};
    bool had_error{};
};

struct SimpleTypeMapper : TypeMapperBase {
    P<Type> source{};
    P<Type> target{};
    Type* map(Type* t);
    bool maps_this_only();
};

struct ArrayTypeMapper : TypeMapperBase {
    Arr<Type*> sources{};
    Arr<Type*> targets{};
    Type* map(Type* t);
    bool maps_this_only();
};

struct ArrayToSingleTypeMapper : TypeMapperBase {
    Arr<Type*> sources{};
    P<Type> target{};
    Type* map(Type* t);
    bool maps_this_only();
};

struct DeferredTypeMapper : TypeMapperBase {
    Arr<Type*> sources{};
    Arr<Func<Type*()>> targets{};
    Type* map(Type* t);
    bool maps_this_only();
};

struct FunctionTypeMapper : TypeMapperBase {
    Func<Type*(Type*)> fn{};
    Type* map(Type* t);
};

struct MergedTypeMapper : TypeMapperBase {
    P<TypeMapper> m1{};
    P<TypeMapper> m2{};
    Type* map(Type* t);
};

struct CompositeTypeMapper : TypeMapperBase {
    P<Checker> c{};
    P<TypeMapper> m1{};
    P<TypeMapper> m2{};
    Type* map(Type* t);
};

struct Relation {
    u64* slots{};
    u32 mask = 0, live = 0;
    u32 skipped = 0;
    u64* find(u64 key);
    RelationComparisonResult get(CacheHashKey key);
    void set(CacheHashKey key, RelationComparisonResult result);
    COLD void grow();
    int size();
};

struct ErrorState {
    P<ErrorChain> error_chain{};
    Slice<Ast::Diagnostic*> related_info{};
};

struct ErrorChain {
    P<ErrorChain> next{};
    Diagnostics::Message* message{};
    Slice<Any> args{};
};

struct ExternalModuleContainerIndex {
    bool complete{};
    HashMap<Ast::Symbol*, Slice<Ast::Symbol*>> containers_by_target{};
    HashMap<Ast::Symbol*, int> module_order{};
    void add(Ast::Symbol* target, Ast::Symbol* container);
};

struct AccessibleSymbolChainContext {
    P<Ast::Symbol> symbol{};
    P<Ast::Node> enclosing_declaration{};
    Ast::SymbolFlags meaning{};
    HashMap<Ast::SymbolId, HashMap<SymbolTableID, Unit>> visited_symbol_tables_map{};
};

struct SymbolTrackerImpl : Nodebuilder::SymbolTracker {
    P<NodeBuilderContext> context{};
    P<Nodebuilder::SymbolTracker> inner{};
    bool disable_track_symbol{};
    bool track_symbol(Ast::Symbol* symbol, Ast::Node* enclosing_declaration, Ast::SymbolFlags meaning);
    void report(Nodebuilder::Problem problem, Str name, Str symbol_name);
    void report_inference_fallback(Ast::Node* node);
};

struct AccessibleChainCacheKey {
    P<Ast::Node> location{};
    Ast::SymbolFlags meaning{};
    bool operator==(const AccessibleChainCacheKey&) const = default;
    u64 hash() const { return hash_all(location, meaning); }
};

struct TypeAlias {
    P<Ast::Symbol> symbol_{};
    Arr<Type*> type_arguments_{};
    Ast::Node* to_type_reference_node(NodeBuilderImpl* b);
    static Ast::Symbol* symbol(TypeAlias*);
    static Slice<Type*> type_arguments(TypeAlias*);
};

inline void KeyBuilder::write_alias(TypeAlias* alias) {
    write(alias != nullptr);
    if (alias) {
        write_symbol(alias->symbol_);
        write_types(alias->type_arguments_);
    }
}

struct IntrinsicType : TypeBase {
    Str intrinsic_name{};
};

struct UniqueESSymbolType : TypeBase {
    Str name{};
};

struct TupleElementInfo {
    ElementFlags flags{};
    P<Ast::Node> labeled_declaration{};
    bool operator==(const TupleElementInfo&) const = default;
    u64 hash() const { return hash_all(flags, labeled_declaration); }
};

struct TupleType : InterfaceType {
    Arr<TupleElementInfo> element_infos{};
    int min_length{};
    int fixed_length{};
    ElementFlags combined_flags{};
    bool readonly{};
};

struct InstantiationExpressionType : ObjectType {
    P<Ast::Node> node{};
};

struct ReverseMappedType : ObjectType {
    P<Type> source{};
    P<Type> mapped_type{};
    P<Type> constraint_type{};
};

struct EvolvingArrayType : ObjectType {
    P<Type> element_type{};
    P<Type> final_array_type{};
};

struct IndexType : ConstrainedType {
    P<Type> target_{};
    IndexFlags index_flags{};
};

struct TemplateLiteralType : ConstrainedType {
    Arr<Str> texts{};
    Arr<Type*> types_{};
};

struct StringMappingType : ConstrainedType {
    P<Type> target_{};
};

struct SubstitutionType : ConstrainedType {
    P<Type> base_type{};
    P<Type> constraint{};
};

struct ConditionalRoot {
    P<Ast::ConditionalTypeNode> node{};
    P<Type> check_type{};
    P<Type> extends_type{};
    bool is_distributive{};
    Arr<Type*> infer_type_parameters{};
    Arr<Type*> outer_type_parameters{};
    HashMap<CacheHashKey, Type*> instantiations{};
    P<TypeAlias> alias{};
};

struct CompositeSignature {
    bool is_union{};
    Slice<Signature*> signatures{};
};

struct TypePredicate {
    TypePredicateKind kind{};
    i32 parameter_index{};
    Str parameter_name{};
    P<Type> t{};
};

struct LanguageFeatureMinimumTargetMap {
    Core::ScriptTarget async_functions{};
    Core::ScriptTarget for_await_of{};
    Core::ScriptTarget async_generators{};
    Core::ScriptTarget object_spread_rest{};
    Core::ScriptTarget private_names_and_class_static_blocks{};
    Core::ScriptTarget using_and_await_using{};
    Core::ScriptTarget class_and_class_element_decorators{};
};

struct Anon3 {
    Str jsx{};
    Str intrinsic_elements{};
    Str element_class{};
    Str element_attributes_property_name_container{};
    Str element_children_attribute_name_container{};
    Str element{};
    Str element_type{};
    Str intrinsic_attributes{};
    Str intrinsic_class_attributes{};
    Str library_managed_attributes{};
};

struct Anon4 {
    Str fragment{};
};

constexpr int ordered_set_map_threshold = 16;
constexpr int max_serialization_level = 2;
constexpr int max_template_literal_type_length = 50000000;
constexpr int max_template_literal_type_spans = 100000;
constexpr int max_page_link_count = 16777216;
constexpr int default_maximum_truncation_length = 160;
constexpr int no_truncation_maximum_truncation_length = 1000000;
constexpr int MAX_REVERSE_MAPPED_NESTING_INSPECTION_DEPTH = 3;
constexpr Str external_helpers_module_name_text = "tslib";
extern Func<HashMap<Str, Slice<FeatureMapEntry>>()> get_feature_map;
extern Func<HashMap<Str, Ast::Symbol*>()> primitive_type_alias_suggestions;
SLOW bool is_static_private_identifier(Ast::Symbol* s);
bool is_compound_like_assignment(Ast::Node* assignment);
bool is_shorthand_ambient_module(Ast::Node* node);
bool is_private_within_ambient(Ast::Node* node);
SLOW int compare_types_with_equal_flags(Type* t1, Type* t2);
int get_sort_order_flags(Type* t);
int compare_type_names(Type* t1, Type* t2);
Ast::Symbol* get_type_name_symbol(Type* t);
int compare_tuple_types(TupleType* t1, TupleType* t2);
int compare_element_labels(Ast::Node* n1, Ast::Node* n2);
int compare_type_lists(Slice<Type*> s1, Slice<Type*> s2);
int compare_type_mappers(TypeMapper* m1, TypeMapper* m2);
TypeMapperKind comparable_mapper_kind(TypeMapperKind kind);
Ast::ModifierFlags get_declaration_modifier_flags_from_symbol_ex(Ast::Symbol* s, bool is_write);
SLOW Ast::ModifierFlags other_modifier_flags_from_symbol(Ast::Symbol* s, bool is_write);
Ast::ModifierFlags modifier_flags_of_member(Ast::Symbol* s, Ast::Node* declaration);
bool is_shift_operator_or_higher(Ast::Kind kind);
bool is_variable_declaration_in_variable_statement(Ast::Node* node);
bool is_late_bound_name(Str name);
Str pseudo_big_int_to_string(JsNum::PseudoBigInt value);
int count_global_symbols(Slice<Ast::SourceFile*> files);
Ast::Node* get_global_type_declaration(Ast::Symbol* symbol);
bool is_primitive_type_name(Str s);
bool is_es2015_or_later_constructor_name(Str s);
bool is_immediately_used_in_initializer_of_block_scoped_variable(Ast::Node* declaration, Ast::Node* usage,
                                                                 Ast::Node* decl_container);
bool is_same_scope_descendent_of(Ast::Node* initial, Ast::Node* parent, Ast::Node* stop_at);
bool is_property_immediately_referenced_within_declaration(Ast::Node* declaration, Ast::Node* usage,
                                                           bool stop_at_any_property_declaration);
bool is_instance_property_with_initializer_or_private_identifier_property(Ast::Node* n);
bool super_call_is_root_level_in_constructor(Ast::Node* super_call, Ast::Node* body);
bool node_immediately_references_super_or_this(Ast::Node* node);
Ast::Node* get_first_non_ambient_class_or_function_declaration(Ast::Symbol* symbol);
bool has_type_json_import_attribute(Ast::Node* node);
Diagnostics::Message* get_verbatim_module_syntax_error_message(Ast::Node* node);
bool is_not_overload(Ast::Node* node);
bool is_es2015_or_later_iterable(Str n);
bool is_identifier_that_starts_with_underscore(Ast::Node* node);
Ast::Node* import_clause_from_imported(Ast::Node* node);
bool has_type_parameter_by_name(Slice<Type*> type_parameters, Str name);
Str get_unique_type_parameter_name(Slice<Type*> type_parameters, Str base_name);
bool is_spread_into_call_or_new(Ast::Node* node);
bool some_signature(Slice<Signature*> signatures, Func<bool(Signature*)> f);
bool signature_has_literal_types(Signature* s);
bool accepts_void(Type* t);
Ast::Node* get_error_node_for_call_node(Ast::Node* node);
bool has_common_dom_type_name(Type* t);
Ast::Node* get_adjusted_node_for_error(Ast::Node* node);
Ast::Node* get_first_declaration(Ast::Symbol* symbol);
Ast::SymbolFlags get_excluded_symbol_flags(Ast::SymbolFlags flags);
Ast::Node* get_module_specifier_from_node(Ast::Node* node);
bool resolution_extension_is_ts_or_json(Str ext);
bool is_esm_format_import_importing_commonjs_format_file(Core::ModuleKind usage_mode, Core::ModuleKind target_mode);
bool signature_has_rest_parameter(Signature* sig);
CacheHashKey get_type_list_key(Slice<Type*> types);
bool is_type_reference_with_generic_arguments(Type* t, int max_depth, bool ignore_constraints, bool* constrained);
bool is_non_deferred_type_reference(Type* t);
IndexInfo* find_index_info(Slice<IndexInfo*> index_infos, Type* key_type);
Ast::Node* get_base_type_node_of_class(Type* t);
Type* get_target_type(Type* t);
bool is_late_bindable_ast(Ast::Node* node);
Ast::Node* get_effective_set_accessor_type_annotation_node(Ast::Node* node);
bool may_return_never(Ast::Node* fn);
bool is_thisless(Ast::Symbol* symbol);
bool is_thisless_variable_like_declaration(Ast::Node* node);
bool is_thisless_type(Ast::Node* node);
bool is_thisless_function_like_declaration(Ast::Node* node);
bool is_thisless_type_parameter(Ast::Node* node);
bool is_prototype_property(Ast::Symbol* symbol);
bool is_conflicting_private_property(Ast::Symbol* prop);
CacheHashKey get_active_mapper_cache_key(Type* t, TypeAlias* alias);
bool get_modified_readonly_state(bool state, MappedTypeModifiers modifiers);
Type* get_non_distributed_type_parameter(Type* t);
bool is_simple_identifier_type_reference(Ast::Node* node);
Str get_symbol_path(Ast::Symbol* symbol);
bool is_tuple_type(Type* t);
bool is_local_type_alias(Ast::Symbol* symbol);
Ast::Node* get_type_reference_name(Ast::Node* node);
bool is_unary_tuple_type_node(Ast::Node* node);
Str get_string_literal_value(Type* t);
JsNum::Number get_number_literal_value(Type* t);
JsNum::PseudoBigInt get_big_int_literal_value(Type* t);
bool get_boolean_literal_value(Type* t);
bool is_literal_type(Type* t);
bool is_unit_type(Type* t);
bool is_string_literal_outside_enum(Type* t);
bool is_union_with_undefined(Type* t);
bool is_union_with_null(Type* t);
bool is_intersection_type(Type* t);
bool is_not_undefined_type(Type* t);
bool is_not_null_type(Type* t);
int get_constituent_count_of_types(Slice<Type*> types);
void for_each_type(Type* t, Func<void(Type*)> f);
template <class F> INLINE bool some_type(Type* t, const F& f) {
    return t->flags_ & TypeFlagsUnion ? Core::some(t->types(), f) : f(t);
}

template <class F> INLINE bool every_type(Type* t, const F& f) {
    return t->flags_ & TypeFlagsUnion ? Core::every(t->types(), f) : f(t);
}

template <class F> INLINE bool some_contained_type(Type* t, const F& f) {
    return t->flags_ & TypeFlagsUnionOrIntersection ? Core::some(t->types(), f) : f(t);
}

template <class F> INLINE bool every_contained_type(Type* t, const F& f) {
    return t->flags_ & TypeFlagsUnionOrIntersection ? Core::every(t->types(), f) : f(t);
}

bool contains_type(Slice<Type*> types, Type* t);
Tup2<Slice<Type*>, bool> insert_type(Slice<Type*> types, Type* t);
Ast::Node* get_index_node_for_access_expression(Ast::Node* access_node);
bool index_type_less_than(Type* index_type, int limit);
bool is_const_enum_object_type(Type* t);
bool is_const_enum_symbol(Ast::Symbol* symbol);
Ternary compare_types_equal(Type* s, Type* t);
bool has_rest_parameter(Ast::Node* signature);
bool is_rest_parameter(Ast::Node* param);
bool should_mark_identifier_alias_referenced(Ast::Node* node);
bool is_part_of_import_equals_module_reference(Ast::Node* location);
MappedTypeModifiers get_mapped_type_modifiers(Type* t);
Str apply_string_mapping(Ast::Symbol* symbol, Str str);
bool is_spread_argument(Ast::Node* arg);
bool is_zero_big_int(Type* t);
bool is_const_enum_or_const_enum_only_module(Ast::Symbol* s);
Ast::FlowNode* get_flow_node_of_node(Ast::Node* node);
Ast::FlowList* get_branch_label_antecedents(Ast::FlowNode* flow, Slice<Ast::FlowReduceLabelData*> reduce_labels);
Ast::Node* get_candidate_variable_declaration_initializer(Ast::Node* node);
bool is_evolving_array_type_list(Slice<Type*> types);
Tup2<Str, bool> try_get_name_from_type(Type* t);
bool is_coercible_under_double_equals(Type* source, Type* target);
bool is_initializer_string_or_number_literal_expression(Ast::Node* expr);
bool is_initializer_big_int_literal_expression(Ast::Node* expr);
int compare_types_and_depth(Type* t1, Type* t2);
int get_type_depth(Type* t, int max_depth);
int get_type_list_depth(Slice<Type*> types, int max_depth);
Type* get_single_type_variable_from_intersection_types(InferenceState* n, Slice<Type*> types);
bool tuple_types_definitely_unrelated(Type* source, Type* target);
InferenceInfo* get_inference_info_for_type(InferenceState* n, Type* t);
InferenceInfo* new_inference_info(Type* type_parameter);
InferenceInfo* clone_inference_info(InferenceInfo* info);
void clear_cached_inferences(Slice<InferenceInfo*> inferences);
bool has_inference_candidates(InferenceInfo* info);
bool has_inference_candidates_or_default(InferenceInfo* info);
bool has_type_parameter_default(Type* tp);
bool has_overlapping_inferences(Slice<InferenceInfo*> a, Slice<InferenceInfo*> b);
Slice<Ast::Node*> get_all_jsdoc_tags(Ast::Node* node);
Slice<Ast::Node*> get_access_stack(Ast::Node* ref);
bool is_identifier_type_reference(Ast::Node* node);
bool types_are_same_reference(Type* a, Type* b);
bool can_use_property_access(Str name);
bool starts_with_single_or_double_quote(Str str);
bool starts_with_square_bracket(Str str);
Ast::Node* try_get_module_specifier_from_declaration(Ast::Node* node);
Ast::Node* try_get_module_specifier_from_declaration_worker(Ast::Node* node);
bool mark_as_synthetic(Ast::Node* node);
Func<void()> clone_node_builder_context(NodeBuilderContext* context);
Ast::NodeVisitor* get_existing_node_tree_visitor(NodeBuilderImpl* b, RecoveryBoundary* bound);
template <class T> T* cast_type_mapper(TypeMapper* m, TypeMapperKind kind);
Type* get_mapped_type(Type* t, TypeMapper* mapper);
TypeMapper* new_type_mapper(Slice<Type*> sources, Slice<Type*> targets);
TypeMapper* merge_type_mappers(TypeMapper* m1, TypeMapper* m2);
TypeMapper* prepend_type_mapping(Type* source, Type* target, TypeMapper* mapper);
TypeMapper* append_type_mapping(TypeMapper* mapper, Type* source, Type* target);
TypeMapper* new_simple_type_mapper(Type* source, Type* target);
TypeMapper* new_array_type_mapper(Slice<Type*> sources, Slice<Type*> targets);
TypeMapper* new_array_to_single_type_mapper(Slice<Type*> sources, Type* target);
TypeMapper* new_deferred_type_mapper(Slice<Type*> sources, Slice<Func<Type*()>> targets);
TypeMapper* new_function_type_mapper(Func<Type*(Type*)> fn);
TypeMapper* new_merged_type_mapper(TypeMapper* m1, TypeMapper* m2);
TypeMapper* new_composite_type_mapper(Checker* c, TypeMapper* m1, TypeMapper* m2);
bool is_structural_pseudo_type(PseudoChecker::PseudoType* t);
Ast::Diagnostic* create_diagnostic_chain_from_error_chain(ErrorChain* chain, Ast::Node* error_node,
                                                          Slice<Ast::Diagnostic*> related_info);
bool is_hyphenated_jsx_name(Str name);
bool is_excess_property_check_target(Type* t);
bool starts_and_ends_like(Str s, TemplateLiteralType* target);
bool has_matching_recursion_identity(Type* t, RecursionId identity);
RecursionId get_recursion_identity(Type* t);
Type* get_recursion_identity_target(Type* t);
RecursionId get_recursion_identity_from_target(Type* t);
bool is_object_or_instantiable_non_primitive(Type* t);
bool is_non_primitive_type(Type* t);
bool should_check_as_excess_property(Ast::Symbol* prop, Ast::Symbol* container);
bool is_ignored_jsx_property(Type* source, Ast::Symbol* source_prop);
Str add_to_dotted_name(Str head, Str tail);
Str get_property_name_arg(Any arg);
bool is_conversion_or_interface_implementation_message(Diagnostics::Message* message);
int chain_depth(ErrorChain* chain);
bool has_non_global_augmentation_external_module_symbol(Ast::Node* declaration);
Ast::SymbolFlags get_qualified_left_meaning(Ast::SymbolFlags right_meaning);
bool is_identifier_export_name(Str name);
bool is_umd_export_symbol(Ast::Symbol* symbol);
bool is_namespace_reexport_declaration(Ast::Node* node);
bool is_property_or_method_declaration_symbol(Ast::Symbol* symbol);
SymbolTrackerImpl* new_symbol_tracker_impl(NodeBuilderContext* context, Nodebuilder::SymbolTracker* tracker);

}
