# Fork guide: `lzcc`, native objects, and freestanding builds

This fork keeps the original FTLC compiler and runtime, and adds workflows for building native objects, linking with system libraries, sharing the runtime, and compiling freestanding programs.

Everything described here is available from the same compiler binary. The behavior is selected by the name it is invoked as, or by explicit flags.

## Personalities: `ftlc` and `lzcc`

| Name | Behavior |
|---|---|
| `ftlc` | Original standalone compiler: static executables with FTLC's runtime built in. |
| `lzcc` | GCC/Clang-compatible driver: native ELF objects, external system linker, automatic FTLC runtime linking. |

```sh
ln -s /path/to/ftlc lzcc
lzcc --version
```

`--driver=ftlc` forces the standalone personality and `--driver=cc` forces the `lzcc` driver. Low-level native-object flags are accepted by either name, but the normal user-facing entry point for native objects is `lzcc`.

## Using `lzcc`

`lzcc` accepts the usual driver flags and invokes the system linker for final links.

```sh
lzcc hello.c -o hello
lzcc -O3 -Wall -Wextra main.cpp util.cpp -o app
```

Common options:

- `-c` compiles each source file to a native ELF object.
- `-shared` builds a shared library against the shared FTLC runtime.
- `-fPIC` / `-fno-pic` controls position-independent code.
- `-I/-D/-U`, `-L/-l/-Wl`, `-pthread`, `-O*`, `-g`, `-std=`, warning flags, and dependency flags are passed through in the familiar way.
- `-o <file>` selects the output file.
- `-E`, `-S`, and `-fsyntax-only` delegate to the standalone compiler behavior.

Examples:

```sh
# Compile and link a whole program
lzcc main.cpp -o app

# Compile separate objects, then link
lzcc -c main.cpp -o main.o
lzcc -c util.cpp -o util.o
lzcc main.o util.o -o app

# Build a shared library
lzcc -shared -fPIC library.cpp -o liblibrary.so
```

For separate compilation (`-c` plus archives or multi-object links), use the legacy standalone mode (`lzcc --driver=ftlc`, or invoke the binary as `ftlc`). The compatibility driver's `-c` path emits native module objects intended for C-ABI boundaries rather than cross-unit C++ imports.

### Linker and runtime cache

By default `lzcc` invokes `cc` for the final link. Override it with `LZCC_LINKER`:

```sh
LZCC_LINKER=clang lzcc main.c -o app
```

`lzcc -shared` builds or reuses a cached `libftlc.so` and links the library against it. The cache directory defaults to `$XDG_CACHE_HOME/lzcc` or `~/.cache/lzcc`. Override it with `LZCC_RUNTIME_DIR`; force a rebuild with `LZCC_REBUILD_RUNTIME=1`.

```sh
LZCC_RUNTIME_DIR="$PWD/runtime-cache" lzcc -shared -fPIC mod.cpp -o libmod.so
```

Objects produced by `lzcc -c` are native ELF objects intended for linking through `lzcc` (or with an explicit FTLC runtime object). They are not standalone host-compiler objects.

## Runtime symbol forwarding

FTLC's runtime normally supplies its own implementations. A consumer object can instead forward selected runtime symbols to the host C library or to another symbol.

The default `libc` profile forwards:

- `dlopen`, `dlsym`, `dlclose`, `dlerror`;
- `pthread_create`, `pthread_join`, `pthread_detach`, `pthread_exit`.

The default profile is embedded in the driver, so a copied `lzcc` binary still has `libc` forwarding available without any profile directory. A `profiles/libc.forward` or `assets/profiles/libc.forward` file in the working directory or near the executable takes precedence (the legacy `profiles/` lookup is kept for compatibility).

Profile files use one `runtime_symbol[=host_symbol]` mapping per line; `#` starts a comment.

```text
# assets/profiles/libc.forward
dlopen=dlopen
pthread_create=pthread_create
```

Relevant flags:

