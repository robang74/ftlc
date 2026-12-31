// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace TsOptions {
TsPath::PathPattern ConfigFileSpecs::get_matched_include_spec(TsPath::RootedFilePath file_name,
                                                              TsPath::RootedDirectoryPath current_directory) {
    for (auto [index, spec] : enumerate(validated_include_specs)) {
        auto patterns = VfsMatch::compile_glob_patterns(slice_of<TsPath::PathPattern>(spec), current_directory,
                                                        VfsMatch::UsageFiles);
        if (VfsMatch::match_file_name_index(patterns, file_name) >= 0)
            return validated_include_specs_before_substitution[index];
    }
    return "";
}

TsPath::FileSpec ConfigFileSpecs::get_matched_file_spec(TsPath::PathKey file_path) {
    return file_spec_by_path[file_path];
}

void ParsedCompilerOptions::parse_option(Str key, Any value) {
    if (compiler_option_contains_config_dir_template(key, value)) unresolved_paths.set(key, value);
    else parse_compiler_options(key, value, compiler_options);
}

Tup2<ParsedTsconfig*, Slice<Ast::Diagnostic*>> parse_own_config_of_json_source_file(
    Ast::SourceFile* source_file, Vfs::FS* fs, TsPath::RootedDirectoryPath base_path,
    TsPath::RootedFilePath config_file_name) {
    auto compiler_options = get_default_compiler_options(config_file_name);
    Slice<TsPath::RootedFilePath>& extended_config_paths = *create<Slice<TsPath::RootedFilePath>>();
    Slice<Ast::Node*>& root_compiler_options = *create<Slice<Ast::Node*>>();
    Slice<Ast::Diagnostic*> errors{};
    Func<Tup2<Any, Slice<Ast::Diagnostic*>>(Str, Any, Ast::PropertyAssignment*, CommandLineOption*, CommandLineOption*)>
        on_property_set = own([=, &extended_config_paths, &root_compiler_options](
                                  Str key_text, Any value, Ast::PropertyAssignment* property_assignment,
                                  CommandLineOption* parent_option,
                                  CommandLineOption* option) mutable -> Tup2<Any, Slice<Ast::Diagnostic*>> {
            Slice<Ast::Diagnostic*> property_set_errors{};
            if (option && option != extends_option_declaration) {
                tie(value, property_set_errors) = convert_json_option(option, value, base_path, property_assignment,
                                                                      property_assignment->initializer, source_file);
            }
            if (parent_option && parent_option->name != "undefined" && value != nullptr) {
                if (option && option->name != "") {
                    if (parent_option->name == "compilerOptions") compiler_options->parse_option(option->name, value);
                } else if (key_text != "" && extra_key_diagnostics(parent_option->name)) {
                    auto unknown_name_diag = extra_key_diagnostics(parent_option->name);
                    if (parent_option->element_options != nullptr) {
                        auto possible_option = parent_option->element_options.get(key_text);
                        if (!possible_option)
                            possible_option = parent_option->element_options.get_spelling_suggestion(key_text);
                        if (possible_option && possible_option->name != key_text) {
                            property_set_errors.push(create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(
                                source_file, property_assignment->name(),
                                extra_key_did_you_mean_diagnostics(parent_option->name),
                                Args(key_text, possible_option->name)));
                        } else {
                            property_set_errors.push(create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(
                                source_file, property_assignment->name(), unknown_name_diag, Args(key_text)));
                        }
                    }
                }
            } else if (parent_option == tsconfig_root_options_map) {
                if (option == extends_option_declaration) {
                    auto [config_path, err] =
                        get_extends_config_path_or_array(value, fs, base_path, config_file_name, property_assignment,
                                                         property_assignment->initializer, source_file);
                    extended_config_paths = config_path;
                    property_set_errors.push_all(err);
                } else if (!option) {
                    if (key_text == "excludes") {
                        property_set_errors.push(create_diagnostic_for_node_in_source_file(
                            source_file, property_assignment->name(),
                            Diagnostics::Unknown_option_excludes_Did_you_mean_exclude, nullptr));
                    }
                    if (Core::find(options_for_compiler,
                                   [&](CommandLineOption* option) { return option->name == key_text; }))
                        root_compiler_options.push(property_assignment->name());
                }
            }
            return {value, property_set_errors};
        });
    auto [json, err] = convert_config_file_to_object(
        source_file,
        create(JsonConversionNotifier{.root_options = tsconfig_root_options_map, .on_property_set = on_property_set}));
    errors.push_all(err);
    if (auto [json_object, ok] = as_ok<JsonMap*>(json);
        len(root_compiler_options) != 0 && ok && !json_object->has("compilerOptions")) {
        errors.push(create_diagnostic_for_node_in_source_file(
            source_file, root_compiler_options[0],
            Diagnostics::X_0_should_be_set_inside_the_compilerOptions_object_of_the_config_json_file,
            Args(Ast::get_text_of_property_name(root_compiler_options[0]))));
    }
    return {create(ParsedTsconfig{
                .raw = json, .options = compiler_options, .extended_config_paths = extended_config_paths}),
            errors};
}

Tup2<Any, Slice<Ast::Diagnostic*>> convert_config_file_to_object(Ast::SourceFile* source_file,
                                                                 JsonConversionNotifier* json_conversion_notifier) {
    Ast::Node* root_expression{};
    if (len(source_file->statements->nodes) > 0) root_expression = source_file->statements->nodes[0]->expression();
    if (root_expression && root_expression->kind != Ast::KindObjectLiteralExpression) {
        Str base_file_name =
            source_file->file_name().base_name() == "jsconfig.json" ? Str("jsconfig.json") : "tsconfig.json";
        auto errors = slice_of<Ast::Diagnostic*>(create_diagnostic_for_node_in_source_file(
            source_file, root_expression, Diagnostics::The_root_value_of_a_0_file_must_be_an_object,
            Args(base_file_name)));
        if (Ast::is_array_literal_expression(root_expression)) {
            if (auto first_object = Core::find(root_expression->elements(), Ast::is_object_literal_expression))
                return convert_to_json(source_file, first_object, json_conversion_notifier);
        }
        return {Any(create<JsonMap>()), errors};
    }
    return convert_to_json(source_file, root_expression, json_conversion_notifier);
}

