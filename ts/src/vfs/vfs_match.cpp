// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace VfsMatch {
bool is_implicit_glob(Str last_path_component) { return !Strings::contains_any(last_path_component, ".*?"); }

Str get_include_base_path(Str absolute) {
    auto wildcard_offset = Strings::index_any(absolute, "*?");
    if (wildcard_offset < 0) {
        if (!TsPath::has_extension(absolute)) return absolute;
        else return TsPath::remove_trailing_directory_separator(TsPath::get_directory_path(absolute));
    }
    return absolute.to(
        max<int>(Strings::last_index_byte(absolute.to(wildcard_offset), '/'), TsPath::get_root_length(absolute)));
}

Slice<TsPath::RootedDirectoryPath> get_base_paths(TsPath::RootedDirectoryPath path,
                                                  Slice<TsPath::PathPattern> includes) {
    auto include_base_paths = Core::map<TsPath::PathPattern, TsPath::RootedDirectoryPath>(includes, [&](Str include) {
        return TsPath::to_rooted_directory_path(get_include_base_path(TsPath::normalize_path(
                                                    TsPath::combine_paths(path.as_string(), slice_of<Str>(include)))),
                                                path);
    });
    Slices::sort_stable_func(include_base_paths, [](Str a, Str b) { return TsPath::compare_paths(a, b); });
    auto base_paths = slice_of<TsPath::RootedDirectoryPath>(path);
    for (auto candidate : include_base_paths)
        if (!Core::some(base_paths,
                        [&](TsPath::RootedDirectoryPath base) { return TsPath::contains_path(base, candidate); }))
            base_paths.push(candidate);
    return base_paths;
}

Tup2<GlobPattern, bool> compile_glob_pattern(Str spec, TsPath::RootedDirectoryPath base_path, Usage usage) {
    auto parts = TsPath::get_normalized_path_components(spec, base_path.as_string());
    if (usage != UsageExclude && Core::last_or_nil(parts) == "**") return {GlobPattern{}, false};
    parts[0] = TsPath::remove_trailing_directory_separator(parts[0]);
    if (is_implicit_glob(Core::last_or_nil(parts))) parts = append(parts, "**", "*");
    auto p = GlobPattern{.components = make_slice<Component>(0, len(parts)),
                         .is_exclude = usage == UsageExclude,
                         .exclude_min_js = usage == UsageFiles};
    for (auto part : parts) p.components.push(parse_component(part, usage != UsageExclude));
    while (p.start_len < len(parts) && p.components[p.start_len].kind == KindLiteral) p.start_len++;
    p.start = Strings::join(parts.to(p.start_len), "/") + "/";
    return {p, true};
}

Component parse_component(Str s, bool is_include) {
    if (s == "**") return Component{.kind = KindDoubleAsterisk};
    if (!Strings::contains_any(s, "*?")) return Component{.kind = KindLiteral, .literal = s};
    return Component{.kind = KindWildcard, .segments = parse_segments(s), .skip_package_folders = is_include};
}

Slice<Segment> parse_segments(Str s) {
    Slice<Segment> result{};
    for (int at; (at = Strings::index_any(s, "*?")) >= 0; s = s.from(at + 1)) {
        if (at) result.push(Segment{.kind = SegLiteral, .literal = s.to(at)});
        result.push(Segment{.kind = s[at] == '*' ? SegStar : SegQuestion});
    }
    if (len(s)) result.push(Segment{.kind = SegLiteral, .literal = s});
    return result;
}

bool GlobPattern::matches(Str path) { return match(path, "", false); }
bool GlobPattern::matches_parts(Str prefix, Str suffix) { return match(prefix, suffix, false); }
bool GlobPattern::matches_prefix_parts(Str prefix, Str suffix) { return match(prefix, suffix, true); }

bool GlobPattern::match(Str prefix, Str suffix, bool prefix_only) {
    bool same = start_len > 0 && Strings::has_prefix(prefix, start);
    return match_path_parts(prefix, suffix, same ? len(start) : 0, same ? start_len : 0, prefix_only);
}

bool GlobPattern::match_path_parts(Str prefix, Str suffix, int path_offset, int comp_idx, bool prefix_only) {
    while (true) {
        auto [path_part, next_offset, ok] = next_path_part_parts(prefix, suffix, path_offset);
        if (!ok) {
            if (prefix_only) return true;
            return pattern_satisfied(comp_idx);
        }
        if (comp_idx >= len(components)) return is_exclude && !prefix_only;
        auto comp = components[comp_idx];
        switch (comp.kind) {
            case KindDoubleAsterisk:
                if (match_path_parts(prefix, suffix, path_offset, comp_idx + 1, prefix_only)) return true;
                if (!is_exclude && (is_hidden_path(path_part) || is_package_folder(path_part))) return false;
                path_offset = next_offset;
                continue;
            case KindLiteral:
                if (comp.literal != path_part) return false;
                break;
            case KindWildcard:
                if (comp.skip_package_folders && is_package_folder(path_part)
                    || !match_wildcard(comp.segments, path_part))
                    return false;
                break;
        }
        path_offset = next_offset;
        ++comp_idx;
    }
}