```sh
lzcc main.c                                  # default libc profile (on by default)
lzcc --forward-profile=none main.c           # disable forwarding
lzcc --no-forward main.c                     # same, without loading a profile
lzcc --forward-profile=assets/profiles/custom.forward main.c
lzcc --forward-symbol=dlopen=my_dlopen main.c
ftlc --module-object --forward-profile=assets/profiles/libc.forward -o mod.o mod.c
```

`--forward-symbol` wins over profile entries. Runtime-object builds (`--runtime-object` and `libftlc.so`) ignore forwarding and keep their own implementations ready. `LZCC_PROFILE_DIR` adds a directory to the profile search path.

## Native object modes

The low-level object modes are available from both `ftlc` and `lzcc`. Native object output is currently implemented for x86-64 Linux.

| Flag | Purpose |
|---|---|
| `--native-object` | Emit a whole-program relocatable ELF object. Requires `-o <file>`. |
| `--runtime-object` | Emit the hosted FTLC runtime once as a native object. No input files are needed. |
| `--external-runtime` | Build a native object that references a separate `--runtime-object`. |
| `--module-object` | Emit a main-less PIC module object with an external runtime. Implies `--external-runtime`. |
| `--shared-object` | Compatibility alias for `--module-object`. |
| `-fPIC` | Emit position-independent code for native/module objects. |
| `-fcommon` | Emit ELF common symbols compatible with GCC/Clang objects. |
| `--forward-symbol=<from>[=<to>]` | Forward one runtime symbol to a host or custom symbol. |

Conflicting modes are rejected early (for example, `--runtime-object` cannot be combined with `--external-runtime`, and freestanding options cannot be combined with runtime-object modes).

### Direct native object

```sh
ftlc --native-object app.c -o app.o
cc -no-pie app.o -lm -lpthread -ldl -o app
```

The object contains the program and its private runtime. Undefined C symbols are imports resolved by the host linker.

### Shared static runtime

Build the runtime once and reference it from consumer objects:

```sh
ftlc --runtime-object -o runtime.o
ftlc --external-runtime --native-object app.c -o app.o
cc -no-pie app.o runtime.o -lm -lpthread -ldl -o app
```

`lzcc` automates this split for normal builds. Runtime symbols are exported with the `__ftlc_rt_` prefix.

### Shared `libftlc.so`

For position-independent objects, build a shared runtime and link modules against it:

```sh
ftlc -fPIC --runtime-object -o runtime-pic.o
cc -shared -Wl,-soname,libftlc.so -o libftlc.so runtime-pic.o -lm -lpthread -ldl

ftlc --module-object -fPIC mod.c -o mod.o
cc -shared mod.o -L. -lftlc -Wl,-rpath,'$ORIGIN' -o libmod.so
```

`lzcc -shared` performs these steps automatically and caches `libftlc.so` as described above. Module objects can be loaded with `dlopen` without exporting runtime symbols from the main executable.

### Host names and C ABI

Native-object mode uses the SysV C ABI at the host boundary for supported signatures: scalars, pointers, by-value structs (including stack-passed and mixed INTEGER/SSE aggregates), and C variadics. Internal C++ functions keep FTLC's normal ABI.

Functions and global variables can be imported or exported with host attributes. Use `import_name` / `export_name` for the symbol name and optional `import_module` for the module name (default `env`):

```cpp
[[gnu::export_name("add")]]
int add(int a, int b) { return a + b; }

[[clang::import_name("puts")]]
int host_puts(const char* s);

__attribute__((export_name("global_value")))
int global_value = 42;

__attribute__((import_module("env"), import_name("host_callback")))
int host_callback(int x);
```

Namespaced forms `[[gnu::...]]` and `[[clang::...]]`, as well as GNU `__attribute__((...))`, are supported. Host-named functions must use a C-compatible signature; namespaced imports/exports work on both functions and globals.

