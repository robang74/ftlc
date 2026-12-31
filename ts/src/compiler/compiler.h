// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Compiler {
struct ProjectReferenceParseTask {
    TsPath::RootedFilePath config_name{};
    TsOptions::ParsedCommandLine* resolved{};
    Slice<ProjectReferenceParseTask*> sub_tasks{};
    void parse(ProjectReferenceParser* project_reference_parser);
};

struct IncludeReasonDiagnosticKey {
    FileIncludeReason* reason{};
    bool relative_file_name{};
    TsPath::RootedDirectoryPath relative_to{};
    bool operator==(const IncludeReasonDiagnosticKey&) const = default;
    u64 hash() const { return hash_all(reason, relative_file_name, relative_to); }
};

struct IncludeProcessor {
    Collections::SyncMap<IncludeReasonDiagnosticKey, Ast::Diagnostic*> reason_diagnostics{};
    Collections::SyncMap<FileIncludeReason*, ReferenceFileLocation*> reason_to_reference_location{};
    Collections::SyncMap<FileIncludeReason*, Ast::Diagnostic*> include_reason_to_related_info{};
    Collections::SyncMap<TsPath::PathKey, Slice<Ast::Diagnostic*>> redirect_and_file_format{};
    Ast::DiagnosticsCollection* computed_diagnostics{};
    Sync_::Once computed_diagnostics_once{};
    Ast::ObjectLiteralExpression* compiler_options_syntax{};
    Sync_::Once compiler_options_syntax_once{};
    Ast::DiagnosticsCollection* get_diagnostics(Program* p);
    ReferenceFileLocation* get_reference_location(FileIncludeReason* r, Program* program);
    Ast::ObjectLiteralExpression* get_compiler_options_object_literal_syntax(Program* program);
    Ast::Diagnostic* get_related_info(FileIncludeReason* r, Program* program);
    Slice<Ast::Diagnostic*> explain_redirect_and_implied_format(Program* program, TsPath::PathKey file_path,
                                                                Func<Str(TsPath::RootedFilePath)> to_file_name);
};

struct CheckerAssociationPolicy {
    bool prioritize_source_files{};
    int source_file_weight_multiplier{};
    int balance_penalty_multiplier{};
};

struct ProcessingDiagnostic {
    TsPath::PathKey file{};
    FileIncludeReason* diagnostic_reason{};
    Diagnostics::Message* message{};
    Slice<Str> args{};
    Ast::Diagnostic* to_diagnostic(Program* program);
    Ast::Diagnostic* explain_unknown_reference(Program* program);
    Ast::Diagnostic* create_diagnostic_explaining_file(Program* program);
};

struct ProgramConfig {
    TsOptions::ParsedCommandLine* config{};
    Core::Tristate single_threaded{};
};

struct ProgramHosts {
    CompilerHost* host{};
};

struct ProgramOptions : ProgramConfig, ProgramHosts {};

struct ProcessedFiles {
    FilesParser* files_parser{};
    Slice<ProcessingDiagnostic*> processing_diagnostics{};
    Slice<Ast::SourceFile*> files{};
    HashMap<TsPath::PathKey, ParseTask*> tasks_by_path{};
    Slice<ParseTaskResult*> results{};
    ProjectReferenceFileMapper* project_reference_file_mapper{};
    HashMap<TsPath::PathKey, LibFile*> lib_files{};
    HashMap<TsPath::PathKey, TsPath::RootedFilePath> output_file_to_project_reference_source{};
    HashMap<TsPath::PathKey, Slice<TsPath::RootedFilePath>> redirect_targets_map{};
    HashMap<TsPath::PathKey, RedirectsFile*> redirect_files_by_path{};
    Slice<FileIncludeReason*> include_reasons(TsPath::PathKey path);
    ParseTaskResult& result_of(TsPath::PathKey path);
};

