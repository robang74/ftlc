# Build from source

With an installed `ftlc` on x86-64 Linux, from the release's top directory (on another machine see
[other targets](#other-targets)):

```sh
flags="-std=c++23 -O3 -Wall -Wextra -Wno-unused-parameter"
mkdir -p build/gen
ftlc -std=c++23 -O3 src/tools/mkembed.cpp -o build/mkembed && build/mkembed src build/gen
ftlc -std=c++23 -O3 -Isrc -Ibuild/gen src/tools/mkimage.cpp -o build/mkimage
build/mkimage build/gen/libimage.bin build/gen/libimage_embed.cpp
ftlc $flags -Isrc -Ibuild/gen src/unity.cpp -static -o build/stage1
```

The compiler chooses its CLI personality from `argv[0]`: `ftlc` keeps the standalone static default, while a symlink/copy named `lzcc` (`ln -sf build/stage2 build/lzcc`) selects the GCC/Clang-compatible driver. See the [fork guide](fork.md) for the `lzcc`, native-object, runtime-forwarding, and freestanding workflows.

`build/stage1` is a working compiler. The published binary also carries a cache of precompiled runtime code,
recorded by compiling the programs in `src/tools/train`, and is built twice:

```sh
top=$PWD; mkdir -p build/rtmemo && n=0
for f in src/tools/train/*.c src/tools/train/*.cpp; do for o in -O0 -O3; do n=$((n+1)); mkdir -p build/rtmemo/$n
  (cd build/rtmemo && FTLC_RTMEMO_RECORD="$PWD/$n" FTLC_NOCACHE=1 "$top/build/stage1" $o "$top/$f" -o /dev/null); done; done
build/mkembed --rtmemo build/rtmemo build/gen
memo=-DFTLC_RTMEMO_IMAGE=$(sha256sum build/gen/rtmemo.inc | cut -c1-64)
build/stage1 $flags $memo -Isrc -Ibuild/gen src/unity.cpp -static -o build/stage2
build/stage2 $flags $memo -Isrc -Ibuild/gen src/unity.cpp -static -o build/stage3 && cmp build/stage2 build/stage3
```

`build/stage2` is the x64-linux compiler; stages 2 and 3 are compared to verify the self-hosted build is
reproducible. Without an `ftlc`, build the first compiler with GCC 14 or later:
`g++ -std=c++23 -O0 -w -Isrc -Ibuild/gen src/unity.cpp -static -o build/stage0` (and `mkembed`, `mkimage` with g++
the same way), then use `build/stage0` for stage 1.

## With xmake

A stock xmake 3.x installation can build and install the compiler from a fresh checkout, without a preinstalled
`lzcc` or `ftlc`:

```sh
xmake
xmake install -o ~/.local
```

The script uses xmake's configured host C++ compiler for the bridge build (GCC 14+ or an equivalent C++23
Clang), then performs the staged self-hosted build, records the runtime memo, and checks that stages 2 and 3 are
identical. It builds the normal and plugin-enabled variants by default and installs:

- `bin/lzcc` and the compatibility symlink `bin/ftlc`;
- `bin/lzcc-plugins` and the compatibility symlink `bin/ftlc-plugins`.

Use `xmake f --plugins=n` to skip building the plugin variants, `xmake -r` to force a full rebuild, and
`xmake clean` to remove the generated `build/xmake` tree. Existing builds are skipped when the sources and host
compiler are unchanged.

## Other targets

Targets: `x64-linux`, `a64-linux`, `a64-macos`, `x64-windows`, `wasm64-wasi`, `wasm32-wasi`. For example
`a64-linux`:

```sh
defines="-DFTL_ARCH_A64 -DFTL_OS_LINUX"; target=a64-linux; gen=build/gen/$target
build/mkembed src $gen $target
build/stage2 -std=c++23 -O3 $defines -Isrc -I$gen src/tools/mkimage.cpp -o build/mkimage-$target
build/mkimage-$target $gen/libimage.bin $gen/libimage_embed.cpp
build/stage2 $flags $defines -Isrc -I$gen src/unity.cpp -static -o build/cross-$target   # a cross compiler
mkdir -p build/$target
build/cross-$target $flags $defines -fsigned-char -Isrc -I$gen src/unity.cpp -o build/$target/ftlc   # runs there
```

On an arm64 machine, build for that target from the start: use the installed `ftlc` in place of `build/stage2`, and the
last command is not needed: `build/cross-$target` runs there. On arm64 Linux give `-fsigned-char` to every one of these
commands, also to the one that builds `mkembed`; on macOS leave out `-static`.

`-fsigned-char` is needed for a compiler that runs on arm64 Linux. With `target=a64-macos`
(`-DFTL_ARCH_A64 -DFTL_OS_MACOS`, no `-fsigned-char`) the hosted compiler runs on Apple silicon. The other cross
compilers take `-DFTL_ARCH_X64 -DFTL_OS_WINDOWS` (`x64-windows`), `-DFTL_ARCH_WASM64 -DFTL_OS_WASI` (`wasm64-wasi`)
and `-DFTL_ARCH_WASM32 -DFTL_OS_WASI` (`wasm32-wasi`).

`-fsigned-char` is needed for a compiler that runs on arm64 Linux. With `target=a64-macos`
(`-DFTL_ARCH_A64 -DFTL_OS_MACOS`, no `-fsigned-char`) the hosted compiler runs on Apple silicon. The other cross
compilers take `-DFTL_ARCH_X64 -DFTL_OS_WINDOWS` (`x64-windows`), `-DFTL_ARCH_WASM64 -DFTL_OS_WASI` (`wasm64-wasi`)
and `-DFTL_ARCH_WASM32 -DFTL_OS_WASI` (`wasm32-wasi`).

## Release builds

Releases are published by pushing a `v<version>` tag that matches `src/version.h` (for example `v0.5.3` when
`ftlc_public_version` is `0.5.3`). If the GitHub release was created first through the web UI, run the `release`
workflow manually with that tag to upload the assets to it. The workflow builds every target and plugin variant
through `tools/build-release.sh`:

```sh
bash tools/build-release.sh --stage2 build/stage2 --mkembed build/mkembed --out dist
```

It produces `lzcc-<target>` and `lzcc-<target>-plugins` desktop binaries, `lzcc-x64-windows*.exe` for Windows, and
`ftlc-wasm32-wasi*.wasm` / `ftlc-wasm64-wasi*.wasm` for WASI, plus `latest.txt` and a generated `checksums.txt`.
The WASI-hosted binaries are named `ftlc-*` because the `lzcc` driver is not available in WebAssembly-hosted builds.