static bool is_list_value(const Any& value) { return value.is<Slice<Any>>() || value.is<Slice<Str>>(); }

bool is_compiler_options_value(CommandLineOption* option, Any value) {
    if (option) {
        if (value == nullptr) return !option->disallow_null_or_undefined();
        if (option->kind == "list") return is_list_value(value);
        if (option->kind == "listOrElement") {
            if (is_list_value(value)) return true;
            else return is_compiler_options_value(option->elements(), value);
        }
        if (option->kind == "string") return value.is<Str>();
        if (option->kind == "boolean") return value.is<bool>();
        if (option->kind == "number") return value.is<double>();
        if (option->kind == "object") return value.is<JsonMap*>();
        if (option->kind == "enum" && value.is<Str>()) return true;
    }
    return false;
}

Tup2<Slice<Any>, Slice<Ast::Diagnostic*>> convert_json_option_of_list_type(CommandLineOption* option, Any values,
                                                                           TsPath::RootedDirectoryPath base_path,
                                                                           Ast::PropertyAssignment* property_assignment,
                                                                           Ast::Node* value_expression,
                                                                           Ast::SourceFile* source_file) {
    Ast::Node* expression{};
    Slice<Ast::Diagnostic*> errors{};
    if (auto [values2, ok] = as_ok<Slice<Any>>(values); ok) {
        auto mapped_values = Core::map_index<Any, Any>(values2, [&](Any v, int index) -> Any {
            if (value_expression) expression = value_expression->elements()[index];
            auto [result, err] =
                convert_json_option(option->elements(), v, base_path, property_assignment, expression, source_file);
            errors.push_all(err);
            return result;
        });
        auto filtered_values = mapped_values;
        if (!option->list_preserve_falsy_values) {
            filtered_values = Core::filter(mapped_values, [&](Any v) {
                return (v != nullptr && v != Any(false) && v != Any(double(0)) && v != Any(""));
            });
        }
        return {filtered_values, errors};
    }
    return {nullptr, errors};
}

bool starts_with_config_dir_template(Str value) {
    return Strings::has_prefix(Strings::to_lower(value), Strings::to_lower(config_dir_template));
}

bool is_network_path_value(Str value, TsPath::RootedDirectoryPath base_path) {
    return TsPath::is_network_path(TsPath::get_normalized_absolute_path(value, base_path));
}

Tup2<Any, Slice<Ast::Diagnostic*>> convert_json_option(CommandLineOption* opt, Any value,
                                                       TsPath::RootedDirectoryPath base_path,
                                                       Ast::PropertyAssignment* property_assignment,
                                                       Ast::Node* value_expression, Ast::SourceFile* source_file) {
    auto wrong = [&](Ast::Node* node, Diagnostics::Message* message,
                     Slice<Any> args) -> Tup2<Any, Slice<Ast::Diagnostic*>> {
        return {nullptr,
                slice_of<Ast::Diagnostic*>(create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(
                    source_file, node, message, args))};
    };
    if (opt->is_command_line_only)
        return wrong(property_assignment ? property_assignment->name() : nullptr,
                     Diagnostics::Option_0_can_only_be_specified_on_command_line, Args(opt->name));
    if (!is_compiler_options_value(opt, value))
        return wrong(value_expression, Diagnostics::Compiler_option_0_requires_a_value_of_type_1,
                     Args(opt->name, get_compiler_option_value_type_string(opt)));
    bool is_list = is_list_value(value);
    if (opt->kind == command_line_option_type_list || opt->kind == command_line_option_type_list_or_element && is_list)
        return convert_json_option_of_list_type(opt, value, base_path, property_assignment, value_expression,
                                                source_file);
    if (opt->kind == command_line_option_type_list_or_element)
        return convert_json_option(opt->elements(), value, base_path, property_assignment, value_expression,
                                   source_file);
    if (value == nullptr) return {nullptr, nullptr};
    if (opt->kind == command_line_option_type_enum)
        return convert_json_option_of_enum_type(opt, as<Str>(value), value_expression, source_file);
    if (!command_line_option_path_kind_is_rooted(opt->path_kind)) return {value, nullptr};
    auto path = TsPath::normalize_slashes(as<Str>(value));
    if (is_network_path_value(path, base_path))
        return wrong(value_expression, Diagnostics::Network_path_0_is_not_supported, Args(as<Str>(value)));
    if (!starts_with_config_dir_template(path)) path = TsPath::get_normalized_absolute_path(path, base_path);
    return {Any(path == "" ? Str(".") : path), nullptr};
}

Tup2<Slice<TsPath::RootedFilePath>, Slice<Ast::Diagnostic*>> get_extends_config_path_or_array(
    Any value, Vfs::FS* fs, TsPath::RootedDirectoryPath base_path, TsPath::RootedFilePath config_file_name,
    Ast::PropertyAssignment* property_assignment, Ast::Node* value_expression, Ast::SourceFile* source_file) {
    Slice<TsPath::RootedFilePath> extended_config_path_array{};
    auto new_base = base_path;
    if (config_file_name != "") new_base = config_file_name.directory();
    if (value == nullptr) {
        auto [_1, errors] = convert_json_option(extends_option_declaration, value, base_path, property_assignment,
                                                value_expression, source_file);
        return {extended_config_path_array, errors};
    }
    if (value.is<Str>()) {
        auto [val, err] = get_extends_config_path(as<Str>(value), fs, new_base, value_expression, source_file);
        if (val != "") extended_config_path_array.push(val);
        return {extended_config_path_array, err};
    }
    Slice<Ast::Diagnostic*> errors{};
    if (is_list_value(value)) {
        for (auto [index, file_name] : enumerate(as<Slice<Any>>(value))) {
            Ast::Node* expression = nullptr;
            if (value_expression) expression = value_expression->elements()[index];
            if (is_string_value(file_name)) {
                auto [val, err] = get_extends_config_path(as<Str>(file_name), fs, new_base, expression, source_file);
                if (val != "") extended_config_path_array.push(val);
                errors.push_all(err);
            } else {
                auto [_3, err] = convert_json_option(extends_option_declaration->elements(), file_name, base_path,
                                                     property_assignment, expression, source_file);
                errors.push_all(err);
            }
        }
    } else {
        tie(ignore, errors) = convert_json_option(extends_option_declaration, value, base_path, property_assignment,
                                                  value_expression, source_file);
    }
    return {extended_config_path_array, errors};
}

