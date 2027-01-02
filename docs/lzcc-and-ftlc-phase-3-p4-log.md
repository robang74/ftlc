# LZCC-on-FTLC Integration Guide (Condensed)

**Repo:** `robang74/ftlc` | **Goal:** Maintain LZCC as a low-divergence fork on top of upstream FTLC releases.
**Current Active Integration Branch:** `devel6` (the sole writable integration line for the current phase). `devel5` is a protected comparison/reference branch; `lzcc` and `master` remain read-only.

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

1. `master` remains the upstream reference and points to FTLC v0.5.10; earlier release tags remain available.
2. `master`, `lzcc`, `devel5`, and all other non-target branches are read-only for the current phase. Do not attempt writes to them.
3. `devel6` is the sole authorized writable target. Re-fetch its head before each write; use ordinary fast-forward commits and no force-pushes.
4. The maintainer has an offline backup, but that is a recovery measure, not permission to modify other branches or bypass normal Git safeguards.

The earlier `devel5`-only instructions in §8.5 and historical checkpoints are superseded for the current phase by §8.33 below.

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

## 6. Historical integration of upstream FTLC 0.5.8–0.5.10 on `devel3` (carried forward as history on `devel5`)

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

## 7. Phase 3 — FTLC 0.5.10 Integration on `devel4` (2027-01-01)

- **State & scope:** Writable target `devel4` only (head `6d19a23e`, version label `0.5.10`); semantic port from upstream `master` `7233e2ee` (0.5.10) vs. base `b4d01300` (0.5.7). Source-inspection only (no build, QEMU, ABI, or CI claims). Detailed log: `docs/merge/lzcc-and-ftlc-phase-3-p1-log.md`.
- **Boundaries:** Keep standalone FTLC static, LZCC GCC-compatible driver/native `.o`, `-shared -fPIC`, upstream `dlopen`, and Linux `glibc_bridge` distinct. Target post-merge shape: vanilla FTLC core with LZCC as a thin build/link-time substitution layer via narrow seams.
- **Source ports (pending validation):**
  - **AArch64 scheduling (`76748ed3`, `85f8935a`):** Bottom-up callee/runtime ordering and conservative clobber masks reusing allocator hooks (`passes.h`, `ir.h`, `pipeline.cpp`, `a64/codegen.cpp`); `SIZE_MAX` scan, marked jump tables, no `copies` on optimized non-macOS bottom-up output.
  - **x86-64 codegen (`51017595`, `31857e0b`, `b7ece6b2`):** Loop-latch guard, VEX F64 lane-zero/low-bits/`dest_or_dying()`, `zf_holds()` checks; memo keys add `may_hang`, epoch-gated dominators, fnptr/runtime facts, and global-string ordinals (local-const bypass & whole-program cache reuse deferred).
  - **Frontend & IR (`c585b055`, `76603a86`, `a954616b`, `eb52f52d`, `da3508f1`, `fce896c0`):** `preprocess.cpp` template/local-static classification; `branches.cpp` range proofs, reverse arm-sinking, and 2048-capped non-Phi increment scans; `narrow.cpp` `FMinNum`/`FMaxNum`; `lower.cpp` NEON template/vtoint gating; `array_optional.hpp` iterator overloads.
  - **Linux `-fdlopen` / `glibc_bridge` (replaces §7.14):** Wired via `fp_to_raw_helper()`/thunks, `order.txt`, Linux lifecycle hooks, and x64/A64 bridge stubs preserving finalizer/TLS layout (non-Linux keeps `dynamic_loading`).
  - **Release & cache foundation (`30d65e46`, `f311f621`, `99d2543b`):** Unprefixed `src/version.h` tag handling and single Summary/Publish in release workflow; `Ftl::lzcc_build_mode` propagated for `--driver=cc`/`lzcc`/`LZCC_BACKEND` (upstream `module_key()` and whole-program reuse not yet implemented).
- **Carry-overs & kept deltas:** File stamps, hidden-spec/var-template locality, `flat_map`/`flat_set` cleanup, and `alias.cpp`/`builtins.cpp`/`simplify.cpp`/`unroll.cpp`/`slp.cpp`/`cfg.cpp`/`memory.cpp`/`support.cpp`/`core.c`/`malloc.c`/`a64.c` fast paths were already present; kept `include_expand.cpp` guard span, `parse_decls.cpp`/`parse_exprs.cpp` ODR/reflection/char8 superset, `__ftl_dl_dlsym`, `__ftl_va_view`, deferred-free allocator, and `__FTL_FE_INVALID`.
- **Next work:** Port vanilla whole-program cache + LZCC `module_key`/eligibility; implement build/link seams; reconcile `dlopen`/`glibc_bridge`; run AArch64 (QEMU/native/freestanding), x64 (VEX/flags/memo), and `-fdlopen` validation gates; decide FTL TS scope.


## 8. Phase 3 Part 12 — Independent Original-Author `lzcc` Merge Comparison & Alignment Plan (2027-01-01)

### 8.1 Captured Baseline

- **Writable target:** `devel5`, head `1fc8f42aa91c62effdc19a5054b732eba857b2e7` (tree `ee5cebdbf972b3b40b36abb4a5e7880a58566d57`).
- **Read-only comparison line:** `lzcc`, head `c5f181753ad42b670ab813a347c944a52bd80bcf` (tree `d772649b143bdd546ec8d6a6d2578b2f709e5cfb`). GitHub reports this branch as protected; no writes are authorized.
- **Upstream reference:** `master`, FTLC 0.5.10 at `7233e2ee3a1d51f7301efe9fee13c26480c48b9e`.
- **Merge base:** `b4d0130073301882fcef1bbd54048f210fa94761`.
- The histories are independent and diverged. Relative to the common ancestor, `devel5` contains 350 commits and `lzcc` contains 81 commits. These counts describe branch history, not the amount of unique feature work.
- The preceding sections documenting `devel3`/`devel4` are historical checkpoints. This section supersedes their target-branch instructions for the present comparison; `devel5` is now the only writable integration target.

### 8.2 Recursive Tree Inventory

A recursive Git-tree comparison of the captured branch heads found:

| Relationship | Files |
|---|---:|
| Identical blob and mode | 329 |
| Same path, different blob or mode | 83 |
| Present only on `devel5` | 204 |
| Present only on `lzcc` | 1 |

- The 204 `devel5`-only paths comprise 189 `ts/` distribution files, 8 documentation/log paths, 2 GitHub workflow/action paths, and one each for `.gitattributes`, `.gitmodules`, `LICENSES/adversarial-codebase-check-p1.md`, `Makefile`, and `checksums.txt`. Preserve these; their absence from `lzcc` does not indicate missing compiler integration.
- The sole `lzcc`-only path is `src/api/jit.cpp`. Its absence is a candidate feature gap, not yet a conclusion that the entire JIT feature can be copied independently.
- Of the 83 shared paths whose contents differ, 7 match the captured upstream `master` blob on `devel5`, 3 match it on `lzcc`, 64 differ from upstream on both branches, and 9 have no same-path counterpart in upstream. This is a fingerprint classification only; it does not determine which implementation is correct.
- Keep the existing `devel5` TypeScript distribution, Makefile, `dotests` workflow, release/package work, license-provenance material, and integration logs. Do not replace these with the smaller `lzcc` tree merely to reduce tree differences.

### 8.3 Confirmed Feature/API Difference: JIT

- Original-author commit **`3b35cfd21b2708914747adb46e252a425a71e7c8`**, authored by KaruroChori, adds an explicit compiler-library JIT path. Its commit touches the API headers and wrappers, `src/api/jit.cpp`, `src/api/library.cpp`, x64/AArch64 code generation, driver/frontend/native-object integration, `unity.cpp`, and JIT documentation.
- The added implementation includes in-memory ELF module loading, relocation handling, runtime/host symbol resolution, and x86-64/AArch64 Linux support. The commit also adds source-text and raw-function-emission inputs to the compiler-library request API.
- At the captured baseline, `devel5` had neither `src/api/jit.cpp` nor the corresponding request fields and JIT declarations; those feature gaps have since been ported in checkpoints 8.6–8.10, with the public structured API deliberately adapted to a size-safe v3 request.
- **ABI compatibility decision (implemented on devel5):** do not enlarge the existing `lzcc_compile_request` while keeping the same entry point. The original layout and `lzcc_compile()` remain ABI v2; extensions use a distinct `lzcc_compile_request_v3`, `lzcc_compile_v3()`, and `lzcc_compile_v3_abi_version()` (version macro `LZCC_COMPILE_V3_ABI_VERSION`). This lets old v2 callers continue to pass the original-sized request without the new library reading beyond it. Clients must check the version-3 entry point before calling it. This intentionally differs from original-author commit 3b35cfd, which appends fields to the v2 request without a size discriminator.
- Do not copy only `src/api/jit.cpp` or cherry-pick the entire original-author commit without reviewing its dependencies and compatibility contract. Treat the feature as a dependency-complete unit.

### 8.4 Alignment Work Plan

1. **Public compiler-library contract:** Compare `compile.h`, `compile.hpp`, and `src/api/library.cpp`; establish the request-structure compatibility rule, ABI-version policy, source-text lifetime, emitted-function contract, diagnostics, and callback semantics.
2. **JIT dependency closure:** Trace the original-author JIT commit through the IR name support, x64/AArch64 emission, native-object relocation subset, Linux symbol resolution, runtime interaction, unity inclusion, build targets, and tests. Port only after confirming that the corresponding `devel5` seams are compatible.
3. **Driver and cache:** Compare `driver/main.cpp`, `upgrade.cpp`, build/link behavior, runtime selection, whole-program cache identity, and module-key/eligibility behavior. Preserve the standalone FTLC and GCC-compatible LZCC personalities.
4. **Backend and IR:** Review x64/AArch64 code generation, allocator/backend interfaces, IR passes, relocation handling, and architecture-specific guards by behavior and invariant, not by wholesale file replacement.
5. **Frontend and language integration:** Review parser, preprocessor, semantic analysis, templates, reflection, source inclusion, and function-pointer/C-ABI behavior. Retain the newer upstream 0.5.10 algorithms where applicable while preserving LZCC language capabilities.
6. **Runtime and interoperability:** Reconcile ELF/Mach-O handling, `dlopen`, `glibc_bridge`, runtime symbol forwarding, shared/PIC behavior, and documented ABI limitations.
7. **Build, release, and documentation:** Compare the original `xmake` and release integration with the existing `devel5` Makefile, `tools/build-release.sh`, `release.yml`, and `dotests.yml`. Retain the additive build/test/release capabilities already present on `devel5`.
8. **Verification:** Add or adapt focused tests for every adopted feature, then run bootstrap/self-hosting, standalone FTLC, LZCC driver, API, native-object/shared-library, JIT (x64 and AArch64 Linux), runtime/ABI, cache, and CI checks as supported. The pinned `robang74/lzcc-tests` submodule contains `tests/jit/check.sh` (currently x86-64 Linux) and `tests/emit-function.sh` (ARM64-oriented). The former is now wired into both `dotests.yml` and the Makefile alongside the new native-module smoke test. Add dedicated AArch64 module-object/JIT execution coverage when an arm64 runner or QEMU environment is available. A source comparison or static inspection must not be reported as a successful build or test.

