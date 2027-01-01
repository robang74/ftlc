<!--
SPDX-License-Identifier: LGPL-3.0-or-later
Copyright (c) 2026 karurochari
Copyright (c) 2026 lazy-eggplant
-->

# Compiler library API

The compiler core can be used in-process through a small C ABI. It is declared in
`include/lzcc/compile.h` and exported by library builds of the compiler (including the WebAssembly
module). The first version wraps the standalone compiler command line, so existing options and
frontend/backend behavior apply, but compilation runs inside the caller instead of a child process.

## API

```c
#include <lzcc/compile.h>

static void diagnostics(const char* data, size_t size, void* user) {
    fwrite(data, 1, size, stderr);
}

int main(void) {
    const char* argv[] = {"ftlc", "-O3", "-Iinclude", "main.cpp", "-o", "app"};
    lzcc_compile_callbacks callbacks = {diagnostics, NULL, NULL};
    return lzcc_compile_args((int)(sizeof(argv) / sizeof(argv[0])), argv, &callbacks);
}
```

`lzcc_compile_args` accepts the standalone compiler's arguments. `argv[0]` is the program name;
the personality is always the standalone compiler (`ftlc`), not the `lzcc` driver, because the
driver needs an external linker and process spawning. Output files are written to disk as usual.

The return value uses the compiler's exit statuses:

- `0`: success (warnings are allowed)
- `1`: errors in the program or link
- `2`: wrong command line
- `4`: internal compiler error

The call does not call `exit` or terminate the host. Diagnostics that would go to stderr are passed to
`callbacks->diagnostic`; output that would go to stdout (for example from `-E`) is passed to
`callbacks->output`. A `NULL` callback writes to the corresponding standard stream. `callbacks` itself
may be `NULL`.

`lzcc_compile_abi_version()` returns `LZCC_COMPILE_ABI_VERSION` (ABI v2). That request layout is frozen: the
original `lzcc_compile()` entry point continues to read only the v2 structure, preserving existing
binary callers.

The extended structured API uses a distinct `lzcc_compile_request_v3` and `lzcc_compile_v3()`.
Check `lzcc_compile_v3_abi_version() == LZCC_COMPILE_V3_ABI_VERSION` before using it. Keeping the
v3 extension in a separate structure and entry point avoids reading beyond an older application's
v2 request allocation. The C++ wrapper in `compile.hpp` uses ABI v3 and therefore requires a
library that exports the v3 entry points.

C++ callers can include `<lzcc/compile.hpp>`, which provides `lzcc::compile(argv)` and returns a
`CompileResult` containing the status, captured diagnostics and captured stdout:

```cpp
#include <lzcc/compile.hpp>

auto result = lzcc::compile({"ftlc", "-O2", "main.cpp", "-o", "app"});
if (!result.ok()) {
    // result.diagnostics has the compiler output
}
```

## Structured requests and in-memory output

`lzcc_compile` takes a zero-initialized `lzcc_compile_request` instead of an argument
vector. Set only the fields you need:

```c
lzcc_compile_request request = {0};
const char* sources[] = {"main.cpp", "util.cpp"};
request.sources = sources;
request.source_count = 2;
request.output = "app";
request.optimization = "-O2";
request.include_dirs = (const char*[]){"include"};
request.include_dir_count = 1;
request.defines = (const char*[]){"NDEBUG"};
request.define_count = 1;

lzcc_compile_callbacks callbacks = {0};
callbacks.diagnostic = on_diagnostic;
int status = lzcc_compile(&request, &callbacks);
```

Set `capture_output = 1` to suppress the output file and receive its bytes through
`callbacks.artifact` instead. This is the basis for compiling to memory or feeding generated
modules into a JIT. `CompileResult::artifact` exposes the same path in C++:

```cpp
lzcc::CompileRequest request;
request.add_source("main.cpp");
request.optimization = "-O3";
request.capture_output = true;
auto result = lzcc::compile(request);
// result.artifact holds the executable/module/object bytes
```

For WebAssembly or other targets that take linker exports, use `request.exports` and
`request.max_memory`; they become `-Wl,--export=...` and `-Wl,--max-memory=...`.

### ABI v3: generated source and raw function output

The v3 request embeds the original v2 request as `base`, then adds optional in-memory source and
raw-function output fields:

```c
lzcc_compile_request_v3 request = {0};
request.base.optimization = "-O3";
request.base.capture_output = 1;
request.source_text = "double square(double x) { return x * x; }";
request.source_name = "generated.c";
request.emit_function = "square";

if (lzcc_compile_v3_abi_version() != LZCC_COMPILE_V3_ABI_VERSION)
    return 4; /* incompatible compiler-library ABI */
int status = lzcc_compile_v3(&request, &callbacks);
```

