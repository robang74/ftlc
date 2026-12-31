// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace OutputPaths {
TsPath::RootedDirectoryPath compute_common_source_directory_of_filenames(
    Slice<TsPath::RootedFilePath> file_names, TsPath::RootedDirectoryPath current_directory) {
    if (len(file_names) == 0) return current_directory;
    return TsPath::common_directory_of_files(file_names);
}

TsPath::RootedDirectoryPath get_computed_common_source_directory(Slice<TsPath::RootedFilePath> emitted_files,
                                                                 TsPath::RootedDirectoryPath current_directory) {
    return compute_common_source_directory_of_filenames(emitted_files, current_directory);
}

TsPath::RootedDirectoryPath get_common_source_directory(
    Core::CompilerOptions* options, Func<Slice<TsPath::RootedFilePath>()> files,
    TsPath::RootedDirectoryPath current_directory,
    Func<bool(Slice<TsPath::RootedFilePath>, TsPath::RootedDirectoryPath)> check_source_files_belong_to_path) {
    TsPath::RootedDirectoryPath common_source_directory{};
    if (options->root_dir != "") {
        common_source_directory = options->root_dir;
        if (check_source_files_belong_to_path != nullptr)
            check_source_files_belong_to_path(files(), common_source_directory);
    } else if (options->config_file_path != "") {
        common_source_directory = options->config_file_path.directory();
        if (check_source_files_belong_to_path != nullptr)
            check_source_files_belong_to_path(files(), common_source_directory);
    } else {
        common_source_directory = compute_common_source_directory_of_filenames(files(), current_directory);
    }
    return common_source_directory;
}

OutputPaths* get_output_paths_for(Ast::SourceFile* source_file, Core::CompilerOptions* options, OutputPathsHost* host,
                                  ForceEmitPaths force) {
    auto file_name = source_file->file_name();
    auto own_output_file_path = get_own_emit_output_file_path_for_file_name(
        file_name, options, host, get_output_extension_for_file_name(file_name, options->jsx));
    auto is_json_file = Ast::is_json_source_file(source_file);
    auto is_json_emitted_to_same_location = is_json_file && TsPath::compare_paths(file_name, own_output_file_path) == 0;
    auto paths = create<OutputPaths>();
    if ((force.js || options->emit_declaration_only != Core::TSTrue) && !is_json_emitted_to_same_location) {
        paths->js_file_path_ = own_output_file_path;
        if (!Ast::is_json_source_file(source_file))
            paths->source_map_file_path_ = get_source_map_file_path(paths->js_file_path_, options);
    }
    if (force.dts || options->get_emit_declarations() && !is_json_file) {
        paths->declaration_file_path_ = get_declaration_emit_output_file_path_for_file_name(file_name, options, host);
        if (options->get_are_declaration_maps_enabled()
            || force.declaration_map && options->declaration_map == Core::TSTrue)
            paths->declaration_map_path_ = paths->declaration_file_path_.append_suffix(".map");
    }
    return paths;
}

TsPath::RootedFilePath get_output_js_file_name_worker(TsPath::RootedFilePath input_file_name,
                                                      Core::CompilerOptions* options, OutputPathsHost* host) {
    return get_output_file_name_without_changing_extension(input_file_name, options->out_dir, host)
        .change_extension(get_output_extension_for_file_name(input_file_name, options->jsx));
}

TsPath::RootedFilePath get_output_declaration_file_name_worker(TsPath::RootedFilePath input_file_name,
                                                               Core::CompilerOptions* options, OutputPathsHost* host) {
    auto dir = options->declaration_dir;
    if (len(dir) == 0) dir = options->out_dir;
    return change_to_declaration_extension(get_output_file_name_without_changing_extension(input_file_name, dir, host));
}

Str get_output_extension(Str file_name, Core::JsxEmit jsx) {
    if (TsPath::file_extension_is(file_name, TsPath::extension_json)) return TsPath::extension_json;
    else if (jsx == Core::JsxEmitPreserve
             && TsPath::file_extension_is_one_of(file_name,
                                                 slice_of<Str>(TsPath::extension_jsx, TsPath::extension_tsx)))
        return TsPath::extension_jsx;
    else if (TsPath::file_extension_is_one_of(file_name, slice_of<Str>(TsPath::extension_mts, TsPath::extension_mjs)))
        return TsPath::extension_mjs;
    else if (TsPath::file_extension_is_one_of(file_name, slice_of<Str>(TsPath::extension_cts, TsPath::extension_cjs)))
        return TsPath::extension_cjs;
    else return TsPath::extension_js;
}