struct Program : OutputPaths::OutputPathsHost, ProcessedFiles {
    ProgramConfig opts{};
    ProgramHosts hosts{};
    Module::DefaultResolver* resolver{};
    IncludeProcessor include_processor{};
    CheckerPool* checker_pool{};
    TsPath::RootedDirectoryPath common_source_directory_{};
    Sync_::Once common_source_directory_once{};
    Collections::SyncMap<Ast::SourceFile*, Slice<Ast::Diagnostic*>> declaration_diagnostic_cache{};
    Slice<Ast::Diagnostic*> program_diagnostics{};
    Collections::Set<TsPath::PathKey> contested_outputs{};
    bool types_checked{};
    Func<bool()> find_more_to_check{};
    Sync_::Once source_files_to_emit_once{};
    Slice<Ast::SourceFile*> source_files_to_emit{};
    Symlinks::KnownSymlinks known_symlinks{};
    Sync_::Once known_symlinks_once{};
    Collections::SyncMap<Ast::Node*, Checker::SharedVariances*>
        variances{};
    Sync_::Once packages_map_once{};
    HashMap<Str, bool> packages_map{};
    bool file_exists(TsPath::RootedFilePath path);
    TsPath::RootedDirectoryPath base_directory();
    TsPath::RootedDirectoryPath get_current_directory();
    TsPath::RootedDirectoryPath get_nearest_ancestor_directory_with_package_json(TsPath::RootedDirectoryPath dirname);
    PackageJson::InfoCacheEntry* get_package_json_info(TsPath::RootedFilePath pkg_json_path);
    Slice<TsPath::RootedFilePath> get_redirect_targets(TsPath::PathKey path);
    TsPath::RootedFilePath get_source_of_project_reference_if_output_included(Ast::HasFileName* file);
    TsOptions::SourceOutputAndProjectReference* get_project_reference_from_source(TsPath::PathKey path);
    TsOptions::SourceOutputAndProjectReference* get_project_reference_from_output_dts(TsPath::PathKey path);
    TsOptions::ParsedCommandLine* get_redirect_for_resolution(Ast::HasFileName* file);
    TsPath::RootedFilePath get_parse_file_redirect_by_file_name(TsPath::RootedFilePath file_name);
    bool range_resolved_project_reference(
        Func<bool(TsPath::PathKey, TsOptions::ParsedCommandLine*, TsOptions::ParsedCommandLine*, int)> f);
    Slice<Ast::SourceFile*> source_files();
    Core::CompilerOptions* options();
    CompilerHost* host();
    bool single_threaded();
    void bind_source_files();
    Module::ResolvedModule* get_resolved_module(Ast::HasFileName* file, Str module_reference, Core::ModuleKind mode);
    Module::ResolvedModule* get_resolved_module_from_module_specifier(Ast::HasFileName* file,
                                                                      Ast::Node* module_specifier);
    HashMap<Str, bool> get_packages_map();
    Slice<Ast::Diagnostic*> get_syntactic_diagnostics(Ast::SourceFile* source_file);
    Slice<Ast::Diagnostic*> get_semantic_diagnostics();
    Slice<Ast::Diagnostic*> get_diagnostics();
    Slice<Ast::Diagnostic*> get_include_processor_diagnostics(Ast::SourceFile* source_file);
    void explain_files(Io::Writer* w, TsPath::RootedDirectoryPath current_directory);
    bool skip_type_checking(Ast::SourceFile* source_file);
    bool can_include_bind_and_check_diagnostics(Ast::SourceFile* source_file);
    Slice<Ast::SourceFile*> get_source_files_to_emit();
    void verify_compiler_options();
    void verify_project_references();
    Slice<Ast::Diagnostic*> get_declaration_diagnostics(Ast::SourceFile* source_file);
    Slice<Ast::Diagnostic*> with_bind_diagnostics(Ast::SourceFile* source_file, Slice<Ast::Diagnostic*> found);
    Tup2<Slice<Ast::Diagnostic*>, HashMap<int, Ast::CommentDirective>> get_diagnostics_with_preceding_directives(
        Ast::SourceFile* source_file, Slice<Ast::Diagnostic*> diags);
    Ast::SourceFileMetaData get_source_file_meta_data(TsPath::PathKey path);
    Core::CompilerOptions* options_for(Ast::HasFileName* file);
    Core::ModuleKind get_emit_module_format_of_file(Ast::HasFileName* source_file);
    Core::ModuleKind get_emit_syntax_for_usage_location(Ast::HasFileName* source_file, Ast::Node* location);
    Core::ModuleKind get_implied_node_format_for_emit(Ast::HasFileName* source_file);
    Core::ModuleKind get_mode_for_usage_location(Ast::HasFileName* source_file, Ast::Node* location);
    Core::ModuleKind get_default_resolution_mode_for_file(Ast::HasFileName* source_file);
    bool is_source_file_default_library(TsPath::PathKey path);
    TsPath::RootedDirectoryPath common_source_directory();
    bool check_source_files_belong_to_path(Slice<TsPath::RootedFilePath> source_files,
                                           TsPath::RootedDirectoryPath root_directory);
    Ast::SourceFile* get_source_file(TsPath::RootedFilePath file_name);
    Ast::SourceFile* get_source_file_for_resolved_module(Module::ResolvedModule* resolved);
    Ast::SourceFile* get_source_file_with_redirect(TsPath::RootedFilePath file_name, TsPath::PathKey path);
    Ast::SourceFile* get_source_file_by_path(TsPath::PathKey path);
    Slice<Ast::SourceFile*> get_source_files();
    bool is_source_file_from_external_library(Ast::SourceFile* file);
    Tup2<Str, Ast::Node*> get_jsx_runtime_import_specifier(TsPath::PathKey path);
    Ast::Node* get_import_helpers_import_specifier(TsPath::PathKey path);
    bool source_file_may_be_emitted(Ast::SourceFile* source_file);
    Symlinks::KnownSymlinks* get_symlink_cache();
};

