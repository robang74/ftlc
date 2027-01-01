# Targets

| Target | Status | Page |
|---|---|---|
| x86-64 Linux | stable; the released binary | [x64-linux](targets/x64-linux.md) |
| arm64 Linux | experimental; a released binary | [a64-linux](targets/a64-linux.md) |
| RISC-V 64 Linux (RVA23) | experimental; on `feature/riscv-backend`, built from `src/` | [riscv64-rva23-linux](https://github.com/KaruroChori/lzcc/blob/feature/riscv-backend/docs/targets/riscv64-rva23-linux.md) |
| macOS (Apple silicon) | experimental; a released binary | [a64-macos](targets/a64-macos.md) |
| Windows (x64) | experimental; a released binary | [x64-windows](targets/x64-windows.md) |
| WebAssembly (WASI) | experimental; released WASI-hosted compiler module, also built from `src/` | [wasm](targets/wasm.md) |

Each target is its own compiler binary; there is no `-target` option. "Experimental" means it passes FTLC's tests
but has had little real use: please [report bugs](https://github.com/robang74/ftlc/issues). The WebAssembly files are
FTLC itself as a module, for a WASI engine; a compiler that runs on Linux and writes modules is
[built from source](build.md).
