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

struct RawRequest {
    std::vector<const char*> sources, includes, defines, undefines, flags, link_flags, library_dirs, libraries, exports;
    lzcc_compile_request_v3 raw{};

    explicit RawRequest(const CompileRequest& request) {
        sources = c_strings(request.sources);
        includes = c_strings(request.include_dirs);
        defines = c_strings(request.defines);
        undefines = c_strings(request.undefines);
        flags = c_strings(request.flags);
        link_flags = c_strings(request.link_flags);
        library_dirs = c_strings(request.library_dirs);
        libraries = c_strings(request.libraries);
        exports = c_strings(request.exports);

        auto& base = raw.base;
        base.sources = sources.data(); base.source_count = sources.size();
        base.output = request.output.empty() ? nullptr : request.output.c_str();
        base.language = request.language.empty() ? nullptr : request.language.c_str();
        base.entry = request.entry.empty() ? nullptr : request.entry.c_str();
        base.optimization = request.optimization.empty() ? nullptr : request.optimization.c_str();
        base.include_dirs = includes.data(); base.include_dir_count = includes.size();
        base.defines = defines.data(); base.define_count = defines.size();
        base.undefines = undefines.data(); base.undefine_count = undefines.size();
        base.flags = flags.data(); base.flag_count = flags.size();
        base.link_flags = link_flags.data(); base.link_flag_count = link_flags.size();
        base.library_dirs = library_dirs.data(); base.library_dir_count = library_dirs.size();
        base.libraries = libraries.data(); base.library_count = libraries.size();
        base.exports = exports.data(); base.export_count = exports.size();
        base.max_memory = request.max_memory;
        base.debug = request.debug; base.pic = request.pic; base.freestanding = request.freestanding;
        base.compile_only = request.compile_only; base.syntax_only = request.syntax_only;
        base.preprocess = request.preprocess; base.assembly = request.assembly;
        base.capture_output = request.capture_output;
        raw.source_text = request.source_text.empty() ? nullptr : request.source_text.c_str();
        raw.source_name = request.source_name.empty() ? nullptr : request.source_name.c_str();
        raw.emit_function = request.emit_function.empty() ? nullptr : request.emit_function.c_str();
    }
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
    if (lzcc_compile_v3_abi_version() != LZCC_COMPILE_V3_ABI_VERSION) {
        result.status = 4;
        result.diagnostics = "incompatible lzcc compiler-library ABI v3\n";
        return result;
    }
    detail::RawRequest raw(request);
    lzcc_compile_callbacks callbacks = detail::make_callbacks(&result);
    result.status = lzcc_compile_v3(&raw.raw, &callbacks);
    return result;
}


class JitImage {
   public:
    JitImage() noexcept = default;
    ~JitImage() { reset(); }
    JitImage(const JitImage&) = delete;
    JitImage& operator=(const JitImage&) = delete;
    JitImage(JitImage&& other) noexcept : image_(other.image_) { other.image_ = nullptr; }
    JitImage& operator=(JitImage&& other) noexcept {
        if (this != &other) {
            reset();
            image_ = other.image_;
            other.image_ = nullptr;
        }
        return *this;
    }

    [[nodiscard]] bool valid() const noexcept { return image_ != nullptr; }
    [[nodiscard]] explicit operator bool() const noexcept { return valid(); }
    [[nodiscard]] void* handle() const noexcept { return image_; }
    [[nodiscard]] void* lookup(const std::string& name) const {
        return image_ ? lzcc_jit_lookup(image_, name.c_str()) : nullptr;
    }
    void reset() noexcept {
        if (image_) lzcc_jit_destroy(image_);
        image_ = nullptr;
    }
    static JitImage adopt(lzcc_jit_image* image) noexcept {
        JitImage out;
        out.image_ = image;
        return out;
    }

   private:
    lzcc_jit_image* image_ = nullptr;
};

struct JitResult {
    int status = 4;
    std::string diagnostics;
    std::string output;
    JitImage image;

    [[nodiscard]] bool ok() const noexcept { return status == 0; }
    [[nodiscard]] explicit operator bool() const noexcept { return ok(); }
};

inline JitResult jit_compile(const CompileRequest& request,
                             lzcc_jit_symbol_fn resolve = nullptr,
                             void* resolve_user = nullptr) {
    JitResult result;
    if (lzcc_compile_v3_abi_version() != LZCC_COMPILE_V3_ABI_VERSION) {
        result.status = 4;
        result.diagnostics = "incompatible lzcc compiler-library ABI v3\n";
        return result;
    }
    detail::RawRequest raw(request);
    lzcc_compile_callbacks callbacks{};
    callbacks.diagnostic = [](const char* data, std::size_t size, void* user) {
        static_cast<JitResult*>(user)->diagnostics.append(data, size);
    };
    callbacks.output = [](const char* data, std::size_t size, void* user) {
        static_cast<JitResult*>(user)->output.append(data, size);
    };
    callbacks.user = &result;
    lzcc_jit_image* image = nullptr;
    result.status = lzcc_jit_compile(&raw.raw, resolve, resolve_user, &callbacks, &image);
    result.image = JitImage::adopt(image);
    return result;
}

}  // namespace lzcc
