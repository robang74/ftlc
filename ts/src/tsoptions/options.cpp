// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace TsOptions {
Tup2<Str, bool> get_lib_file_name(Str lib_name) {
    lib_name = TsPath::to_file_name_lower_case(lib_name);
    if (Collections::Set<Str>::has(lib_files_set, lib_name)) return {lib_name, true};
    auto [lib, ok] = lib_map->get(lib_name);
    if (!ok) return {"", false};
    return {as<Str>(lib), true};
}

Str get_default_lib_file_name(Core::CompilerOptions* options) {
    auto [name, ok] = target_to_lib_map.find(options->get_emit_script_target());
    if (!ok) return "lib.d.ts";
    return name;
}

NameMap* get_name_map_from_list(Slice<CommandLineOption*> opt_decls) {
    auto options_names = create<Collections::OrderedMap<Str, CommandLineOption*>>();
    auto short_option_names = make_map<Str, Str>();
    for (auto option : opt_decls) {
        options_names->set(Strings::to_lower(option->name), option);
        if (option->short_name != "") short_option_names.set(option->short_name, option->name);
    }
    return create(NameMap{.options_names = options_names, .short_option_names = short_option_names});
}

CommandLineOption* NameMap::get(Str name) { return options_names->get_or_zero(Strings::to_lower(name)); }

CommandLineOption* NameMap::get_option_declaration_from_name(Str option_name, bool allow_short) {
    option_name = Strings::to_lower(option_name);
    if (allow_short) {
        if (auto short_ = short_option_names[option_name]; short_ != "") option_name = short_;
    }
    return get(option_name);
}

Ast::Diagnostic* create_diagnostic_for_invalid_enum_type(CommandLineOption* opt, Ast::SourceFile* source_file,
                                                         Ast::Node* node) {
    auto names_of_type = Slices::collect(JsonMap::keys(opt->enum_map()));
    auto string_names = format_enum_type_keys(opt, names_of_type);
    auto opt_name = Str("--") + opt->name;
    return create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(
        source_file, node, Diagnostics::Argument_for_0_option_must_be_Colon_1, Args(opt_name, string_names));
}

Str format_enum_type_keys(CommandLineOption* opt, Slice<Str> keys) {
    if (opt->deprecated_keys())
        keys = Core::filter(keys, [&](Str key) { return !Collections::Set<Str>::has(opt->deprecated_keys(), key); });
    return Str("'") + Strings::join(keys, "', '") + "'";
}

Str get_compiler_option_value_type_string(CommandLineOption* option) {
    if (option->kind == command_line_option_type_list_or_element)
        return Fmt::sprintf("%v or Array", Args(get_compiler_option_value_type_string(option->elements())));
    else if (option->kind == command_line_option_type_list) return "Array";
    else return Str(option->kind);
}

Ast::Diagnostic* unknown_option_on_command_line(Str name, Str as_written, bool is_build) {
    if (is_build) {
        if (auto option = command_line_compiler_options_map.get(name))
            return Ast::new_compiler_diagnostic(Diagnostics::Compiler_option_0_may_not_be_used_with_build,
                                                Args(option->name));
        if (auto option = command_line_options_to_map(build_opts).get_spelling_suggestion(name))
            return Ast::new_compiler_diagnostic(Diagnostics::Unknown_build_option_0_Did_you_mean_1,
                                                Args(as_written, option->name));
        return Ast::new_compiler_diagnostic(Diagnostics::Unknown_build_option_0, Args(as_written));
    }
    if (auto option = build_name_map->get(name))
        return Ast::new_compiler_diagnostic(option->name == "build"
                                                ? Diagnostics::Option_build_must_be_the_first_command_line_argument
                                                : Diagnostics::Compiler_option_0_may_only_be_used_with_build,
                                            Args(name));
    if (auto option = command_line_compiler_options_map.get_spelling_suggestion(name))
        return Ast::new_compiler_diagnostic(Diagnostics::Unknown_compiler_option_0_Did_you_mean_1,
                                            Args(as_written, option->name));
    return Ast::new_compiler_diagnostic(Diagnostics::Unknown_compiler_option_0, Args(as_written));
}

Ast::Diagnostic* create_diagnostic_for_node_in_source_file(Ast::SourceFile* source_file, Ast::Node* node,
                                                           Diagnostics::Message* message, Slice<Any> args) {
    return Ast::new_diagnostic(
        source_file, Core::new_text_range(Scanner::skip_trivia(source_file->text(), node->loc.pos()), node->end()),
        message, args);
}

Ast::Diagnostic* create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(Ast::SourceFile* source_file,
                                                                                  Ast::Node* node,
                                                                                  Diagnostics::Message* message,
                                                                                  Slice<Any> args) {
    if (source_file && node) return create_diagnostic_for_node_in_source_file(source_file, node, message, args);
    return Ast::new_compiler_diagnostic(message, args);
}