Tup2<TsPath::RootedFilePath, Slice<Ast::Diagnostic*>> get_extends_config_path(Str extended_config, Vfs::FS* fs,
                                                                              TsPath::RootedDirectoryPath base_path,
                                                                              Ast::Node* value_expression,
                                                                              Ast::SourceFile* source_file) {
    extended_config = TsPath::normalize_slashes(extended_config);
    auto wrong = [&](Diagnostics::Message* message, Str arg) -> Tup2<TsPath::RootedFilePath, Slice<Ast::Diagnostic*>> {
        return {"",
                slice_of<Ast::Diagnostic*>(create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(
                    source_file, value_expression, message, Args(arg)))};
    };
    if (is_network_path_value(extended_config, base_path))
        return wrong(Diagnostics::Network_path_0_is_not_supported, extended_config);
    if (TsPath::is_rooted_disk_path(extended_config) || Strings::has_prefix(extended_config, "./")
        || Strings::has_prefix(extended_config, "../")) {
        auto path = TsPath::to_rooted_file_path(extended_config, base_path);
        if (fs->file_exists(path) || path.extension_is(TsPath::extension_json)) return {path, nullptr};
        path = path.append_suffix(TsPath::extension_json);
        if (fs->file_exists(path)) return {path, nullptr};
        return wrong(Diagnostics::File_0_not_found, extended_config);
    }
    if (auto resolved = Module::resolve_config(extended_config, base_path.resolve_file("tsconfig.json"), fs);
        Module::ResolvedModule::is_resolved(resolved))
        return {resolved->resolved_file_name, nullptr};
    if (extended_config == "") return wrong(Diagnostics::Compiler_option_0_cannot_be_given_an_empty_string, "extends");
    return wrong(Diagnostics::File_0_not_found, extended_config);
}

CommandLineOption* CommandLineOptionNameMap::get(Str name) {
    auto [opt, ok] = (*this).find(name);
    if (!ok) tie(opt, ignore) = (*this).find(Strings::to_lower(name));
    return opt;
}

CommandLineOption* CommandLineOptionNameMap::get_spelling_suggestion(Str name) {
    return Core::get_spelling_suggestion<CommandLineOption*>(
        name, Maps::values(*this), [&](CommandLineOption* option) -> Str { return option->name; },
        [&](CommandLineOption* a, CommandLineOption* b) -> int { return Strings::compare(a->name, b->name); });
}

CommandLineOptionNameMap command_line_options_to_map(Slice<CommandLineOption*> compiler_options) {
    auto result = make_map<Str, CommandLineOption*>(len(compiler_options) * 2);
    for (int i = 0; i < len(compiler_options); ++i) {
        result.set(compiler_options[i]->name, compiler_options[i]);
        result.set(Strings::to_lower(compiler_options[i]->name), compiler_options[i]);
    }
    return result;
}

Tup2<Any, Slice<Ast::Diagnostic*>> convert_array_literal_expression_to_json(Ast::SourceFile* source_file,
                                                                            Slice<Ast::Node*> elements,
                                                                            CommandLineOption* element_option) {
    if (len(elements) == 0) return {Any(slice_of<Any>()), nullptr};
    Slice<Ast::Diagnostic*> errors{};
    Slice<Any> value{};
    for (auto element : elements) {
        auto [converted_value, err] = convert_property_value_to_json(source_file, element, element_option, nullptr);
        errors.push_all(err);
        if (converted_value != nullptr) value.push(converted_value);
    }
    return {Any(value), errors};
}

Tup2<JsonMap*, Slice<Ast::Diagnostic*>> convert_object_literal_expression_to_json(
    Ast::SourceFile* source_file, Ast::ObjectLiteralExpression* node, CommandLineOption* object_option,
    JsonConversionNotifier* json_conversion_notifier) {
    JsonMap* result{};
    result = create<JsonMap>();
    Slice<Ast::Diagnostic*> errors{};
    for (auto element : node->properties->nodes) {
        if (element->kind != Ast::KindPropertyAssignment) {
            errors.push(
                Ast::new_diagnostic(source_file, element->loc, Diagnostics::Property_assignment_expected, nullptr));
            continue;
        }
        if (auto token = element->question_token(); token) {
            errors.push(Ast::new_diagnostic(source_file, token->loc,
                                            Diagnostics::The_0_modifier_can_only_be_used_in_TypeScript_files,
                                            Args(Str("?"))));
        }
        Str text_of_key = "";
        if (!Ast::is_computed_non_literal_name(element->name()))
            tie(text_of_key, ignore) = Ast::try_get_text_of_property_name(element->name());
        auto key_text = text_of_key;
        CommandLineOption* option = nullptr;
        if (key_text != "" && object_option && object_option->element_options != nullptr) {
            option = object_option->element_options.get(key_text);
            if (option && option->name != key_text) option = nullptr;
        }
        auto [value, err] = convert_property_value_to_json(source_file, element->as_property_assignment()->initializer,
                                                           option, json_conversion_notifier);
        errors.push_all(err);
        if (key_text != "") {
            result->set(key_text, value);
            if (json_conversion_notifier) {
                auto [_3, err] = json_conversion_notifier->on_property_set(
                    key_text, value, element->as_property_assignment(), object_option, option);
                errors.push_all(err);
            }
        }
    }
    return {result, errors};
}

Tup2<Any, Slice<Ast::Diagnostic*>> convert_to_json(Ast::SourceFile* source_file, Ast::Node* root_expression,
                                                   JsonConversionNotifier* json_conversion_notifier) {
    if (!root_expression) return {Any(Unit{}), nullptr};
    CommandLineOption* root_options = json_conversion_notifier ? json_conversion_notifier->root_options : nullptr;
    return convert_property_value_to_json(source_file, root_expression, root_options, json_conversion_notifier);
}

bool is_double_quoted_string(Ast::Node* node) { return Ast::is_string_literal(node); }