Function-pointer bridging converts between FTLC function-pointer IDs and raw host C callback addresses when values cross the native C ABI boundary, including callbacks passed to host imports, exported functions, by-value POD fields, and shared-runtime callbacks. Callbacks reached through arbitrary pointer graphs or unions are not supported. See [C and C++ interoperability limitations](interoperability.md) for the tested contract, known limitations, and test coverage.

## Freestanding workflow

`-ffreestanding` (also selected by `--no-runtime`, `-nostdlib`, `-nodefaultlibs`, and `-nostartfiles`) builds without FTLC's hosted runtime or library prelude. `-fno-freestanding` and `-fhosted` return to hosted mode.

```sh
ftlc -ffreestanding -e _start bare.c -o bare.elf
```

In freestanding mode:

- `__STDC_HOSTED__` is `0` and the hosted runtime is omitted.
- A minimal freestanding prelude supplies basic integer/size types, atomics, memory/bit helpers, and `__int128` support; hosted-only headers and runtime features report errors.
- `-e <symbol>` / `--entry=<symbol>` chooses the ELF entry point (default `_start`). It is only valid with freestanding mode.
- Supported targets are x86-64 Linux, AArch64 Linux, and WebAssembly/WASI. Hosted-only features and runtime-object modes report errors when combined with freestanding.

With `--native-object`, freestanding mode emits a runtime-free `ET_REL` object containing only the user's code. It has no `main` or startup, exports external user functions, and leaves undefined C calls as imports, so it can be linked with `ld`, `cc -nostdlib`, linker scripts, or another freestanding runtime:

```sh
ftlc -ffreestanding --native-object -e _start bare.c -o bare.o
cc -nostdlib -Wl,-T,layout.ld bare.o -o bare.elf
```

WebAssembly freestanding builds can emit bare modules with explicit exports and memory limits:

```sh
ftlc -ffreestanding -Wl,--export=entry -Wl,--max-memory=65536 module.c -o module.wasm
```

## Git includes

The compiler exposes include-prefix hooks for plugins. The bundled `git` plugin uses the `git:` prefix to fetch a
header from a git repository and cache it locally. It is part of the plugin builds (`ftlc-plugins` / `lzcc-plugins`);
a plain `ftlc`/`lzcc` without plugins reports `git:` includes as unresolved. This makes examples and small libraries
usable without a manual checkout or `-I` flag:

```c
#include <git:github.com/KaruroChori/kd3@da0866e8c73f1e33eec4e3f88261725f81da0ddf#include/kd3/kd3.hpp>
```

The syntax is:

```text
#include <git:REPOSITORY[@REF]#PATH>
```

- `REPOSITORY` is a URL (`https://`, `ssh://`, `git://`, `file://`), an absolute local path, a GitHub shorthand
  `github.com/owner/repo`, or `owner/repo`.
- `REF` is optional and may be a branch, tag, or commit. Pin a commit for reproducible builds; without it the
  repository's default branch is used.
- `PATH` is relative to the repository root.

Fetched repositories live under `$LZCC_GIT_CACHE` (or `$FTLC_GIT_CACHE`, then `$XDG_CACHE_HOME/lzcc/git`, then
`~/.cache/lzcc/git`). Directories containing the header are added to the include search path so nested
`<...>`/`"..."` includes in the fetched library resolve as usual. `git` must be installed; network access is only
needed when a repository/ref is not already cached. Host builds (x86-64 and arm64 Linux) fetch as needed; the
Windows-hosted compiler does not provide the plugin. A WebAssembly-hosted compiler cannot spawn `git`, so its git
plugin resolves headers that were preloaded into a cache directory named by `$LZCC_GIT_CACHE`.

