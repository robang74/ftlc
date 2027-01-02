#!/usr/bin/env bash
# Build selected release binaries for the requested targets and variants.
# Usage: tools/build-release.sh [--stage2 PATH] [--mkembed PATH] [--out DIR] [--gen-root DIR] [--targets LIST] [--variants LIST] [--append] [--no-manifest] [--build-dir DIR] [--cross-only] [--reuse-cross]
# Run from any directory in the repository. The stage2 compiler must target x64-linux.
set -euo pipefail

stage2="build/stage2"
mkembed="build/mkembed"
out="dist"
build_dir="build"
gen_root=""
target_list=""
variant_list=""
append=0
write_manifest=1
cross_only=0
reuse_cross=0

while [ $# -gt 0 ]; do
    case "$1" in
        --stage2) stage2=${2:?}; shift 2 ;;
        --mkembed) mkembed=${2:?}; shift 2 ;;
        --out) out=${2:?}; shift 2 ;;
        --build-dir) build_dir=${2:?}; shift 2 ;;
        --gen-root) gen_root=${2:?}; shift 2 ;;
        --targets) target_list=${2:?}; shift 2 ;;
        --variants) variant_list=${2:?}; shift 2 ;;
        --append) append=1; shift ;;
        --no-manifest) write_manifest=0; shift ;;
        --cross-only) cross_only=1; shift ;;
        --reuse-cross) reuse_cross=1; shift ;;
        -h|--help) sed -n '2,4p' "$0"; exit 0 ;;
        *) echo "build-release: unknown argument: $1" >&2; exit 2 ;;
    esac
done

[ -n "$gen_root" ] || gen_root="$build_dir/release-gen"

cd "$(dirname "$0")/.."
test -x "$stage2" || { echo "build-release: stage2 compiler not executable: $stage2" >&2; exit 2; }
test -x "$mkembed" || { echo "build-release: mkembed not executable: $mkembed" >&2; exit 2; }

default_targets=(x64-linux a64-linux a64-macos x64-windows wasm32-wasi wasm64-wasi)
default_variants=(normal plugins)
if [ -n "$target_list" ]; then
    read -r -a targets <<< "${target_list//,/ }"
else
    targets=("${default_targets[@]}")
fi
if [ -n "$variant_list" ]; then
    read -r -a variants <<< "${variant_list//,/ }"
else
    variants=("${default_variants[@]}")
fi
[ "${#targets[@]}" -gt 0 ] || { echo "build-release: empty target list" >&2; exit 2; }
[ "${#variants[@]}" -gt 0 ] || { echo "build-release: empty variant list" >&2; exit 2; }
for variant in "${variants[@]}"; do
    case "$variant" in
        normal|plugins) ;;
        *) echo "build-release: unknown variant: $variant (expected normal and/or plugins)" >&2; exit 2 ;;
    esac
done
for target in "${targets[@]}"; do
    case "$target" in
        x64-linux|a64-linux|a64-macos|x64-windows|wasm32-wasi|wasm64-wasi) ;;
        *) echo "build-release: unknown target: $target" >&2; exit 2 ;;
    esac
done
contains() {
    local needle=$1 value
    shift
    for value in "$@"; do
        [ "$value" = "$needle" ] && return 0
    done
    return 1
}

flags=()
if [ -n "${FTLC_FLAGS:-}" ]; then
    read -r -a flags <<< "$FTLC_FLAGS"
else
    flags=(-std=c++23 -O3 -Wall -Wextra)
fi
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
if [ "${#memo[@]}" -eq 0 ] && [ -s "$build_dir/gen/rtmemo.inc" ]; then
    memo=("-DFTLC_RTMEMO_IMAGE=$(sha256sum "$build_dir/gen/rtmemo.inc" | cut -c1-64)")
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
    # WASI-hosted builds compile without lzcc_driver, so only these retain ftlc.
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
    for candidate in "$build_dir/gen/rtmemo.inc" "$build_dir/xmake/gen/rtmemo.inc" "$(dirname "$stage2")/gen/rtmemo.inc"; do
        if [ -f "$candidate" ]; then
            cp "$candidate" "$gen_dir/rtmemo.inc"
            return 0
        fi
    done
    echo "build-release: warning: MEMO is set but rtmemo.inc was not found; building without the runtime memo" >&2
    memo=()
}

assets=()
if [ "$cross_only" != 1 ] && contains plugins "${variants[@]}"; then ensure_plugin_manifest; fi
if [ "$cross_only" = 1 ] && [ "$reuse_cross" = 1 ]; then
    echo "build-release: --cross-only and --reuse-cross cannot be combined" >&2
    exit 2
fi
if [ "$cross_only" = 1 ] && contains x64-linux "${targets[@]}"; then
    echo "build-release: x64-linux does not need a cross compiler" >&2
    exit 2
fi
if [ "$reuse_cross" = 1 ] && contains x64-linux "${targets[@]}"; then
    echo "build-release: --reuse-cross applies only to non-native targets" >&2
    exit 2
fi
if [ "$append" != 1 ]; then
    rm -rf "$out" "$gen_root"
fi
mkdir -p "$out" "$gen_root" "$build_dir/release"

