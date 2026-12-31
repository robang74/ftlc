// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace VfsMatch {
struct GlobPattern {
    Slice<Component> components{};
    bool is_exclude{};
    bool exclude_min_js{};
    Str start{};
    int start_len{};
    bool matches(Str path);
    bool matches_parts(Str prefix, Str suffix);
    bool matches_prefix_parts(Str prefix, Str suffix);
    bool match(Str prefix, Str suffix, bool prefix_only);
    bool match_path_parts(Str prefix, Str suffix, int path_offset, int comp_idx, bool prefix_only);
    bool pattern_satisfied(int comp_idx);
    bool match_wildcard(Slice<Segment> segs, Str s);
    bool match_segments(Slice<Segment> segs, Str s);
    bool should_include_min_js(Str filename, Slice<Segment> segs);
};

struct Component {
    ComponentKind kind{};
    Str literal{};
    Slice<Segment> segments{};
    bool skip_package_folders{};
};

struct Segment {
    SegmentKind kind{};
    Str literal{};
};

struct GlobMatcher {
    Slice<GlobPattern> includes{};
    Slice<GlobPattern> excludes{};
    bool had_includes{};
    Tup2<int, bool> matches_file_parts(Str prefix, Str suffix);
    bool matches_directory_parts(Str prefix, Str suffix);
};

struct MatchedFile {
    int include;
    TsPath::RootedFilePath path;
};

struct MatchedDirectory {
    TsPath::RootedDirectoryPath path{};
    TsPath::RootedDirectoryPath real_path{};
};

struct Directory {
    TsPath::RootedDirectoryPath real_path{};
    Slice<MatchedFile> files{};
    Slice<MatchedDirectory> directories{};
};

Component parse_component(Str s, bool is_include);
Slice<Segment> parse_segments(Str s);
Tup3<Str, int, bool> next_path_part_parts(Str prefix, Str suffix, int offset);
bool is_hidden_path(Str name);
bool is_package_folder(Str name);

}
