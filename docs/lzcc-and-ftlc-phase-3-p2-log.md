# LZCC-on-FTLC Integration Guide (Condensed)

**Repo:** `robang74/ftlc` | **Goal:** Maintain LZCC as a low-divergence fork on top of upstream FTLC releases.
**Active Integration Branch:** `devel4` (the only writable integration line for this work; `devel3`, `devel2`, and earlier branches are historical lineage and reference material).

---

## 1. Rationale (The "WHY")

LZCC is a fork of FTLC, not an independent compiler. Replacing LZCC with upstream files defeats the fork; keeping old fork internals unchanged forfeits upstream improvements and creates unmaintainable divergence. The strategy is: **use the newest FTLC as the foundation and port LZCC's capabilities (behavior, not obsolete implementation details) onto it.**

> With lzcc, we can have FTLC’s extreme compile speed and its own runtime while still participating in the normal Unix toolchain world (objects, shared libraries, system linker, existing build systems, selective host-libc use). Without the native-object + driver + runtime-forwarding work, lzcc would just be “FTLC with a few extra language toys.” With it, you get a practical hybrid: use the fast closed-world mode when you want pure FTLC, and switch to the compatibility driver when you need to interoperate with the rest of the ecosystem. The language extensions and plugins are valuable, but they ride on top of a working interoperability foundation. Get the toolchain personality solid first; the rest becomes much easier to keep alive across future upstream FTLC bumps. That interoperability model is the difference that makes lzcc worth maintaining as a long-lived fork rather than a short-lived experiment.

### 1.1 Dual Compiler Personalities

One source tree, two distinct operating modes:

- **`ftlc` (`--driver=ftlc`):** Standalone, closed-world compilation, FTLC's own runtime/stdlib, static Linux executables, no unnecessary system linker/toolchain dependency. Upstream users must not be forced into LZCC behavior.

- **`lzcc` (`--driver=cc`):** GCC/Clang-compatible CLI, native object generation, system linker integration, shared libs/PIC, reusable/external/shared runtime modes, host-libc/custom symbol forwarding, C-ABI function-pointer bridging, freestanding compilation, daemon service, library API, plugins/generated code, Git includes.

### 1.2 Interoperability Contract (Preserve Limitations)

Do not confuse native C object compatibility with full C++ ABI compatibility:

- Native-object / SysV C ABI is primarily implemented and tested on x86-64 Linux.
- C-compatible functions, pointers, scalars, and supported aggregates cross the host boundary.
- LZCC C++ objects share the LZCC C++ ABI (not interchangeable with GCC/Clang C++ ABIs).
- Exceptions do not unwind safely across C boundaries.
- Function-pointer bridging has limits through arbitrary pointer graphs/data structures.
- Cross-TU virtual dispatch has documented limitations. Do not remove or bypass these limits without real ABI/runtime implementation and testing.

---

## 2. Human Decisions (Keep As-Is)

1. `master` is the upstream reference and currently points to FTLC v0.5.10; earlier release tags remain available.
2. `master`, `lzcc`, and every integration branch other than `devel4` are read-only for this work. Do not attempt writes to them.
3. `devel4` is the sole authorized writable target. Re-fetch its head before each write; use ordinary fast-forward commits and no force-pushes.
4. The maintainer has an offline backup, but that is a recovery measure, not permission to modify other branches or bypass normal Git safeguards.

### Update n.1

- `lzcc` branch contains now the lzcc v0.5.6 which in minimal part has already been integrated into `devel` branch. Before proceeding with the integration with `ftlc` a porting is necessary.
- `master` now contains the release 0.5.9 from `ftlc`, therefore more potential changes have been introduced. The suggestion is to bring in `lzcc` v0.5.6 into `devel` and then proceed with `ftlc`.
- `lzcc` is not going to proceed with the integration of `ftlc`, hence the suggestion above. Moreover, now the `release.yml` can support the building check currently broken on `devel`.

### Update n.2

The conflicts between `devel` and `lzcc` v0.5.6 are inclusive also of the previous conflicts however the file n.1 is useful as long as that integration might have been left incomplete.
- 1. `merge-conflicts-ftlc-057-in-lzcc-v055.txt` (not fully completed)
- 2. `merge-conflicts-devel-in-lzcc-v056.txt` (yet to elaborate)

Hence it seems reasonable to take n.2 as reference and n.1 when how to resolve a merge is in doubt and then it is required to investigate back into the code evolution.

---

## 3. Evolution Timeline

