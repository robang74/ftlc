// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace OutputPaths {
struct OutputPaths {
    TsPath::RootedFilePath js_file_path_{};
    TsPath::RootedFilePath source_map_file_path_{};
    TsPath::RootedFilePath declaration_file_path_{};
    TsPath::RootedFilePath declaration_map_path_{};
    TsPath::RootedFilePath declaration_file_path() { return declaration_file_path_; }
    TsPath::RootedFilePath js_file_path() { return js_file_path_; }
    TsPath::RootedFilePath source_map_file_path() { return source_map_file_path_; }
    TsPath::RootedFilePath declaration_map_path() { return declaration_map_path_; }
};

struct ForceEmitPaths {
    bool dts{};
    bool js{};
    bool declaration_map{};
};

Str get_output_extension_for_file_name(TsPath::RootedFilePath file_name, Core::JsxEmit jsx);
TsPath::RootedFilePath get_declaration_emit_output_file_path_for_file_name(TsPath::RootedFilePath file,
                                                                           Core::CompilerOptions* options,
                                                                           OutputPathsHost* host);
TsPath::RootedFilePath change_to_declaration_extension(TsPath::RootedFilePath path);
TsPath::RootedFilePath get_output_file_name_without_changing_extension(TsPath::RootedFilePath input_file_name,
                                                                       TsPath::RootedDirectoryPath output_directory,
                                                                       OutputPathsHost* host);
TsPath::RootedFilePath get_source_file_name_in_new_dir(TsPath::RootedFilePath file_name,
                                                       TsPath::RootedDirectoryPath new_dir_path,
                                                       TsPath::RootedDirectoryPath common_source_directory);
TsPath::RootedFilePath get_own_emit_output_file_path_for_file_name(TsPath::RootedFilePath file_name,
                                                                   Core::CompilerOptions* options,
                                                                   OutputPathsHost* host, Str extension);
TsPath::RootedFilePath get_source_map_file_path(TsPath::RootedFilePath js_file_path, Core::CompilerOptions* options);

}
