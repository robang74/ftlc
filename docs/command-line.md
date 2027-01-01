# Command line

```sh
ftlc [options] <file.c|file.cpp|file.o>...   # standalone static compiler
lzcc [options] <file.c|file.cpp|file.o>...   # GCC/Clang-compatible toolchain driver
ftlc run [options] <file> [args]...          # several files: ftlc run <files>... -- [args]...
ftlc upgrade [<version>] [--check] [--force]  # upstream command; disabled in this fork
ftlc help [<topic>]
```

The compiler selects its personality from `argv[0]`. `ftlc` keeps the standalone static default; a
symlink or copy named `lzcc` selects the GCC/Clang-compatible driver. `--driver=ftlc|cc` overrides the
default explicitly, and the low-level `--native-object`/`--runtime-object`/`--module-object` modes
remain available from both names. See the [fork guide](fork.md) for the `lzcc` workflow, native
objects, runtime forwarding, and freestanding builds.

`lzcc` accepts standard GCC/Clang driver options (`-c` for native ELF objects, `-shared` for shared
libraries, `-fPIC`, `-fno-exceptions`, `-fno-rtti`, `-I/-D/-U`, `-L/-l/-Wl`, `-pthread`, dependency and preprocessing flags) and invokes
the system linker (`cc`, or `LZCC_LINKER`) for final links. It supplies the FTLC runtime automatically;
objects produced with `lzcc -c` should be linked with `lzcc` (or explicitly with an FTLC runtime
object). `lzcc -shared` links against a cached `libftlc.so` (`LZCC_RUNTIME_DIR` overrides its location).

## Runtime symbol forwarding

`lzcc` forwards a default set of runtime symbols to the host libc; control it with
`--forward-profile`, `--forward-symbol`, and `--no-forward`. See the
[fork guide](fork.md#runtime-symbol-forwarding) for the profile format, the default profile, and examples.

## Output

```sh
ftlc -o app main.c util.c   # a static executable (default name: a.out)
ftlc -pie -o app main.c     # Linux: a static PIE, loaded at a random address
ftlc -c util.c              # an FTLC source-payload object, for a later ftlc link only
lzcc -c util.c              # a native ELF object for an lzcc/external link
ftlc -S main.c              # writes main.s, an assembly listing for reading (needs objdump)
ftlc -E main.c              # preprocess only
ftlc -MD -MF dep.d main.c   # make dependencies (also -MMD -MT -MP)
```

`-lm`, `-lpthread`, `-lstdc++` need nothing with `ftlc`; any other library: add its sources. With
`lzcc`, standard `-l`/`-L` libraries are passed to the external linker.

An object file made by `ftlc -c` and an archive of them hold the source text, absolute paths and the
`-D` definitions: treat them as source; only `ftlc` can link them. `lzcc -c` instead produces native ELF
objects for the system linker. To share a program without its source, ship the linked executable.

### Experimental function output

To get one function's machine code before executable linking, give its name and an explicit output path.
Available on ARM64 and x86-64. On x86-64, constant-pool data referenced by the function is appended
and RIP-relative displacements are patched; on ARM64 the function must have no data references.
For example, put this in `margin.cpp` without a `main` function:

```cpp
extern "C" double margin(double price, double cost) {
    return price > 0 ? (price - cost) * 100 / price : 0;
}
```

```sh
ftlc -O3 --emit-function=margin margin.cpp -o margin.bin
```

The file contains just the emitted instructions (and constant data on x86-64), with no header, symbol
table or runtime initialization. Use a unique, externally visible name. The compiler rejects missing or
ambiguous emitted names and functions that still need call, external data, TLS or assembly relocations
after optimization. This check does not validate ABI compatibility, pointer use or runtime assumptions.
The caller must supply the correct signature and alignment. This mode skips the build cache.

On Apple Silicon and x86-64, the `emit-function.sh` and `tests/jit/check.sh` cases in the
[lzcc-tests](https://github.com/KaruroChori/lzcc-tests) repository link or map the bytes into a native
caller and check both the results and rejected inputs.

## Speed

```sh
ftlc main.c                 # optimized: -O3 is the default
ftlc -O0 main.c             # no optimization; -g alone also picks -O0
ftlc -Os main.c             # smaller code
ftlc -j 8 main.c            # threads (default: one per core)
ftlc --cache main.c         # reuse unchanged compiles (FTLC_CACHE=1: always)
ftlc --pgo-train='{exe} input.txt' main.c   # profile-guided, in one step
ftlc --diff-opt main.c      # run at -O0 and -O3 and compare the output
ftlc --facts=facts.json main.c   # what the optimizer did, as JSON
```

On Linux, `FTLC_UNIT_JOBS=4 ftlc -j8 -c a.c b.c c.c d.c` compiles up to four of the sources at once (largest
first), each with its share of the threads (here two); `-fsyntax-only` too. The default is one source at a time.
Diagnostics show in the order the command names the sources, and the exit status is the worst. Each source
compiling at once takes its own memory. A command that writes other files (`-o` with `-c`, `-MD`, `--fix`,
`--plugin-out`), reads standard input or names one object twice (`a/x.c b/x.c`) compiles one source at a time.

`-g` adds debug information. On x86-64 Linux at `-O0`, gdb stops at a function or a `file:line`, `bt` shows
names and lines, and locals, arguments and class members print; library types such as `std::string` show their
raw fields.

`--facts=<file>` writes one JSON object, `{"ftlc_facts": 1, "opt": 3, "functions": [...]}`, with an entry for
each function in the program: its `name`, where it is defined (`at`, as `file:line`), its size before and after
optimization (`ir_before`, `ir_after`) and in machine code (`code_bytes`), the calls it inlined (`inlined`), the
calls left and why each was not inlined (`calls`, e.g. `"callee too large (76 > 60 IR instructions)"`), its loops
and whether each was vectorized, or why not (`loops`), and whether it may throw, allocate or make a system call
(`may_throw`, `allocates`, `syscall`: `null`, or the call or instruction that does). `runtime` is `true` for the
standard library's own functions. The program is the same as without `--facts`. The file is written at the link:
with `-c` there is nothing to write.

## Language and target

```sh
ftlc -std=c17 main.c                    # C standard (default gnu23)
ftlc -std=c++26 main.cpp                # C++ is C++23; c++26 adds contracts
ftlc -I inc -D NAME=1 main.c            # headers from inc; define NAME as 1
ftlc -march=x86-64 main.c               # any x86-64 CPU (default: haswell)
ftlc -ffast-math main.c                 # relax FP math (FMA, reassociation, finite math)
ftlc -fsanitize=undefined main.c        # check for undefined behavior at run time
```

## Warnings and diagnostics

```sh
ftlc -Wall -Wextra main.c       # more warnings
ftlc -Wno-sign-compare main.c   # one warning off, by the [-W...] name it prints
ftlc -Werror main.c             # warnings as errors
ftlc --fix main.c               # apply the suggested fixes, build nothing (--fix-dry-run: a diff)
ftlc --diagnostics-format=json main.c   # one JSON object per diagnostic
```

See [diagnostics](diagnostics.md).

## Other commands

The upstream FTLC command supports `upgrade` and `install`; this fork deliberately disables self-update.
Running `ftlc upgrade` in an LZCC build reports that the compiler is maintained from the fork and does not
replace it with an upstream binary. Install or rebuild fork revisions using the fork's release/build workflow;
see [install](install.md) and the [fork update policy](fork.md#fork-update-policy).