1. **Ancestor (`04df8fc`):** Divergence point between FTLC and LZCC 0.5.5.
2. **Initial Port (`devel`, `c2bc2c4` -> `2899a0a`):** LZCC 0.5.5 ported onto FTLC 0.5.7 (`master` at `b4d0130`). Unverified by CI; WIP published to keep history inspectable.
3. **Upstream 0.5.8 Pivot (`5028e2f`, Dec 30, 2026):** Direct child of `b4d0130`. Heavy overlap with `devel` (29 shared paths, notably `sema_funcptr.cpp`, `driver/main.cpp`, x64/a64 codegen). Decision: pivot to 0.5.8 rather than finishing 0.5.7 twice.
4. **Update n.1 & n.2:** `lzcc` moved to v0.5.6; `master` moved to FTLC 0.5.9. Strategy shifted to merging `lzcc` v0.5.6 into integration line first, then upstream `ftlc`.
5. **Active Porting (`devel2`, Checkpoints 1–25):** Incremental source-level commits on `devel2` with no force pushes and protected branches untouched. **Note:** Source-level checkpoints only; no compiler build or regression suite run yet in these sessions.

---

## 4. Reusable Merge Playbook (The "HOW")

1. **Baseline:** Record branch heads, common ancestor, and integration target. Never touch `master` or `lzcc`.
2. **Inventory:** Read `docs/{fork,interoperability,library-api,command-line,targets,build}.md`. Classify changed paths: (a) FTLC-only (keep), (b) LZCC-only (port), (c) both (merge by intent), (d) moved/split (locate new home before porting).
3. **Port in Dependency Order:** Common types/interfaces -> AST/parser -> sema/lookup -> TU/templates -> IR/opt -> arch codegen -> runtime/stdlib -> native-object/ABI -> driver/daemon -> API/plugins/build -> docs/release.
4. **Resolve by Intent:** Preserve newer upstream algorithms and data models; re-express LZCC behavior on top. Never concatenate arch-specific tables blindly (compare by arch + symbol). Never replace whole files with upstream changes.
5. **Audit Integration Points:** Verify unity-build inclusion, `#ifdef` guards, CLI dispatch, symbol visibility, runtime linking, and library exports.
6. **Verify Incrementally:** Self-hosting bootstrap (stage2 vs stage3) -> `ftlc` standalone -> `lzcc` driver (`hello.c`, `-c`, `-shared -fPIC`) -> runtime/ABI/forwarding -> freestanding/daemon -> plugins/API -> per-target tests (do not equate cross-compile with runtime pass).
7. **History:** Small reviewable WIP commits. Do not rewrite history to hide reverted experiments.

### Key Lessons / Obstacles

- A clean textual merge does not prove semantic correctness (especially in lookup, templates, TU finalization, ABI, function-pointer bridging).
- A build passing on Linux does not verify macOS, Windows, freestanding, or WASI fallback.
- Adding source files is not integration; every feature must be wired through build, runtime, CLI, and init paths.

---

## 5. Carried-Forward Work from `devel2` (Checkpoints 1–25)

The checkpoints below document the earlier integration work. They are not, by themselves, proof that every item is present and correct on `devel4`; the active branch must be audited against its own tree before treating them as current implementation facts.

### Completed Source-Level Commits