Tup2<Any, Slice<Ast::Diagnostic*>> convert_property_value_to_json(Ast::SourceFile* source_file,
                                                                  Ast::Node* value_expression,
                                                                  CommandLineOption* option,
                                                                  JsonConversionNotifier* json_conversion_notifier) {
    switch (value_expression->kind) {
        case Ast::KindTrueKeyword: return {Any(true), nullptr};
        case Ast::KindFalseKeyword: return {Any(false), nullptr};
        case Ast::KindNullKeyword: return {nullptr, nullptr};
        case Ast::KindStringLiteral:
            if (!is_double_quoted_string(value_expression)) {
                return {Any(value_expression->text()),
                        slice_of<Ast::Diagnostic*>(
                            Ast::new_diagnostic(source_file, value_expression->loc,
                                                Diagnostics::String_literal_with_double_quotes_expected, nullptr))};
            }
            return {Any(value_expression->text()), nullptr};
        case Ast::KindNumericLiteral: return {Any(double(JsNum::from_string(value_expression->text()))), nullptr};
        case Ast::KindPrefixUnaryExpression:
            if (value_expression->as_prefix_unary_expression()->operator_ != Ast::KindMinusToken
                || value_expression->as_prefix_unary_expression()->operand->kind != Ast::KindNumericLiteral) {
                break;
            }
            return {Any(double(-JsNum::from_string(value_expression->as_prefix_unary_expression()->operand->text()))),
                    nullptr};
        case Ast::KindObjectLiteralExpression: {
            auto object_literal_expression = value_expression->as_object_literal_expression();
            return convert_object_literal_expression_to_json(source_file, object_literal_expression, option,
                                                             json_conversion_notifier);
        }
        case Ast::KindArrayLiteralExpression: {
            auto [result, errors] =
                convert_array_literal_expression_to_json(source_file, value_expression->elements(), option);
            return {result, errors};
        }
    }
    Slice<Ast::Diagnostic*> errors{};
    if (option) {
        errors = slice_of<Ast::Diagnostic*>(Ast::new_diagnostic(
            source_file, value_expression->loc, Diagnostics::Compiler_option_0_requires_a_value_of_type_1,
            Args(option->name, get_compiler_option_value_type_string(option))));
    } else {
        errors = slice_of<Ast::Diagnostic*>(Ast::new_diagnostic(
            source_file, value_expression->loc,
            Diagnostics::
                Property_value_can_only_be_string_literal_numeric_literal_true_false_null_object_literal_or_array_literal,
            nullptr));
    }
    return {nullptr, errors};
}

Tup2<Any, Slice<Ast::Diagnostic*>> convert_to_object(Ast::SourceFile* source_file) {
    Ast::Node* root_expression{};
    if (len(source_file->statements->nodes) != 0) root_expression = source_file->statements->nodes[0]->expression();
    return convert_to_json(source_file, root_expression, nullptr);
}

Tup2<TsConfigSourceFile*, Slice<Ast::Diagnostic*>> read_json_config_file(TsPath::RootedFilePath file_name,
                                                                         TsPath::PathKey path, Vfs::FS* fs) {
    Slice<Ast::Diagnostic*> errors = slice_of<Ast::Diagnostic*>();
    auto text = try_read_file(file_name, fs, errors);
    auto options = Ast::SourceFileParseOptions{.file_name = file_name, .path_key = path};
    if (text != "")
        return {
            create(TsConfigSourceFile{.source_file = Parser::parse_source_file(options, text, Core::ScriptKindJSON)}),
            errors};
    auto factory = create<Ast::NodeFactory>();
    auto no_statements = factory->new_node_list(slice_of<Ast::Node*>());
    auto end_of_file = factory->new_token(Ast::KindEndOfFile);
    auto file = factory->new_source_file(options, "", no_statements, end_of_file)->as_source_file();
    file->set_diagnostics(errors);
    return {create(TsConfigSourceFile{.source_file = file}), errors};
}

Tup2<ParsedTsconfig*, Slice<Ast::Diagnostic*>> get_extended_config(TsConfigSourceFile* source_file,
                                                                   TsPath::RootedFilePath extended_config_file_name,
                                                                   Vfs::FS* fs, Slice<TsPath::PathKey> resolution_stack,
                                                                   ExtendedConfigCache* extended_config_cache,
                                                                   ExtendsResult* result) {
    Slice<Ast::Diagnostic*> errors{};
    auto extended_config_path = TsPath::to_path_key(extended_config_file_name);
    ExtendedConfigCacheEntry* cache_entry{};
    if (extended_config_cache != nullptr && !Slices::contains(resolution_stack, extended_config_path))
        cache_entry = extended_config_cache->get_extended_config(extended_config_file_name, extended_config_path,
                                                                 resolution_stack, fs);
    else
        cache_entry = parse_extended_config(extended_config_file_name, extended_config_path, resolution_stack, fs,
                                            extended_config_cache);
    if (len(cache_entry->errors) > 0) errors.push_all(cache_entry->errors);
    if (cache_entry->extended_result) {
        result->extended_source_files.add(cache_entry->extended_result->source_file->file_name());
        for (auto extended_source_file : cache_entry->extended_result->extended_source_files)
            result->extended_source_files.add(extended_source_file);
    }
    return {cache_entry->extended_config, errors};
}

ExtendedConfigCacheEntry* parse_extended_config(TsPath::RootedFilePath file_name, TsPath::PathKey path,
                                                Slice<TsPath::PathKey> resolution_stack, Vfs::FS* fs,
                                                ExtendedConfigCache* extended_config_cache) {
    auto [extended_result, read_errors] = read_json_config_file(file_name, path, fs);
    auto entry = create(ExtendedConfigCacheEntry{.extended_result = extended_result});
    if (len(read_errors) > 0) {
        entry->errors = read_errors;
        return entry;
    }
    if (auto parse_diagnostics = extended_result->source_file->diagnostics(); len(parse_diagnostics) > 0) {
        entry->errors = parse_diagnostics;
        return entry;
    }
    tie(entry->extended_config, entry->errors) =
        parse_config(extended_result, fs, file_name.directory(), file_name, resolution_stack, extended_config_cache);
    return entry;
}