bool GlobPattern::pattern_satisfied(int comp_idx) {
    for (auto c : components.from(comp_idx))
        if (c.kind != KindDoubleAsterisk) return false;
    return true;
}

Tup3<Str, int, bool> next_path_part_single(Str s, int offset) {
    if (offset >= len(s)) return {"", offset, false};
    if (offset == 0 && len(s) > 0 && s[0] == '/') return {"", 1, true};
    while (offset < len(s) && s[offset] == '/') offset++;
    if (offset >= len(s)) return {"", offset, false};
    auto rest = s.from(offset);
    if (auto idx = Strings::index_byte(rest, '/'); idx >= 0) return {rest.to(idx), offset + idx, true};
    return {rest, len(s), true};
}

Tup3<Str, int, bool> next_path_part_parts(Str prefix, Str suffix, int offset) {
    if (len(suffix) == 0) return next_path_part_single(prefix, offset);
    if (len(prefix) == 0) return next_path_part_single(suffix, offset);
    auto total_len = len(prefix) + len(suffix);
    if (offset >= total_len) return {"", offset, false};
    if (offset == 0 && prefix[0] == '/') return {"", 1, true};
    if (offset < len(prefix)) {
        while (offset < len(prefix) && prefix[offset] == '/') offset++;
        if (offset < len(prefix)) {
            auto rest = prefix.from(offset);
            auto idx = Strings::index_byte(rest, '/');
            return {rest.to(idx), offset + idx, true};
        }
    }
    auto s_off = offset - len(prefix);
    if (s_off >= len(suffix)) return {"", offset, false};
    return {suffix.from(s_off), total_len, true};
}

bool GlobPattern::match_wildcard(Slice<Segment> segs, Str s) {
    if (!is_exclude && len(segs) > 0 && is_hidden_path(s) && (segs[0].kind == SegStar || segs[0].kind == SegQuestion))
        return false;
    bool matched = len(segs) == 2 && segs[0].kind == SegStar && segs[1].kind == SegLiteral
        ? Strings::has_suffix(s, segs[1].literal)
        : match_segments(segs, s);
    return matched && should_include_min_js(s, segs);
}

bool GlobPattern::match_segments(Slice<Segment> segs, Str s) {
    int seg_idx = 0;
    int s_idx = 0;
    int star_seg_idx = -1;
    int star_s_idx = 0;
    while (s_idx < len(s)) {
        if (seg_idx < len(segs)) {
            auto seg = segs[seg_idx];
            switch (seg.kind) {
                case SegLiteral: {
                    if (auto end = s_idx + len(seg.literal); end <= len(s) && seg.literal == s.sub(s_idx, end)) {
                        s_idx = end;
                        ++seg_idx;
                        continue;
                    }
                    break;
                }
                case SegQuestion: {
                    if (s[s_idx] != '/') {
                        auto [_1, size] = Utf8::decode_rune_in_string(s.from(s_idx));
                        s_idx += size;
                        ++seg_idx;
                        continue;
                    }
                    break;
                }
                case SegStar:
                    star_seg_idx = seg_idx;
                    star_s_idx = s_idx;
                    ++seg_idx;
                    continue;
            }
        }
        if (star_seg_idx >= 0 && star_s_idx < len(s) && s[star_s_idx] != '/') {
            auto [_2, size] = Utf8::decode_rune_in_string(s.from(star_s_idx));
            star_s_idx += size;
            s_idx = star_s_idx;
            seg_idx = star_seg_idx + 1;
            continue;
        }
        return false;
    }
    while (seg_idx < len(segs) && segs[seg_idx].kind == SegStar) seg_idx++;
    return seg_idx >= len(segs);
}

bool GlobPattern::should_include_min_js(Str filename, Slice<Segment> segs) {
    return !exclude_min_js || !Strings::has_suffix(filename, ".min.js")
        || Core::some(segs, [](Segment seg) { return Strings::contains(seg.literal, ".min."); });
}

bool is_hidden_path(Str name) { return len(name) > 0 && name[0] == '.'; }

bool is_package_folder(Str name) {
    switch (len(name)) {
        case 12: return Strings::equal_fold(name, "node_modules");
        case 13: return Strings::equal_fold(name, "jspm_packages");
        case 16: return Strings::equal_fold(name, "bower_components");
    }
    return false;
}

Slice<GlobPattern> compile_glob_patterns(Slice<TsPath::PathPattern> specs, TsPath::RootedDirectoryPath base_path,
                                         Usage usage) {
    Slice<GlobPattern> patterns{};
    for (auto spec : specs)
        if (auto [p, ok] = compile_glob_pattern(spec, base_path, usage); ok) patterns.push(p);
    return patterns;
}

