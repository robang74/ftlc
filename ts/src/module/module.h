// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Module {
struct ModuleResolutionCacheKey {
    TsPath::RootedDirectoryPath containing_directory{};
    Str module_name{};
    Core::ModuleKind resolution_mode{};
    TsPath::RootedFilePath redirect_config_name{};
    bool operator==(const ModuleResolutionCacheKey&) const = default;
    u64 hash() const { return hash_all(containing_directory, module_name, resolution_mode, redirect_config_name); }
};

struct TypeRefDirectiveResolutionCacheKey {
    TsPath::RootedDirectoryPath containing_directory{};
    Str type_reference_name{};
    Core::ModuleKind resolution_mode{};
    TsPath::RootedFilePath redirect_config_name{};
    bool from_inferred_types_containing_file{};
    bool operator==(const TypeRefDirectiveResolutionCacheKey&) const = default;
    u64 hash() const {
        return hash_all(containing_directory, type_reference_name, resolution_mode, redirect_config_name,
                        from_inferred_types_containing_file);
    }
};

struct PackageId {
    Str name{};
    Str sub_module_name{};
    Str version{};
    Str peer_dependencies{};
    bool operator==(const PackageId&) const = default;
    u64 hash() const { return hash_all(name, sub_module_name, version, peer_dependencies); }
    Str string();
    Str package_name();
};

struct Resolved {
    TsPath::RootedFilePath path{};
    Str extension{};
    PackageId package_id{};
    TsPath::RootedFilePath original_path{};
    bool resolved_using_ts_extension{};
    static bool is_resolved(Resolved*);
};

struct ResolutionCandidate {
    TsPath::RootedPath path{};
    bool directory_only{};
    Str as_string();
    Str string() { return as_string(); }
    TsPath::RootedDirectoryPath as_directory_path();
    TsPath::RootedDirectoryPath directory();
    bool has_trailing_directory_separator() { return directory_only; }
    TsPath::FileNameStem remove_file_extension();
    TsPath::FileNameStem remove_extension(Str extension);
    bool has_directory_prefix(TsPath::RootedDirectoryPath directory);
    TsPath::RelativePath relative_to_directory(TsPath::RootedDirectoryPath directory);
    Tup2<TsPath::FileNameStem, Str> split_extension();
};

struct DiagAndArgs {
    Diagnostics::Message* message{};
    Slice<Any> args{};
};

struct DefaultResolver {
    Core::CompilerOptions* compiler_options{};
    Vfs::FS* fs{};
    TsPath::RootedDirectoryPath base_directory{};
    Collections::SyncMap<TsPath::PathKey, PackageJson::InfoCacheEntry*> package_jsons{};
    Collections::SyncMap<ModuleResolutionCacheKey, ResolvedModule*> module_resolution_cache{};
    Collections::SyncMap<TypeRefDirectiveResolutionCacheKey, ResolvedTypeReferenceDirective*>
        type_ref_directive_resolution_cache{};
    Collections::SyncMap<Core::StringLists, ParsedPatterns*> parsed_patterns_for_paths{};
    Tracer* new_trace_builder();
    PackageJson::InfoCacheEntry* get_package_scope_for_path(TsPath::RootedDirectoryPath directory);
    Tup2<ResolvedTypeReferenceDirective*, Slice<DiagAndArgs>> resolve_type_reference_directive(
        Str type_reference_directive_name, TsPath::RootedFilePath containing_file, Core::ModuleKind resolution_mode,
        TsOptions::ParsedCommandLine* redirected_reference);
    Tup2<ResolvedModule*, Slice<DiagAndArgs>> resolve_module_name(Str module_name,
                                                                  TsPath::RootedFilePath containing_file,
                                                                  Core::ModuleKind resolution_mode,
                                                                  TsOptions::ParsedCommandLine* redirected_reference);
    ResolvedModule* resolve_package_directory(Str module_name, TsPath::RootedFilePath containing_file,
                                              Core::ModuleKind resolution_mode,
                                              TsOptions::ParsedCommandLine* redirected_reference);
    ResolvedModule* resolve_config(Str module_name, TsPath::RootedFilePath containing_file);
    ParsedPatterns* get_parsed_patterns_for_paths(Core::StringLists paths);
};

struct ParsedPatterns {
    Collections::Set<Str> matchable_string_set{};
    Slice<Core::Pattern> patterns{};
};

struct ModeAwareCacheKey {
    Str name{};
    Core::ModuleKind mode{};
    bool operator==(const ModeAwareCacheKey&) const = default;
    u64 hash() const { return hash_all(name, mode); }
};

struct ResolvedModule {
    Slice<Ast::Diagnostic*> resolution_diagnostics{};
    TsPath::RootedFilePath resolved_file_name{};
    TsPath::PathKey resolved_path{};
    TsPath::RootedFilePath original_path{};
    Str extension{};
    bool resolved_using_ts_extension{};
    bool is_external_library_import{};
    bool is_custom_resolution{};
    PackageId package_id{};
    TsPath::RootedFilePath alternate_result{};
    static bool is_resolved(ResolvedModule*);
};

struct ResolvedTypeReferenceDirective {
    Slice<Ast::Diagnostic*> resolution_diagnostics{};
    bool primary{};
    TsPath::RootedFilePath resolved_file_name{};
    TsPath::PathKey resolved_path{};
    TsPath::RootedFilePath original_path{};
    PackageId package_id{};
    bool is_external_library_import{};
    bool is_resolved();
};

constexpr Str inferred_types_containing_file = "__inferred type names__.ts";
TsPath::RootedDirectoryPath parse_node_module_package_root(Str path, bool is_directory);
Core::CompilerOptions* get_compiler_options_with_redirect(Core::CompilerOptions* compiler_options,
                                                          TsOptions::ParsedCommandLine* redirected_reference);
Slice<Str> get_conditions(Core::CompilerOptions* options, Core::ModuleKind resolution_mode);
NodeResolutionFeatures get_node_resolution_features(Core::CompilerOptions* options);
int move_to_next_directory_separator_if_available(Str path, int prev_separator_index, bool is_folder);
ParsedPatterns* try_parse_patterns(Collections::OrderedMap<Str, Slice<Str>>* path_mappings);
Core::Pattern match_pattern_or_exact(ParsedPatterns* patterns, Str candidate);
ResolutionCandidate normalize_path_for_cjs_resolution(TsPath::RootedDirectoryPath containing_directory,
                                                      Str module_name);
bool matches_pattern_with_trailer(Str target, Str name);
bool extension_is_ok(Extensions extensions, Str extension);
Str extensions_string(Extensions);

}