`source_text` is compiled in addition to any paths in `base.sources`; `source_name` is a virtual
path used for diagnostics and include resolution (default `<memory>`). In-memory inputs bypass
source-file reads and are marked uncacheable. `emit_function` asks the backend to emit one
self-contained function into the captured artifact; the architecture-specific relocation limits
are documented with the backend feature and tests.

## In-memory native JIT modules

On x86-64 and AArch64 Linux, the API can compile a structured v3 request into a native module
object, load that object into a managed memory mapping, and return an opaque image handle. This
path uses the same source-text and compiler options as `lzcc_compile_v3()`; output-file and
compile-only modes are managed internally by the JIT loader.

```c
lzcc_compile_request_v3 request = {0};
const char* exports[] = {"jit_answer"};
request.base.exports = exports;
request.base.export_count = 1;
request.base.optimization = "-O2";
request.source_text = "extern \"C\" int jit_answer(void) { return 42; }";
request.source_name = "jit_answer.cpp";

lzcc_jit_image* image = NULL;
int status = lzcc_jit_compile(&request, NULL, NULL, NULL, &image);
if (status == 0) {
    int (*answer)(void) = (int (*)(void))lzcc_jit_lookup(image, "jit_answer");
    /* call answer(), then release the image */
    lzcc_jit_destroy(image);
}
```

The optional symbol resolver callback handles host imports not found in the process or FTLC
runtime. Image destruction removes registered exit callbacks owned by the image and unmaps it.
Thread-local storage relocations are currently rejected. Module finalizers are not run on destroy;
avoid relying on `.fini_array` teardown for dynamically unloaded images. The caller must ensure
that no thread is executing code from an image when it is destroyed.

The C++ wrapper provides `lzcc::jit_compile()`, `lzcc::JitResult`, and the move-only
`lzcc::JitImage` RAII handle. Exported symbols can be retrieved with `result.image.lookup(name)`.

## Building a library module

A native shared library can be built from the unity source with `LZCC_LIBRARY` defined, which omits
the compiler's `main`:

```sh
g++ -std=c++23 -O2 -fPIC -shared -DLZCC_LIBRARY -Isrc -Ibuild/gen src/unity.cpp -o liblzcc.so
```

The generated `build/gen` files are the same ones used by the normal bootstrap build (`mkembed` and
`mkimage`); see [Building from source](build.md).

For WebAssembly, compile the same source as a WASI reactor module. The API functions carry
`export_name` attributes, so they are exported from the module:

```sh
# Use a host compiler that targets wasm32-wasi (see build.md#other-targets).
build/cross-wasm32-wasi -std=c++23 -O3 -DLZCC_LIBRARY \
    -mexec-model=reactor -Isrc -Ibuild/gen/wasm32-wasi \
    src/unity.cpp -o lzcc-lib.wasm
```

A WebAssembly host instantiates the module, calls `_initialize` once, and can then call
`lzcc_compile_args` repeatedly. The host supplies the WASI filesystem (including the virtual
filesystem in a browser shim) and any additional imports. On WASI, the compiler does not spawn
processes; git includes are resolved from the preloaded `LZCC_GIT_CACHE` as in the normal WASI
compiler build.

Each call resets the compiler's per-invocation diagnostics and option state, so the same module
instance can be reused for multiple builds. Calls are not reentrant or thread-safe; serialize them on
one thread. Compilation itself remains single-threaded on WASI, as in the normal WebAssembly compiler.

## Background daemon and client

The main `lzcc`/`ftlc` binary can run as a long-lived Unix-socket daemon and transparently forward
compilations to it:

```sh
# Start the daemon in the background
lzcc daemon
lzcc daemon --socket /tmp/lzccd.sock --jobs 4
lzcc daemon --foreground --socket /tmp/lzccd.sock   # debug/foreground mode

# Compile through it using an explicit socket or LZCCD_SOCKET
lzcc --socket /tmp/lzccd.sock -O2 main.c -o app
LZCCD_SOCKET=/tmp/lzccd.sock lzcc -O2 main.c -o app
```

The default socket is `$XDG_RUNTIME_DIR/lzccd-UID.sock` or `/tmp/lzccd-UID.sock`. If the configured
daemon is reachable, the main binary forwards the standalone compiler invocation and streams
diagnostics/stdout back; otherwise it falls back to local compilation. The daemon runs one job at a
time (the library API is not reentrant), executes each job in the client's working directory, and
writes output files there. `--jobs N` sets `FTLC_JOBS` for the daemon. Stop it with
`SIGINT`/`SIGTERM`; the socket is removed on clean shutdown.