struct FileIncludeReason {
    FileIncludeKind kind{};
    bool is_default_lib{};
    int index{};
    ReferencedFileData* referenced_file{};
    AutomaticTypeDirectiveFileData* automatic_type_directive{};
    static bool is_referenced_file(FileIncludeReason*);
    ReferenceFileLocation* get_referenced_location(Program* program);
    Ast::Diagnostic* to_diagnostic(Program* program, bool relative_file_name, TsPath::RootedDirectoryPath relative_to);
    Ast::Diagnostic* compute_diagnostic(Program* program, Func<Str(TsPath::RootedFilePath)> to_file_name);
    Ast::Diagnostic* compute_reference_file_diagnostic(Program* program,
                                                       Func<Str(TsPath::RootedFilePath)> to_file_name);
    Ast::Diagnostic* to_related_info(Program* program);
    Ast::Diagnostic* compute_reference_file_related_info(Program* program);
};

struct ReferencedFileData {
    TsPath::PathKey file{};
    int index{};
    SyntheticImportKind synthetic{};
};

struct ReferenceFileLocation {
    Ast::SourceFile* file{};
    Ast::Node* node{};
    Ast::FileReference* ref{};
    Module::PackageId package_id{};
    bool is_synthetic{};
    Str text();
    Ast::Diagnostic* diagnostic_at(Diagnostics::Message* message, Slice<Any> args);
};

struct AutomaticTypeDirectiveFileData {
    Str type_reference{};
    Module::PackageId package_id{};
};

struct LibResolution {
    Str library_name{};
    Module::ResolvedModule* resolution{};
    Slice<Module::DiagAndArgs> trace{};
};

struct LibFile {
    Str name{};
    TsPath::RootedFilePath path{};
    TsPath::PathKey path_key{};
};

struct RedirectsFile : Ast::HasFileName {
    int index{};
    TsPath::RootedFilePath file_name_{};
    TsPath::PathKey path{};
    TsPath::PathKey target{};
    TsPath::RootedFilePath file_name() { return file_name_; }
    TsPath::PathKey path_key() { return path; }
};

struct JsxRuntimeImportSpecifier {
    Str module_reference{};
    Ast::Node* specifier{};
};