### 8.5 Commit and Review Discipline

- Only write to `devel5`. Do not modify `lzcc`, `master`, or any other branch.
- Re-fetch the `devel5` head before every write and use ordinary fast-forward commits; do not force-push.
- Make small, dependency-complete, reviewable commits and push each completed change promptly. Update this log in the same commit or immediately after each meaningful checkpoint, recording the commit SHA, changed files, validation performed, and any remaining uncertainty.
- **Corrected sequencing gate:** no further feature imports or feature development until the remaining `devel5`↔`lzcc` alignment audit is complete and recorded. Subsequent commits should be limited to fixing build blockers and completing the comparison/verification plan. Reconcile branch differences first; only then decide whether additional original-author changes are missing and should be ported.
- The current comparison is source/tree inspection only. No build, JIT execution, ABI compatibility test, QEMU run, or CI result is claimed by this checkpoint.
- **Baseline CI finding (addressed):** at the captured baseline, neither `.github/workflows/dotests.yml` nor the Makefile invoked the pinned JIT/raw-function tests. They are now wired into both paths by checkpoint 8.10; actual execution remains pending.


### 8.6 Implementation Checkpoint 1 — Size-Safe Compiler API v3 (2027-01-01)

- **Commit:** `fe023aaee7e447910232bd66d9d25bbae0d30202` (pushed to `devel5`).
- **Files:** `src/support/common.h`, `src/front/include_expand.cpp`, `src/api/library.cpp`, `include/lzcc/compile.h`, `include/lzcc/compile.hpp`, and `docs/library-api.md`.
- **Implemented:** in-memory source storage and source-reader dispatch; source marked uncacheable; v3 request carries the old v2 request as `base` plus `source_text`, `source_name`, and `emit_function`; v2 entry point and structure layout remain unchanged; C++ wrapper constructs and calls the v3 request and checks the v3 ABI version.
- **Compatibility intent:** `lzcc_compile()` continues to read only `lzcc_compile_request` v2. New clients use `lzcc_compile_v3()` after checking `lzcc_compile_v3_abi_version()`. This is a deliberate safer variation from upstream PR #58.
- **Static review performed:** confirmed the existing v2 declaration is not enlarged; v3 has a distinct type and exported version/compile entry points; the API call passes bounded `StringView` values synchronously and clears the global memory-source views after the call; in-memory source is excluded from caching. The `compile.hpp` wrapper uses the explicit v3 ABI version function before invoking the v3 symbol.
- **Not yet verified:** no compiler build, C/C++ ABI binary compatibility test, in-memory include test, raw function generation test, or runtime execution has been run. Next step is x86-64 raw function backend implementation, then JIT/native module work and CI wiring.


### 8.7 Implementation Checkpoint 2 — x86-64 Raw Function Emission (2027-01-01)

- **Commit:** `5c7d59d49cd02bd3b407028f50f9b16ce5db6cc1` (pushed to `devel5`).
- **Files:** `src/arch/x64/codegen.cpp`, `docs/command-line.md`.
- **Implemented from the original-author feature delta:** bypass whole-image setup for `--emit-function`; extract exactly one non-runtime function's machine code; append and align its constant-pool entries; patch supported RIP-relative constant-pool references; reject ambiguous/missing functions, call/assembly relocations, non-pool or non-absolute data relocations, and invalid/out-of-range pool fixups.
- **Preserved existing AArch64 behavior:** `devel5` already had the AArch64 raw-function selection path, which accepts only the relocation-free subset. Documentation now distinguishes x86-64 constant-pool support from the stricter AArch64 restriction.
- **Static review performed:** compared the patch against original-author commit `3b35cfd`; checked `SymReloc` members (`pool`, `rel`, `index`, `addend`), `PoolReq` kinds, `FuncCode` code/pool/call vectors, and existing `write_output_file` API on `devel5`. The branch already handled `--emit-function` command-line parsing and AArch64 function output.
- **Not yet verified:** no x86-64 binary build/run, executable mapping test, relocation rejection test, or `tests/jit/check.sh` run yet. The code follows the original-author implementation, but dynamic validation remains mandatory.


### 8.8 Implementation Checkpoint 3 — AArch64 Native Object Support and Cross-Arch Driver Alignment (2027-01-01)

- **Commit:** `d079e4c6db6ce7859cd5e6fcf2c00c29c186a945` (pushed to `devel5`).
- **Files:** `src/targets.h`, `src/os/linux/native.h`, `src/os/linux/elf.cpp`, `src/driver/main.cpp`, `src/ir/lower.cpp`, `src/arch/a64/codegen.cpp`.
- **Ported from original-author commit `3b35cfd`:**
  - Added `target_native_object` for x86-64/AArch64 Linux.
  - Extended the Linux ELF writer gate to both architectures.
  - Added AArch64 ELF relocation types and mappings for call/jump26, ADRP, low-12 address operations, and explicit TLS rejection; ELF machine is selected from `arch_info.elf_machine`.
  - Kept x86-64-only function-pointer trampoline slots behind an x86-64 build guard.
  - Updated driver availability checks for native/runtime/external/module objects, enabled x86-64 `--emit-function` parsing/help alongside AArch64, and aligned root selection to retain normal non-constexpr functions while excluding constexpr builtins.
  - Adapted the undefined-variable diagnostic guard so unresolved variables are deferred to the linker for native-object output on supported targets.
  - Updated AArch64 backend setup so PIC/native-object builds enable PIE and module/runtime-object builds do not emit an executable entry sequence.
- **Static review:** all original-author native-object hunks applied cleanly except `src/ir/lower.cpp`, whose newer/different code shape required a one-line semantically equivalent adaptation. The AArch64 codegen change was applied against the current branch's additional `data_span`/branch-range initialization. No full build or AArch64 linker/QEMU test has yet run.
- **Next:** add the JIT module loader with its API adapted to the new size-safe v3 request, then connect and execute x86-64 JIT and AArch64 module tests.

### 8.9 Implementation Checkpoint 4 — Native JIT Loader and C++ RAII API (2027-01-01)

- **Commit:** `403b1711eef3cedc80aa8ce444f60ce3d6e37b33` (pushed to `devel5`).
- **Files:** `src/api/jit.cpp`, `src/unity.cpp`, `include/lzcc/compile.h`, `include/lzcc/compile.hpp`, `docs/library-api.md`.
- **Implemented:** ported the original-author ELF JIT loader for x86-64/AArch64 Linux; adapted `lzcc_jit_compile()` to accept the size-safe v3 request; JIT subcompilation now calls `lzcc_compile_v3()`, forces module-object/PIC/captured-output mode, and preserves optional in-memory source; rejects conflicting compile-only/preprocess/assembly/raw-function modes; exposed lookup/destroy; added C++ `JitImage` RAII and `jit_compile()`.
- **ABI policy:** JIT consumes the distinct v3 request and never reads beyond the frozen v2 structure. Existing v2 `lzcc_compile()` callers remain unaffected.
- **Static review:** the imported loader has architecture-specific ELF parsing/relocation branches and explicit TLS relocation rejection; destruction removes image-owned `atexit` entries before unmapping. No dynamic module load/lookup/call/destroy test has yet run.
- **Known lifecycle limitation from upstream implementation:** module `.fini_array` callbacks are not executed on `lzcc_jit_destroy()`. The API documentation calls this out; callers must ensure no thread is executing the image at destruction.
- **Next:** add an x86-64 Linux smoke test for native JIT image compile/lookup/call/destroy and wire the existing raw-function expression test into `dotests.yml` and the Makefile.

### 8.10 Implementation Checkpoint 5 — JIT Regression and CI Wiring (2027-01-01)

- **Commit:** `ad21ff5771eb776903914ff12693b486f0c19bf4` (pushed to `devel5`; Makefile/workflow follow-up corrections are recorded in §8.11).
- **Files:** `tools/jit-api-smoke.cpp`, `tools/jit-api-check.sh`, `.github/workflows/dotests.yml`, `Makefile`, and `include/lzcc/compile.hpp` (explicit `<utility>` include).
- **Tests wired:** existing pinned `tests/jit/check.sh` exercises generated in-memory source plus x86-64 raw-function emission; the new native-module smoke test builds `liblzcc.so`, calls `lzcc_jit_compile()`, looks up an exported function, invokes it, and destroys the image. One aggregate suite case is added to the test pass floor (414 → 415).
- **Architecture:** the existing raw-function shell test is x86-64-only. The native-module check recognizes x86-64/AArch64 Linux; AArch64 execution is not exercised by the current x86-64 GitHub runner and needs a dedicated arm64 runner/QEMU environment.
- **Not yet verified:** no CI workflow has run after these changes. The test scripts and workflow wiring are committed for the next manual `workflow_dispatch`; no pass is claimed by this log entry.


### 8.11 Test-Infrastructure Corrections and Static Recheck (2027-01-01)

- **Commits:** `dd28dda331cd4a505b9c2ef97a7c9ee6a9b1bd35` restored the Makefile from its clean pre-JIT revision and reapplied the test hooks, and `2fa4b594b89a58c68a4090859d9f5d2136c1dfa1` removed shell-variable escaping from the newly inserted recipe by using make-expanded compiler paths and status files for daemon/JIT outcomes.
- The same first follow-up corrected the JIT preflight continuation lines in `.github/workflows/dotests.yml` to single shell continuation characters.
- **Static checks:** the current Makefile has one default-goal/header block, the JIT runner calls both `tests/jit/check.sh` and `tools/jit-api-check.sh`, and the workflow contains the matching test step, outcome accounting, and summary entry. The CI preflight checks the new script/source paths.
- **Small robustness adjustment:** in-memory source reading now avoids calling `String::append` with an empty view; the native JIT smoke test explicitly includes `<cstddef>`.
- **Not verified:** no local Makefile parse, build, shell-script execution, workflow run, ABI binary-compatibility check, x86-64 JIT execution, or AArch64/QEMU test has been performed. These commits address static issues found during review; they are not validation results.


### 8.12 Final Static Review Checkpoint (2027-01-01)

