// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant
//
// In-process C ABI around the compiler core. Included by src/unity.cpp after
// driver/main.cpp so it can reuse the existing option parser and compile path.

#include "../../include/lzcc/compile.h"

namespace {

#if defined(__wasi__)
#  define LZCC_API_EXPORT(name) __attribute__((export_name(name)))
#else
#  define LZCC_API_EXPORT(name)
#endif

constexpr StringView memory_output_path = "<lzcc-output>";

void api_text_sink(StringView text, void* user) {
    auto* callback = static_cast<const lzcc_compile_callbacks*>(user);
    if (callback && callback->diagnostic)
        callback->diagnostic(text.data(), static_cast<size_t>(text.size()), callback->user);
    else
        std::fwrite(text.data(), 1, text.size(), stderr);
}

void api_output_sink(StringView text, void* user) {
    auto* callback = static_cast<const lzcc_compile_callbacks*>(user);
    if (callback && callback->output)
        callback->output(text.data(), static_cast<size_t>(text.size()), callback->user);
    else
        std::fwrite(text.data(), 1, text.size(), stdout);
}

bool api_artifact_sink(const char* path, StringView data, bool, void* user) {
    if (StringView(path) != memory_output_path) return false;
    auto* callback = static_cast<const lzcc_compile_callbacks*>(user);
    if (callback && callback->artifact)
        callback->artifact(data.data(), static_cast<size_t>(data.size()), callback->user);
    return true;
}

void reset_library_state() {
    using namespace Ftl;
    memory_source_path = {};
    memory_source_text = {};
    reset_cell_diagnostics();
    diag_set_text_sinks(nullptr, nullptr, nullptr);
    diag_capture(nullptr);
    front_end_cache_group(false);
    diag_ctx = {};
    diag_all_candidates = false;
    diag_lib_frames = false;
    diag_set_cxx_std(2023);
    set_line_map(nullptr);
    diag_set_line_marks(nullptr);
    diag_set_end_lines(nullptr);
    diag_set_line_order(nullptr);
    diag_set_line_alias(nullptr);
    set_diag_file("<input>");

    release_ast();
    IR::reset_ir_state();
    Types::reset();
    bump_arena_epoch();
    parse_setup = ParseSetup{};
    lex_options = LexOptions{};
    macro_prefix_map.clear();
    unit_base_files.clear();
    runtime_forward_symbols.clear();
    load_deps.clear();
    load_dirs.clear();
    load_unit_dirs.clear();
    Plugin::whole_program = true;
    Plugin::link_warnings = false;
    dropped_members.clear();
    link_want.clear();
    asm_reads.clear();
    asm_invalid_text.clear();
    Track::recorder = nullptr;
    output_copy = nullptr;
    output_sink = nullptr;
    output_sink_context = nullptr;
    Backend::func_code_cache = nullptr;
    Backend::func_memo = nullptr;
    loop_stats_on = false;

    sanitize = {};
    signed_wrap = false;
    int_conversion_off = false;
    implicit_decl_off = false;
    freestanding = false;
    native_object = false;
    pic = false;
    runtime_object = false;
    external_runtime = false;
    module_object = false;
    allow_cross_tu_virtual = false;
    c_abi = false;
    profiling = false;
    stack_protector = 0;
    dynamic_loading = false;
    rounding_math = false;
    fast_math = {};
    popcnt_insn = false;
    x87_long_double = false;
    c_before_c23 = false;
    c_stdc_version = 202311;
    gnu89_inline = false;
    fcommon = false;
    unit_contracts = nullptr;
    unit_common = nullptr;
    unit_no_char8 = nullptr;
    native_libc = false;
    target_vector_bytes = 16;
    target_isa_bits = target_is_x64 ? 1 : 0;
    target_attr_isa = nullptr;

    lzcc_cli_mode = false;
    cli_display_name.clear();
}

struct ApiCall {
    int argc;
    char** argv;
    const lzcc_compile_callbacks* callbacks;
    bool capture_output;
    int result;
    StringView memory_source_path;
    StringView memory_source_text;
};

int run_api_call(void* p) {
    ApiCall* call = static_cast<ApiCall*>(p);
    reset_library_state();
    Ftl::memory_source_path = call->memory_source_path;
    Ftl::memory_source_text = call->memory_source_text;
    Ftl::diag_set_text_sinks(api_text_sink, api_output_sink, const_cast<lzcc_compile_callbacks*>(call->callbacks));
    if (call->capture_output) {
        Ftl::output_sink = api_artifact_sink;
        Ftl::output_sink_context = const_cast<lzcc_compile_callbacks*>(call->callbacks);
    }
    try {
        call->result = main_on_large_stack(call->argc, call->argv);
    } catch (const Ftl::LibraryExit& e) {
        call->result = e.code;
    } catch (const Ftl::CellError&) {
        call->result = 1;
    } catch (...) {
        call->result = 4;
    }
    return call->result;
}

int run_compile_storage(Vec<String>& storage, const lzcc_compile_callbacks* callbacks, bool capture_output,
                        StringView memory_source_path = {}, StringView memory_source_text = {}) {
    Ftl::library_mode = true;
    Vec<char*> mutable_argv;
    mutable_argv.reserve(storage.size() + 1);
    for (String& s : storage) mutable_argv.push_back(s.data());
    mutable_argv.push_back(nullptr);

    int old_argc = main_argc;
    char** old_argv = main_argv;
    main_argc = static_cast<int>(storage.size());
    main_argv = mutable_argv.data();

    ApiCall call{main_argc, mutable_argv.data(), callbacks, capture_output, 4, memory_source_path, memory_source_text};
    try {
        Ftl::run_with_large_stack(usize{256} << 20, run_api_call, &call);
    } catch (const Ftl::LibraryExit& e) {
        call.result = e.code;
    } catch (...) {
        call.result = 4;
    }

    main_argc = old_argc;
    main_argv = old_argv;
    Ftl::library_mode = false;
    Ftl::memory_source_path = {};
    Ftl::memory_source_text = {};
    Ftl::diag_set_text_sinks(nullptr, nullptr, nullptr);
    Ftl::diag_capture(nullptr);
    Ftl::output_sink = nullptr;
    Ftl::output_sink_context = nullptr;
    return call.result;
}

bool valid_string_array(const char* const* values, size_t count) {
    if (count && !values) return false;
    for (size_t i = 0; i < count; ++i)
        if (!values[i]) return false;
    return true;
}

void push_joined(Vec<String>& storage, const char* prefix, const char* value) {
    String s(prefix);
    s += value;
    storage.push_back(std::move(s));
}

}  // namespace

