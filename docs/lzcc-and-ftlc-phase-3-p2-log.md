## 6. Integration of upstream FTLC 0.5.8–0.5.10 into `devel3`

### 6.1–6.4 Baseline, Docs & Scope (2026-12-31)

- **Target:** `devel3` only (never touch `master`, `lzcc`, `devel`, or `devel2`). Upstream: `master` (`7233e2e`, FTLC 0.5.10), diverged from common ancestor `b4d0130` (0.5.7).
- **Upstream themes:** 0.5.8 (`dlopen`/callbacks, multi-TU statics), 0.5.9 (FTL TS, upgrades), 0.5.10 (AArch64 codegen, regalloc/isel, optimizer correctness, cache reuse, macOS TLS destructors).
- **Docs & scope:** Keep LZCC `readme.md` and fork contracts authoritative; gate `docs/shared-libraries.md` while `-fdlopen` is off. FTL TS (`ts/`, 189 files) is a downstream release deliverable (including ARM64 QEMU `--embed-libs`), not part of `unity.cpp` or compiler-core porting. Runtime memo (`src/tools/train/`) is build-time `rtmemo.inc` generation.
- **Verification:** Source-only; trigger fresh `release.yml` dispatch on current `devel3` HEAD (do not rerun pre-fix #35/#36).

### 6.5–6.6 Initial SHA Inventory & Review Priorities (2026-12-31)

- Early fingerprint check flagged `regalloc.cpp` and `cache.cpp` as identical and `a64/codegen.cpp`, `x64/codegen.cpp`, `funcalloc.h`, `driver/main.cpp`, `upgrade.cpp`, `sema_funcptr.cpp` as high-priority deltas. *Superseded by 6.37 and 6.45.*

### 6.7–6.12 Wiring, IR State, Allocator Caps & Keyed Cache (2026-12-31)

- **`25fddf6`:** Removed missing `#include "ir/carries.cpp"` from `unity.cpp` (later re-gated in 6.38).
- **`a5c52d4` / `cbe4920`:** Declared & wired `scale_fields_in_place()` (`passes.h`, x64 `g_field`).
- **`ea8c992`:** Added `Function::may_hang = true` (`ir.h`).
- **`239f0fb` / `6e920a2`:** Declared & wired `widen_local_fields()` (after SROA) and `clamp_conversions()` (NEON, ≤2 rounds).
- **`103498d`:** Removed `max_children = 4096` and `skip_dormant` (>64 loops) in `funcalloc.h`; kept LZCC allocator heuristics.
- **`4094993`:** Passed `pack_key` to `BuildCache::{decode,encode}_pack(...)` in `driver/main.cpp`.

### 6.13–6.17 SLP, AArch64 Relocs, x64 Div/Remat & Cache Key (2026-12-31)

- **`f833197`:** Ported 0.5.10 `slp.cpp` with LZCC `Node::Unary` (`FSqrt`/`FAbs`) and upstream `FNeg` shift/mask path.
- **`9fccb36`:** Added `A64Adr21` and `A64Literal19` to `Backend::RelocKind` (`backend.h`).
- **`eb9b575`:** Ported x64 `divide_by_constant()` `quot` path.
- **`be26ea5`:** Ported writer-indexed `reloadable_load()` cache (`writers_in_`/`writers_`) in x64 `codegen.cpp`.
- **`75904cc`:** Packed `f.may_hang` into `facts_key()` (`pipeline.cpp`).

### 6.18–6.19 Dynamic Loader Audit & Fallback (2026-12-31)

- Found missing `dlopen.c` / `glibc_bridge.c` broke `order.txt` embedding.
- **`6f57dec`, `28b6236`, `fe13665`, `cd7fb49`, `b3cd90f`:** Restored pre-0.5.8 `dlopen*` failure stubs (`posix_more.c`), removed missing manifest entries, set `target_has_dlopen = false`, removed stale help, updated `docs/targets/x64-linux.md`. (All remaining `order.txt` files verified present.)

### 6.20–6.26 Mid-Port Fixes, `#embed`, Cleanup, BMI2 & AArch64 Near-Data (2026-12-31)

- **`bbb3aaa` / `ab117ed`:** Skip `SDiv`/`SRem` in NEON reciprocal division (`constants.cpp`); guard deferred `strlen` with `may_copy_body()` (`inline.cpp`).
- **`fd23c28` / `0786947`:** Guarded x64 `Fold::TestReg` with `bmi_and()` and BMI2 `RORX` with `low_bits_read()`.
- **`1d0b853`:** Tracked opened `#embed` file identity via `fstat` + `Track::read_stamp()` (`preprocess.cpp`).
- **`fc200eb`, `0e215f5`, `5e773bc`:** Removed obsolete `concept_hides_outer()` (kept LZCC function-wrapper templates).
- **6.24:** Source cross-check; `devel3` vs `master` diverged (3 vs 113 commits from `b4d0130`).
- **`c5b4e1f`, `bd6467c`, `a697fd4`:** Ported AArch64 near-data addressing (`DataSpan`, `text_after`, `code_after`, `near_data()`, `A64Adr21`/`A64Literal19`) + `A64MovAbs32` fallback (kept LZCC `DataFix::func`, macOS PIE, freestanding early return).

### 6.27–6.30 `glibc_bridge.h` Repair & Status (2026-12-31)

- **`41d5c41`:** Restored `src/os/linux/glibc_bridge.h` (exact 0.5.10 blob) for `elf.cpp`; kept `target_has_dlopen = false` and `order.txt` unchanged.
- Consolidated queue (6.29) and noted #35/#36 failed pre-fix (6.30).

### 6.31–6.36 New-File Checkpoint, Stage 1/2/3 Repairs & AArch64 MinNum (2026-12-31)

- **`0f74e46`:** Added 212 upstream files (211 byte-identical; kept fork `v0.5.7.md`), including `carries.cpp`, `{dlopen,glibc_bridge}.c`, `docs/`, and `ts/`.
- **`c6a4bb3`, `ab66b73`, `85f1bfb`, `f7f2cc5`, `bf7fa08`, `3e7e12d`, `3fed65b`, `7b2f7f8`:** Restored IR ops/flags (`FMinNum`/`FMaxNum`, `AddC`/`SubB`/`Carry`, `SumLanes32`/`SumLanes32To64`, `short_tail`), separate `glibc_bridge` state + TLS retention, `[[maybe_unused]]` placement, x64 allocator traits, and legacy ELF rejection of A64 relocs.
- **6.33:** Clarified FTL TS scope and runtime memo process.
- **`a8f77e8`:** Added AArch64 `FMINNM`/`FMAXNM` and `SumLanes32`/`SumLanes32To64` lowering.
- **`ff76b95`, `ee5ec60`, `f138c26`, `da9ddecb`:** Added AArch64 allocator traits + `ShiftNarrow`/`NarrowFloats`, `u8` cast for `ELF64_ST_INFO`, and declared/wired `fold_nested_minimums()`.

### 6.37–6.45 Full Tree Diff, Carry Subsystem & Record Vectorization (2026-12-31)

- **6.37 / 6.45:** Full compare (576 upstream vs 608 `devel3`: 446 identical, 129 differing, 1 upstream-only, 33 LZCC-only). **Confirmed identical to `master`:** `regalloc.cpp/.h`, `cache.cpp`, `run.cpp` (plus `a64_asm.h`, `neon_form.h`, `vectorize_bytes.h`, `neon_vops.h`, `x64_asm.h` move tracking); `funcalloc.h` differs only in whitespace. Unused `BuildCache` helpers exist upstream.
- **Carry subsystem (6.38–6.43, unverified):** Declared `form_carries()` + gated `ir/carries.cpp` under `FTL_ARCH_X64`; **`c2841da`** (flag state/helpers), **`955aac1`** (pass trigger/windows/`AddC`/`SubB`/`Carry`), **`ea3c995`** (folding/hints/frame-wrap guard), **`c2fedd5`** (LEA/`INC`/ANDN/BLS/shift + `moves_to` rewind), **`3a96934`** (reverted accidental BLS placeholder).
- **6.44:** Declared & wired `vectorize_records()` under `target_has_neon && full && !small`.

### 6.46 Hand-off & Review Boundary (2026-12-31)

- **Done (source-only, no CI/build):** x64 carry/EFLAGS work (`ea3c995`, `c2fedd5`, `3a96934` BLS placeholder fix), AArch64 `vectorize_records()` under `full && !small` (6.44), and SHA audit corrections (`regalloc.cpp/.h`, `cache.cpp`, `run.cpp` identical; `funcalloc.h` whitespace-only). Protected branches untouched.
- **Pending:** (1) AArch64 call-preservation/codegen ordering (`pipeline.cpp` callee-first scheduling + `FuncCode::clobbers`/tables/literal-pool boundaries); (2) remaining x64 0.5.10 delta (448+/106-, BMI2/low-bit review); (3) `driver/main.cpp` (152+/33-) + `glibc_bridge` end-to-end; (4) `sema_funcptr.cpp`, `sema_library.cpp`, `preprocess.cpp`, `targets.h` (recheck `libimage.cpp`/plugins); (5) `release.yml` + FTL TS/QEMU/archive/checksums; (6) full x64/AArch64 bootstrap, runtime, cache, and CI validation.
- **Next:** Review `ea3c995`, `c2fedd5`, `3a96934`, 6.44 commits; port AArch64 call-preservation/ordering as one unit.

### 6.47 Stage-1 Compile Fixes (2026-12-31)

- **`4cf1c6b`:** Removed duplicate `small` in `src/ir/pipeline.cpp`.
- **`a1fca33`:** `FuncGen::all_folded_index_uses` takes/iterates `const Inst*`.
- Ignored non-fatal `-Wno-padding` note; no CI rerun yet.

### 6.48–6.50 Workflow Flags & AArch64 Intrinsic Gate (2026-12-31)

- **`d504871` → `8dcc5d4`:** Tried `-Wno-padded` (wrong for GCC), then restored FTLC's 7× `-Wno-padding` in `.github/workflows/release.yml` (covers bootstrap/helpers/memo).
- **`a2e953a`:** Added `-Wno-padding` to `tools/build-release.sh` flags array for cross-target release assets.
- **`24c0f0f` (corrects 6.49):** Gated x86 intrinsics in `src/rt/prelude/intrinsics.hpp` with `#if defined(__x86_64__) && !defined(FTL_ARCH_A64)` (host is x64 during AArch64 cross-compiles, so `__aarch64__` wasn't enough).
- Double-free / SIGABRT (signal 6) left unclassified pending post-fix rerun; source-level check only.


---

### 6.46 Session hand-off: remaining integration work and review boundary (2026-12-31)

At this checkpoint, the source-level integration work completed in sections 6.41–6.44 is committed, and the path-level corrections in 6.45 have been applied. I am stopping before making further speculative code changes so the current state can be reviewed as a coherent checkpoint.

#### Completed in this session

- x64 carry-aware allocation/folding and EFLAGS-preserving instruction selection are recorded in 6.41–6.43. The accidental BLS placeholder was corrected in its own commit; the current file was re-fetched and checked for the restored branch.
- AArch64 record vectorization is now connected to the optimization pipeline under the upstream-equivalent `full && !small` gate (6.44).
- The allocator/cache path classification was corrected using blob-SHA comparison (6.45): `regalloc.cpp/.h`, `cache.cpp`, and `run.cpp` are identical to upstream; the remaining `funcalloc.h` textual difference is whitespace only. The earlier claims that these were substantive pending ports are withdrawn.

#### Still pending — do not treat as completed

1. **AArch64 call-preservation and codegen ordering.** Upstream 0.5.10's `src/ir/pipeline.cpp` adds a callee-first scheduling helper and records per-function codegen ordering; `src/arch/a64/codegen.cpp` adds `FuncCode::clobbers`, `tables`, and literal-pool boundary metadata, decodes generated instructions to derive clobber masks, and uses the known callee masks plus ABI argument-register allocation to preserve values across calls. The current LZCC tree does not yet have the complete dependency chain. The `vectorize_records()` gate fixed in 6.44 is only one independent AArch64 optimizer omission; it does **not** complete the 0.5.10 AArch64 integration. This is the highest-priority remaining performance/correctness group.

2. **x64 0.5.10 optimizer/codegen delta.** The current `src/arch/x64/codegen.cpp` still differs materially from upstream (the compare reports 448 additions and 106 deletions on the upstream side). The carry/EFLAGS work in 6.41–6.43 covers only a subset. In particular, the upstream low-bit-read analysis and BMI2 shift-selection changes previously inspected have not been ported in this session. They need a focused review and tests for variable and constant shifts, flags liveness, and low-bit consumers before being considered complete.

3. **Driver and glibc bridge integration.** `src/driver/main.cpp` still has a substantial delta (152 additions, 33 deletions), including the `glibc_bridge` option path. `src/os/linux/elf.cpp` and `src/rt/runtime/order.txt` contain related bridge/runtime changes. The missing `glibc_bridge.h` was part of the earlier missing-file repair, but the complete option → frontend/sema → linker/runtime behavior still needs end-to-end review, including the intended glibc loader restrictions.

4. **Frontend/plugin and platform deltas.** `src/front/sema_funcptr.cpp` and `src/front/sema_library.cpp` carry variadic function-pointer and dynamic-library bridge behavior. `src/front/preprocess.cpp` includes a file-open/stat race check. `src/targets.h` differs for target feature selection. These must be checked against LZCC's own language and target behavior rather than copied mechanically. Recheck the current tree before relying on earlier tentative classifications of `libimage.cpp` and plugin files; the latest compare response did not list them as changed paths.

5. **Release and FTL TS wiring.** FTL TS remains a project component/tool, not part of the GCC-like C/C++ compiler core. Its source/build/release workflow should be reviewed as a separate feature group. Confirm the `release.yml` artifact names, QEMU ARM execution, source archive/checksum reproducibility, and install/upgrade semantics against the current branch before changing release behavior.

6. **Integration-wide validation.** After the above code groups are integrated, run the full x64 bootstrap/self-hosting checks, AArch64 QEMU bootstrap and runtime tests, dynamic-library/glibc bridge tests, cache tests, and release workflow checks. The present commits are source-level integration only; they do not establish successful compilation or runtime correctness.

#### Review notes / safe next sequence

- Review commits `ea3c995`, `c2fedd5`, `3a96934`, and the two 6.44 code commits first. The log-only corrections are `6.45` and this hand-off entry.
- Next code group should be **AArch64 call-preservation/codegen ordering**, kept separate from x64 BMI2 and driver/glibc bridge work. It spans IR scheduling metadata, AArch64 emitted-code analysis, and ABI-aware argument-register allocation; do not cherry-pick only the allocator call-mask fields.
- No changes were made to `master` or any branch other than `devel3`. No build/test result is claimed in this entry.