- **CP1 (`a4010be`):** `src/arch/x64/att_asm.cpp` (wider cr/dr range + prefix validation) & `codegen.cpp` (FTLC lambda cache key + LZCC ISA/opt/PIC/protector/FP fingerprint).
- **CP3 (`5422a87`):** POSIX prelude `openpty`/`forkpty` + `mallinfo`/`mallinfo2` (kept FTLC networking/`getlogin_r`).
- **CP4 (`41a7bf9`):** `src/ir/host_names.cpp` — export C-ABI functions directly without FTLC-to-host wrapper.
- **CP5 (`06b7d01`):** `src/plugin/derive.cpp` — registered plugin transform validation + declaration `src_begin`/`src_end` spans.
- **CP7 (`2163aab`):** `src/rt/prelude/type_traits.hpp` — `quoted` overload set (kept FTLC `byte`/smart-pointer/streambuf constraints).
- **CP8 (`7ecd948`):** `src/rt/os/macos.c` & `macos_sys.h` — Darwin `thread_policy_set` wrapper (CoreFoundation TZ intentionally skipped; `chrono.hpp` is UTC-only).
- **CP9 (`0a538d0`):** Function-wrapper template args (`function`/`move_only_function` fallback).
- **CP11 (`ddbcfae`):** `Parser::func_name()` using `defer_home(fn_)` + native-libc redeclaration rule.
- **CP12 (`227c086`):** Removed duplicate `function_wrapper_template(bool)` declaration in `parser_impl.h`.
- **CP13 (`ddbcfae`):** `src/ir/lower.cpp` — validated x86-64 SysV aggregate classifier + reusable piece helpers.
- **CP14 (`79c0962`):** Connected classifier to `make_ir_function` (C-ABI/variadic/weak/aggregate metadata).
- **CP15 (`94a1d8a`):** System V x86-64 variadic call lowering (kept `devel2` sequencing/EH/raw fnptr ABI).
- **CP16 (`b0e90fd`):** AArch64 SLP `Unary` node (`FSqrt`/`FAbs`/`FNeg`, paired-vector mode).
- **CP17 (`a150373`):** `lower_host_names` C-ABI aggregate/fnptr validation + Darwin AArch64 stack-slot alignment.
- **CP18 (`32aa7e6`):** Mach-O host-library selection, `*`/`*raw` dyld bind opcodes, non-call fnptr relocs.
- **CP19 (`9c33600`):** Darwin `backtrace_symbols` ownership (copy into single FTLC-allocated block, free Darwin list).
- **CP20 (`36a49e5`):** `src/front/preprocess.cpp` — fixed `OpenRead` aggregate initializer for `unsure` set.
- **CP22 (`7f2cd2e`):** `define_static_string`/`define_static_array` hooks, `Func::param_names`, `Program::asm_names`.
- **CP23 (`ab2506f`):** Member-template default-argument lookup scoping + lambda-captured default names.
- **CP24 (`a3a7156`):** Field-initializer probe saves/restores `init_class_` and catches `SoftFail` inside `setjmp`.

### Audited / Intentionally Retained `devel2` (No Replacement)

- **CP2 / CP25:** AArch64 `split_loops()`, Windows `--stack` reserve/suffix, x86-64 variadic save area, AArch64 NEON unary/FMA lowering, driver (`lzcc.cpp`, `library.cpp`, `daemon.cpp`, `run.cpp`), allocator leak/pending-free fixes, include-plan/plugin-input contracts.
- **CP10:** Nested-template `>>` closing; exception-lowering offset/library-base handling.
- **CP12:** `sema_funcptr.cpp` (no safe standalone LZCC-only change); `preprocess.cpp` arch/feature tables.
- **CP21:** TU/lazy-instantiation fixed-point draining, ODR comparison, per-TU header-static copies.

### Remaining Work Before Complete

1. **AArch64 SLP `Fma`:** Verify whether any remaining LZCC SLP profitability/placement deltas are needed alongside `devel2`'s existing FMA emission.
2. **Front-end / Preprocessor:** Final review of remaining diffs in `parse_decls.cpp`, `parser.cpp`, `parser_state.cpp`, `sema_{classes,exceptions,exprs,overload,templates}.cpp`, `preprocess.cpp`.
3. **Stdlib:** Remaining diffs in `format.hpp`, `memory.hpp`, `streambuf.hpp` (do not drop FTLC constraints).
4. **macOS TZ (Optional):** CoreFoundation time-zone integration only if expanding beyond UTC-only `chrono.hpp`.
5. **Verification (Critical):** Run full bootstrap build, `ftlc`/`lzcc` personality tests, runtime/ABI tests, and CI (`release.yml`) across supported targets.

---

## 6. Historical integration of upstream FTLC 0.5.8–0.5.10 on `devel3` (carried forward as history on `devel4`)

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
- **Pending at the 6.46 historical checkpoint (superseded by §7 current status):** (1) AArch64 call-preservation/codegen ordering (now ported at source level by `76748ed` and `85f8935`; validation remains pending); (2) remaining x64 0.5.10 delta (448+/106-, BMI2/low-bit review); (3) `driver/main.cpp` (152+/33-) + `glibc_bridge` end-to-end; (4) `sema_funcptr.cpp`, `sema_library.cpp`, `preprocess.cpp`, `targets.h` (recheck `libimage.cpp`/plugins); (5) `release.yml` + FTL TS/QEMU/archive/checksums; (6) full x64/AArch64 bootstrap, runtime, cache, and CI validation.
- **Carry-forward corrections:** checkpoint 6.25 already ports `low_bits_read()` and a guarded constant-shift `RORX` case; 6.26 ports AArch64 near-data addressing with a far-range fallback; 6.44 wires record vectorization. The separate AArch64 callee-aware scheduling/clobber-summary unit was subsequently ported in §7; all of these remain source-level until validated.
- **Historical next step at 6.46:** review the actual `devel4` tree, then port AArch64 call-preservation/ordering as one dependency-complete unit. That step is now recorded as completed at source level in §7.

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

