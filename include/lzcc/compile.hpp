// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant
//
// Small C++ wrapper around the compiler library C ABI.

#pragma once

#include "compile.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace lzcc {

struct CompileResult {
    int status = 4;
    std::string diagnostics;
    std::string output;
    std::string artifact;

    [[nodiscard]] bool ok() const noexcept { return status == 0; }
    [[nodiscard]] explicit operator bool() const noexcept { return ok(); }
};

struct CompileRequest {
    std::vector<std::string> sources;
    std::string output;
    std::string language;
    std::string entry;
    std::string optimization;
    std::vector<std::string> include_dirs;
    std::vector<std::string> defines;
    std::vector<std::string> undefines;
    std::vector<std::string> flags;
    std::vector<std::string> link_flags;
    std::vector<std::string> library_dirs;
    std::vector<std::string> libraries;
    std::vector<std::string> exports;
    std::size_t max_memory = 0;
    bool debug = false;
    bool pic = false;
    bool freestanding = false;
    bool compile_only = false;
    bool syntax_only = false;
    bool preprocess = false;
    bool assembly = false;
    bool capture_output = false;
    std::string source_text;
    std::string source_name;
    std::string emit_function;

    CompileRequest& set_source_text(std::string text, std::string name = "<memory>") {
        source_text = std::move(text);
        source_name = std::move(name);
        return *this;
    }
    CompileRequest& set_emit_function(std::string name) {
        emit_function = std::move(name);
        return *this;
    }

    CompileRequest& add_source(std::string source) {
        sources.push_back(std::move(source));
        return *this;
    }
    CompileRequest& add_include(std::string dir) {
        include_dirs.push_back(std::move(dir));
        return *this;
    }
    CompileRequest& add_define(std::string def) {
        defines.push_back(std::move(def));
        return *this;
    }
    CompileRequest& add_flag(std::string flag) {
        flags.push_back(std::move(flag));
        return *this;
    }
    CompileRequest& add_link_flag(std::string flag) {
        link_flags.push_back(std::move(flag));
        return *this;
    }
};

namespace detail {

inline std::vector<const char*> c_strings(const std::vector<std::string>& values) {
    std::vector<const char*> out;
    out.reserve(values.size());
    for (const std::string& value : values) out.push_back(value.c_str());
    return out;
}

inline lzcc_compile_callbacks make_callbacks(CompileResult* result) {
    lzcc_compile_callbacks callbacks{};
    callbacks.diagnostic = [](const char* data, std::size_t size, void* user) {
        static_cast<CompileResult*>(user)->diagnostics.append(data, size);
    };
    callbacks.output = [](const char* data, std::size_t size, void* user) {
        static_cast<CompileResult*>(user)->output.append(data, size);
    };
    callbacks.user = result;
    callbacks.artifact = [](const char* data, std::size_t size, void* user) {
        static_cast<CompileResult*>(user)->artifact.append(data, size);
    };
    return callbacks;
}

}  // namespace detail

// Compiles with command-line arguments in argv form. argv[0] is the program
// name (for example "ftlc"). Diagnostics and stdout output are captured in the
// returned result.
inline CompileResult compile(const std::vector<std::string>& argv) {
    CompileResult result;
    std::vector<const char*> ptrs = detail::c_strings(argv);
    lzcc_compile_callbacks callbacks = detail::make_callbacks(&result);
    result.status = lzcc_compile_args(static_cast<int>(ptrs.size()), ptrs.data(), &callbacks);
    return result;
}

// Compiles a structured request. With request.capture_output, the main output
// bytes are returned in CompileResult::artifact instead of being written to
// disk.
inline CompileResult compile(const CompileRequest& request) {
    CompileResult result;
    std::vector<const char*> sources = detail::c_strings(request.sources);
    std::vector<const char*> includes = detail::c_strings(request.include_dirs);
    std::vector<const char*> defines = detail::c_strings(request.defines);
    std::vector<const char*> undefines = detail::c_strings(request.undefines);
    std::vector<const char*> flags = detail::c_strings(request.flags);
    std::vector<const char*> link_flags = detail::c_strings(request.link_flags);
    std::vector<const char*> library_dirs = detail::c_strings(request.library_dirs);
    std::vector<const char*> libraries = detail::c_strings(request.libraries);
    std::vector<const char*> exports = detail::c_strings(request.exports);

    lzcc_compile_request raw{};
    raw.sources = sources.data();
    raw.source_count = sources.size();
    raw.output = request.output.empty() ? nullptr : request.output.c_str();
    raw.language = request.language.empty() ? nullptr : request.language.c_str();
    raw.entry = request.entry.empty() ? nullptr : request.entry.c_str();
    raw.optimization = request.optimization.empty() ? nullptr : request.optimization.c_str();
    raw.include_dirs = includes.data();
    raw.include_dir_count = includes.size();
    raw.defines = defines.data();
    raw.define_count = defines.size();
    raw.undefines = undefines.data();
    raw.undefine_count = undefines.size();
    raw.flags = flags.data();
    raw.flag_count = flags.size();
    raw.link_flags = link_flags.data();
    raw.link_flag_count = link_flags.size();
    raw.library_dirs = library_dirs.data();
    raw.library_dir_count = library_dirs.size();
    raw.libraries = libraries.data();
    raw.library_count = libraries.size();
    raw.exports = exports.data();
    raw.export_count = exports.size();
    raw.max_memory = request.max_memory;
    raw.debug = request.debug;
    raw.pic = request.pic;
    raw.freestanding = request.freestanding;
    raw.compile_only = request.compile_only;
    raw.syntax_only = request.syntax_only;
    raw.preprocess = request.preprocess;
    raw.assembly = request.assembly;
    raw.capture_output = request.capture_output;

    lzcc_compile_callbacks callbacks = detail::make_callbacks(&result);
    if (lzcc_compile_v3_abi_version() != LZCC_COMPILE_V3_ABI_VERSION) {
        result.status = 4;
        result.diagnostics = "incompatible lzcc compiler-library ABI v3\n";
        return result;
    }
    lzcc_compile_request_v3 extended{};
    extended.base = raw;
    extended.source_text = request.source_text.empty() ? nullptr : request.source_text.c_str();
    extended.source_name = request.source_name.empty() ? nullptr : request.source_name.c_str();
    extended.emit_function = request.emit_function.empty() ? nullptr : request.emit_function.c_str();
    result.status = lzcc_compile_v3(&extended, &callbacks);
    return result;
}

}  // namespace lzcc