Diagnostics::Message* extra_key_diagnostics(Str s) {
    if (s == "compilerOptions") return Diagnostics::Unknown_compiler_option_0;
    else if (s == "typeAcquisition") return Diagnostics::Unknown_type_acquisition_option_0;
    else if (s == "buildOptions") return Diagnostics::Unknown_build_option_0;
    else return nullptr;
}

Diagnostics::Message* extra_key_did_you_mean_diagnostics(Str s) {
    if (s == "compilerOptions") return Diagnostics::Unknown_compiler_option_0_Did_you_mean_1;
    else if (s == "typeAcquisition") return Diagnostics::Unknown_type_acquisition_option_0_Did_you_mean_1;
    else if (s == "buildOptions") return Diagnostics::Unknown_build_option_0_Did_you_mean_1;
    else return nullptr;
}

INLINE void parse_option(Any value, Core::Tristate& option) { option = parse_tristate(value); }
INLINE void parse_option(Any value, Str& option) { option = parse_string(value); }
INLINE void parse_option(Any value, Slice<Str>& option) { option = parse_string_array(value); }
INLINE void parse_option(Any value, Core::StringLists& option) { option = parse_string_map(value); }
INLINE void parse_option(Any value, int*& option) { option = parse_number(value); }
INLINE void parse_option(Any value, TsPath::RootedFilePath& option) { option = parse_file_name(value); }
INLINE void parse_option(Any value, TsPath::RootedDirectoryPath& option) { option = parse_directory_name(value); }
INLINE void parse_option(Any value, TsPath::RootedPath& option) { option = parse_file_or_directory_name(value); }

INLINE void parse_option(Any value, TsPath::SourceMapLocation& option) {
    option = TsPath::to_source_map_location(parse_string(value));
}

INLINE void parse_option(Any value, Slice<TsPath::RootedDirectoryPath>& option) {
    option = parse_directory_names(value);
}

void parse_option(Any value, Slice<Core::PluginImport>& option) {
    auto [plugins, ok] = as_ok<Slice<Any>>(value);
    if (!ok) return;
    option = Core::map<Any, Core::PluginImport>(plugins, [&](Any plugin) -> Core::PluginImport {
        auto [fields, is_map] = as_ok<JsonMap*>(plugin);
        return {.name = is_map ? parse_string(fields->get_or_zero("name")) : Str("")};
    });
}

template <class Enum> void parse_option(Any value, Enum& option) { option = float_or_int32_to_flag<Enum>(value); }
void parse_compiler_options(Str key, Any value, Core::CompilerOptions* options) {
    if (value == nullptr) return;
    if (auto option = command_line_compiler_options_map.get(key); option) key = option->name;
    if (key == "moduleDetectionKind") key = "moduleDetection";
#define O(T, FIELD, NAME) \
    if (key == NAME) return parse_option(value, options->FIELD);
    COMPILER_OPTIONS(O)
#undef O
}

ParsedCompilerOptions* get_default_compiler_options(TsPath::RootedFilePath config_file_name) {
    auto options = create<Core::CompilerOptions>();
    if (config_file_name != "" && config_file_name.base_name() == "jsconfig.json") {
        options = create(Core::CompilerOptions{.allow_js = Core::TSTrue,
                                               .no_emit = Core::TSTrue,
                                               .skip_lib_check = Core::TSTrue,
                                               .max_node_module_js_depth = alloc<int>(2)});
    }
    return create(ParsedCompilerOptions{.compiler_options = options, .unresolved_paths = make_map<Str, Any>()});
}

template <class T> INLINE bool is_set(const T& option) { return option != T{}; }
template <class T> INLINE bool is_set(const Slice<T>& option) { return option != nullptr; }
void merge_compiler_option_fields(Core::CompilerOptions* target, Core::CompilerOptions* source,
                                  Collections::Set<Str> explicit_null_fields) {
#define O(T, FIELD, NAME) \
    if (explicit_null_fields.has(NAME)) target->FIELD = {}; \
    else if (is_set(source->FIELD)) target->FIELD = source->FIELD;
    COMPILER_OPTIONS(O)
#undef O
}

void handle_option_config_dir_template_substitution(ParsedCompilerOptions* compiler_options,
                                                    TsPath::RootedDirectoryPath base_path) {
    if (!compiler_options) return;
    auto& paths = compiler_options->compiler_options->paths;
    for (auto [key, value] : each(paths))
        if (auto substituted = get_substituted_string_array_with_config_dir_template<Str>(value, base_path);
            substituted.p != value.p) {
            paths = Collections::OrderedMap<Str, Slice<Str>>::clone(paths);
            paths->set(key, substituted);
        }
    for (auto [key, value] : compiler_options->unresolved_paths) {
        if (command_line_compiler_options_map.get(key)->kind == command_line_option_type_list) {
            value = Any(Core::map<Str, Any>(parse_string_array(value), [&](Str path) -> Any {
                return Any(get_substituted_path_with_config_dir_template(path, base_path));
            }));
        } else {
            value = Any(get_substituted_path_with_config_dir_template(parse_string(value), base_path));
        }
        parse_compiler_options(key, value, compiler_options->compiler_options);
    }
    clear(compiler_options->unresolved_paths);
}

}
