// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace ModuleSpecifiers {
struct NodeModulePathParts {
    TsPath::RootedDirectoryPath top_level_node_modules_search_root{};
    TsPath::RootedDirectoryPath top_level_node_modules_directory{};
    TsPath::RootedDirectoryPath package_root_directory{};
    Str package_name{};
    TsPath::RelativePath package_relative_path{};
    bool is_direct_node_modules_file{};
};

struct AmbientModuleInfo {
    TsPath::ModuleSpecifier name{};
    Ast::Symbol* symbol{};
};

struct Info {
    TsPath::RootedFilePath importing_source_file_name{};
    TsPath::RootedDirectoryPath source_directory{};
    HashMap<Str, Str>* from_paths = nullptr;
};

struct PkgJsonDirAttemptResult {
    TsPath::RootedFilePath module_file_to_try{};
    TsPath::RootedDirectoryPath package_root_directory{};
    bool blocked_by_exports{};
    TsPath::ModuleSpecifier verbatim_from_exports{};
};

struct SpecPair {
    ModuleSpecifierEnding ending{};
    TsPath::ModuleSpecifier value{};
};

struct ModuleSpecifiersResult {
    Slice<TsPath::ModuleSpecifier> specifiers{};
    Ast::Symbol* ambient_module_symbol{};
};

struct ModulePath {
    TsPath::RootedFilePath file_name{};
    bool is_in_node_modules{};
    bool is_redirect{};
};

Str extension_from_path(Str path);
bool is_path_relative_to_parent(TsPath::RelativePath path);
TsPath::RelativePath get_relative_path_if_in_same_volume(TsPath::RootedFilePath path,
                                                         TsPath::RootedDirectoryPath directory_path);
AmbientModuleInfo try_get_module_name_from_ambient_module(Ast::Symbol* module_symbol, Checker::Checker* checker);
Slice<ModulePath> get_each_file_name_of_module(TsPath::RootedFilePath importing_file_name,
                                               TsPath::RootedFilePath imported_file_name, Compiler::Program* host,
                                               bool prefer_symlinks);
TsPath::ModuleSpecifier process_ending(TsPath::ModuleSpecifier specifier, TsPath::RootedFilePath source_file_name,
                                       Slice<ModuleSpecifierEnding> allowed_endings, Core::CompilerOptions* options,
                                       Compiler::Program* host);
TsPath::ModuleSpecifier try_get_module_name_from_root_dirs(Slice<TsPath::RootedDirectoryPath> root_dirs,
                                                           TsPath::RootedFilePath module_file_name,
                                                           TsPath::RootedDirectoryPath source_directory,
                                                           Slice<ModuleSpecifierEnding> allowed_endings,
                                                           Core::CompilerOptions* compiler_options,
                                                           Compiler::Program* host);
PkgJsonDirAttemptResult try_directory_with_package_json(TsPath::RootedDirectoryPath package_root_directory,
                                                        TsPath::RootedDirectoryPath package_base_directory,
                                                        Str package_name, ModulePath path_obj,
                                                        Ast::SourceFile* importing_source_file, Compiler::Program* host,
                                                        Core::ModuleKind override_mode, Core::CompilerOptions* options,
                                                        Slice<ModuleSpecifierEnding> allowed_endings);
bool is_package_main_file(TsPath::RootedFilePath module_file_name, TsPath::RootedDirectoryPath package_root_directory,
                          Str main_file_relative, Str package_type);
TsPath::ModuleSpecifier try_get_module_name_from_exports(Core::CompilerOptions* options, Compiler::Program* host,
                                                         TsPath::RootedFilePath target_file_name,
                                                         TsPath::RootedDirectoryPath package_directory,
                                                         Str package_name, PackageJson::JSONValue exports,
                                                         Slice<Str> conditions);
TsPath::ModuleSpecifier try_get_module_name_from_package_json_imports(
    TsPath::RootedFilePath module_file_name, TsPath::RootedDirectoryPath source_directory,
    Core::CompilerOptions* options, Compiler::Program* host, Core::ModuleKind import_mode, bool prefer_ts_extension);
Str try_get_module_name_from_paths(Str relative_to_base_url, TsPath::RootedFilePath file_name,
                                   Collections::OrderedMap<Str, Slice<Str>>* paths,
                                   Slice<ModuleSpecifierEnding> allowed_endings,
                                   TsPath::RootedDirectoryPath base_directory, Compiler::Program* host,
                                   Core::CompilerOptions* compiler_options);
bool validate_ending(SpecPair c, Str relative_to_base_url, TsPath::RootedFilePath file_name,
                     Core::CompilerOptions* compiler_options, Compiler::Program* host);
Str try_get_module_name_from_exports_or_imports(Core::CompilerOptions* options, Compiler::Program* host,
                                                TsPath::RootedFilePath target_file_name,
                                                TsPath::RootedDirectoryPath package_directory, Str package_name,
                                                PackageJson::JSONValue exports, Slice<Str> conditions,
                                                MatchingMode mode, bool is_imports, bool prefer_ts_extension);
int count_path_components(Str path);
Slice<ModulePath> get_all_module_paths_worker(Info info, TsPath::RootedFilePath imported_file_name,
                                              Compiler::Program* host);
Slice<TsPath::ModuleSpecifier> compute_module_specifiers(Info info, Slice<ModulePath> module_paths,
                                                         Core::CompilerOptions* compiler_options,
                                                         Ast::SourceFile* importing_source_file,
                                                         Compiler::Program* host, bool for_esm,
                                                         Core::ModuleKind override_import_mode);
TsPath::ModuleSpecifier get_local_module_specifier(TsPath::RootedFilePath module_file_name, Info info,
                                                   Core::CompilerOptions* compiler_options, Compiler::Program* host,
                                                   Core::ModuleKind import_mode,
                                                   Slice<ModuleSpecifierEnding> allowed_endings, bool paths_only);
TsPath::ModuleSpecifier try_get_module_name_as_node_module(ModulePath path_obj, Info info,
                                                           Ast::SourceFile* importing_source_file,
                                                           Compiler::Program* host, Core::CompilerOptions* options,
                                                           bool for_esm, Core::ModuleKind override_mode);

}