extern "C" unsigned int LZCC_API_EXPORT("lzcc_compile_abi_version") lzcc_compile_abi_version(void) {
    return LZCC_COMPILE_ABI_VERSION;
}

extern "C" int LZCC_API_EXPORT("lzcc_compile_args") lzcc_compile_args(int argc, const char* const* argv,
                                                                      const lzcc_compile_callbacks* callbacks) {
    if (argc <= 1 || !argv) return 2;
    for (int i = 0; i < argc; ++i)
        if (!argv[i]) return 2;

    Vec<String> storage;
    storage.reserve(static_cast<usize>(argc));
    for (int i = 0; i < argc; ++i) {
        // Always use the standalone compiler personality; the lzcc driver
        // needs an external linker and process spawning.
        storage.emplace_back(i == 0 ? StringView("ftlc") : StringView(argv[i]));
    }
    return run_compile_storage(storage, callbacks, false);
}

static int compile_request_impl(const lzcc_compile_request* request,
                                const lzcc_compile_callbacks* callbacks,
                                const char* source_text, const char* source_name, const char* emit_function) {
    if (!request) return 2;
    if (!valid_string_array(request->sources, request->source_count)
        || !valid_string_array(request->include_dirs, request->include_dir_count)
        || !valid_string_array(request->defines, request->define_count)
        || !valid_string_array(request->undefines, request->undefine_count)
        || !valid_string_array(request->flags, request->flag_count)
        || !valid_string_array(request->link_flags, request->link_flag_count)
        || !valid_string_array(request->library_dirs, request->library_dir_count)
        || !valid_string_array(request->libraries, request->library_count)
        || !valid_string_array(request->exports, request->export_count))
        return 2;
    if (request->capture_output && (!callbacks || !callbacks->artifact)) return 2;

    String memory_source_name;
    StringView memory_source_path, memory_source_view;
    if (source_text) {
        memory_source_name = source_name && *source_name ? source_name : "<memory>";
        memory_source_path = memory_source_name;
        memory_source_view = source_text;
    }

    Vec<String> storage;
    storage.emplace_back("ftlc");
    if (emit_function && *emit_function) push_joined(storage, "--emit-function=", emit_function);
    for (size_t i = 0; i < request->flag_count; ++i) storage.emplace_back(request->flags[i]);
    if (request->optimization && *request->optimization) storage.emplace_back(request->optimization);
    if (request->debug) storage.emplace_back("-g");
    if (request->pic) storage.emplace_back("-fPIC");
    if (request->freestanding) storage.emplace_back("-ffreestanding");
    if (request->compile_only) storage.emplace_back("-c");
    if (request->syntax_only) storage.emplace_back("-fsyntax-only");
    if (request->preprocess) storage.emplace_back("-E");
    if (request->assembly) storage.emplace_back("-S");
    for (size_t i = 0; i < request->include_dir_count; ++i)
        push_joined(storage, "-I", request->include_dirs[i]);
    for (size_t i = 0; i < request->define_count; ++i) push_joined(storage, "-D", request->defines[i]);
    for (size_t i = 0; i < request->undefine_count; ++i) push_joined(storage, "-U", request->undefines[i]);
    for (size_t i = 0; i < request->library_dir_count; ++i)
        push_joined(storage, "-L", request->library_dirs[i]);
    for (size_t i = 0; i < request->export_count; ++i)
        push_joined(storage, "-Wl,--export=", request->exports[i]);
    if (request->max_memory) {
        String flag = "-Wl,--max-memory=";
        flag += std::to_string(request->max_memory);
        storage.push_back(std::move(flag));
    }
    if (request->language && *request->language) {
        storage.emplace_back("-x");
        storage.emplace_back(request->language);
    }
    if (request->entry && *request->entry) {
        storage.emplace_back("-e");
        storage.emplace_back(request->entry);
    }
    if (request->capture_output) {
        storage.emplace_back("-o");
        storage.emplace_back(memory_output_path.data(), memory_output_path.size());
    } else if (request->output && *request->output) {
        storage.emplace_back("-o");
        storage.emplace_back(request->output);
    }
    for (size_t i = 0; i < request->source_count; ++i) storage.emplace_back(request->sources[i]);
    if (!memory_source_path.empty()) storage.emplace_back(memory_source_name);
    for (size_t i = 0; i < request->library_count; ++i)
        push_joined(storage, "-l", request->libraries[i]);
    for (size_t i = 0; i < request->link_flag_count; ++i) storage.emplace_back(request->link_flags[i]);

    return run_compile_storage(storage, callbacks, request->capture_output != 0,
                               memory_source_path, memory_source_view);
}

}  // namespace

extern "C" unsigned int LZCC_API_EXPORT("lzcc_compile_v3_abi_version") lzcc_compile_v3_abi_version(void) {
    return LZCC_COMPILE_V3_ABI_VERSION;
}

extern "C" int LZCC_API_EXPORT("lzcc_compile") lzcc_compile(
    const lzcc_compile_request* request, const lzcc_compile_callbacks* callbacks) {
    return compile_request_impl(request, callbacks, nullptr, nullptr, nullptr);
}

extern "C" int LZCC_API_EXPORT("lzcc_compile_v3") lzcc_compile_v3(
    const lzcc_compile_request_v3* request, const lzcc_compile_callbacks* callbacks) {
    if (!request) return 2;
    return compile_request_impl(&request->base, callbacks, request->source_text,
                                request->source_name, request->emit_function);
}