Plugins register an include prefix with `.include_prefixes` and handle it with `.include` (see
[Plugins](plugins.md#include-prefixes)).

## Plugins and pragmas

Plugins are compiled into the compiler binary; they are not loaded at run time. Build `ftlc-plugins` with `sh plugins/build.sh`, then use that binary directly or as the `lzcc` personality (copy or symlink it as `lzcc`). The `lzcc` driver forwards plugin options to the compiler backend:

```sh
lzcc --plugins
lzcc --plugin-trace file.cpp -o app
lzcc --plugin-out=build/plugin-output file.cpp -o app
lzcc --emit-vscode=.vscode-syntax
lzcc -Wplugin-<name> file.cpp -o app
```

Plugins can claim `#pragma` and `_Pragma` names through `.pragmas` and handle them with `.pragma`. The pragma text is passed after line splicing and comment removal, and `_Pragma` generated by a macro is dispatched too. See [Plugins](plugins.md#pragmas-pragma-and-_pragma-hooks) for the API, `PragmaIn` fields, `Out::code` / `Out::string`, and `--plugin-trace`.

The default plugin build also includes an OpenMP stub (`plugins/omp/omp.cpp`): `#pragma omp ...` and `_Pragma("omp ...")` are accepted but intentionally produce no parallel code, so programs remain serial. A plain `ftlc`/`lzcc` binary without plugins lists no plugins for `--plugins` and does not include the stub; use an `ftlc-plugins` build (optionally copied or symlinked as `lzcc`) for plugin support.

## C++26 reflection (experimental)

The fork implements a practical subset of C++26 reflection for `-std=c++26 -freflection`. Both the C++26 language mode and the flag are required; reflection syntax and `-freflection` are rejected otherwise.

- `<meta>` and `std::meta::info`, plus `access_context::unchecked()` and `current()`;
- reflection `^^` for types, class templates, namespaces, fields, member/free functions, parameters, and enumerators;
- type, member, value/enumerator, and function/member-pointer splices (`[: expr :]`, `&[:Fn:]`, `typename [: ... :]`), and `template for (constexpr auto mem : members)`;
- annotations `[[= value ]]` on data members, classes/structs, and functions;
- consteval queries used by the library ecosystem: `nonstatic_data_members_of`, `members_of`, `parameters_of`, `return_type_of`, `enumerators_of`, `annotations_of`, `identifier_of`, `type_of`, `template_of`, `dealias`, `remove_const`, `remove_cvref`, `is_same_type`, `is_structural_type`, `is_class_type`, `is_lvalue_reference_type`, `is_integral_type`, `is_floating_point_type`, `is_type`, `is_function`, `has_identifier`, `is_static_member`, `extract`, and `reflect_constant*` entry points;
- `std::define_static_array`, `std::define_static_string`, and `std::define_static_object`.

This is intentionally a focused subset rather than full standard reflection; it has been validated on real projects (including `reflite` and `mcpp`). The full standard API surface (including reflection-based type generation and every metafunction) is not implemented yet.

## Fork update policy

Self-update is disabled in the fork: `ftlc upgrade` reports that lzcc is updated from the fork and does not install upstream releases. Build or pull the fork and rebuild as described in [Build from source](build.md).

For maintainers, upstream releases are synchronized with merge commits so upstream history and tags remain ancestors of the fork's `master`; backup branches are kept for rewritten work.

## Using lzcc with Xmake

The repository includes an `lzcc` toolchain definition for ordinary stock xmake projects; no custom xmake build
is required. Install the compiler as described in [Build from source](build.md), then either include the toolchain
directly in a project's `xmake.lua`:

```lua
includes("/path/to/lzcc/tools/xmake/lzcc/xmake.lua")

set_toolchains("lzcc")
```

or copy/symlink `tools/xmake/lzcc` into `~/.xmake/toolchains/lzcc` and select it with
`set_toolchains("lzcc")` or `xmake f --toolchain=lzcc`. The toolchain finds `lzcc` on `PATH`, or uses the binary
named by the `LZCC` environment variable:

```sh
LZCC="$HOME/.local/bin/lzcc" xmake
```

## Current scope

- Native object, module, and shared-runtime output is currently x86-64 Linux.
- Freestanding mode covers x86-64 Linux, AArch64 Linux, and WebAssembly/WASI.
- The OpenMP plugin is a source-compatibility stub, not parallel OpenMP.
- The default `ftlc` hosted workflow remains static and unchanged.