- **Commit:** `393adad9139aeb0f36b43abe7408a4e8d8334a11` (source hardening and this log reconciliation pushed to `devel5`).
- In-memory source reader now appends non-empty header/source views only; `tools/jit-api-smoke.cpp` includes `<cstddef>` explicitly.
- The phase log now records the actual commits for native-object support, JIT loader, JIT test wiring, Makefile/workflow corrections, and the final source-reader adjustment. Historical statements describing the baseline as missing JIT CI hooks are explicitly marked as baseline findings.
- **Remote static recheck:** `devel5` contains the complete expected test hooks in `Makefile` and `.github/workflows/dotests.yml`; the Makefile was reconstructed from the clean pre-JIT revision before the additions, and the follow-up uses make-expanded compiler paths/status files rather than new shell variables. The workflow preflight uses one continuation backslash per continued line.
- **CI status:** no push-triggered workflow run or commit status was returned for this checkpoint. The test workflow remains available for manual dispatch; no CI success is claimed.
- **Validation still required:** build/self-host, the full `make tests` suite, workflow dispatch, v2 ABI binary compatibility, v3 in-memory source compile, x86-64 JIT module compile/lookup/call/destroy, and native-object/JIT execution on AArch64 Linux.


### 8.13 Bootstrap Blocker — Duplicate Namespace Close (2027-01-01)

- **Reported failure:** stage 1 fails in `src/api/library.cpp:299` with `expected declaration before '}' token`.
- **Root cause:** the anonymous namespace was already closed at line 203. The hand-rewritten `compile_request_impl` tail accidentally retained a second `}` / `// namespace` at line 299.
- **Fix commit:** `04656ad9fc963153a6d38db2dcb84c3a5eadcfca` removes only the duplicate closer. A fresh remote fetch confirms exactly one anonymous-namespace close remains, at line 203, and the v3 ABI exports follow at file scope.
- **Missing-file check:** `src/api/jit.cpp` is already present on `devel5` (blob `b4c2dd2bacb3a6ef9797a60261f0ca9fc913d368`) and `src/unity.cpp` includes it. It was imported in checkpoint 8.9; no duplicate or replacement file was added for this correction.
- **Validation state:** the supplied stage-1 compiler error is addressed at source level. No new workflow run or commit status was returned for fix commit `04656ad`; the build has not yet been rerun, so further compiler diagnostics remain unknown.
- **Process correction:** the maintainer's sequencing criticism is accepted. JIT/native-object feature implementation is now frozen. Complete the remaining original-author branch alignment audit before adding more features; until then, only build-blocker fixes and audit documentation are in scope.

### 8.14 Selective Correctness Backports and Alignment Inventory (2027-01-02)

- **Build/test harness correction commit:** `a255e2b8890f4de2f51d3bcd135b13ab4e167048`.
  - `src/rt/runtime/posix.c`: removed the second `case 75` from the local `sysconf()` implementation. The duplicate architecture-specific case was absent in both `lzcc` and upstream `master`; the existing `case 75: return PTHREAD_STACK_MIN;` is retained.
  - `src/api/jit.cpp`: simplified the relocation-width expression so the duplicated 4-byte branches no longer trigger `-Wduplicated-branches`.
  - `Makefile` and `.github/workflows/dotests.yml`: corrected the runner path from the parent-relative `tests/jit/check.sh` to `tests/tests/jit/check.sh`. The pinned `tests` submodule contains `tests/jit/check.sh`, so the parent checkout path includes both `tests/` components.
- **Selective original-author correctness backport:** commit `8c967e697a2a2f419461e578f0482ced370d7755`, based on original-author commit `86f21bdf9b` (“Fix parallel lowering arena double free”).
  - `src/ir/lower.cpp`: the losing parallel-lowering path now calls `arena().destroy(irf)`; the previous `std::destroy_at(irf)` ran the destructor but did not release the arena allocation. The `Arena::destroy` API exists in this branch.
  - `src/front/preprocess.cpp`: worker string copying is bounded at the captured `strings_at` limit, matching the resized destination vector; the `lines_from`/`strings_at` snapshot is now taken after work ordering is calculated.
  - These are targeted correctness changes, not additional functionality.
- **Branch relation snapshot (GitHub compare/tree data):**
  - Common base: `b4d0130073301882fcef1bbd54048f210fa94761`.
  - At comparison commit `3144813839cbd1e2861ec4f54dbc002ba00002fc`, `devel5` was 368 commits ahead of the base and `lzcc` was 81 commits ahead. The branches are diverged, not a linear fast-forward.
  - Current recursive-tree comparison: 207 paths exist only on `devel5`, none exist only on `lzcc`, and 83 shared paths have different blobs. The 207 devel5-only paths are mostly the `ts/` distribution (189 paths) plus the branch's build/test workflows, Makefile, checksums, docs/logs, and JIT smoke-test support. Preserve these additions.
  - Of the 83 differing paths, 7 devel5 blobs match `master`, 3 lzcc blobs match `master`, and 73 match neither. This is a content-hash inventory only; it does not determine which implementation is semantically better.
- **Original-branch improvements already confirmed in devel5 during spot checks:**
  - `src/rt/runtime/malloc.c` is byte-identical between branches, including the pending-buffer cross-thread free batching.
  - `src/driver/daemon.cpp`, `src/plugin/plugin.h`, `src/plugin/view.cpp`, and `src/rt/prelude/meta.hpp` are byte-identical.
  - The x86-64 PIC switch clobber and stack-only argument-register accounting fixes are present in `src/arch/x64/codegen.cpp`.
  - The SoftFail exception-based parser path and C-ABI callback-struct rewriting are present in both branches (the containing files still have other differences).
  - `src/arch/wasm/codegen.cpp` is identical between branches; `src/ir/vectorize.cpp` on devel5 matches `master`.
  - `src/os/linux/native.h` differs only in redundant `u8(...)` casts around `ELF64_ST_INFO` initializers; the native function-symbol lookup/relocation structure is otherwise shared in this file.
- **Alignment plan — selective, behavior-led sync (no wholesale merge):**
  1. Finish the correctness review of the 83 differing shared paths; maintain a per-change disposition: **retain devel5**, **port lzcc**, **reconcile**, or **do not port**, with the reason and affected behavior recorded.
  2. Prioritize memory/concurrency and runtime correctness (`src/ir`, `src/front/preprocess.cpp`, `src/rt`, allocator/thread paths); verify whether additional fixes from the original external-correctness-suite work (`aa3ac70b48`) are present or need selective backport.
  3. Audit ABI/API and driver boundaries (`include/lzcc/*`, `src/api/*`, `src/driver/*`), preserving the devel5 size-safe additive v3 API and unchanged v2 contract rather than copying any incompatible request-structure changes.
  4. Audit backend and target correctness (`src/arch/*`, `src/backend/*`, `src/os/*`, `src/ir/*`), then runtime/platform and plugin behavior; retain improvements already shared and port only changes whose dependencies and behavior are understood.
  5. Reconcile release workflow, packaging, licenses, and documentation separately. Keep the devel5 TypeScript distribution and project-specific build/test infrastructure.
  6. Only after the source-alignment inventory is complete, perform a clean stage-1 bootstrap build, then the no-cache test suite and architecture-specific runtime/JIT checks. Do not treat test-wiring changes as evidence of test readiness.
- **Validation state:** the source fixes above are confirmed by fresh branch fetches. GitHub returned no workflow runs and no commit statuses for commits `a255e2b` and `8c967e6`; no local build, stage-1 rerun, or test suite has been executed. The static-link `dlopen` warning remains a separate warning and was not addressed. No build/test success is claimed.
- **Work sequencing:** further feature development and JIT test expansion remain frozen while the alignment review is completed. Build-blocker fixes, selective proven correctness backports, and audit-log updates remain in scope.

### 8.15 Selective Frontend / Function-Pointer Alignment Backports (2027-01-02)

- **Test evidence supplied by the maintainer:** the no-cache suite reported 420/467 passed (the current expected threshold was 415/467). The actionable diagnostics included:
  - using_declaration_beside_unnamed_namespace.cpp: imported overloads from an unnamed namespace were not retained in the overload set.
  - issues/10a.cpp: std::is_base_of rejected an incomplete base type while eagerly completing template arguments.
  - system_libraries.cpp: generated function-pointer wrappers for dynamic-library symbols were declared but not defined.
  - pointers_and_threads.cpp: the bridge start entry was not present in the generated module. The standalone Makefile mkembed signature error and the incomplete JIT suite are intentionally deferred, as requested.
- **Frontend correctness commit:** 5a59182417b952236684b12c5a9f24e7cd3ad12d (pushed to devel5).
  - src/front/sema_overload.cpp: overload-set construction now considers functions in the namespace of the using-declaration when the target namespace is distinct from the current namespace and the introduced namespace.
  - src/front/sema_templates.cpp: runtime-template argument completion skips the first argument of is_base_of / is_base_of_v, whose base type is permitted to be incomplete.
  - These changes target the two directly reproduced test diagnostics; no test execution after the commit is claimed.
- **Foreign function-pointer interop alignment commit:** cf38ecd8e5eb9f941361eb8c2398faf789c9c521 (pushed to devel5).
  - src/front/parser_impl.h and src/front/sema_funcptr.cpp: added the original branch's library-aware function-pointer handling, cached typed foreign-call helpers, variadic function-pointer dispatch, callback-address conversion for function-pointer arguments passed to loaded libraries, and typed-wrapper argument/result adaptation.
  - Existing devel5 raw-function-pointer and callback/JIT paths were retained rather than replacing the complete frontend file with the original branch version.
  - This is a source-level selective port, not a claim that -fdlopen/glibc interoperability is now complete. It requires compiler build and runtime validation before it can be considered accepted.
- **glibc bridge diagnostic remains open:** fresh comparison confirms src/rt/runtime/glibc_bridge.c, the Linux runtime order entry, the parser's __ftl_glibc_bridge_start root registration, and early code_flags() activation are present on devel5. The current evidence therefore does not support a missing-source or late-option explanation. The code generator still reports the entry missing in the user's test run; the cause remains unresolved and no fallback was added to suppress the diagnostic.
- **Alignment progress:** the above are targeted backports identified from the latest test output, not completion of the full 83-path behavioral audit described in §8.14. Continue the branch comparison across frontend, ABI/API, driver, runtime, backend and target paths. Keep JIT expansion and the broad build/test campaign deferred until that alignment pass is complete.
- **Validation state:** only remote source/tree inspection and Git object/ref checks have been performed in this environment. No local compiler build, Makefile run, post-change test-suite execution, JIT run or GitHub Actions success is claimed. The latest user-provided test report predates commits 5a59182 and cf38ecd; their effect must be measured by a fresh run after the alignment phase.


### 8.15 Stage-1 Build Blocker — Stale Callback Conversion Name (2027-01-02)

- **Reported compiler error:** `src/front/sema_funcptr.cpp:1626: callback_address was not declared`.
- **Root cause:** the `fp_raw_call()` path retained the older `lzcc` helper name `callback_address()`, but the `devel5` callback bridge uses the newer raw-address conversion path. The branch has `fp_to_raw_arg(Expr*, Type*, SrcLoc)`, backed by `fp_to_raw_helper()` and `raw_callback_thunk()`; there is no `callback_address()` declaration or implementation in this branch.
- **Fix:** replace the stale call with `fp_to_raw_arg(a, t, loc)`, passing the unqualified function-pointer parameter type already checked by the call-site condition. This reuses the existing devel5 native callback bridge rather than importing the older `Callbacks`/converter maps and duplicating the newer mechanism.
- **Scope:** one source-line correction in `src/front/sema_funcptr.cpp`; no new feature or API added.
- **Validation:** static source checks confirm exactly one stale reference existed, the replacement helper is defined in the same translation unit, and its declaration is present in `parser_impl.h`. The stage-1 compiler has not yet been rerun; subsequent diagnostics remain unknown.