## 7. Phase 3 part 2 — FTLC 0.5.10 integration on `devel4` (2027-01-01)

- **Writable target:** `devel4` only. Initial inspected head: `6d19a23e1af51f4d96d7a2de50c34804f050985c`. Do not write to `master`, `lzcc`, `devel3`, or any other branch.
- **Upstream:** `master` at `7233e2ee3a1d51f7301efe9fee13c26480c48b9e` (FTLC 0.5.10). Common ancestor: `b4d0130073301882fcef1bbd54048f210fa94761` (FTLC 0.5.7). The upstream side has three release commits after the base; the fork side has its own integration history. This requires semantic porting, not a fast-forward.
- `src/version.h` already declares `0.5.10`; that is a version label, not evidence that every upstream behavior is present. The 300-path branch comparison includes both-side differences and 177 FTL TS paths; do not treat that count as an unported compiler-file count.
- **Keep distinct:** FTLC standalone/static compilation; LZCC's GCC-compatible driver and native object output; LZCC's `-shared -fPIC` / shared-runtime workflow; FTLC's upstream `dlopen` support; and the separate Linux `glibc_bridge` mechanism.
- **Prior source ports recorded in §6:** x64 carry/EFLAGS work (6.38–6.43); narrow low-bit/BMI2 constant-shift `RORX` selection (6.25); AArch64 near-data addressing with a far-range fallback (6.26); AArch64 record vectorization (6.44); plus frontend, cache, runtime, and build fixes. These are source-level checkpoints, not test results.
- **Remaining high-risk integration groups:** AArch64 callee-first/call-preservation (`76748ed`, `85f8935`) needs build, QEMU, and LZCC native-object/freestanding validation; x64 F64 lane/loop/flag refinements (`5101759`) need build and runtime validation, while upstream x64 code-cache/local-constant serialization and callback/glibc_bridge runtime helpers remain to be integrated; dynamic-loader and callback-entry metadata + ELF/runtime support; driver/upgrade/release behavior; and a deliberate FTL TS inclusion/distribution decision.
- **LZCC's structural value:** two compiler personalities selected by executable name / `--driver`; a compatibility driver and system-linker boundary; native-object and runtime modes; forwarding profiles; ABI bridges with explicit limitations; plugins, generated code, library API, daemon, Git includes, freestanding and Xmake workflows. Preserve these as connected product/architecture behavior, not just individual patches.
- **Post-merge direction (record only):** keep upstream FTLC as baseline and reapply LZCC as dependency-ordered patch groups plus explicit injection seams. For static executable vs `.o` vs `.so`, prefer mode-aware backend/object, relocation, runtime, and driver interfaces or narrow compile-time gates/adapters over scattered path-string rerouting. Do not implement this architecture during the current merge.
- **AArch64 code checkpoint:** the source port is recorded in commits `76748ed` and `85f8935`; the LZCC allocator's existing per-call clobber-mask and kept-argument hooks were reused. The current AArch64 emitter has no trailing literal pool, so the scan boundary is `SIZE_MAX`; embedded jump tables are marked. Bottom-up optimized Linux codegen disables the now-unreachable identical-function copy scan, while non-bottom-up paths retain it.
- **Verification:** repository and source inspection only. The modified files were re-fetched from `devel4` and feature-presence checks passed. No bootstrap, runtime/ABI suite, AArch64 QEMU execution, or successful CI run is claimed. Every next commit must append its exact change, rationale, verification boundary, and follow-up to this log and the detailed p1 log when the handover changes.
- **Detailed source of truth:** [`docs/merge/lzcc-and-ftlc-phase-3-p1-log.md`](merge/lzcc-and-ftlc-phase-3-p1-log.md). This file remains the compact handover; keep its current branch and pending-work summary synchronized with the detailed log.


### 7.1 AArch64 callee-aware scheduling — source port, validation pending