Tup2<ParsedTsconfig*, Slice<Ast::Diagnostic*>> parse_config(TsConfigSourceFile* source_file, Vfs::FS* fs,
                                                            TsPath::RootedDirectoryPath base_path,
                                                            TsPath::RootedFilePath config_file_name,
                                                            Slice<TsPath::PathKey> resolution_stack,
                                                            ExtendedConfigCache* extended_config_cache) {
    auto resolved_path = TsPath::to_path_key(base_path);
    if (config_file_name != "") resolved_path = TsPath::to_path_key(config_file_name);
    Slice<Ast::Diagnostic*> errors{};
    if (Slices::contains(resolution_stack, resolved_path)) {
        errors.push(Ast::new_compiler_diagnostic(
            Diagnostics::Circularity_detected_while_resolving_configuration_Colon_0,
            Args(Strings::join(append(Core::map<TsPath::PathKey, Str>(
                                          resolution_stack.from(Slices::index(resolution_stack, resolved_path)),
                                          [](TsPath::PathKey s_) -> Str { return s_.as_string(); }),
                                      resolved_path.as_string()),
                               " -> "))));
        auto [raw_result, err] = convert_to_object(source_file->source_file);
        errors.push_all(err);
        return {create(ParsedTsconfig{.raw = raw_result}), errors};
    }
    auto [own_config, err] =
        parse_own_config_of_json_source_file(source_file->source_file, fs, base_path, config_file_name);
    errors.push_all(err);
    own_config->content_mapper_source_file = source_file->source_file;
    if (own_config->options && own_config->options->compiler_options->paths)
        own_config->options->compiler_options->paths_base_path = base_path;
    auto apply_extended_config = [&](ExtendsResult* result, TsPath::RootedFilePath extended_config_path) {
        auto [extended_config, extended_errors] =
            get_extended_config(source_file, extended_config_path, fs, resolution_stack, extended_config_cache, result);
        errors.push_all(extended_errors);
        if (extended_config && extended_config->options) {
            auto extends_raw = extended_config->raw;
            Str relative_difference = "";
            auto rebase_extended_specs = [&](Slice<Any> specs) -> Slice<Any> {
                return Core::map<Any, Any>(specs, [&](Any value) -> Any {
                    auto [spec, is_string] = as_ok<Str>(value);
                    if (!is_string || starts_with_config_dir_template(spec) || TsPath::is_rooted_disk_path(spec))
                        return value;
                    if (relative_difference == "")
                        relative_difference =
                            TsPath::convert_to_relative_path(extended_config_path.directory().as_string(), base_path);
                    return Any(TsPath::combine_paths(relative_difference, slice_of<Str>(spec)));
                });
            };
            auto own_raw = as<JsonMap*>(own_config->raw), raw = as<JsonMap*>(extends_raw);
            auto inherit = [&](Str name, Slice<Any>& specs) {
                if (own_raw && own_raw->has(name) || !raw) return;
                if (auto extended = as<Slice<Any>>(raw->get_or_zero(name)); extended != nullptr)
                    specs = rebase_extended_specs(extended);
            };
            inherit("include", result->include);
            inherit("exclude", result->exclude);
            inherit("files", result->files);
            if (raw && raw->has("contentMappers"))
                result->content_mapper_source_file = extended_config->content_mapper_source_file;
            if (raw && own_raw && as<bool>(raw->get_or_zero("compileOnSave")) && !own_raw->has("compileOnSave"))
                own_raw->set("compileOnSave", Any(true));
            merge_parsed_compiler_options(result->options, extended_config->options, extends_raw);
        }
    };
    if (len(own_config->extended_config_paths) != 0) {
        resolution_stack.push(resolved_path);
        ExtendsResult* result = create(
            ExtendsResult{.options = create(ParsedCompilerOptions{.compiler_options = create<Core::CompilerOptions>(),
                                                                  .unresolved_paths = make_map<Str, Any>()})});
        for (auto extended_config_path : own_config->extended_config_paths)
            apply_extended_config(result, extended_config_path);
        auto inherit = [&](Str name, Slice<Any> specs) {
            if (specs != nullptr) as<JsonMap*>(own_config->raw)->set(name, Any(specs));
        };
        inherit("include", result->include);
        inherit("exclude", result->exclude);
        inherit("files", result->files);
        for (auto [extended_source_file, _] : result->extended_source_files.m) {
            if (TsPath::to_path_key(extended_source_file) != resolved_path) {
                source_file->extended_source_files = Core::insert_sorted(
                    source_file->extended_source_files, extended_source_file, Cmp::compare<TsPath::RootedFilePath>);
            }
        }
        own_config->options = merge_parsed_compiler_options(result->options, own_config->options, own_config->raw);
    }
    return {own_config, errors};
}

bool is_string_value(Any value) { return is<Str>(value); }

