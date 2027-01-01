# lzcc

> [!note]
> 
> This branch is a merged development fork combining FTLC and lzcc, maintained by Roberto A. Foglietta.
>
> It is experimental; the licensing split, provenance notes and adoption caveat are recorded in [LICENSE](LICENSE).

The `lzcc` line in this merged project descends from the [KaruroChori/lzcc](https://github.com/KaruroChori/lzcc) fork, itself based on [FTLC](https://github.com/rysana-os/ftlc), and follows the same upstream-MIT / fork-additions-LGPL licensing split. This repository merges the FTLC and lzcc development lines and is maintained by Roberto A. Foglietta.

When I say fast, I really mean it! We are talking about 10x to 100x of difference compared to GCC/Clang[^1]. Most importantly, the actual performance of the final binary are not total trash. With O3 with both gcc and lzcc, the drop was around 20% average. More precise figures attached to a reproducible pipeline are in the making.  

`lzcc` keeps FTLC's single-binary runtime and compiler core, and adds a GCC/Clang-style interface, [limited interoperability](./docs/interoperability.md) when linking code compiled with other toolchains, freestanding support, and so much more. For a more comprehensive list of features, check the list down below.  

- The fork's primary platform is `amd64 Linux`, while `arm64 Linux` is sporadically tested.

- We also test for wasm build, since they are used in our landing page at [karurochori.github.io/lzcc](https://karurochori.github.io/lzcc/).  

- There are no crossbuils being tested in a regular way right now but they should all work.

- The regression suite is maintained in the [robang74/lzcc-tests](https://github.com/robang74/lzcc-tests) submodule as a fork by Roberto A. Foglietta, based on the suite originally published at [KaruroChori/lzcc-tests](https://github.com/KaruroChori/lzcc-tests).

<br>

## Features this fork adds

| Feature | What it adds |
|---|---|
| **`lzcc`** | GCC/Clang-compatible CLI allowing to compile objects compatible with external linkers (SysV C ABI and limited C++ interop). |
| **Shared runtime** | You can share the upstream fltc runtime across multiple executables at the same time. `-fPIC` works. |
| **Runtime symbol forwarding** | It is possible to forward selected runtime symbols to host libc or custom symbols with `--forward-profile`, `--forward-symbol`, `--no-forward`. |
| **Freestanding builds** | `-ffreestanding` works for those who are into that. |
| **fast-math** | With several different subcommands to toggle indivual features. |
| **C++26 reflections** | Not fully complete yet, but enough to cover all of my projects using reflections |
| **Daemonized service** | Share a `lzcc` server in the background to speed up jobs on small files considerably |
| **Support of pragmas in plugin** | Plugins can claim `#pragma` / `_Pragma` names; the default plugin build includes a serial OpenMP stub. |
| **Support for writing code in plugins** | Plugins can generate code. Check the [interpolate](./plugins/interp/example.cpp) to see what is possible. |
| **Git includes (plugin)** | Fetch headers directly from git repositories: `#include <git:repo@ref#include/path.hpp>` with local caching; built as a plugin on the include-prefix hook. |
| **C/C++ extensions** | C `defer` (ISO/IEC TS 25755), `constexpr` array elements in C static initializers |

See the [Fork guide](docs/fork.md) for flags, examples, and current limitations.

<br>

## Platform support

Most compatibility features like the SysV C ABI, external linker support, etc. is only supported on `amd64 linux`. Features like the daemonized service are technically available on any unix system.  

### Build and install

Precompiled binaries for all supported targets (normal and plugin-enabled) are attached to [GitHub Releases](https://github.com/KaruroChori/lzcc/releases) and see [Install](docs/install.md) for asset names. Each release includes a `checksums.txt`.

With [xmake](https://xmake.io/):

```sh
xmake
xmake install -o ~/.local
```

This installs `lzcc`, the `ftlc` compatibility symlink, and their plugin-enabled variants (`lzcc-plugins`, `ftlc-plugins`). See [docs/build.md](docs/build.md) for the manual staged bootstrap and cross-compiler builds.

### Quick examples

```sh
# GCC/Clang-style driver
lzcc main.c -o app
lzcc -c util.c -o util.o
lzcc -shared -fPIC -o libmod.so mod.c

# Shared runtime + DSOs
LZCC_RUNTIME_DIR="$PWD/cache" lzcc -shared -fPIC lib.cpp -o libfoo.so

# Native object for the system linker
ftlc --native-object app.c -o app.o
cc -no-pie app.o -lm -lpthread -ldl -o app

# Freestanding bare module
ftlc -ffreestanding -e _start -Wl,--export=entry -Wl,--max-memory=65536 app.c -o app.wasm

# C defer (TS 25755)
lzcc -std=gnu23 demo.c -o demo
```

<br>

## Documentation

- [Fork guide](docs/fork.md): `lzcc`, native objects, forwarding, freestanding, plugins, reflection, git includes
- [Building from source](docs/build.md): bootstrap, xmake, cross targets
- [Command line](docs/command-line.md)
- [Targets](docs/targets.md)
- [Differences from GCC and Clang](docs/differences.md)
- [Library additions](docs/library.md)
- [Compiler library API](docs/library-api.md)
- [Changes](docs/changes.md)

### About upstream

FTLC is a fast C23 and C++23 compiler with its own runtime and library. It compiles directly to machine code, optimizes by default, and uses all cores. The upstream project has its own documentation and issue tracker at [rysana-os/ftlc](https://github.com/rysana-os/ftlc).

### Licence

Upstream FTLC code is MIT licensed, with a runtime exception: programs you compile with lzcc/FTLC are yours. The lzcc fork's additions and modifications are LGPL-3.0-or-later; see [LICENSE](LICENSE) for the split and `LICENSES/` for the LGPL and GPL texts. A few math routines come from LLVM and Arm under Apache 2.0 with LLVM exceptions. FTLC and its logo are trademarks of Rysana, Inc.; this fork uses the separate name `lzcc` (“lazy c compiler”). The glibc is LGPL-2.1, and dynamic linking against it (what glibc_bridge does) is unambiguously permitted for any license, including proprietary.

> [!INFO]
> 
> The `Makefile` and the building / test systems provided by YML files are under GPLv3 license by Roberto A. Fogletta.

### Evaluation

As stated by a partial tiny but focused adversarial codebase analysis (which the report available [here](LICENSES/adversarial-codebase-check-p1.md)), the above licensing terms and inventory is **incomplete**, at least. Note that such analysis, despite adopting forensic principle as the primary strategy of investigation, has not been conducted with tools that can be fully trusted when an expected scaling value would be at stake. And the same applies to the code produced because the {gcc, g++, clang} compilers output have been massively challenged over decades.

- **Survivorship signal**: because `devel4` branch's codebase reflects three levels of independent developments and authorship passes, a warning about *code-plagarism* that persists there is a real, entrenched signal, not a disposable edit, though it still needs attribution/provenance verification.

Under these circumstances, even when `ftlc`/`lzcc` would be able to compete with `gcc`/`g++`/`clang` and maintain a sensitive advantage in speed (plausible goals), for long years would be useful for fast CD/CI chain for preliminary testing. If the tests fail using a fast compiler, then both the artifact and compiler codebase should be checked and potentially corrected. If it passes, then compiling with established compilers before delivery/deployment will be a conservative but also the only reasonable way to go into production.

All in all, the `ftlc`/`lzcc` support the idea of *fail earlier, fail fast* principle as a viable and conveniently quick approach. And potentially, in the long run, being a solid alternative of the established compilers which probably will evolve as well, at a pace that isn't possible to determine beforehand. In fact, the MIT licensing terms also allows GPL-ed compilers to predate and benefit from faster or more advanced implementations.

From this point of view, the most plausible (but not necessarily the most probable) final outcome is that `ftlc`/`lzcc` would ending up to be a functioning proof-of-concept that more established compilers (including the Intel's `cc`) needs, in order to match the modern need-for-speed demands,  to be revisited, reworked and potentially refactored, at least. Which isn't a negligible contribution from an Open-Source ecosystem evolution perspective.

#### Notes

[^1]: scaling depends on the number of cores available, but even in single core it performs significantly better