- **Code commits:** `76748ed399a55b8f900c779a4cf9b0d6976e2819` and `85f8935a429aeadf1d69e52f7bf7a8fe16023211`.
- **Files:** `src/ir/passes.h`, `src/ir/ir.h`, `src/ir/pipeline.cpp`, `src/arch/a64/codegen.cpp`.
- The new bottom-up schedule records generated-before direct callees and shared runtime helpers. The AArch64 code generator derives a conservative per-function register clobber mask and supplies per-call masks to the existing LZCC allocator hooks.
- The LZCC allocator already contained `call_masks_`, detection of the `call_clobbers()` trait, and kept-argument support; those facilities were reused rather than rewritten.
- This is not a wholesale replacement of LZCC's AArch64 emitter. Its near-data placement, relocation fallback, `DataFix::func`, function extraction / C-cell output, freestanding entry, native-object, and macOS code paths remain in place.
- The current emitter does not have a terminal literal pool, so the code scan defaults to the full generated word stream (`SIZE_MAX`). Jump-table emission explicitly marks embedded table data. Unknown instructions and uncertain call/callee cases fall back to all registers clobbered.
- For optimized non-macOS output, `copies` is disabled because bottom-up pipeline dispatch returns before the identical-function copy pass; this matches the upstream AArch64 model. The LZCC copy hooks remain available when bottom-up scheduling is off.
- **Not yet verified:** compiler build, AArch64 QEMU execution, call-heavy runtime, indirect/direct/recursive call correctness, setjmp/naked asm, jump-table decoding, native-object/shared-runtime, and freestanding output. See detailed §7.7 in the p1 log for the full rationale and validation list.


### 7.2 x86-64 lane lowering and loop/flag safety — source port, validation pending

- **Code commit:** 51017595e24b79ef77a56b03ec920a6b995a190f.
- **File:** src/arch/x64/codegen.cpp.
- Added the upstream nested-loop Phi-latch safety condition to rotate_joined_latches().
- Added the optimized VEX F64 lane-zero use analysis, Fold::LowBits lowering in scalar FP arithmetic, and dest_or_dying() to reuse a dead source register safely.
- Replaced two strict last-byte EFLAGS checks with the existing zf_holds() abstraction, which accounts for harmless register moves emitted after the flag-setting instruction.
- The x64 emitter's LZCC-specific runtime helper, native-object, callback, linker and memoization structures were not changed in this commit. The VEX path is gated by optimization and VEX availability; the existing soft-float fallback remains separate.
- **Not yet verified:** x64 build, AVX/VEX hardware or emulator execution, lane-zero semantics with same-block/mixed uses, register-pressure/spill cases, nested-loop dominance, or flag-dependent branches after moves.
- **Next x64 audit:** verify the per-function memo-key fix in §7.3; then decide whether whole-program cache reuse is warranted and reconcile callback/glibc_bridge entry sequences with LZCC's host-entry, ELF, linker and runtime modes. Local-constant/code-pool serialization remains separate because LZCC currently excludes functions with local constants from per-function memoization.


### 7.3 x86-64 function-memo key dependencies — source port, validation pending

- **Code commits:** 31857e0b617b131da492a7279c84de4b44b17b33 and b7ece6b2745db7578b7851803296cbd8a3b18451.
- **File:** src/arch/x64/codegen.cpp.
- Added Function::may_hang to the hashed callee facts.
- Portable memo keys now record CFG analysis epochs and include dominator IDs only when the dominator analysis matches the current CFG epoch.
- Exact memo keys now include facts for reached function-pointer table targets and relevant runtime helpers. The immutable-global relocation traversal registers and hashes string ordinals reached indirectly through global data.
- The LZCC memo bypass for functions with local_consts remains; upstream local-constant/code-pool serialization was not ported because those functions are not eligible for memoization in this branch.
- LZCC's extra GOT/GOTTP/TLS-GD/local/code/image relocation distinctions remain in its own serializer. No replacement with upstream SymReloc layout was made.
- **Whole-program cache reuse remains deferred:** cache.cpp already has lookup_program/store support, but current LZCC main.cpp does not enable it. Upstream module_key() does not account for LZCC fn_entries or the full native-object/runtime output state. Extend and test eligibility/keying before enabling; do not activate mechanically.
- **Callback/glibc bridge remains deferred:** LZCC has its own function-entry and host import/export contracts, while upstream dlopen support remains disabled in this fork pending complete runtime/manifest/target integration. Review driver, sema metadata, ELF, runtime order, object/shared-runtime and ABI behavior together.
- **Not yet verified:** x64 build, memo cache hit/replay, cache invalidation, global-string relocation round trip, function-pointer table dependency changes, or runtime equivalence. Detailed rationale and test checklist are in §7.9 of the p1 log.


### 7.4 C++ preprocessor translation-unit classifier — source port, validation pending