### 8.16 JIT Integration — Implemented, Not Yet Validated (2027-01-02)

- **Current state:** the JIT implementation and test wiring exist on `devel5`; the integration is not complete until the build and runtime checks pass. Relevant pieces are `src/api/jit.cpp`, the additive v3 compile API, `JitImage` C++ wrapper, raw-function emission, `tests/jit/check.sh`, and `tools/jit-api-check.sh`.
- **Latest test report:** the JIT suite outcome was `skipped`, as were the language, driver, compatibility, C++ object, dlopen, and daemon suites. This is not a JIT-specific test failure. In `.github/workflows/dotests.yml`, all these test steps require either a successful external bootstrap compiler selection or `compiler-build.outputs.asset_build_outcome == 'success'`. Stage 1 failed, so stage 2/3 and the asset build were skipped, and all test suites were gated off. The reported `0/0` means no test cases ran; it provides no pass/fail evidence for JIT.
- **Required validation after restoring the compiler build:**
  1. Complete stage 1/2/3 and produce the x86-64 test compiler.
  2. Run the pinned `tests/jit/check.sh` expression/raw-function test (x86-64 Linux only); it builds `liblzcc.so`, exercises the in-memory compile API and `emit_function`, then runs the expression evaluator.
  3. Run `tools/jit-api-check.sh`; verify v3 ABI version, native module compilation, export lookup, function call, and image destruction through the C API.
  4. Verify v2 ABI compatibility and v3 source/output/diagnostic callbacks independently; the existing smoke test currently focuses on v3 and one exported function.
  5. Add/run an AArch64 Linux validation job. The JIT API smoke script supports AArch64, but the current workflow runner and the pinned raw-function test are x86-64-only.
- **Known loader scope/limitations to retain in the checklist:** non-empty TLS sections/relocations are rejected; module `.fini_array` callbacks are not executed by `lzcc_jit_destroy()`; destruction requires the caller to ensure no thread is still executing image code. Review external-symbol resolution, GOT/PLT trampolines, relocation bounds/range handling, init-array execution, and cleanup/error paths under actual runtime tests.
- **Next action:** first resolve and record the actual Stage-1 compiler diagnostic from the retained build log. Do not treat the current skipped JIT result as a JIT regression, and do not mark JIT integration complete until the x86-64 tests and the available AArch64/API checks have executed successfully.
- **Validation state:** workflow gating, runner scope, JIT API smoke coverage, and the loader's TLS/fini limitations were checked from the current source and pinned test submodule. No JIT test was executed in the reported run; no new runtime/build success is claimed.


### 8.17 Full Compiler/Test Run — Compiler Green, Integration Suites Still Red (2027-01-02)

- **Latest maintainer-provided result:** stage 1/2/3 = `ok / ok / ok`; compiler build and release asset build = success; preflight, driver, and daemon = success; aggregate tests = `422/467` (threshold `415/467`). Despite exceeding the aggregate threshold, the workflow correctly fails because several required integration suites failed.
- **Failed suites and first diagnostics:**
  - **Language/issue/multi-file/reject:** `issues/10a.cpp` fails its `static_assert` at both `-O0` and `-O3`; `issues/17c.cpp` exits 1 at both optimization levels; `issues/25b.cpp` reports `ux` does not name a type. The `grep: write error: Broken pipe` is diagnostic-pipeline noise, not established as a compiler defect.
  - **C ABI/compatibility:** supported case `c_api_lib` fails.
  - **C++ object:** FTLC reports no definition of `main`; determine whether this is a test invocation/link-mode issue or object emission/linking regression.
  - **glibc dlopen:** missing `__ftl_glibc_bridge_start` entry for `pointers_and_threads.cpp`; `system_libraries.cpp` also reports undefined generated `__ftl_by_address.__ftl_fnptr_call<...>` wrappers.
  - **JIT raw-function/native-module:** suite outcome is failure. The supplied summary contains no JIT-specific diagnostic lines, so the failing subtest and cause remain unknown; inspect the retained `artifacts/logs/jit.log` before changing loader code.
- **Interpretation:** unlike the earlier run recorded in §8.16, this run reached the test suites: compiler stages and asset build succeeded, so the JIT outcome is now actionable and must not be described as skipped. JIT integration remains incomplete and requires its own failure log and end-to-end checks. The aggregate count exceeds its threshold but does not override the failed mandatory integration suites.
- **Work plan (keep tracks separate):**
  1. **JIT:** inspect the retained JIT log; identify the first failing compile/load/lookup/call/destroy step; fix only the demonstrated cause; rerun raw-function and native-module tests. Then verify C API v3 and v2 compatibility, and AArch64 Linux coverage.
  2. **C ABI / dlopen:** investigate `c_api_lib`, bridge-start root registration/emission, and generated `__ftl_by_address` wrapper definitions as one interop track, without assuming the previous source-presence checks prove runtime correctness.
  3. **C++ object:** inspect the exact compile/link command and expected entry-point semantics before changing object emission.
  4. **Language tests:** isolate the three named cases and compare expected diagnostics/behavior with the pinned test revision; do not infer that the static-assert failure is an implementation regression without reading the case and runner.
- **Validation state:** stage 1/2/3 and release asset build success are reported by the maintainer's workflow output. The suite failures above are also maintainer-reported. No local reproduction or post-failure fix has been performed in this checkpoint. The JIT-specific log contents were not included in the supplied excerpt and remain required for diagnosis.
- **Sequencing:** continue the selective alignment audit, but prioritize the concrete failing integration boundaries now that a full compiler build is green. No new JIT feature scope is authorized; focus on completing and validating the existing JIT integration.


### 8.18 JIT Shared-Library Build ICE — Exact Reproduction Boundary (2027-01-02)