ParsedCommandLine* parse_json_config_file_content_worker(
    TsConfigSourceFile* source_file, Vfs::FS* fs, TsPath::RootedDirectoryPath base_path,
    Core::CompilerOptions* existing_options, JsonMap* existing_options_raw, TsPath::RootedFilePath config_file_name,
    Slice<TsPath::PathKey> resolution_stack, ExtendedConfigCache* extended_config_cache) {
    auto base_directory = base_path;
    TsPath::RootedDirectoryPath base_path_for_file_names =
        config_file_name != "" ? config_file_name.directory() : base_directory;
    Slice<Ast::Diagnostic*> errors{};
    ParsedTsconfig* parsed_config{};
    tie(parsed_config, errors) =
        parse_config(source_file, fs, base_directory, config_file_name, resolution_stack, extended_config_cache);
    merge_parsed_compiler_options(parsed_config->options,
                                  create(ParsedCompilerOptions{.compiler_options = existing_options}),
                                  Any(existing_options_raw));
    handle_option_config_dir_template_substitution(parsed_config->options, base_path_for_file_names);
    if (config_file_name != "" && parsed_config->options)
        parsed_config->options->compiler_options->config_file_path = config_file_name;
    auto raw = as<JsonMap*>(parsed_config->raw);
    if (!raw) raw = create<JsonMap>();
    auto list_of = [&](Str name) { return as_ok<Slice<Any>>(raw->get_or_zero(name)); };
    auto references = list_of("references").a, file_specs = list_of("files").a, include_specs = list_of("include").a;
    auto [exclude_specs, has_exclude] = list_of("exclude");
    if (file_specs != nullptr && len(file_specs) == 0 && len(references) == 0
        && raw->get_or_zero("extends") == nullptr) {
        auto files = for_each_ts_config_prop_array<Ast::Node>(
            source_file->source_file, "files",
            [&](Ast::PropertyAssignment* property) -> Ast::Node* { return property->initializer; });
        errors.push(create_diagnostic_for_node_in_source_file(
            source_file->source_file, files, Diagnostics::The_files_list_in_config_file_0_is_empty,
            Args(config_file_name != "" ? config_file_name.as_string() : "tsconfig.json")));
    }
    if (!has_exclude && parsed_config->options)
        for (Str directory : {parsed_config->options->compiler_options->out_dir,
                              parsed_config->options->compiler_options->declaration_dir})
            if (directory != "") exclude_specs.push(Any(directory));
    bool is_default_include_spec = file_specs == nullptr && include_specs == nullptr;
    if (is_default_include_spec) include_specs = slice_of<Any>(Any(default_include_spec));
    auto validated = [&](Slice<Any> specs, bool disallow_trailing_recursion, Str key) {
        auto [valid, wrong] =
            validate_specs(specs, disallow_trailing_recursion, base_path_for_file_names, source_file->source_file, key);
        errors.push_all(wrong);
        return valid;
    };
    auto validated_include_specs_before_substitution = validated(include_specs, true, "include");
    auto validated_include_specs = get_substituted_string_array_with_config_dir_template<TsPath::PathPattern>(
        validated_include_specs_before_substitution, base_path_for_file_names);
    auto validated_exclude_specs = get_substituted_string_array_with_config_dir_template<TsPath::PathPattern>(
        validated(exclude_specs, false, "exclude"), base_path_for_file_names);
    Slice<TsPath::FileSpec> validated_files_spec_before_substitution{};
    for (auto value : file_specs) {
        auto [spec, ok] = as_ok<Str>(value);
        if (!ok) continue;
        if (is_network_path_value(spec, base_path_for_file_names))
            errors.push(create_diagnostic_for_spec(source_file->source_file, "files",
                                                   Diagnostics::Network_path_0_is_not_supported, spec));
        else validated_files_spec_before_substitution.push(spec);
    }
    auto validated_files_spec = get_substituted_string_array_with_config_dir_template<TsPath::FileSpec>(
        validated_files_spec_before_substitution, base_path_for_file_names);
    auto validated_file_names = make_slice<TsPath::RootedFilePath>(len(validated_files_spec));
    auto file_spec_by_path = make_map<TsPath::PathKey, TsPath::FileSpec>(len(validated_files_spec));
    for (auto [i, spec] : enumerate(validated_files_spec)) {
        TsPath::RootedFilePath file_name{};
        if (spec == "") file_name = base_path_for_file_names;
        else file_name = TsPath::to_rooted_file_path(spec.as_string(), base_path_for_file_names);
        validated_file_names[i] = file_name;
        auto path = TsPath::to_path_key(file_name);
        if (!file_spec_by_path.has(path)) file_spec_by_path.set(path, validated_files_spec_before_substitution[i]);
    }
    auto specs = create(
        ConfigFileSpecs{.validated_file_names = validated_file_names,
                        .file_spec_by_path = file_spec_by_path,
                        .validated_include_specs = validated_include_specs,
                        .validated_exclude_specs = validated_exclude_specs,
                        .validated_include_specs_before_substitution = validated_include_specs_before_substitution,
                        .is_default_include_spec = is_default_include_spec});
    if (len(list_of("contentMappers").a) > 0) {
        auto file = parsed_config->content_mapper_source_file;
        auto key = for_each_ts_config_prop_array<Ast::Node>(
            file, "contentMappers", [&](Ast::PropertyAssignment* property) -> Ast::Node* { return property->name(); });
        errors.push(create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(
            file, key, Diagnostics::Content_mappers_require_the_runExternalCode_command_line_flag_to_be_enabled,
            nullptr));
    }
    auto [file_names, literal_file_names_len] = get_file_names_from_config_specs(
        *specs, base_path_for_file_names, parsed_config->options->compiler_options, fs);
    if (len(file_names) == 0 && !raw->has("files") && !raw->has("references") && len(resolution_stack) == 0)
        errors.push(Ast::new_compiler_diagnostic(
            Diagnostics::No_inputs_were_found_in_config_file_0_Specified_include_paths_were_1_and_exclude_paths_were_2,
            Args(config_file_name, Core::stringify_json(Any(include_specs)),
                 Core::stringify_json(Any(exclude_specs)))));
    Slice<Core::ProjectReference*> project_references{};
    for (auto [index, reference] : enumerate(references)) {
        auto fields = as<JsonMap*>(reference);
        if (!fields) continue;
        auto wrong = [&](Str property, Diagnostics::Message* message, Slice<Any> args) {
            errors.push(create_diagnostic_at_project_reference_property(source_file, index, property, message, args));
        };
        auto [path, is_text] = as_ok<Str>(fields->get_or_zero("path"));
        auto circular = fields->get_or_zero("circular");
        if (!is_text) {
            wrong("path", Diagnostics::Compiler_option_0_requires_a_value_of_type_1,
                  Args(Str("reference.path"), Str("string")));
        } else if (path == "") {
            wrong("path", Diagnostics::Compiler_option_0_cannot_be_given_an_empty_string, Args(Str("reference.path")));
        } else if (is_network_path_value(path, base_path_for_file_names)) {
            wrong("path", Diagnostics::Network_path_0_is_not_supported, Args(path));
        } else {
            if (fields->has("circular") && !is<bool>(circular))
                wrong("circular", Diagnostics::Compiler_option_0_requires_a_value_of_type_1,
                      Args(Str("reference.circular"), Str("boolean")));
            project_references.push(
                create(Core::ProjectReference{.path = TsPath::to_rooted_path(path, base_path_for_file_names),
                                              .original_path = path,
                                              .circular = as<bool>(circular)}));
        }
    }
    return build<ParsedCommandLine>([&](ParsedCommandLine& o_) {
        o_.parsed_config = create(ParsedOptions{.compiler_options = parsed_config->options->compiler_options,
                                                .file_names = file_names,
                                                .project_references = project_references});
        o_.config_file = source_file;
        o_.raw = parsed_config->raw;
        o_.errors = errors;
        o_.config_file_specs = specs;
        o_.base_directory_ = base_path_for_file_names;
        o_.literal_file_names_len = literal_file_names_len;
    });
}

