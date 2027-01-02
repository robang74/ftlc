#!/usr/bin/env bash
# Build the compiler library and exercise the native JIT C ABI.
# Usage: tools/jit-api-check.sh <ftlc-or-lzcc> <source-root>
set -euo pipefail
if [[ $# -ne 2 ]]; then
    echo "usage: tools/jit-api-check.sh <ftlc-or-lzcc> <source-root>" >&2
    exit 2
fi
compiler=$(realpath "$1")
srcroot=$(realpath "$2")
if [[ "$(uname -s)" != Linux || ( "$(uname -m)" != x86_64 && "$(uname -m)" != aarch64 ) ]]; then
    echo "jit module: skipped (requires x86-64/AArch64 Linux)"
    exit 0
fi
[[ -f "$srcroot/src/unity.cpp" && -f "$srcroot/tools/jit-api-smoke.cpp" ]] || {
    echo "jit module: source tree not found at $srcroot" >&2
    exit 2
}
[[ -d "$srcroot/build/gen" ]] || {
    echo "jit module: missing $srcroot/build/gen (run bootstrap and host-tool generation first)" >&2
    exit 2
}
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
ln -s "$compiler" "$out/lzcc"
mkdir -p "$out/rt"
export LZCC_RUNTIME_DIR="$out/rt" FTLC_NOCACHE=1 LC_ALL=C
if ! (cd "$srcroot" && FTLC_JOBS="${FTLC_JOBS:-4}" "$out/lzcc" --allow-cross-tu-virtual -std=c++23 -O2 \
    -fPIC -shared -DLZCC_LIBRARY -Isrc -Ibuild/gen src/unity.cpp -o "$out/liblzcc.so") >"$out/build-lib.log" 2>&1; then
    echo "jit module: FAIL could not build liblzcc.so"
    tail -n 50 "$out/build-lib.log"
    exit 1
fi
cxx=${CXX:-g++}
if ! command -v "$cxx" >/dev/null 2>&1; then cxx=c++; fi
if ! "$cxx" -std=c++23 -O2 -I"$srcroot/include" "$srcroot/tools/jit-api-smoke.cpp" \
    -L"$out" -llzcc -Wl,-rpath,"$out:$LZCC_RUNTIME_DIR" -Wl,-rpath-link,"$LZCC_RUNTIME_DIR" \
    -o "$out/jit-api-smoke" >"$out/build-host.log" 2>&1; then
    echo "jit module: FAIL could not build host"
    cat "$out/build-host.log"
    exit 1
fi
if ! LD_LIBRARY_PATH="$LZCC_RUNTIME_DIR:$out${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    timeout --signal=TERM --kill-after=2s 60 "$out/jit-api-smoke" >"$out/run.log" 2>&1; then
    echo "jit module: FAIL native JIT API"
    cat "$out/run.log"
    exit 1
fi
cat "$out/run.log"