struct ProjectReferenceFileMapper {
    TsOptions::ParsedCommandLine* config{};
    HashMap<TsPath::PathKey, TsOptions::ParsedCommandLine*> config_to_project_reference{};
    HashMap<TsPath::PathKey, Slice<TsPath::PathKey>> references_in_config_file{};
    HashMap<TsPath::PathKey, TsOptions::SourceOutputAndProjectReference*> source_to_project_reference{};
    HashMap<TsPath::PathKey, TsOptions::SourceOutputAndProjectReference*> output_dts_to_project_reference{};
    Collections::SyncMap<TsPath::PathKey, TsOptions::SourceOutputAndProjectReference*> realpath_dts_to_source{};
    Vfs::FS* loading_from{};
    TsPath::PathKey root_config_path();
    Tup2<TsPath::RootedFilePath, TsPath::PathKey> get_parse_file_redirect(Ast::HasFileName* file);
    TsOptions::SourceOutputAndProjectReference* get_project_reference_from_source(TsPath::PathKey path);
    TsOptions::SourceOutputAndProjectReference* get_project_reference_from_output_dts(TsPath::PathKey path);
    void resolve_symlink(Ast::HasFileName* file);
    Core::CompilerOptions* get_compiler_options_for_file(Ast::HasFileName* file);
    TsOptions::ParsedCommandLine* get_redirect_parsed_command_line_for_resolution(Ast::HasFileName* file);
    Tup2<TsOptions::ParsedCommandLine*, TsPath::RootedFilePath> get_redirect_for_resolution(Ast::HasFileName* file);
    bool range_resolved_project_reference(
        Func<bool(TsPath::PathKey, TsOptions::ParsedCommandLine*, TsOptions::ParsedCommandLine*, int)> f);
    bool range_resolved_reference_worker(
        Slice<TsPath::PathKey> references,
        Func<bool(TsPath::PathKey, TsOptions::ParsedCommandLine*, TsOptions::ParsedCommandLine*, int)> f,
        TsOptions::ParsedCommandLine* parent, Collections::Set<TsPath::PathKey>* seen_ref);
};

struct ParseTask : Ast::HasFileName {
    TsPath::RootedFilePath normalized_file_path{};
    TsPath::PathKey path{};
    Ast::SourceFile* file{};
    LibFile* lib_file{};
    ParseTask* redirected_parse_task{};
    Slice<ParseTask*> sub_tasks{};
    bool loaded{};
    bool is_for_automatic_type_directive{};
    bool failed_lookup{};
    FileIncludeReason* include_reason{};
    Module::PackageId* package_id{};
    bool increase_depth{};
    bool elide_on_depth{};
    ParseTaskData* data{};
    ParseTaskResult* parse_task_result{};
    TsPath::RootedFilePath file_name() { return normalized_file_path; }
    TsPath::PathKey path_key() { return path; }
    void load(FileLoader* loader);
    void add_sub_task(ResolvedRef ref, LibFile* lib_file = nullptr);
};

struct ParseTaskResult {
    Ast::SourceFileMetaData metadata{};
    Module::ModeAwareCache<Module::ResolvedModule*> resolutions_in_file{};
    Slice<Module::DiagAndArgs> resolutions_trace{};
    Module::ModeAwareCache<Module::ResolvedTypeReferenceDirective*> type_resolutions_in_file{};
    Slice<Module::DiagAndArgs> type_resolutions_trace{};
    Slice<ProcessingDiagnostic*> processing_diagnostics{};
    bool has_diagnostics{};
    Ast::Node* import_helpers_import_specifier{};
    JsxRuntimeImportSpecifier* jsx_runtime_import_specifier{};
};

struct ResolvedRef {
    TsPath::RootedFilePath file_name{};
    TsPath::PathKey path{};
    bool increase_depth{};
    bool elide_on_depth{};
    FileIncludeReason* include_reason{};
    Module::PackageId* package_id{};
};

