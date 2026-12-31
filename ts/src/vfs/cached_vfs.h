// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace CachedVfs {
struct FS : Vfs::FS {
    Vfs::FS* fs{};
    Collections::SyncMap<TsPath::RootedDirectoryPath, bool> directory_exists_cache{};
    Collections::SyncMap<TsPath::RootedFilePath, bool> file_exists_cache{};
    Collections::SyncMap<TsPath::RootedDirectoryPath, Vfs::Entries> get_accessible_entries_cache{};
    Collections::SyncMap<TsPath::RootedPath, TsPath::RootedPath> realpath_cache{};
    template <class K, class V, class F>
    static V cached(Collections::SyncMap<K, V>& cache, const K& path, const F& ask) {
        if (auto [known, ok] = cache.load(path); ok) return known;
        V answer = ask();
        cache.store(path, answer);
        return answer;
    }
    bool directory_exists(TsPath::RootedDirectoryPath path) {
        return cached(directory_exists_cache, path, [&] { return fs->directory_exists(path); });
    }
    bool file_exists(TsPath::RootedFilePath path) {
        return cached(file_exists_cache, path, [&] { return fs->file_exists(path); });
    }
    void exists(TsPath::RootedFilePath path) { file_exists_cache.store(path, true); }
    Vfs::Entries get_accessible_entries(TsPath::RootedDirectoryPath path) {
        return cached(get_accessible_entries_cache, path, [&] { return fs->get_accessible_entries(path); });
    }
    Tup2<Str, bool> read_file(TsPath::RootedFilePath path) { return fs->read_file(path); }
    TsPath::RootedPath realpath(TsPath::RootedPath path) {
        return cached(realpath_cache, path, [&] { return fs->realpath(path); });
    }
};

}