- **Code commit:** c585b05558e15963a0c895ab62265b8ac235ba96.
- **File:** src/front/preprocess.cpp.
- The token_state() classifier now tracks template declarations separately from general inline/shared state, treats top-level static template definitions conservatively, and forces conservative handling for selected nested type/array declarations in function-local C++ static contexts.
- Preserved the LZCC-specific assignment transition that clears is_static after a top-level assignment.
- The upstream #embed input stamp/fstat check was already present in devel4 and was not duplicated.
- **Not yet verified:** preprocessing tests, multi-TU C++ builds, static template cases, nested local-static types/arrays, or incremental #embed/cache behavior. See detailed §7.10 in the p1 log.


### 7.5 IR branch reasoning and dependency-aware branch-arm sinking — source port, validation pending

- **Code commit:** 76603a863f10b613820f02005b1603dcff353203.
- **File:** src/ir/branches.cpp.
- Added the upstream Add-based non-negative range proof, including a signed-minimum guard before negating the constant offset.
- Changed branch-arm candidate slot construction to reverse dependency-aware scanning. Producers already marked as operands of later instructions are not independently moved; their same-block operands are marked as dependencies. Added the empty-slot guard.
- Preserved LZCC's chain_node(), counter_offset(), and insertion behavior.
- **Not yet verified:** boundary range proofs, Phi/non-movable dependency cases, branch-chain and counter-offset behavior, or optimizer differential tests. See detailed §7.11 in the p1 log.

### 7.6 IR increment-sinking scan bounds and safety — source port, validation pending

- **Code commit:** a954616bd059d3fb1a6650a45982619f99a430bd.
- **File:** src/ir/branches.cpp.
- Removed the blanket block-size >2048 skip. Phi-based recurrence scans now cover the remaining block; non-Phi cases use a bounded 2048-instruction horizon and are rejected when that horizon truncates the scan before the block end.
- Preserved LZCC's narrower 256-instruction read_at() address-chain probe and its loop-induction/compare/successor-sinking logic.
- **Not yet verified:** large-block stress tests, late Phi uses, truncated non-Phi ranges, memory-use chains, loop induction and compare rewrites. See detailed §7.12 in the p1 log.


### 7.7 Frontend carry-overs — verified present, no duplicate port

- include expansion, .incbin, plugin loading, and #embed already track input file stamps in devel4.
- fn_template_value() already filters hidden specializations; static variable-template TU locality is also present.
- The predef table already avoids the obsolete flat_map/flat_set feature claims.
- include_expand.cpp intentionally uses the start-of-line offset for the opening guard span rather than the upstream inner-directive position. Preserve this LZCC source-location behavior.
- parse_exprs.cpp and parse_decls.cpp contain extensive fork-specific lookup, reflection, char8, owning-container, ordering and declaration behavior. Upstream runtime throw/static-member-template hunks need per-function semantic review, not mechanical insertion.
- This is a source audit, not a build/test result. See detailed §7.13 in the p1 log.


### 7.8 parse_decls TU/ODR model — intentional LZCC superset

- A direct comparison of both complete parse_decls.cpp files found that LZCC's unit_defines_tag(), tu_unit_defines_same(), tu_first_difference(), and class/enum parsing track namespace context, template heads, class-vs-enum identity, TU-local declarations, and additional ODR-sensitive source/layout details.
- File-scope assembly, reflection, lazy-template and declaration behavior add further LZCC-specific coupling. No wholesale upstream replacement or unsupported isolated hunk was applied.
- parse_exprs.cpp also deliberately differs for ordering lookup, char8 mode, static-member-template references, and runtime throw behavior; sema_templates.cpp already carries static variable-template locality.
- **Not yet verified:** parser unit tests, multi-TU ODR tests, compiler build or runtime. See detailed §7.14 in the p1 log.

### 7.9 LZCC release contract and workflow correction

- **Code commit:** 30d65e46c364b762363d298e23b826e9550a46d2.
- The release job now always reads the unprefixed version from src/version.h, validates raw/v/z tag forms separately, and exports VERSION and TAG independently.
- Removed the redundant second Summary/Publish pair. Kept LZCC's tag-driven release model, staged bootstrap, target/plugin asset builder, WASI ftlc names, and warning flags.
- Upstream master has a different commit-triggered source-archive and FTL TS release pipeline; do not replace the LZCC release contract mechanically. FTL TS packaging needs a separate scope decision.
- **Verification:** re-fetched workflow and checked tag logic, unprefixed version export, one Summary, one Publish, -Wno-padding, and build-release.sh invocation. No workflow run or release upload was executed.
- See detailed §7.15 in the p1 log for rationale and follow-up checks.