for target in "${targets[@]}"; do
    echo "==> $target"
    read -r -a defines <<< "$(target_defines "$target")"
    read -r -a hosted <<< "$(hosted_flags "$target")"
    ext=$(target_ext "$target")
    prefix=$(target_prefix "$target")
    normal="$prefix-$target$ext"
    plugins="$prefix-$target-plugins$ext"
    gen="$gen_root/$target"
    cross="$build_dir/release/cross-$target"

    build_normal=0
    build_plugins=0
    if contains normal "${variants[@]}"; then
        if [ "$append" = 1 ] && [ -s "$out/$normal" ]; then
            assets+=("$normal")
            echo "    keeping existing $normal"
        else
            build_normal=1
        fi
    fi
    if contains plugins "${variants[@]}"; then
        if [ "$append" = 1 ] && [ -s "$out/$plugins" ]; then
            assets+=("$plugins")
            echo "    keeping existing $plugins"
        else
            build_plugins=1
        fi
    fi
    if [ "$cross_only" != 1 ] && [ "$build_normal" = 0 ] && [ "$build_plugins" = 0 ]; then
        echo "    selected assets already present"
        continue
    fi

    # Native x64 normal is stage2. Other target assets reuse a separately
    # materialized cross compiler and its generated target embedding sources.
    need_generated=0
    if [ "$target" != x64-linux ] || [ "$build_plugins" = 1 ]; then
        need_generated=1
    fi
    if [ "$cross_only" = 1 ]; then
        rm -rf "$gen"
        need_generated=1
    elif [ "$reuse_cross" = 1 ]; then
        test -x "$cross" || { echo "build-release: cross compiler is missing: $cross" >&2; exit 2; }
        test -s "$gen/libimage.bin" && test -s "$gen/libimage_embed.cpp" && test -s "$gen/libimage_embed_literal.inc" || {
            echo "build-release: generated target image is missing for $target; rebuild $cross first" >&2
            exit 2
        }
        need_generated=0
    fi
    if [ "$need_generated" = 1 ]; then
        mkdir -p "$gen"
        run_build "generate embedded sources" "$mkembed" src "$gen" "$target"
        mkimage="$build_dir/release/mkimage-$target"
        run_build "stage2 builds target mkimage" "$stage2" "${flags[@]}" "${warn_flags[@]}" "${defines[@]}" -Isrc -I"$gen" src/tools/mkimage.cpp -o "$mkimage"
        run_build "generate embedded image source" "$mkimage" "$gen/libimage.bin" "$gen/libimage_embed.cpp"
    fi

    if [ "$target" = x64-linux ]; then
        if [ "$build_normal" = 1 ]; then
            cp "$stage2" "$out/$normal"
            chmod +x "$out/$normal"
            test -s "$out/$normal"
            assets+=("$normal")
            echo "    built $normal"
        fi
        if [ "$build_plugins" = 1 ]; then
            prepare_x64_memo "$gen"
            run_build "stage2 builds x64 plugin compiler" "$stage2" "${flags[@]}" "${warn_flags[@]}" "${memo[@]}" "${defines[@]}" -DFTL_PLUGINS \
                -Iplugins -Isrc -I"$gen" src/unity.cpp -static -o "$out/$plugins"
            test -s "$out/$plugins"
            assets+=("$plugins")
            echo "    built $plugins"
        fi
    else
        if [ "$reuse_cross" = 1 ]; then
            echo "    reusing $cross"
        else
            run_build "stage2 generates target compiler" "$stage2" "${flags[@]}" "${warn_flags[@]}" "${defines[@]}" -Isrc -I"$gen" src/unity.cpp -static -o "$cross"
        fi
        if [ "$cross_only" = 1 ]; then
            test -x "$cross"
            echo "    prepared cross compiler $cross"
            continue
        fi
        if [ "$build_normal" = 1 ]; then
            run_build "target compiler self-builds normal compiler" "$cross" "${flags[@]}" "${warn_flags[@]}" "${hosted[@]}" "${defines[@]}" -Isrc -I"$gen" src/unity.cpp -o "$out/$normal"
            test -s "$out/$normal"
            assets+=("$normal")
            echo "    built $normal"
        fi
        if [ "$build_plugins" = 1 ]; then
            run_build "target compiler self-builds plugin compiler" "$cross" "${flags[@]}" "${warn_flags[@]}" "${hosted[@]}" "${defines[@]}" -DFTL_PLUGINS \
                -Iplugins -Isrc -I"$gen" src/unity.cpp -o "$out/$plugins"
            test -s "$out/$plugins"
            assets+=("$plugins")
            echo "    built $plugins"
        fi
    fi
done
if [ "$cross_only" = 1 ]; then
    echo "cross compilers prepared in $build_dir/release"
    exit 0
fi
[ "${#assets[@]}" -gt 0 ] || { echo "build-release: no assets selected" >&2; exit 2; }

if [ "$write_manifest" = 1 ]; then
    version=$(sed -n 's/.*ftlc_public_version = "\([^"]*\)".*/\1/p' src/version.h)
    test -n "$version"
    printf '%s\n' "$version" > "$out/latest.txt"
    (
        cd "$out"
        printf '%s\n' "${assets[@]}" | LC_ALL=C sort | xargs sha256sum > checksums.txt
        sha256sum -c checksums.txt >/dev/null
    )
fi

echo "release assets in $out"
ls -lh "$out"
