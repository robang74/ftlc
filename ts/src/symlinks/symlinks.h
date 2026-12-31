// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Symlinks {
struct KnownSymlinks {
    Collections::SyncSet<TsPath::PathKey> directories{};
    Collections::SyncMap<TsPath::PathKey, Collections::SyncSet<TsPath::RootedDirectoryPath>*>
        directories_by_realpath_{};
    bool has_directory(TsPath::PathKey symlink_path);
    Collections::SyncMap<TsPath::PathKey, Collections::SyncSet<TsPath::RootedDirectoryPath>*>*
    directories_by_realpath();
    void process_resolution(TsPath::RootedFilePath original_file_name, TsPath::RootedFilePath resolved_file_name);
    Tup2<TsPath::RootedDirectoryPath, TsPath::RootedDirectoryPath> guess_directory_symlink_from_file_paths(
        TsPath::RootedFilePath a, TsPath::RootedFilePath b);
    bool is_node_modules_or_scoped_package_directory(Str s);
};

}