Ast::Diagnostic* create_diagnostic_for_spec(Ast::SourceFile* json_source_file, Str spec_key,
                                            Diagnostics::Message* message, Str spec) {
    auto element = get_ts_config_prop_array_element_value(json_source_file, spec_key, spec);
    Ast::Node* node = element ? element->as_node() : nullptr;
    return create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(json_source_file, node, message,
                                                                            Args(spec));
}

Tup2<Slice<TsPath::PathPattern>, Slice<Ast::Diagnostic*>> validate_specs(Slice<Any> specs,
                                                                         bool disallow_trailing_recursion,
                                                                         TsPath::RootedDirectoryPath base_path,
                                                                         Ast::SourceFile* json_source_file,
                                                                         Str spec_key) {
    Slice<Ast::Diagnostic*> errors{};
    Slice<TsPath::PathPattern> final_specs{};
    for (auto value : specs) {
        auto [spec, ok] = as_ok<Str>(value);
        if (!ok) continue;
        if (auto diag = spec_to_diagnostic(spec, disallow_trailing_recursion, base_path))
            errors.push(create_diagnostic_for_spec(json_source_file, spec_key, diag, spec));
        else final_specs.push(spec);
    }
    return {final_specs, errors};
}

Diagnostics::Message* spec_to_diagnostic(Str spec, bool disallow_trailing_recursion,
                                         TsPath::RootedDirectoryPath base_path) {
    if (Strings::has_prefix(TsPath::get_normalized_absolute_path(spec, base_path), "//"))
        return Diagnostics::Network_path_0_is_not_supported;
    if (disallow_trailing_recursion && invalid_trailing_recursion(spec))
        return Diagnostics::File_specification_cannot_end_in_a_recursive_directory_wildcard_Asterisk_Asterisk_Colon_0;
    if (invalid_dot_dot_after_recursive_wildcard(spec)) {
        return Diagnostics::
            File_specification_cannot_contain_a_parent_directory_that_appears_after_a_recursive_directory_wildcard_Asterisk_Asterisk_Colon_0;
    }
    return nullptr;
}

bool invalid_trailing_recursion(Str spec) {
    auto s = Strings::trim_suffix(spec, "/");
    return s == "**" || Strings::has_suffix(s, "/**");
}

bool invalid_dot_dot_after_recursive_wildcard(Str s) {
    int wildcard_index = Strings::has_prefix(s, "**/") ? 0 : Strings::index(s, "/**/");
    if (wildcard_index == -1) return false;
    return (Strings::has_suffix(s, "/..") ? len(s) : Strings::last_index(s, "/../")) > wildcard_index;
}

Ast::StringLiteral* get_ts_config_prop_array_element_value(Ast::SourceFile* ts_config_source_file, Str prop_key,
                                                           Str element_value) {
    Func<Ast::Node*(Ast::PropertyAssignment*)> callback =
        get_callback_for_finding_property_assignment_by_value(element_value);
    return for_each_ts_config_prop_array<Ast::StringLiteral>(
        ts_config_source_file, prop_key, [&](Ast::PropertyAssignment* property) -> Ast::StringLiteral* {
            if (auto value = callback(property); value) return value->as_string_literal();
            return nullptr;
        });
}

template <class T, class F2>
T* for_each_ts_config_prop_array(Ast::SourceFile* ts_config_source_file, Str prop_key, const F2& callback) {
    if (ts_config_source_file)
        return for_each_property_assignment<T>(get_ts_config_object_literal_expression(ts_config_source_file), prop_key,
                                               callback, nullptr);
    return nullptr;
}

Ast::Diagnostic* create_diagnostic_at_reference_syntax(ParsedCommandLine* config, int index,
                                                       Diagnostics::Message* message, Slice<Any> args) {
    if (!config->config_file) return nullptr;
    return for_each_ts_config_prop_array<Ast::Diagnostic>(
        config->config_file->source_file, "references", [&](Ast::PropertyAssignment* property) -> Ast::Diagnostic* {
            if (Ast::is_array_literal_expression(property->initializer)) {
                auto value = property->initializer->elements();
                if (len(value) > index)
                    return create_diagnostic_for_node_in_source_file(config->config_file->source_file, value[index],
                                                                     message, args);
            }
            return nullptr;
        });
}

Ast::Diagnostic* create_diagnostic_at_project_reference_property(TsConfigSourceFile* source_file, int index,
                                                                 Str property_name, Diagnostics::Message* message,
                                                                 Slice<Any> args) {
    Ast::Node* node{};
    if (source_file) {
        node = for_each_ts_config_prop_array<Ast::Node>(
            source_file->source_file, "references", [&](Ast::PropertyAssignment* property) -> Ast::Node* {
                if (Ast::is_array_literal_expression(property->initializer)) {
                    auto elements = property->initializer->elements();
                    if (len(elements) > index && Ast::is_object_literal_expression(elements[index])) {
                        {
                            auto property_node = for_each_property_assignment<Ast::Node>(
                                elements[index]->as_object_literal_expression(), property_name,
                                [&](Ast::PropertyAssignment* property) -> Ast::Node* { return property->initializer; },
                                nullptr);
                            if (property_node) return property_node;
                        }
                        return elements[index];
                    }
                }
                return nullptr;
            });
    }
    return create_diagnostic_for_node_in_source_file_or_compiler_diagnostic(source_file->source_file, node, message,
                                                                            args);
}

Func<Ast::Node*(Ast::PropertyAssignment*)> get_callback_for_finding_property_assignment_by_value(Str value) {
    return own([=](Ast::PropertyAssignment* property) mutable -> Ast::Node* {
        if (Ast::is_array_literal_expression(property->initializer)) {
            return Core::find(property->initializer->elements(), [&](Ast::Node* element) {
                return Ast::is_string_literal(element) && element->text() == value;
            });
        }
        return nullptr;
    });
}

Ast::Node* get_options_syntax_by_array_element_value(Ast::ObjectLiteralExpression* object_literal, Str prop_key,
                                                     Str element_value) {
    return for_each_property_assignment<Ast::Node>(
        object_literal, prop_key, get_callback_for_finding_property_assignment_by_value(element_value), nullptr);
}

