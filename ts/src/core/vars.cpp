// MIT License, see LICENSE
// Copyright (c) 2026 Rysana, Inc.
// Based on Microsoft TypeScript, Copyright (c) Microsoft Corporation, licensed under Apache-2.0.
// Translated to C++ and modified by Rysana, Inc. in 2026. See NOTICE.md.

namespace Core {
Sync_::Pool levenshtein_buffers_pool =
    Sync_::Pool{.create = own([]() mutable -> Any { return Any(create<LevenshteinBuffers>()); })};
HashMap<Str, bool> unprefixed_node_core_modules = map_of<Str, bool>({{"assert", true},
                                                                     {"assert/strict", true},
                                                                     {"async_hooks", true},
                                                                     {"buffer", true},
                                                                     {"child_process", true},
                                                                     {"cluster", true},
                                                                     {"console", true},
                                                                     {"constants", true},
                                                                     {"crypto", true},
                                                                     {"dgram", true},
                                                                     {"diagnostics_channel", true},
                                                                     {"dns", true},
                                                                     {"dns/promises", true},
                                                                     {"domain", true},
                                                                     {"events", true},
                                                                     {"fs", true},
                                                                     {"fs/promises", true},
                                                                     {"http", true},
                                                                     {"http2", true},
                                                                     {"https", true},
                                                                     {"inspector", true},
                                                                     {"inspector/promises", true},
                                                                     {"module", true},
                                                                     {"net", true},
                                                                     {"os", true},
                                                                     {"path", true},
                                                                     {"path/posix", true},
                                                                     {"path/win32", true},
                                                                     {"perf_hooks", true},
                                                                     {"process", true},
                                                                     {"punycode", true},
                                                                     {"querystring", true},
                                                                     {"readline", true},
                                                                     {"readline/promises", true},
                                                                     {"repl", true},
                                                                     {"stream", true},
                                                                     {"stream/consumers", true},
                                                                     {"stream/promises", true},
                                                                     {"stream/web", true},
                                                                     {"string_decoder", true},
                                                                     {"sys", true},
                                                                     {"timers", true},
                                                                     {"timers/promises", true},
                                                                     {"tls", true},
                                                                     {"trace_events", true},
                                                                     {"tty", true},
                                                                     {"url", true},
                                                                     {"util", true},
                                                                     {"util/types", true},
                                                                     {"v8", true},
                                                                     {"vm", true},
                                                                     {"wasi", true},
                                                                     {"worker_threads", true},
                                                                     {"zlib", true}});
HashMap<Str, bool> exclusively_prefixed_node_core_modules = map_of<Str, bool>({{"node:quic", true},
                                                                               {"node:sea", true},
                                                                               {"node:sqlite", true},
                                                                               {"node:test", true},
                                                                               {"node:test/reporters", true}});
Func<HashMap<Str, bool>()> node_core_modules =
    Sync_::once_value<HashMap<Str, bool>>(own([]() mutable -> HashMap<Str, bool> {
        auto node_core_modules =
            make_map<Str, bool>(len(unprefixed_node_core_modules) * 2 + len(exclusively_prefixed_node_core_modules));
        for (auto [unprefixed, _] : unprefixed_node_core_modules) {
            node_core_modules.set(unprefixed, true);
            node_core_modules.set(Str("node:") + unprefixed, true);
        }
        Maps::copy(node_core_modules, exclusively_prefixed_node_core_modules);
        return node_core_modules;
    }));
HashMap<ModuleKind, ModuleResolutionKind> module_kind_to_module_resolution_kind =
    map_of<ModuleKind, ModuleResolutionKind>(
        {{ModuleKindNode16, ModuleResolutionKindNode16}, {ModuleKindNodeNext, ModuleResolutionKindNodeNext}});
Str version_text = "7.2.0-dev";

Str version_of_port = "7.2.0-dev.20261208.1";

Str major_minor_text = []() -> Str {
    bool seen_major = false;
    auto i = Strings::index_func(version_text, [&](rune r) -> bool {
        if (r == '.') {
            if (seen_major) return true;
            seen_major = true;
        }
        return false;
    });
    if (i == -1) panic(Str("invalid version string: ") + version_text);
    return version_text.to(i);
}();

}