Str get_output_extension_for_file_name(TsPath::RootedFilePath file_name, Core::JsxEmit jsx) {
    return get_output_extension(file_name.as_string(), jsx);
}

TsPath::RootedFilePath get_declaration_emit_output_file_path_for_file_name(TsPath::RootedFilePath file,
                                                                           Core::CompilerOptions* options,
                                                                           OutputPathsHost* host) {
    TsPath::RootedDirectoryPath output_dir{};
    if (len(options->declaration_dir) > 0) output_dir = options->declaration_dir;
    else if (len(options->out_dir) > 0) output_dir = options->out_dir;
    if (output_dir != "")
        return change_to_declaration_extension(
            get_source_file_name_in_new_dir(file, output_dir, host->common_source_directory()));
    return change_to_declaration_extension(file);
}

TsPath::RootedFilePath change_to_declaration_extension(TsPath::RootedFilePath path) {
    auto path_without_extension = path.remove_file_extension();
    if (path_without_extension.as_string() == path.as_string()) {
        if (auto extension = path.any_extension(nullptr); extension != "")
            path_without_extension = path.remove_extension(extension);
    }
    return path_without_extension.append_suffix(path.declaration_emit_extension());
}

TsPath::RootedFilePath get_output_file_name_without_changing_extension(TsPath::RootedFilePath input_file_name,
                                                                       TsPath::RootedDirectoryPath output_directory,
                                                                       OutputPathsHost* host) {
    if (output_directory != "") {
        auto [relative_path, ok] =
            TsPath::relative_path_from_directory(host->common_source_directory(), input_file_name);
        if (!ok) return input_file_name;
        return output_directory.resolve_relative_file(relative_path);
    }
    return input_file_name;
}

TsPath::RootedFilePath get_source_file_name_in_new_dir(TsPath::RootedFilePath file_name,
                                                       TsPath::RootedDirectoryPath new_dir_path,
                                                       TsPath::RootedDirectoryPath common_source_directory) {
    if (file_name == common_source_directory) return file_name;
    if (auto [relative_path, ok] = TsPath::relative_path_within_directory(common_source_directory, file_name); ok)
        return new_dir_path.resolve_relative_file(relative_path);
    return file_name;
}

TsPath::RootedFilePath get_own_emit_output_file_path_for_file_name(TsPath::RootedFilePath file_name,
                                                                   Core::CompilerOptions* options,
                                                                   OutputPathsHost* host, Str extension) {
    TsPath::RootedFilePath emit_output_file_path{};
    if (len(options->out_dir) > 0)
        emit_output_file_path =
            get_source_file_name_in_new_dir(file_name, options->out_dir, host->common_source_directory());
    else emit_output_file_path = file_name;
    return emit_output_file_path.remove_file_extension().append_suffix(extension);
}

TsPath::RootedFilePath get_source_map_file_path(TsPath::RootedFilePath js_file_path, Core::CompilerOptions* options) {
    if (options->source_map == Core::TSTrue && options->inline_source_map != Core::TSTrue)
        return js_file_path.append_suffix(".map");
    return "";
}

TsPath::RootedFilePath get_build_info_file_name(Core::CompilerOptions* options) {
    if (!options->is_incremental() && options->build != Core::TSTrue) return "";
    if (options->ts_build_info_file != "") return options->ts_build_info_file;
    if (options->config_file_path == "") return "";
    auto config_file_name = options->config_file_path;
    TsPath::RootedFilePath build_info_file_name{};
    if (options->out_dir != "") {
        if (options->root_dir != "") {
            auto [relative_path, ok] = TsPath::relative_path_from_directory(options->root_dir, config_file_name);
            build_info_file_name = ok ? options->out_dir.resolve_relative_file(relative_path) : config_file_name;
        } else {
            build_info_file_name = options->out_dir.resolve_file(config_file_name.base_name());
        }
    } else {
        build_info_file_name = config_file_name;
    }
    return build_info_file_name.remove_file_extension().append_suffix(TsPath::extension_ts_build_info);
}

}