GlobMatcher* new_glob_matcher(Slice<TsPath::PathPattern> include_specs, Slice<TsPath::PathPattern> exclude_specs,
                              TsPath::RootedDirectoryPath base_path, Usage usage) {
    return create(GlobMatcher{.includes = compile_glob_patterns(include_specs, base_path, usage),
                              .excludes = compile_glob_patterns(exclude_specs, base_path, UsageExclude),
                              .had_includes = len(include_specs) > 0});
}

Tup2<int, bool> GlobMatcher::matches_file_parts(Str prefix, Str suffix) {
    for (auto& exclude : excludes)
        if (exclude.matches_parts(prefix, suffix)) return {0, false};
    for (int i = 0; i < len(includes); ++i)
        if (includes[i].matches_parts(prefix, suffix)) return {i, true};
    return {0, !had_includes};
}

bool GlobMatcher::matches_directory_parts(Str prefix, Str suffix) {
    for (auto& exclude : excludes)
        if (exclude.matches_parts(prefix, suffix)) return false;
    for (auto& include : includes)
        if (include.matches_prefix_parts(prefix, suffix)) return true;
    return !had_includes;
}

struct DirectoryReader {
    Vfs::FS* host{};
    GlobMatcher* file_matcher{};
    GlobMatcher* directory_matcher{};
    Slice<Str> extensions{};
    Core::WorkGroup* wg{};
    Sync_::Mutex mu{};
    HashMap<TsPath::RootedDirectoryPath, Directory*> ahead{};
    Collections::Set<TsPath::PathKey> visited{};
    Slice<Slice<TsPath::RootedFilePath>> results{};
    Directory* read(TsPath::RootedDirectoryPath path, TsPath::RootedDirectoryPath real_path) {
        auto entries = host->get_accessible_entries(path);
        auto found = create(Directory{.real_path = real_path});
        auto prefix = TsPath::ensure_trailing_directory_separator(path.as_string());
        for (auto name : entries.files)
            if (TsPath::file_extension_is_one_of(name, extensions))
                if (auto [include, ok] = file_matcher->matches_file_parts(prefix, name); ok)
                    found->files.push({include, TsPath::to_path_key(path.resolve_file(name))});
        for (auto name : entries.directories)
            if (directory_matcher->matches_directory_parts(prefix, name))
                found->directories.push({.path = path.resolve_directory(name),
                                         .real_path = entries.symlinks.has(name) ? TsPath::RootedDirectoryPath()
                                                                                 : real_path.resolve_directory(name)});
        return found;
    }

    void read_ahead(TsPath::RootedDirectoryPath path, TsPath::RootedDirectoryPath real_path) {
        wg->queue(own([=, this] {
            auto found = read(path, real_path != "" ? real_path : TsPath::RootedDirectoryPath(host->realpath(path)));
            mu.lock();
            ahead.ref(path) = found;
            mu.unlock();
            for (auto child : found->directories)
                if (child.real_path != "") read_ahead(child.path, child.real_path);
        }));
    }

    void visit(TsPath::RootedDirectoryPath path, TsPath::RootedDirectoryPath real_path) {
        auto found = ahead[path];
        if (real_path == "") real_path = found ? found->real_path : TsPath::RootedDirectoryPath(host->realpath(path));
        if (!visited.add_if_absent(TsPath::to_path_key(real_path))) return;
        if (!found) found = read(path, real_path);
        for (auto [include, file] : found->files) results[include].push(file);
        for (auto child : found->directories) visit(child.path, child.real_path);
    }
};

Slice<TsPath::RootedFilePath> read_directory(Vfs::FS* host, TsPath::RootedDirectoryPath path, Slice<Str> extensions,
                                             Slice<TsPath::PathPattern> excludes, Slice<TsPath::PathPattern> includes,
                                             bool single_threaded) {
    auto file_matcher = new_glob_matcher(includes, excludes, path, UsageFiles);
    DirectoryReader reader{
        .host = host,
        .file_matcher = file_matcher,
        .directory_matcher = new_glob_matcher(includes, excludes, path, UsageDirectories),
        .extensions = extensions,
        .wg = Core::new_work_group(Core::work_group_concurrency(single_threaded)),
        .results = make_slice<Slice<TsPath::RootedFilePath>>(max<int>(len(file_matcher->includes), 1))};
    auto base_paths = get_base_paths(path, includes);
    if (!single_threaded) {
        for (auto base_path : base_paths) reader.read_ahead(base_path, "");
        reader.wg->run_and_wait();
    }
    for (auto base_path : base_paths) reader.visit(base_path, "");
    return Core::flatten(reader.results);
}

int match_file_name_index(Slice<GlobPattern> patterns, TsPath::RootedFilePath path) {
    for (int i = 0; i < len(patterns); ++i)
        if (patterns[i].matches(path)) return i;
    return -1;
}

}
