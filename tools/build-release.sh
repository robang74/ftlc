#!/usr/bin/env bash
# Build release binaries for every supported target, including plugin variants.
# Usage: tools/build-release.sh [--stage2 PATH] [--mkembed PATH] [--out DIR] [--gen-root DIR]
# Run from any directory in the repository. The stage2 compiler must target x64-linux.
set -euo pipefail

stage2="build/stage2"
mkembed="build/mkembed"
out="dist"
gen_root="build/release-gen"

while [ $# -gt 0 ]; do
    case "$1" in
        --stage2) stage2=${2:?}; shift 2 ;;
        --mkembed) mkembed=${2:?}; shift 2 ;;
        --out) out=${2:?}; shift 2 ;;
        --gen-root) gen_root=${2:?}; shift 2 ;;
        -h|--help) sed -n '2,4p' "$0"; exit 0 ;;
        *) echo "build-release: unknown argument: $1" >&2; exit 2 ;;
    esac
done

cd "$(dirname "$0")/.."
test -x "$stage2" || { echo "build-release: stage2 compiler not executable: $stage2" >&2; exit 2; }
test -x "$mkembed" || { echo "build-release: mkembed not executable: $mkembed" >&2; exit 2; }

flags=(-std=c++23 -O3 -Wall -Wextra)
warn_flags=()
if [ -n "${WARN_FLAGS:-}" ]; then
    read -r -a warn_flags <<< "$WARN_FLAGS"
fi
memo=()

# Emit the compiler role, target and exact argv when FTLC_BUILD_TRACE=1.
run_build() {
    local phase=$1
    shift
    if [ "${FTLC_BUILD_TRACE:-0}" = 1 ]; then
        printf 'build-release: runner=%s target=%s phase=%s executable=%s\n' \
            "$(uname -m)" "${target:-setup}" "$phase" "$1"
        printf 'build-release: argv:'
        printf ' %q' "$@"
        printf '\n'
    fi
    "$@"
}
if [ -n "${MEMO:-}" ]; then
    read -r -a memo <<< "$MEMO"
fi

ensure_plugin_manifest() {
    if [ ! -f plugins/ftlc_plugins.inc ]; then
        cat > plugins/ftlc_plugins.inc <<'EOF'
#include "data/json.cpp"
#include "data/csv.cpp"
#include "data/toml.cpp"
#include "sql/sql.cpp"
#include "regex/re.cpp"
#include "si/si.cpp"
#include "soa/soa.cpp"
#include "layout/layout.cpp"
#include "omp/omp.cpp"
#include "git/git.cpp"
#include "interp/interp.cpp"
EOF
    fi
}

target_defines() {
    case "$1" in
        x64-linux) echo "-DFTL_ARCH_X64 -DFTL_OS_LINUX" ;;
        a64-linux) echo "-DFTL_ARCH_A64 -DFTL_OS_LINUX" ;;
        a64-macos) echo "-DFTL_ARCH_A64 -DFTL_OS_MACOS" ;;
        x64-windows) echo "-DFTL_ARCH_X64 -DFTL_OS_WINDOWS" ;;
        wasm32-wasi) echo "-DFTL_ARCH_WASM32 -DFTL_OS_WASI" ;;
        wasm64-wasi) echo "-DFTL_ARCH_WASM64 -DFTL_OS_WASI" ;;
        *) echo "build-release: unknown target: $1" >&2; return 1 ;;
    esac
}

target_ext() {
    case "$1" in
        wasm32-wasi|wasm64-wasi) echo ".wasm" ;;
        x64-windows) echo ".exe" ;;
        *) echo "" ;;
    esac
}

target_prefix() {
    case "$1" in
        wasm32-wasi|wasm64-wasi) echo "ftlc" ;;
        *) echo "lzcc" ;;
    esac
}

hosted_flags() {
    case "$1" in
        a64-linux) echo "-fsigned-char" ;;
        *) echo "" ;;
    esac
}

prepare_x64_memo() {
    local gen_dir=$1
    [ ${#memo[@]} -gt 0 ] || return 0
    [ -f "$gen_dir/rtmemo.inc" ] && return 0
    for candidate in build/gen/rtmemo.inc build/xmake/gen/rtmemo.inc "$(dirname "$stage2")/gen/rtmemo.inc"; do
        if [ -f "$candidate" ]; then
            cp "$candidate" "$gen_dir/rtmemo.inc"
            return 0
        fi
    done
    echo "build-release: warning: MEMO is set but rtmemo.inc was not found; building without the runtime memo" >&2
    memo=()
}

targets=(x64-linux a64-linux a64-macos x64-windows wasm32-wasi wasm64-wasi)
assets=()
ensure_plugin_manifest
rm -rf "$out" "$gen_root"
mkdir -p "$out" "$gen_root" build/release

for target in "${targets[@]}"; do
    echo "==> $target"
    read -r -a defines <<< "$(target_defines "$target")"
    read -r -a hosted <<< "$(hosted_flags "$target")"
    ext=$(target_ext "$target")
    prefix=$(target_prefix "$target")
    normal="$prefix-$target$ext"
    plugins="$prefix-$target-plugins$ext"
    gen="$gen_root/$target"
    mkdir -p "$gen"

    run_build "generate embedded sources" "$mkembed" src "$gen" "$target"
    mkimage="build/release/mkimage-$target"
    run_build "stage2 builds target mkimage" "$stage2" "${flags[@]}" "${warn_flags[@]}" "${defines[@]}" -Isrc -I"$gen" src/tools/mkimage.cpp -o "$mkimage"
    run_build "generate embedded image source" "$mkimage" "$gen/libimage.bin" "$gen/libimage_embed.cpp"

    if [ "$target" = x64-linux ]; then
        cp "$stage2" "$out/$normal"
        chmod +x "$out/$normal"
        prepare_x64_memo "$gen"
        run_build "stage2 builds x64 plugin compiler" "$stage2" "${flags[@]}" "${warn_flags[@]}" "${memo[@]}" "${defines[@]}" -DFTLC_PLUGINS \
            -Iplugins -Isrc -I"$gen" src/unity.cpp -static -o "$out/$plugins"
    else
        cross="build/release/cross-$target"
        run_build "stage2 generates target compiler" "$stage2" "${flags[@]}" "${warn_flags[@]}" "${defines[@]}" -Isrc -I"$gen" src/unity.cpp -static -o "$cross"
        run_build "target compiler self-builds normal compiler" "$cross" "${flags[@]}" "${warn_flags[@]}" "${hosted[@]}" "${defines[@]}" -Isrc -I"$gen" src/unity.cpp -o "$out/$normal"
        run_build "target compiler self-builds plugin compiler" "$cross" "${flags[@]}" "${warn_flags[@]}" "${hosted[@]}" "${defines[@]}" -DFTLC_PLUGINS \
            -Iplugins -Isrc -I"$gen" src/unity.cpp -o "$out/$plugins"
    fi

    test -s "$out/$normal"
    test -s "$out/$plugins"
    assets+=("$normal" "$plugins")
    echo "    built $normal and $plugins"
done

version=$(sed -n 's/.*ftlc_public_version = "\([^"]*\)".*/\1/p' src/version.h)
test -n "$version"
printf '%s\n' "$version" > "$out/latest.txt"
(
    cd "$out"
    printf '%s\n' "${assets[@]}" | LC_ALL=C sort | xargs sha256sum > checksums.txt
    sha256sum -c checksums.txt >/dev/null
)

echo "release assets in $out"
ls -lh "$out"