### 7.10 IR float narrowing for FMinNum/FMaxNum — source port, validation pending

- **Code commit:** eb52f52d36451de82630cd788979a7ed7e77b1e0.
- **File:** src/ir/narrow.cpp.
- Added FMinNum/FMaxNum to floatish operand analysis, recursive narrowing, F64 candidate selection, and floating Phi-web arithmetic classification.
- Preserved LZCC's additional FFma Phi-web case.
- Direct re-check confirmed alias.cpp already has may_hang analysis/propagation and builtins.cpp already lowers fminnum/fmaxnum plus AArch64 literal strlen; those were not changed.
- **Not yet verified:** F32/F64 narrowing, NaN and signed-zero behavior, mixed Phi webs, or optimized/unoptimized runtime equivalence. See detailed §7.16 in the p1 log.


### 7.11 AArch64 NEON runtime-template ABI and VToInt gate — source port, validation pending

- **Code commit:** da3508f19c1a4150a59b4a758e37ff9a7d7cb58b.
- **File:** src/ir/lower.cpp.
- Runtime template instantiations on NEON targets now participate in reference/copy-in argument-piece lowering, while other runtime, variadic and dispatcher functions stay excluded.
- __builtin_ftl_vtoint is rejected on non-x86 targets only when NEON is unavailable; the AArch64 backend already implements Op::VToInt.
- Preserved LZCC C++ ABI / C runtime ABI gates, host imports, and the __ftl_fnptr_raw helper identity. Did not copy upstream __ftl_fnptr_raw_wide handling because the helper is not present in this fork.
- **Not yet verified:** AArch64 runtime-template argument layout, aggregate/scalar copy-in references, VToIntKind coverage, or no-NEON rejection. See detailed §7.17 in the p1 log.


### 7.12 IR optimizer carry-overs — keep current LZCC implementations

- `alias.cpp` already has endless-loop detection and `may_hang` propagation; `builtins.cpp` already lowers FMinNum/FMaxNum and folds AArch64 literal `strlen`.
- `simplify.cpp` already contains the carry/known-zero/FMinNum, bit-mask, constant-difference and AArch64 reciprocal-division refinements.
- `unroll.cpp` already has short-tail and AArch64 vectorization logic, with LZCC-specific `v2f64` support beyond upstream.
- `slp.cpp` already includes product pairing and integer sums; LZCC additionally has `Node::Alternate`, retains `Node::Unary` vectorization for `FSqrt`/`FAbs` that upstream no longer carries, and has extra costing/selection logic.
- `constants.cpp` uses LZCC's `__ftl_dl_dlsym` rather than the upstream bridge symbol. `cfg.cpp` already has branch-weight and cold/likely handling.
- These items were inspected and intentionally not changed. Always verify current branch file contents before treating cumulative compare-patch lines as missing code. See detailed §7.18 in the p1 log.


### 7.13 Memory/support carry-overs — verified present

- `memory.cpp` already contains `widen_local_fields()` and the upstream AArch64 load-forwarding guards (missing predecessors, back-edge stores/traps, bounded scan/call barriers).
- `support.cpp` already has `parallel_graph_erased()` and `read_regular_file()` with `O_NONBLOCK` for unknown-kind inputs unless explicitly allowed; LZCC adds further support helpers.
- No source change was needed. Verification was source-only; no memory optimizer, special-file, parallel scheduler, or compiler tests have run. See detailed §7.19.


### 7.14 Linux glibc bridge / dlopen — initial pre-integration audit (superseded by §7.18)

- `dlopen.c`, `glibc_bridge.c`, and `glibc_bridge.h` are already byte-identical to upstream. LZCC's `elf.cpp` also contains the GlibcBridge thread-pointer/segment work and dynamic ELF layout, alongside its own native-object and legacy output paths.
- At this earlier audit point the feature was gated off: `target_has_dlopen = false`, the driver rejected `-fdlopen`, and `order.txt` omitted the bridge runtime files. This state was superseded by the implementation recorded in §7.18.
- The earlier caution against enabling it with a single flag remains valid, but the requested integration has now wired target selection, frontend callback conversion, runtime composition, Linux lifecycle, x64/A64 startup stubs and ELF output as a coherent source group. See §7.18; validation remains pending.
- No `-fdlopen` build or system-loader runtime test has been performed. See detailed §7.20.


### 7.15 Contiguous prelude iterator arithmetic — source port, validation pending