- **Workflow:** [dotests run 53221818046](https://github.com/robang74/ftlc/actions/runs/53221818046), source HEAD `9379fabd4c5e5d6d7bf39fcd141e6bcac85ec943`; diagnostic artifact `lzcc-0.5.10-9379fab-x86_64-linux-diagnostics`.
- **Actual JIT diagnostic:** `jit: FAIL could not build liblzcc.so`; `ftlc: internal compiler error (signal 11) while compiling src/unity.cpp`. The JIT expression test does not reach host compilation, library loading, in-memory compilation, raw-function emission, lookup, or execution.
- **Exact failing command** from the pinned `tests/jit/check.sh`:
  ```sh
  FTLC_JOBS=4 lzcc --allow-cross-tu-virtual -std=c++23 -O2 \
    -fPIC -shared -DLZCC_LIBRARY -Isrc -Ibuild/gen \
    src/unity.cpp -o "$out/liblzcc.so"
  ```
  Here `lzcc` is a symlink to the tested compiler, and `FTLC_NOCACHE=1` is set. The test script redirects compiler output to a temporary `build-lib.log`, prints its final 40 lines on failure, and deletes that temporary directory on exit. The retained artifact therefore has no compiler backtrace or finer-grained failing pass.
- **Important cross-check:** the same workflow reports signal-11 ICEs in other integration cases: `c_api_lib.c` in the C ABI suite and `one.cpp` in the C++ object suite. These are separate inputs and test paths. This makes a shared compiler failure mode more plausible than a defect specific to the JIT loader, but the common root cause is not yet established.
- **Execution order:** the workflow JIT step runs `tests/tests/jit/check.sh` before `tools/jit-api-check.sh` under `set -e`; the first failure aborts the step, so the native-module API smoke check was not reached. Both scripts independently attempt to build the same `src/unity.cpp` shared library with the same core flags and `FTLC_JOBS=4`.
- **Interpretation:** classify this as a compiler ICE in the `-fPIC -shared -DLZCC_LIBRARY` compilation path (with cross-TU virtuals enabled and four jobs), not as a JIT runtime failure. The passing stage 1/2/3 executable builds do not cover this combination: they build `src/unity.cpp` as a static executable, with different optimization/driver flags.
- **Next diagnostic step:** reproduce the shared-library command with `FTLC_JOBS=1` and `FTLC_JOBS=4`, retaining the temporary build log and any core/backtrace; then vary one axis at a time (`-fPIC`, `-shared`, `-DLZCC_LIBRARY`, `--allow-cross-tu-virtual`, `-O2`). Do not change JIT loader/API code until the compiler crash is localized.
- **Validation state:** the release metadata, pinned test script, workflow job log, and diagnostic artifact were inspected. No local reproduction, stack trace, root cause, or implementation fix is available yet. The earlier §8.17 statement that the JIT-specific diagnostic was still missing is superseded by this checkpoint.


### 8.19 Devel4 Native-Import Bootstrap Failure — Attribution Correction (2027-01-02)

- **Initial reproduction supplied by the maintainer:** a clean `make clean tests CXX=lzcc` on `devel5`, using the prebuilt `lzcc` 0.5.10 compiler from `devel4`, stops while compiling `src/tools/mkembed.cpp` with a native-import signature diagnostic naming `__ftl_libc_exit`.
- **Maintainer's real-hardware clarification:** compiling the source with the original `ftlc` succeeds; the subsequent self-hosting attempt with the `lzcc` binary from `devel4` fails on a native import named `__ftlc__...`. The maintainer attributes this failure to the `devel4` compiler/bootstrap path, not to a regression introduced by `devel5`.
- **Attribution correction:** the C-runtime linkage explanation and targeted `extern "C"` / `runtime_c_abi_symbol()` change described during the initial investigation were a source-level hypothesis, not a demonstrated root cause for the prebuilt `devel4` executable. A source change in `devel5` cannot alter the compiled-in compiler/runtime behavior of that already-built binary. There is no controlled comparison yet proving that the change resolves the hardware failure.
- **Code state:** the targeted source change remains in the branch for now; this log no longer treats it as a confirmed fix for the reported bootstrap failure. Do not broaden the `__ftlc__*` import whitelist or weaken native-import signature checks based on this error alone.
- **Validation state:** the real-hardware behavior is maintainer-reported. The GitHub run discussed in §8.21 selected an external compiler and did not execute the failing self-hosting path. No root cause for the `devel4` binary failure is established here.

### 8.20 Stable External Bootstrap and Empty Runtime-Memo Input (2027-01-02)

- **Maintainer's alternate bootstrap result:** the original FTLC compiler successfully built `build/stage1`; the local build then failed in the runtime-memo recipe because `src/tools/train/*.c` and `*.cpp` expanded to an empty file list. The reported shell fragment became `(( > 0 ))`, producing a syntax error before the memo generator ran.
- **Makefile fix:** removed the non-empty-array assertion from `Makefile`. With Bash `nullglob`, an empty `sources` array is valid: the `for` loop performs zero iterations and `mkembed --rtmemo` still emits a valid empty memo image. The Makefile's `TRAIN_SOURCES` prerequisite may also be empty without preventing the stamp target from running.
- **CI consistency:** removed the equivalent non-empty-array assertion from `.github/actions/build-compiler/action.yml`; its Bash loop likewise safely handles zero training sources. This avoids preserving a second empty-list failure in the shared build action.
- **Bootstrap asset selection:** removed the filename allowlist from `.github/workflows/dotests.yml`. The asset basename is retained only as metadata. Acceptance is determined by the downloaded file: it must be a readable x86-64 ELF executable and must successfully return non-empty `--version` output. This accepts names such as `ftlc-x64-linux` without weakening architecture or executable checks.
- **Previous §8.19 qualification:** the source-side C-linkage change remains in the branch, but the reported failure from a prebuilt `devel4` compiler does not establish that change as the cause or fix; a prebuilt compiler uses its own compiled-in runtime/compiler state. The stable-original-compiler bootstrap is the cleaner way to get a new `devel5` build for comparative testing.
- **Validation:** source inspection confirms the three guards/filename restrictions are removed and the ELF-machine plus `--version` checks remain. No full Makefile run, GitHub Actions run, or new stage build has been executed in this environment; the maintainer's reported original-compiler stage-1 build is the only build evidence in this checkpoint.

### 8.21 External Compiler Baseline Run — No devel5 Compiler Artifact (2027-01-02)

- **Workflow:** [dotests run 53227521116](https://github.com/robang74/ftlc/actions/runs/53227521116), source HEAD `b43c5aa8a6f4c7e1c52ac1fbaadccfd3f40a23b3`; prerelease [tests-v0.5.10-b43c5aa](https://github.com/robang74/ftlc/releases/tag/tests-v0.5.10-b43c5aa).
- **Selected compiler:** the run downloaded `https://github.com/rysana-os/ftlc/releases/download/0.6.2/ftlc-x64-linux`. The workflow set this exact file as `TEST_COMPILER`, then ran the test suites with it. Compiler build, FTLC personality preparation, seed save, and source self-build stages were skipped.
- **Test result:** 321/467 passed against the 415/467 threshold. The suite steps ran, but the result is a baseline for the downloaded upstream compiler, not a validation result for the `devel5` source or its produced `lzcc` executable.
- **Packaging defect found:** the assembler copied the downloaded upstream `ftlc` bytes to `artifacts/packages/lzcc-0.5.10-b43c5aa-x86_64-linux`, marked `compiler_ready=true`, and allowed that file to be published as the `devel5` LZCC asset. The release filename and package identity were therefore misleading; the attached binary was not built from this source HEAD. The job log contains no `__ftlc__...` import error because it never attempted the self-hosting build.
- **Workflow correction:** external bootstrap selections are now test-only. They can still exercise the pinned tests, but are no longer copied or published under an LZCC package name. Release publication is gated on a compiler artifact actually built from the current source; the diagnostic log archive is included in the Actions artifact.
- **Relationship to the hardware report:** as clarified by the maintainer, original `ftlc` builds the source successfully, while the subsequent self-build using the prebuilt `devel4` `lzcc` fails on a native import named `__ftlc__...`. That is a `devel4` bootstrap/compiler issue and is not evidence of a `devel5` source regression.
- **Validation:** the release metadata, full workflow job step outcomes, and job log were inspected. The workflow correction is source-reviewed only; this commit does not claim a new self-hosting build or passing test run. The existing prerelease asset was not deleted by this change and should be treated as mislabeled external-bootstrap bytes, not a `devel5` compiler release.


### 8.22 Function-Address Constants — Missing Original-Branch Frontend Fix (2027-01-02)

- **Failing no-cache run:** [dotests run 53232488433](https://github.com/robang74/ftlc/actions/runs/53232488433), tested source HEAD `b68a928fea0dc5cfec46d1902ebf7650b456348c`, with build-cache restoration disabled. Stage 1/2/3 and release-asset build completed. The retained JIT log reports a signal-11 ICE while building `liblzcc.so` from `src/unity.cpp` with `--allow-cross-tu-virtual -std=c++23 -O2 -fPIC -shared -DLZCC_LIBRARY` and `FTLC_JOBS=4`. Other failures in the same run include the C-ABI `c_api_lib.c` ICE, the C++ object `one.cpp` ICE, glibc bridge-start omissions, and undefined `__ftl_by_address` wrappers for `__ftl_ld`/`__ftl_ldiv`.
- **JIT log qualification:** the Actions job's composite step wrapper itself reports success because it records suite outcomes and returns to the summary step; the authoritative `artifacts/logs/jit.log` says `jit: FAIL could not build liblzcc.so` followed by the signal-11 compiler ICE. The JIT host/API runtime phase was not reached.
- **Missing original-author change found:** commit `3b35cfd21b` (“Explicit JIT api in liblzcc & C++ interop fixes”, branch `lzcc`) adds a distinction between an integer-folded variable reference and an integer-encoded function-address constant:
  - `Expr::is_fn_addr()` recognizes the function-address encoding (`ExprKind::Int`, `bit_offset == 0x80`, non-null `fn`).
  - `Expr::folded_var()` returns the folded `Var*` only when the expression is not a function address.
  - `Parser::folded_var()` and the decltype qualifier lookup use this classifier instead of treating every `ExprKind::Int` with a `var` field as a variable.
- **Selective port:** applied the exact three-part frontend correction to `src/front/ast.h`, `src/front/parse_decls.cpp`, and `src/front/parser_impl.h`. This is a confirmed omitted change in the branch comparison and is directly relevant to function-address constants/function-pointer interop. It is not a broad merge of the `3b35cfd` commit.
- **Other JIT/native fixes checked:** the `__ftl_native_no_fn` fallback stub from `34f2ee5` is already present in devel5's `src/ir/jit_names.cpp`; the C-ABI register-passing passes are also already present. They were not re-imported.
- **Validation state:** the source changes have been applied and are being pushed with this log entry. No rebuild or JIT rerun has yet occurred; therefore this fixes a demonstrated alignment omission but is not yet a verified resolution of the signal-11 crash or the remaining glibc/C-ABI failures.


### 8.23 GCC 14 No-Cache Integration Run — Compiler Failures Across Independent Suites (2027-01-02)

- **Workflow:** [dotests run 53234847430](https://github.com/robang74/ftlc/actions/runs/53234847430), tested source HEAD `2f4273499bd621ddb1c590ad8a58e49e94d20dcf`. Build-cache restoration was disabled. Bootstrap source was the cached seed/GCC 14 fallback; `TEST_COMPILER=build/ftlc`, so this run tests the compiler built from the current source, not an external stable compiler.
- **Build result:** preflight, compiler stages 1/2/3, compiler asset build, driver and daemon checks succeeded. The overall compiler build completed. The aggregate suite result was **422/467**, seven above the configured 415 pass floor, but the workflow correctly failed because individual required suites are hard gates; the aggregate threshold does not waive them.
- **Failed required suites:** language/issue/multi-file/reject; C ABI/compatibility; C++ object; glibc dlopen; JIT raw-function/native-module. Driver and daemon passed.
- **Language-suite diagnostics:** 38 failures in that suite's own summary. Representative independent failures include:
  - issue 10a: negative static assertion unexpectedly accepted/reported as a static-assert failure;
  - issue 25b: `ux` not recognized as a type;
  - issues 41d, 61b/61c and 9a: missing definition/overload resolution failures;
  - issues 32g/32h: `backtrace` / `backtrace_symbols` undeclared;
  - multi-file cases: duplicate class/member-template definitions, late `Kind` lookup, quoted-input operator mismatch, and missing template definition.
  These are real frontend/multi-TU compatibility failures, not explained by a signal interrupt.
- **C ABI and C++ object:** `c_api_lib.c` and `one.cpp` each terminate in compiler ICE signal 11. The C++ object log also first reports `no definition of 'main'`; inspect the exact object-test invocation and the compiler's mode handling rather than assuming this diagnostic is the root cause of the subsequent ICE.
- **glibc dlopen:** two distinct failure classes are present: missing internal entry `__ftl_glibc_bridge_start` for `pointers_and_threads.cpp` and `system_libraries.cpp`, plus undefined generated wrappers for `__ftl_ld` and `__ftl_ldiv`. These indicate incomplete/incorrect glibc bridge and function-address wrapper generation; they are not evidence of a JIT loader failure.
- **JIT:** the retained `artifacts/logs/jit.log` is only three lines: `jit: FAIL could not build liblzcc.so`, followed by signal-11 ICE while compiling `src/unity.cpp`. The test does not reach host dlopen, in-memory compilation, raw-function extraction, module lookup or invocation. Therefore this run does not test the JIT runtime implementation.
- **Workflow reporting nuance:** individual GitHub Actions step wrappers can be marked successful because they capture suite failures into outcome variables and continue to the aggregate evaluator. The authoritative status is the recorded per-suite outcome and diagnostic log, not the wrapper step's green check mark.
- **Signal-interruption approach:** explicitly abandoned. There is no evidence in this run of an external signal interrupting a healthy compiler build; the compiler reports its own signal-11 internal error on multiple unrelated translation units. Do not add retries, signal masking, signal forwarding, or build-process recovery as a substitute for fixing the compiler defect. Preserve the crash as a failure and obtain a reproducible stack trace/core dump.
- **Interpretation:** this is a broad GCC-14-built compiler regression/integration failure across frontend semantics, multi-TU processing, C ABI, object mode, glibc bridge generation, and the shared-library build used by JIT. The passing bootstrap stages establish that the compiler can build itself through stage 3; they do not establish correctness for these other modes.
- **Next investigation order:** (1) reproduce the three signal-11 ICEs with retained backtraces and compare their common compiler phase; (2) fix the C++ object-mode/main handling and C ABI crash; (3) fix the missing glibc bridge entry and `__ftl_ld`/`__ftl_ldiv` wrappers; (4) triage the language/multi-file regressions against the pinned test source and original-author `lzcc` branch; (5) rerun the JIT test only after `liblzcc.so` compiles. Keep the failing compiler binary and logs from this exact no-cache run as the regression baseline.
- **Validation state:** the diagnostic artifact `lzcc-0.5.10-2f42734-x86_64-linux-diagnostics` (Actions artifact ID `18439593011`) and its nested test-log archive were inspected. No source fix or successful rerun is claimed in this checkpoint.


### 8.24 Backport of Post-devel4 Fixes from the Independent `lzcc` Branch (2027-01-02)

- **Comparison correction:** `devel4` and `lzcc` have substantially diverged histories, so the raw ahead/behind count is not a useful integration measure. Review was done against shared source paths and the concrete post-devel4 commits on `lzcc`, especially `86f21bdf9b5fb70a7cc9398b276ec9576afc7f74` and `3b35cfd21b2708914747adb46e252a425a71e7c8`.
- **Backport 1 — preprocessing arena ownership:** `lzcc` commit `86f21bd` had two `library_mode` guards absent from `devel5`: do not release the per-worker `Worker` object when library mode owns the arena, and do not move `UnitOut` into the arena during teardown-skipping library-mode calls. The other relevant hunks from this commit were already present in `devel5`: bounded string-vector copy and `arena().destroy(irf)` in lowering. Ported the two missing guards in commit `bdf4b4725b858bc78e08b387775f61943ffc34e6`.
- **Backport 2 — folded variable-template references:** `lzcc` commit `3b35cfd` changed `var_template_ref` to use `init->folded_var()` rather than accepting only `ExprKind::Int` with `init->var`. This was absent in both `devel4` and `devel5`; ported in `a32b6cf213d7ebec60a29cff9e151d533e2e96ab`. This is a plausible direct contributor to the language/issue failures and should be checked against the pinned regression cases.
- **Diagnostic artifact qualification:** the run 53234847430 artifact's `host-tools.log` records the resulting `mkembed` and `mkimage` ELF files and hashes, but not the compiler command line used to build them. Therefore the artifact alone does not establish which compiler built `mkembed`, and does not disprove the separately reported `make tests CXX=lzcc` failure at `mkembed.cpp`. The artifact does confirm signal-11 ICEs in `c_api_lib.c`, `one.cpp`, and `src/unity.cpp`; the JIT log stops while building `liblzcc.so`, before exercising the JIT loader.
- **Unresolved symbol report:** the reported `__ftlc__libc_exit` failure while using `CXX=lzcc` to compile `mkembed.cpp` has not yet been reproduced from a retained command/log in this workspace. Neither backport is claimed as a fix for that symbol-resolution error. It needs a minimal exact invocation and full diagnostic, including whether the compiler is invoked as `ftlc` or `lzcc`, its flags, and the final link step.
- **Current source commits:** `bdf4b4725b858bc78e08b387775f61943ffc34e6` (library-mode preprocessing ownership); `a32b6cf213d7ebec60a29cff9e151d533e2e96ab` (folded variable-template reference). Both are pushed to `devel5`.
- **Validation:** source-level comparison and backport only. No local compiler build, Makefile `CXX=lzcc` reproduction, or post-backport CI run has been executed in this checkpoint.


### 8.27 Devel6 Reset, Selective Bugfix Carry-Forward, and JIT-Excluded Test Scope (2027-01-02)

- **Branch baseline:** `devel6` starts from `devel4` (base commit `bd54203090610be4f18cf0beee494b608ddf61e1`) with the revised Makefile/build pipeline. The failed `devel5` integration and its speculative runtime-forwarding/dynamic-loading changes are not carried forward.
- **Run 53243404278 diagnosis:** the uploaded artifact reports `Preflight: failure (ready=0)` and `tests suite: 0/0 passed`. Compiler stages 1/2/3 and the x64 release asset build succeeded, but every test suite was skipped. The exact preflight blockers were the absent pinned-submodule files `tools/jit-api-check.sh` and `tools/jit-api-smoke.cpp`. The Makefile had the same JIT-only prerequisites. This is a build/test integration mismatch, not a compiler test result and not evidence for/against the reported 415-pass run.
- **JIT scope:** JIT is excluded from this validation baseline. Removed the JIT helper files from preflight requirements, removed the JIT test step and its one synthetic aggregate case from `.github/workflows/dotests.yml`, and mirrored that exclusion in the Makefile. The minimum passing floor is reset from 415 to the 414 non-JIT baseline. Metadata explicitly records `jit_suite=excluded`; no JIT test result is implied.
- **Missing source file:** imported `src/api/jit.cpp` from the `lzcc` branch as requested. It is intentionally not added to `src/unity.cpp` and is not compiled or tested in this JIT-excluded branch. The associated JIT declarations in `include/lzcc/compile.h` were not imported, keeping the import to the one missing source file.
- **Bugfixes carried forward from the earlier selective review:**
  1. `src/front/preprocess.cpp`: preserve library-mode arena ownership by guarding both the worker release and retained `UnitOut` allocation with `!library_mode`.
  2. `src/front/ast.h`, `src/front/parse_decls.cpp`, and `src/front/parser_impl.h`: distinguish function-address constants (`bit_offset == 0x80` with `fn`) from folded variable references through `is_fn_addr()` and `folded_var()`.
  3. `src/front/sema_classes.cpp`: use `init->folded_var()` for parenthesized decltype-auto reference recovery.
- **Branch identity:** added the source branch/ref alongside HEAD in Makefile info/test metadata, test workflow identity/manifest/release notes/summary, and release workflow notes/summary. Package names remain keyed by version and commit hash; branch identity is diagnostic metadata.
- **Changesets:** preprocessing `1e0758d723a736f65fda492d9ccaa2df8f75cf38`; Expr classification `b9c0a363c440435bcf52c7e3822ed40262725dee`; decltype qualifier lookup `de78e01a2a7020e50421fc4cc697747c384da469`; parser folded-var classification `aa6a1f65207707d0e1706d800f52a127b3570f47`; var-template reference `7877b759ceeea5c2dab858f92916c0580bb826c6`; missing source import `d6f4088ded91e1b602cea4f20bab9d6ecda1c47f`; Makefile `433598272f000bc603d5eb268021f8571fa2cd00`; test workflow `96933ab656e3f949bf435e9874f32861b2d992b8`.
- **Validation state:** source and workflow changes are pushed, but no local build or new CI run has been executed after these changes. The previous run's preflight failure is the only CI evidence inspected for this branch state. Release workflow and metadata edits are source-reviewed only.


### 8.28 Branch-Ref Fallback Correction and Final devel6 Audit (2027-01-02)

- **Makefile branch detection:** the initial `BRANCH_NAME` fallback used shell parameter expansion inside Make's `$(shell ...)` expression. Replaced that fallback with `printenv GITHUB_HEAD_REF || printenv GITHUB_REF_NAME || printf '%s' detached`, while keeping `git symbolic-ref --short HEAD` as the preferred local branch name. This avoids Make expanding shell `${...}` syntax prematurely. Commit: `07d597def9ceb44867e6c46fed1e3796affb4aaa`.
- **Final branch head:** `07d597def9ceb44867e6c46fed1e3796affb4aaa`.
- **Final source audit:** `src/driver/main.cpp` and `src/driver/lzcc.cpp` remain byte-identical to `devel4`; none of the speculative `devel5` runtime-forwarding or dynamic-loading changes were copied. `src/unity.cpp` continues to include `api/library.cpp` only; the imported `src/api/jit.cpp` remains intentionally unlinked and excluded from tests.
- **JIT/test audit:** no JIT runner/helper/log references remain in the test workflow or Makefile execution/preflight paths; only explicit `jit_suite=excluded` metadata remains. Test threshold is 414. The release workflow exposes the source ref in its job outputs, summary, and new release notes. The test workflow records it in identity, build manifest, release notes, fallback metadata, and summary.
- **Validation state:** final file contents and branch pointers were checked through the GitHub API. No local compiler build, Makefile test run, release build, or post-change GitHub Actions run has been executed. Therefore the next CI result is still required to establish that the revised build/test system passes.


### 8.29 Test-Release Markdown Backticks Were Executed by the Shell (2027-01-02)

- **Successful run:** [dotests run 53244870498](https://github.com/robang74/ftlc/actions/runs/53244870498), source HEAD `cacc64e5c2d3f569bbbf0cf7a118b8aad80bc26b`, published tag `tests-v0.5.10-cacc64e`. The suite completed successfully at `414/466` against the `414` non-JIT baseline.
- **Root cause of blank public release fields:** the identity step correctly exported `VERSION=0.5.10`, `SOURCE_BRANCH=devel6`, `SHORT_SHA`, and `PACKAGE_BASE`; the retained job log and `artifacts/meta/identity.txt` confirm those values. In the unquoted `cat <<EOF` release-notes heredocs, Markdown backticks around shell expansions were interpreted as command substitutions. Thus values were executed as shell commands and their output was empty; this was not a missing cross-step environment variable. The unescaped backticks in the final GitHub step-summary echoes had the same defect.
- **Correction:** escape the Markdown backticks in both release-notes heredocs and the final branch/HEAD summary output. Additionally pass `SOURCE_BRANCH` explicitly from the identity step outputs into the assemble and summary steps rather than relying solely on `GITHUB_ENV` propagation.
- **Makefile helper audit:** the `Makefile` at both the published run's commit and current `devel6` contains no reference to `tools/jit-api-check.sh` or `tools/jit/*`. Its `check-test-submodule` loop requires only the five non-JIT test runners, and the tests recipe runs no JIT check. If a local `make tests` still reports that missing path, it is not coming from the current tracked Makefile contents; verify the checkout/ref and local edits with `git rev-parse HEAD` and `git grep -n 'jit-api-check.sh' -- Makefile`.
- **Validation state:** the release template and summary fixes are source-reviewed and pushed. The successful workflow's archived identity and release-notes files were inspected. No new Actions run has yet exercised the corrected heredoc.


### 8.30 Explicit Branch Output in Summary and Refreshable Release Notes (2027-01-02)

- Added `SOURCE_BRANCH: ${{ steps.identity.outputs.source_branch }}` explicitly to the final job-summary step as well as the assembler step; this removes dependence on implicit job environment propagation for user-facing metadata.
- When `publish_release=true`, the existing release is now updated with the generated `release-notes.md` using `gh release edit --notes-file`, in addition to refreshing assets. This allows an intentional same-version/HEAD rerun to repair a published release description.
- **Commits:** workflow metadata/backtick fix `311bb6505f1de9ff090cfb10d3976fe4a811ddd1`; project log `e95ae8a43bcfc84eca1e12855e0bd6b2e2dc0228`; this follow-up records the explicit summary binding and release-note refresh behavior.
- **Validation:** source inspection only; no new CI run or release publication was executed after these changes.


### 8.31 Literal Architecture Label Escaping (2027-01-02)

- The unquoted release-notes heredocs also contained literal Markdown inline code around `x86_64-linux`; this was another unintended shell command substitution and explains the blank Architecture field. Escaped the backticks in both release-notes templates.
- This completes escaping of every interpolated or literal Markdown-code field in the release-notes heredocs. No new Actions run has yet validated the rendered output.



### 8.32 Deferred glibc Bridge Investigation and Idempotent Test-Release Refresh (2027-01-02)

- **Deferred Ubuntu 24.04 bridge issue:** a Makefile test run reports a problem involving `__ftl_glibc_bridge_entry`. The user reports that the original LZCC 0.5.10 does not reproduce it on Ubuntu 24.04. This is not yet attributed to that symbol alone: the suspected scope is the broader glibc bridge and possibly related internal core code. Investigation is deliberately deferred. Before changing code, identify the complete group of bridge/core files involved and agree on the inspection and modification scope.
- **Test-release overwrite policy:** the test workflow now makes an existing version/HEAD release match the generated asset set: it uploads with `gh release upload --clobber`, removes obsolete assets left by earlier runs, and updates the title/notes even when `publish_release=false`. That setting controls publication of a new draft and does not prevent refreshing an existing release; for an existing release, its draft/public visibility is preserved unless `publish_release=true` explicitly requests publication.
- **Reported release failure:** the run for HEAD `1bfffe3` verified the compiler-package and log-archive checksums, then the release operation returned HTTP 500 from the GitHub release API (`/releases/507238383`). The supplied excerpt does not establish which individual `gh` subcommand received the 500; the workflow now retries transient failures and checks for a release after an ambiguous create failure.
- **GitHub API failure handling:** a release lookup now treats only HTTP 404 / “not found” as absence. Other lookup failures, including transient 5xx responses, are retried and then fail safely rather than falling through to duplicate release creation. Asset uploads and release edits also receive bounded retries. If a release-create request fails ambiguously, the workflow rechecks the tag before deciding whether creation failed.
- **Validation state:** workflow and log source changes are committed; no new Actions run has yet validated release replacement or the Ubuntu 24.04 bridge behaviour. The bridge investigation remains deferred.


### 8.33 Current devel6 Baseline — Direct devel5 Tip Comparison and Alignment Plan (2027-01-02)

- **Writable target:** `devel6`, captured head `0cc30bd7999b7df3d0c9046529d44555df144397`.
- **Read-only comparison target:** protected `devel5`, captured head `7fe47165d534ea09daf06e59e8d80e53f148d2ff`.
- **Original-author comparison reference:** protected `lzcc`, captured head `c5f181753ad42b670ab813a347c944a52bd80bcf`.
- **Common ancestor of devel6/devel5:** `1fc8f42aa91c62effdc19a5054b732eba857b2e7`. GitHub reports the branches as diverged (44 commits ahead on devel5 and 29 ahead on devel6 relative to this base); these ancestry counts are not a measure of unique feature work.
- **Direct recursive blob inventory at the captured tips:** 620 blob paths on each branch, no branch-exclusive blob paths, and 31 paths with different blob contents. The differing paths are concentrated in build/workflow/docs, API/JIT, frontend, driver/runtime forwarding and Linux native-object support. The tree inventory does not imply that any complete file should be replaced.
- **Comparison method:** dispositions below are based on direct current-tip file-content inspection, not on treating the merge-base comparison patch as a complete semantic diff.

#### 8.33.1 Confirmed correctness changes missing from devel6

1. **Parallel-lowering arena ownership — import the narrow hunk from original-author-alignment commit `8c967e697a2a2f419461e578f0482ced370d7755`.**
   - File: `src/ir/lower.cpp`.
   - In the losing parallel-lowering path, devel6 currently calls `std::destroy_at(irf)`; devel5 calls `arena().destroy(irf)`.
   - The target's `Arena::destroy(T*)` implementation is present. It performs the destructor call and removes the allocation's registered arena destructor, unlike a bare `std::destroy_at`. Retain the `arena().destroy(irf)` behavior to avoid a later second destruction during arena teardown.
   - **Do not import** the separate `report_undefined_vars` condition from the same file: that change is coupled to devel5's AArch64 native-object support and `target_native_object`, which are not part of this backport.

2. **Preprocessor snapshot and vector-bound corrections — import only the two missing hunks from the same `8c967e697a` change.**
   - File: `src/front/preprocess.cpp`.
   - Bound the source range of the `m.lx.strings` copy at `m.strings_at`, matching the destination vector resized to that snapshot, rather than copying through the full source vector's `end()`.
   - Take `lines_from` and `strings_at` after `largest_first(...)` has calculated the work order, as in devel5, rather than before that ordering operation.
   - **Already present and must remain unchanged:** devel6 has both `!library_mode` guards around retaining the per-worker `Worker` object and moving `UnitOut` storage into the arena. Do not reapply or replace these guards.

3. **Using-declaration overload lookup — import the small predicate extension from commit `5a59182417b952236684b12c5a9f24e7cd3ad12d`.**
   - File: `src/front/sema_overload.cpp`.
   - The additional namespace check considers candidates in the namespace of the original using-declaration when it differs from both the effective target namespace and the introduced namespace.
   - This is the change associated with the reported unnamed-namespace/using-declaration overload case.

4. **Incomplete `is_base_of` base argument — import the small completion guard from the same `5a59182417` commit.**
   - File: `src/front/sema_templates.cpp`.
   - Do not eagerly complete the first template argument for `is_base_of` and `is_base_of_v`; the base type is permitted to be incomplete.
   - This targets the reported `issues/10a.cpp` behavior.

#### 8.33.2 Confirmed already present in devel6 — do not duplicate

- Library-mode preprocessing arena ownership guards in `src/front/preprocess.cpp`.
- Function-address constant classification via `Expr::is_fn_addr()` and `Expr::folded_var()`, with the parser/decltype lookup adaptations in `src/front/ast.h`, `src/front/parse_decls.cpp`, and `src/front/parser_impl.h`.
- Parenthesized `decltype(auto)` reference recovery through `folded_var()` in `src/front/sema_classes.cpp`.
- Variable-template folded-reference recovery in `src/front/sema_classes.cpp`.
- The earlier devel5 commit's bounded worker-string copy and `arena().destroy(irf)` were not both fully present: the former and latter are specifically listed as missing in §8.33.1; the library-mode guards are already present.

#### 8.33.3 Differences deliberately held for separate dependency-complete audits

- **Foreign/variadic function-pointer and loaded-library dispatch:** the devel5 changes in `src/front/sema_funcptr.cpp` and `src/front/parser_impl.h` add `loads_libraries()`, typed foreign-call helpers, variadic-pointer dispatch and callback argument adaptation. These must be audited together with generated `__ftl_by_address` wrappers, runtime helpers, ABI classification and the glibc bridge. Do not transplant this large frontend delta as an isolated patch.
- **glibc bridge and dynamic-loading state:** devel5 changes `Ftl::dynamic_loading` from `l.dlopen && !Ftl::glibc_bridge` to `l.dlopen`. The current devel6 Ubuntu 24.04 report concerns `__ftl_glibc_bridge_entry` and the wider bridge/core interaction. The log's §8.32 deferral remains in force: first define the full bridge/core file group and its data flow, then decide on changes. No fallback or mode toggle is imported in this checkpoint.
- **Runtime forwarding:** changes across `assets/profiles/libc.forward`, `src/support/common.h`, `src/rt/runtime/stdio_out.c`, `src/rt/runtime/threads.c`, `src/driver/main.cpp`, and `src/driver/lzcc.cpp` form one forwarding chain. Do not import selected pieces without confirming symbol naming, C linkage, profile propagation through per-source builds, runtime-object builds, existing-object links, and shared-runtime cache invalidation.
- **AArch64 native-object output:** `src/targets.h`, `src/os/linux/elf.cpp`, `src/os/linux/native.h`, `src/arch/a64/codegen.cpp`, `src/driver/main.cpp`, and the native-object portion of `src/ir/lower.cpp` are a coordinated feature set. Hold for a dedicated relocation/linker/target validation pass.
- **Compiler-library ABI v3, raw-function emission and JIT:** devel5 adds substantial request/API, memory-source, x64 raw-function and JIT loader/test changes. Devel6 deliberately retains the v2 API and its JIT-excluded validation scope; `src/api/jit.cpp` is present but remains unlinked. Preserve the v2 API contract and existing devel6 test floor until a dependency-complete API/JIT plan and binary ABI tests are agreed and implemented.
- **Build/workflow/release and documentation differences:** retain the current devel6 Makefile, simplified O3 build pipeline, non-JIT test wiring and release packaging. The devel5 workflow and Makefile changes must not be copied wholesale.
- **Low-priority runtime difference:** `src/rt/runtime/posix.c` uses an architecture-specific literal for case 75 in devel6 and `PTHREAD_STACK_MIN` in devel5. Record for portability review; do not include in the first correctness changeset without checking the target headers and expected values.

#### 8.33.4 Execution order and validation boundary

1. Apply the four focused correctness backports in §8.33.1, preserving all unrelated devel6 behavior and the library-mode guards.
2. Record each resulting devel6 commit SHA and exact file/hunk disposition here. Re-fetch devel6 before each write; use fast-forward-only commits; never modify devel5 or lzcc.
3. After these small backports, review the glibc/foreign-function-pointer/runtime-forwarding group as one separate unit, starting with bridge entry registration, code generation/root retention, typed wrapper generation and runtime symbol resolution.
4. Review AArch64 native-object support and the v3/JIT/API feature set separately, with focused target-specific and ABI tests before any adoption.
5. Validation for this checkpoint is **remote source/tree inspection only**. No local build, compiler bootstrap, runtime test, ABI test or GitHub Actions run has been executed for these proposed backports. The earlier devel6 non-JIT result recorded in §8.29 is a baseline at its own historical head and is not validation of the changes below.



### 8.34 Selective devel5 Correctness Backports Applied to devel6 (2027-01-02)

- **Target:** `devel6`; four small source commits were pushed sequentially with fast-forward file updates. The captured branch head before updating this log is `bd29027320a90bd4cfb2b2d576c72af52b235250`.
- **Source commit 1 — `b3360340002e8f21d3d527ff5dab95935d0a3c2e`:** `src/ir/lower.cpp` — replaced `std::destroy_at(irf)` with `arena().destroy(irf)` in the losing parallel-lowering path. This ensures the arena's destructor registration is removed along with object destruction, preventing a later duplicate destructor call during arena teardown.
- **Source commit 2 — `b47346c60df18219a4f60ffcdb2eb53b849b7b06`:** `src/front/preprocess.cpp` — bounded the worker string copy at `m.strings_at` and moved the `lines_from`/`strings_at` snapshot until after `largest_first(...)` has calculated the work order. The existing `!library_mode` guards for Worker and UnitOut retention were preserved unchanged.
- **Source commit 3 — `8ca5591ba7099d717c3b80e02a256730a6c709e5`:** `src/front/sema_overload.cpp` — extended the using-declaration overload candidate namespace predicate to include the namespace of the original using-declaration under the same distinction checks present in the devel5/original-alignment correction.
- **Source commit 4 — `bd29027320a90bd4cfb2b2d576c72af52b235250`:** `src/front/sema_templates.cpp` — skipped eager completion of the first template argument for `is_base_of` and `is_base_of_v`, because the base type may be incomplete.
- **Post-edit blob audit at the captured tips:** the two frontend files `sema_overload.cpp` and `sema_templates.cpp` now match the corresponding devel5 blobs exactly; `preprocess.cpp` was also checked for the two imported hunks with library-mode guards retained. `lower.cpp` intentionally retains the separate devel6 native-object/undefined-symbol behavior instead of importing devel5's AArch64-native-object condition.
- **Scope deliberately not imported:** no changes to `sema_funcptr.cpp` / `parser_impl.h` foreign-call dispatch, `dynamic_loading`, glibc bridge, libc forwarding, AArch64 relocation/native-object support, compiler API v3, raw-function emission, JIT loader, Makefile, or CI workflows. These remain subject to the dependency-complete audits in §8.33.3.
- **Validation state:** only remote source edits and GitHub blob inspection were performed. No local compilation, bootstrap, unit/integration suite, runtime/ABI check, QEMU run or GitHub Actions result has been obtained for these four commits. Their correctness rationale is source-level; the next no-cache test run must specifically check the unnamed-namespace using-declaration case, incomplete `is_base_of` case, concurrent/multi-TU preprocessing and the parallel-lowering path.
- **Next:** preserve this four-commit checkpoint; then perform the separately scoped glibc bridge/function-pointer/runtime-forwarding audit before adopting further devel5 behavior.


### 8.35 Original-lzcc Comparison — glibc Bridge and Callback Data Flow (2027-01-02)

- **Comparison references:** current `devel6` after the §8.34 checkpoint and protected original-author branch `lzcc` at `c5f181753ad42b670ab813a347c944a52bd80bcf`.
- **Bridge foundation already aligned:** `src/rt/runtime/glibc_bridge.c`, `src/os/linux/glibc_bridge.h`, and `src/rt/runtime/order.txt` have identical blobs between the branches. `src/front/parser.cpp` also registers `__ftl_glibc_bridge_start` as a root when `glibc_bridge` is active in both branches. The current evidence does not justify importing or replacing these files.
- **Mode predicates reconciled:** devel6's `raw_function_pointers()` includes `glibc_bridge` (`dynamic_loading || glibc_bridge || native_fn_slots()`). Original lzcc's corresponding helper omits `glibc_bridge`, so lzcc explicitly ORs it into two dispatcher predicates. Those two textual differences are semantically equivalent on devel6 and are not imported as a fix.
- **IR/native wrapper path already wired:** devel6 calls `lower_jit_names()` from `src/ir/lower.cpp`; its `src/ir/jit_names.cpp` contains the same `prog.by_address` lowering mechanism. The separate `Program::callbacks` and `Module::callbacks` additions on lzcc belong to its alternative callback-converter registry; they are not required to make the existing devel6 `fp_to_raw_helper` path work and were not copied wholesale.
- **Explicit callback builtin already present:** devel6's `__builtin_ftl_callback` path in `src/front/sema_library.cpp` already validates a function pointer, records the signature in `fp_raw_`, and converts it with `fp_to_raw_arg()`. This is the devel6 equivalent of lzcc's `callback_address()` use; no duplicate builtin or registry was imported.
- **Selective callback/foreign-call backport:** commit `02f6749b37bd465b04ec0c9eedcba30a3c8b6dce` modifies `src/front/parser_impl.h` and `src/front/sema_funcptr.cpp`:
  - Adds the original branch's `loads_libraries()` test (Linux glibc bridge, or a reference to `dlsym` on platforms whose system loader is used).
  - Converts function-pointer parameters before forwarding calls through raw foreign function pointers, reusing devel6's existing `fp_to_raw_arg()`.
  - Makes generated callback thunks enter the callback runtime context and converts function-pointer return values back to raw callable addresses.
  - Always runs the existing `__ftl_callback_prepare` / `__ftl_callback_other` validation around function-ID-to-raw-pointer conversion, matching the original branch's callback boundary semantics without importing its separate `Callbacks` map and `Program::callbacks` machinery.
- **Still under review within task 1:** the original branch also adds `call_variadic_pointer()` and `foreign_call()` (including Windows-specific typed host-call helpers), plus corresponding dispatcher selection/wrapper behavior. These are not covered by commit `02f6749`; review their target-specific dependencies before deciding whether to adopt them.
- **Unresolved bridge-start / by-address diagnostics:** source inspection confirms the bridge source, manifest entry, parser root registration, raw-function-pointer activation and `lower_jit_names()` wiring are present. This does not prove that the correct mode is active in the reported Ubuntu 24.04 invocation or that every generated wrapper reaches lowering. Do not mark the diagnostic fixed based on this source audit; retain the exact failing command/log and inspect option propagation and the emitted undefined-function list if it recurs.
- **Validation state:** remote source/tree inspection and the two-file commit only. No compiler build, bootstrap, runtime callback test, dlsym/dlopen test, Ubuntu 24.04 reproduction or GitHub Actions result has been run after `02f6749`.
- **Next:** finish comparing and, where justified, selectively port the variadic-pointer and target-specific foreign-call paths. Then proceed to runtime forwarding as task 2.


### 8.36 Clang Host Toolchain and Correction to Bridge-Mode Assessment (2027-01-02)

- **Makefile commit:** `4dffff580acbb1a4e7ec72523c4abd12c6f124e4` (after the original Makefile support commit `37ca554cb9cdcdf80c45a52caf1cc32f73cb2c62`; the latter's compiler-detection shell quoting was simplified in the follow-up).
- **Compiler-family detection:** derive `CXX_BANNER` from `$(CXX) --version`; classify Clang from that banner before using GCC's `-dumpfullversion -dumpversion` interface as the GCC fallback. The family and banner are printed by `check-toolchain` and `make info`.
- **Clang host settings:** use `-std=c++2b` (accepted by Clang 15, which reports the option itself as the C++23 working-draft spelling); use `-Wno-padded` and `-Wno-unused-private-field` instead of GCC-only `-Wno-padding` and `-Wno-unused-field`. The GCC host path retains `-std=c++23` and its previous warning spellings.
- **Separate warning domains:** new `HOST_WARN_FLAGS` apply only to Makefile commands invoking the host `$(CXX)` (mkembed, mkimage, stage0). Existing `WARN_FLAGS` stay unchanged for commands invoking the FTLC bootstrap compiler and `tools/build-release.sh`; Clang-only warning names therefore do not leak into FTLC command lines.
- **Standard selection:** `HOST_CXXFLAGS`, `STAGE0_CXXFLAGS`, and the mkimage host compile use `HOST_CXX_STD`; `FTLC_FLAGS` and the test invocation continue to use FTLC's `-std=c++23`.
- **Bridge-mode correction:** the previous tentative explanation that devel6's derived `dynamic_loading` and `glibc_bridge` modes being mutually exclusive could explain the Ubuntu 24.04 failure was too strong. For the Linux `-fdlopen` path, both implementations intentionally select `glibc_bridge=true` and `dynamic_loading=false`; the two global mode booleans are mutually exclusive because the Linux bridge replaces the generic dynamic-loader mode. The original branch stores them as separate `LinkFlags`, while devel6 derives them from one option, but the effective Linux state is the same. This difference is **not established as the cause** of the Ubuntu failure. The reported Clang log fails earlier while compiling `mkembed` and is a host compiler flag issue, not a bridge failure.
- **Validation state:** Makefile source reviewed after push; version extraction uses the Clang `--version` banner and GCC's version dump as separate paths. No local Clang 15 build or GitHub Actions run has yet confirmed the entire bootstrap. Verify with `make clean && make CXX=clang tests` on Ubuntu 24.04, then use the exact failing bridge command/tests separately.
- **Next:** resume task 1 with the target-specific foreign-call adapters and then runtime forwarding (task 2). Preserve the current devel6 API v2 and JIT-excluded baseline.


### 8.37 Native-object C Linkage for the libc Exit Hook (2027-01-02)

- **Reproduction:** make clean tests CXX=lzcc now gets through host-toolchain detection but fails while compiling src/tools/mkembed.cpp. After the callback-runtime references were gated, the remaining import diagnostic is __ftl_libc_exit.
- **All occurrences in src/rt/runtime/stdio_out.c:** one declaration (void __ftl_libc_exit(int code);) and one call from __ftl_exit() when __builtin_ftl_native_object() is true. The declared signature already has a void result and one scalar int parameter.
- **Cause indicated by the importer:** src/driver/main.cpp native-object import validation checks C++ language linkage as well as C-compatible parameter/result types. The plain declaration did not explicitly establish C linkage in the C++ native-object compilation path, despite having a C-compatible signature.
- **Correction:** commit 7df8a779b3b1438b266d4f4ec427ce32cdce54b1 changes the declaration to guarded extern "C" in C++ mode and leaves the ordinary C declaration in C mode. The call site and exported symbol spelling are unchanged.
- **Related callback-import correction:** commit 6434487037392c0cdff177c8bcdcacffdca4b227 gates __ftl_callback_enter, __ftl_callback_prepare, and __ftl_callback_other on loads_libraries(), restoring the previous identity fallback for builds that do not load external libraries.
- **Validation state:** the source and GitHub commits were inspected after the edits. No local or CI build has yet tested this extern "C" correction. The next check is the same make clean tests CXX=lzcc command; the native-object importer should then accept this scalar C import, but subsequent blockers remain unknown.


### 8.38 Runtime C Linkage Metadata in C++ Native-Object Builds (2027-01-02)

- **Follow-up reproduction:** after commit 7df8a779b3b1438b266d4f4ec427ce32cdce54b1, the same native-import error remained for __ftl_libc_exit, with its diagnostic source line shifted by one. The attempted #ifdef __cplusplus declaration guard did not select its C++ branch: the runtime .c source is preprocessed as C, so __cplusplus is not defined. The guard was not a valid fix.
- **Occurrence audit:** src/rt/runtime/stdio_out.c contains one declaration and one call of __ftl_libc_exit. The signature (void result, one int parameter) already satisfies the scalar C ABI rule. The failing native-import check in src/driver/main.cpp additionally requires C linkage when the overall build is C++.
- **Actual metadata path:** src/front/sema_overload.cpp creates each Func with f->runtime = in_runtime() and f->c_runtime = runtime_c_pos(pos_). Before this correction, it assigned f->c_linkage only for non-runtime declarations in mixed-language translation units. Consequently, C-runtime declarations retained the default c_linkage value 0 when parsed as part of a C++ program, even though their source is C. The native-object importer therefore rejected __ftl_libc_exit.
- **Correction:** commit 4c8581c0294616c538af6cf6308dc87e9365dec7 assigns f->c_linkage = 1 whenever f->c_runtime is true, before the existing mixed-language non-runtime linkage assignment. This makes the parser's linkage metadata match the C runtime source language for all such declarations, rather than special-casing one symbol or weakening native-import validation.
- **Cleanup:** commit f1c683708668e3be4b5e5630e77fbdefa2d7ef0a reverts the ineffective __cplusplus guard in src/rt/runtime/stdio_out.c, retaining its original plain C declaration.
- **Related earlier correction:** commit 6434487037392c0cdff177c8bcdcacffdca4b227 keeps callback runtime hooks conditional on loads_libraries(), so ordinary native-object C++ builds do not gain unnecessary callback runtime imports.
- **Validation state:** remote source review only. No local or CI bootstrap has yet verified this compiler-side linkage correction. Retry make clean tests CXX=lzcc; this should remove the __ftl_libc_exit C-linkage diagnostic, while any later independent errors must be investigated separately.