struct FilesParser {
    Core::WorkGroup* wg{};
    Collections::SyncMap<TsPath::PathKey, ParseTaskData*> task_data_by_path{};
    int max_depth{};
    void parse(FileLoader* loader, Slice<ParseTask*> tasks);
    void start(FileLoader* loader, Slice<ParseTask*> tasks, int depth);
    void visit(FileLoader* loader, ParseTask* task, int depth);
    void visit_alone(FileLoader* loader, ParseTask* task, int depth);
    ProcessedFiles get_processed_files(FileLoader* loader);
};

struct ParseTaskData {
    ParseTask* task{};
    TsPath::PathKey path_lower_case{};
    Sync_::Mutex mu{};
    bool busy{};
    Slice<Func<void()>> waiting{};
    int lowest_depth{};
    Atomic::Int32 settled_depth{Math::max_int32};
    Atomic::Bool has_package_id{};
    bool collected{};
    Slice<FileIncludeReason*> include_reasons{};
    Module::PackageId package_id{};
};

constexpr int checker_association_text_weight_divisor = 100;
constexpr int checker_association_source_file_weight_multiplier = 4;
constexpr int checker_association_balance_penalty_multiplier = 16;
constexpr int checker_association_prioritized_source_penalty = 12;
constexpr int file_include_kind_import = 0;
constexpr int file_include_kind_reference_file = 1;
constexpr int file_include_kind_type_reference_directive = 2;
constexpr int file_include_kind_lib_reference_directive = 3;
constexpr int file_include_kind_root_file = 4;
constexpr int file_include_kind_lib_file = 5;
constexpr int file_include_kind_automatic_type_directive_file = 6;
constexpr Str external_helpers_module_name_text = "tslib";
Slice<ProjectReferenceParseTask*> create_project_reference_parse_tasks(
    Slice<TsPath::RootedFilePath> project_references);
bool should_prioritize_source_files(int total_weight, int declaration_weight, int checker_count);
Slice<Ast::Diagnostic*> get_additional_js_syntactic_diagnostics(Ast::SourceFile* file, Core::CompilerOptions* options);
bool has_zero_or_one_asterisk_character(Str str);
bool module_resolution_supports_package_json_exports_and_imports(Core::ModuleResolutionKind module_resolution);
bool is_comment_or_blank_line(Str text, int pos);
Slice<Ast::Diagnostic*> sort_and_deduplicate_diagnostics(Slice<Ast::Diagnostic*> diagnostics);
Slice<Ast::Diagnostic*> compact_and_merge_related_infos(Slice<Ast::Diagnostic*> diagnostics);
Tup2<ProcessedFiles, Module::DefaultResolver*> process_all_program_files(ProgramOptions opts, bool single_threaded);
Ast::Node* new_synthetic_import(Ast::NodeFactory* factory, Str text, Ast::SourceFile* file);
Str get_library_name_from_lib_file_name(Str lib_file_name);
TsPath::RootedFilePath get_inferred_library_name_resolve_from(TsPath::RootedDirectoryPath base_directory,
                                                              Str lib_file_name);
Core::ModuleKind get_mode_for_type_reference_directive_in_file(Ast::FileReference* ref, Ast::SourceFile* file,
                                                               Ast::SourceFileMetaData meta,
                                                               Core::CompilerOptions* options);
Core::ModuleKind get_default_resolution_mode_for_file(TsPath::RootedFilePath file_name, Ast::SourceFileMetaData meta,
                                                      Core::CompilerOptions* options);
Core::ModuleKind get_mode_for_usage_location(TsPath::RootedFilePath file_name, Ast::SourceFileMetaData meta,
                                             Ast::Node* usage, Core::CompilerOptions* options);
bool import_syntax_affects_module_resolution(Core::CompilerOptions* options);
Core::ModuleKind get_emit_syntax_for_usage_location_worker(TsPath::RootedFilePath file_name,
                                                           Ast::SourceFileMetaData meta, Ast::Node* usage,
                                                           Core::CompilerOptions* options);
Module::PackageId* package_id_ref(Module::PackageId* id);

}
