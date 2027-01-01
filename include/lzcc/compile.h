// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant
//
// Public C ABI for compiling in-process with the lzcc/ftlc compiler core.

#ifndef LZCC_COMPILE_H
#define LZCC_COMPILE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// ABI v2 remains frozen for existing callers. Extensions use a size-distinct v3 request.
#define LZCC_COMPILE_ABI_VERSION 2u
#define LZCC_COMPILE_V3_ABI_VERSION 3u

// Receives a chunk of text or output bytes. `data` is only valid for the
// duration of the call.
typedef void (*lzcc_write_fn)(const char* data, size_t size, void* user);

typedef struct lzcc_compile_callbacks {
    // Diagnostics normally written to stderr. NULL writes to stderr.
    lzcc_write_fn diagnostic;
    // Output normally written to stdout (for example -E). NULL writes to stdout.
    lzcc_write_fn output;
    void* user;
    // Receives the main output bytes when a request sets capture_output.
    lzcc_write_fn artifact;
} lzcc_compile_callbacks;

// Zero-initialize this structure for the defaults; set only the fields you
// need. Counts of zero mean the corresponding pointer may be NULL.
typedef struct lzcc_compile_request {
    const char* const* sources;
    size_t source_count;
    const char* output;  // output path; ignored when capture_output is set
    const char* language;
    const char* entry;   // freestanding entry symbol
    const char* optimization;  // e.g. "-O3"; NULL uses the compiler default

    const char* const* include_dirs;
    size_t include_dir_count;
    const char* const* defines;
    size_t define_count;
    const char* const* undefines;
    size_t undefine_count;
    const char* const* flags;
    size_t flag_count;
    const char* const* link_flags;
    size_t link_flag_count;
    const char* const* library_dirs;
    size_t library_dir_count;
    const char* const* libraries;
    size_t library_count;
    const char* const* exports;
    size_t export_count;
    size_t max_memory;

    int debug;
    int pic;
    int freestanding;
    int compile_only;
    int syntax_only;
    int preprocess;
    int assembly;
    int capture_output;  // deliver the main output to callbacks->artifact
} lzcc_compile_request;

// Returns LZCC_COMPILE_ABI_VERSION.
unsigned int lzcc_compile_abi_version(void);

// Compiles using the standalone compiler's command-line syntax. argv[0] is
// the program name; the personality is always the standalone compiler, not the
// lzcc driver. The output file is written to disk as usual.
//
// Returns 0 on success, 1 on compile/link errors, 2 for an invalid command
// line, and 4 for an internal compiler error. The call does not terminate the
// host process. `callbacks` may be NULL.
int lzcc_compile_args(int argc, const char* const* argv, const lzcc_compile_callbacks* callbacks);

// Compiles a structured request. The same return statuses apply. If
// capture_output is nonzero, the main output is not written to disk and is
// passed to callbacks->artifact instead.
int lzcc_compile(const lzcc_compile_request* request, const lzcc_compile_callbacks* callbacks);

// ABI v3 extends the request without changing the layout read by lzcc_compile().
// Applications must check lzcc_compile_v3_abi_version() before using this API.
typedef struct lzcc_compile_request_v3 {
    lzcc_compile_request base;
    const char* source_text;    // optional in-memory source
    const char* source_name;    // optional virtual path; defaults to "<memory>"
    const char* emit_function;  // optional self-contained function output
} lzcc_compile_request_v3;

unsigned int lzcc_compile_v3_abi_version(void);
int lzcc_compile_v3(const lzcc_compile_request_v3* request, const lzcc_compile_callbacks* callbacks);

// Native in-memory JIT modules are supported on x86-64/AArch64 Linux.
typedef void* (*lzcc_jit_symbol_fn)(const char* name, void* user);
typedef struct lzcc_jit_image lzcc_jit_image;

int lzcc_jit_compile(const lzcc_compile_request_v3* request, lzcc_jit_symbol_fn resolve,
                     void* resolve_user, const lzcc_compile_callbacks* callbacks, lzcc_jit_image** image);
void* lzcc_jit_lookup(const lzcc_jit_image* image, const char* name);
int lzcc_jit_destroy(lzcc_jit_image* image);

#ifdef __cplusplus
}
#endif

#endif