- **Code commit:** fce896c00f2b5d49b8fb0df195e19a8ddc1dd65a.
- **File:** src/rt/prelude/array_optional.hpp.
- Added the int and unsigned long overload sets to __ftl_contig_iter: operator[], +=, -=, +, -, and symmetric friend n + iterator. The existing long overloads remain.
- Preserved const conversion and mixed const/non-const comparison/difference support.
- Other runtime differences remain deliberate: dual-ABI __ftl_va_view, deferred-free allocator, and symbolic __FTL_FE_INVALID exception code. The old disabled-dlopen stubs were superseded by the bridge runtime integration in §7.18.
- **Not yet verified:** C++ prelude build, iterator concepts, string/array view ranges algorithms, or target execution. See detailed §7.21.


### 7.16 Runtime support carry-overs and deliberate ABI boundaries

- `core.c` already has `__FTL_WIDE_MEM`; `malloc.c` already declares `__ftl_find_u64`; `a64.c` already contains the AArch64 string/memory fast paths. These were rechecked and not changed.
- Preserve LZCC's expanded `__ftl_va_view`, deferred-free allocator strategy, and symbolic `__FTL_FE_INVALID` exception code.
- Bridge runtime/startup/exit/thread changes in `posix_more.c`, `stdio_out.c`, `threads.c`, `order.txt`, and `os/linux.c` are now source-wired as recorded in §7.18. They are not yet build- or runtime-validated.
- The only confirmed missing runtime-prelude item in this area was the contiguous iterator overload set recorded in §7.21.
- This is source-only verification; no ABI, allocator, FP exception or AArch64 runtime tests have run. See detailed §7.22.

### 7.18 Linux -fdlopen bridge — source integration wired, validation pending

- **Target/driver:** Linux `-fdlopen` now selects `glibc_bridge`; non-Linux native library loading retains its separate `dynamic_loading` path.
- **Frontend/callbacks:** new bridge query/runtime builtins dispatch to bridge hooks. LZCC uses its existing function-ID mapping, `fp_to_raw_helper()`, C-ABI callback thunks and relocation-backed function slots instead of importing upstream's `Module::callbacks` map.
- **Runtime:** `dlopen.c` and Linux-only `glibc_bridge.c` are in runtime order; duplicate unsupported stubs were removed. Linux thread exit/create/release/fork, thread self/stack/tid queries and process exit now call bridge helpers when enabled.
- **Backends/ELF:** x64 and A64 emit bridge call/entry/main-entry/start-main stubs and call `__ftl_glibc_bridge_start`; bridge startup keeps the loader finalizer argument, avoids overriding the glibc thread pointer, and uses bridge TLS layout. Existing Linux ELF bridge interpreter/dynamic/TLS segments and relocations remain in use.
- **Preserved:** old native `dynamic_loading` path, native-object and external-runtime behavior, LZCC function IDs/host imports/exports, callback thunk ABI adaptation, freestanding checks, CPU gates, environment setup and architecture-specific relocation logic.
- **Not yet verified:** option conflict matrix, compiler build, actual system-library load/symbol lookup, callbacks crossing both directions, foreign threads/TLS, fork, exit/finalizer order, x64/A64 execution and native-object interaction. See detailed §7.24.
### 7.19 Cache and build-personality architecture — foundation only

- **Commits:** `f311f6218418f076e1fc132daca378479121406d` adds `Ftl::lzcc_build_mode`; `99d2543bf85e4a7e88a8166c163b818f7ccee21e` propagates it for `--driver=cc`, `lzcc` invocation and the `LZCC_BACKEND` subprocess. `--driver=ftlc` remains vanilla.
- `BuildCache` already has result/program storage primitives, but `devel4` lacks upstream `IR::module_key()` and the whole-program reuse gate.
- Do not use the vanilla module key unchanged for LZCC: LZCC's host imports/exports, `fn_ids`/`fn_entries`, native-object/PIC/shared/external-runtime and loader modes must participate in LZCC's separate cache identity and eligibility.
- **Not implemented yet:** the vanilla FTLC whole-program cache path; the separate LZCC key/reuse path; cache namespace/version separation and tests. The personality bit is currently only a selector foundation.
- **Architecture goal:** one merged FTLC core with vanilla FTLC as the default implementation set; LZCC becomes a thin build/link-time substitution layer for its driver, ABI/runtime and output/policy functions. Use narrow explicit symbol/object boundaries, not a second compiler core and not broad scattered personality conditionals.
- **Next:** port vanilla whole-program caching first, then add an LZCC-specific module key and eligibility. Design the build/link substitution seams after the cache split is understood. See detailed §7.25 in the p1 log.