template <class T, class F2>
T* for_each_property_assignment(Ast::ObjectLiteralExpression* object_literal, Str key, const F2& callback,
                                Slice<Str> key2) {
    if (object_literal) {
        for (auto property : object_literal->properties->nodes) {
            if (!Ast::is_property_assignment(property)) continue;
            if (auto [prop_name, ok] = Ast::try_get_text_of_property_name(property->name()); ok) {
                if (prop_name == key || len(key2) > 0 && key2[0] == prop_name)
                    return callback(property->as_property_assignment());
            }
        }
    }
    return nullptr;
}

Ast::ObjectLiteralExpression* get_ts_config_object_literal_expression(Ast::SourceFile* ts_config_source_file) {
    if (ts_config_source_file && ts_config_source_file->statements
        && len(ts_config_source_file->statements->nodes) > 0) {
        auto expression = ts_config_source_file->statements->nodes[0]->expression();
        if (Ast::is_object_literal_expression(expression)) return expression->as_object_literal_expression();
    }
    return nullptr;
}

Str get_substituted_path_with_config_dir_template(Str value, TsPath::RootedDirectoryPath base_path) {
    return TsPath::get_normalized_absolute_path(Strings::replace(value, config_dir_template, "./", 1), base_path);
}

template <class T>
Slice<T> get_substituted_string_array_with_config_dir_template(Slice<T> list, TsPath::RootedDirectoryPath base_path) {
    Slice<T> result{};
    for (auto [i, element] : enumerate(list)) {
        if (starts_with_config_dir_template(Str(element))) {
            if (result == nullptr) result = Slices::clone(list);
            result[i] = get_substituted_path_with_config_dir_template(Str(element), base_path);
        }
    }
    return result != nullptr ? result : list;
}

Tup2<Slice<TsPath::RootedFilePath>, int> get_file_names_from_config_specs(ConfigFileSpecs config_file_specs,
                                                                          TsPath::RootedDirectoryPath base_path,
                                                                          Core::CompilerOptions* options,
                                                                          Vfs::FS* host) {
    using Files = Collections::OrderedMap<TsPath::PathKey, TsPath::RootedFilePath>;
    Files literal_files{}, wildcard_files{}, wildcard_json_files{};
    auto includes = config_file_specs.validated_include_specs;
    auto supported_extensions = get_supported_extensions(options);
    for (auto file : config_file_specs.validated_file_names) literal_files.set(TsPath::to_path_key(file), file);
    auto has_file = [&](TsPath::PathKey key) { return literal_files.has(key) || wildcard_files.has(key); };
    auto comes_first = [&](TsPath::RootedFilePath file) -> bool {
        auto extension = file.extension();
        auto group =
            Core::find(supported_extensions, [&](Slice<Str> group) { return Slices::contains(group, extension); });
        auto stem = TsPath::remove_extension(file, extension);
        auto is_js = extension == TsPath::extension_js || extension == TsPath::extension_jsx;
        int own = Slices::index(group, extension);
        for (auto before : group.to(own))
            if (has_file(TsPath::to_path_key(stem + before)) && !(before == TsPath::extension_dts && is_js))
                return false;
        for (auto after : group.from(own + 1)) wildcard_files.delete_(TsPath::to_path_key(stem + after));
        return true;
    };
    if (len(includes) > 0) {
        Slice<VfsMatch::GlobPattern> json_includes{};
        if (options->get_resolve_json_module())
            json_includes = VfsMatch::compile_glob_patterns(
                Core::filter(includes,
                             [](Str include) { return Strings::has_suffix(include, TsPath::extension_json); }),
                base_path, VfsMatch::UsageFiles);
        for (auto file : VfsMatch::read_directory(
                 host, base_path,
                 Core::flatten(
                     get_supported_extensions_with_json_if_resolve_json_module(options, supported_extensions)),
                 config_file_specs.validated_exclude_specs, includes, options->single_threaded == Core::TSTrue)) {
            auto key = TsPath::to_path_key(file);
            if (file.extension_is(TsPath::extension_json)) {
                if (VfsMatch::match_file_name_index(json_includes, file) >= 0 && !literal_files.has(key))
                    wildcard_json_files.set(key, file);
            } else if (comes_first(file) && !literal_files.has(key)) wildcard_files.set(key, file);
        }
    }
    auto count = Files::size(&literal_files);
    auto files =
        make_slice<TsPath::RootedFilePath>(0, count + Files::size(&wildcard_files) + Files::size(&wildcard_json_files));
    for (auto map : {&literal_files, &wildcard_files, &wildcard_json_files})
        for (auto [_, file] : each(map)) files.push(file);
    return {files, count};
}

Slice<Slice<Str>> get_supported_extensions(Core::CompilerOptions* compiler_options) {
    return compiler_options->get_allow_js() ? TsPath::all_supported_extensions : TsPath::supported_ts_extensions;
}

Slice<Slice<Str>> get_supported_extensions_with_json_if_resolve_json_module(Core::CompilerOptions* compiler_options,
                                                                            Slice<Slice<Str>> supported_extensions) {
    if (!compiler_options || !compiler_options->get_resolve_json_module()) return supported_extensions;
    if (Core::same(supported_extensions, TsPath::all_supported_extensions))
        return TsPath::all_supported_extensions_with_json;
    if (Core::same(supported_extensions, TsPath::supported_ts_extensions))
        return TsPath::supported_ts_extensions_with_json;
    return Slices::concat(
        slice_of<Slice<Slice<Str>>>(supported_extensions, slice_of<Slice<Str>>(slice_of<Str>(TsPath::extension_json))));
}

Tup2<ParsedCommandLine*, Slice<Ast::Diagnostic*>> get_parsed_command_line_of_config_file_path(
    TsPath::RootedFilePath config_file_name, TsPath::PathKey path, Core::CompilerOptions* options, JsonMap* options_raw,
    Vfs::FS* fs, ExtendedConfigCache* extended_config_cache) {
    Slice<Ast::Diagnostic*> errors{};
    auto text = try_read_file(config_file_name, fs, errors);
    if (len(errors) > 0) return {nullptr, errors};
    auto ts_config_source_file = create(TsConfigSourceFile{
        .source_file = Parser::parse_source_file(
            Ast::SourceFileParseOptions{.file_name = config_file_name, .path_key = path}, text, Core::ScriptKindJSON)});
    return {parse_json_config_file_content_worker(ts_config_source_file, fs, config_file_name.directory(), options,
                                                  options_raw, config_file_name, nullptr, extended_config_cache),
            nullptr};
}

}
