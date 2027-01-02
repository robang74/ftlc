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

---

## 8. Phase 3 — `devel5` Integration, Reset to `devel6` & Targeted Alignment (2027-01-01 to 2027-01-02)

### 8.1–8.5 `devel5` Baseline, Tree Inventory & Alignment Plan (2027-01-01)

- **Baseline:** Writable target `devel5` (`1fc8f42a`) vs. read-only `lzcc` (`c5f18175`) and `master` (`7233e2ee`, FTLC 0.5.10); merge base `b4d01300` (`devel5` 350 commits ahead, `lzcc` 81).
- **Inventory:** 329 identical blobs, 83 differing shared paths, 204 `devel5`-only (189 `ts/`, docs/workflows/Makefile/checksums — keep), 1 `lzcc`-only (`src/api/jit.cpp`).
- **JIT / API policy:** Original-author commit `3b35cfd2` appends fields to `lzcc_compile_request` in place. Decided instead to freeze v2 (`lzcc_compile()`) and add a size-safe v3 API (`lzcc_compile_request_v3`, `lzcc_compile_v3()`, `lzcc_compile_v3_abi_version()`).
- **Sequencing rule:** Fast-forward commits only; no force pushes; freeze new feature imports after initial JIT work until the branch alignment audit is complete.

### 8.6–8.13 Initial `devel5` JIT & Native-Object Implementation (2027-01-01)

- **API v3 (`fe023aae`):** Added in-memory source storage (uncacheable), `emit_function`, and `lzcc_compile_v3` / C++ wrapper in `compile.h`, `compile.hpp`, `library.cpp`, `include_expand.cpp`, `common.h`.
- **x86-64 raw emission (`5c7d59d4`):** `--emit-function` bypasses full image setup, extracts one non-runtime function with RIP-relative constant-pool fixups, and rejects unsupported relocations.
- **AArch64 native object (`d079e4c6`):** Added `target_native_object`, AArch64 ELF relocations (TLS rejected), cross-arch driver/root selection, and PIE/module-object setup.
- **JIT loader (`403b1711`):** Imported `src/api/jit.cpp`, wired into `unity.cpp`, adapted `lzcc_jit_compile()` to v3 request, added C++ `JitImage` RAII wrapper (known limit: `.fini_array` not run on destroy; TLS rejected).
- **CI/test wiring (`ad21ff57`, `dd28dda3`, `2fa4b594`, `393adad9`):** Wired `tests/jit/check.sh` and `tools/jit-api-check.sh` into `Makefile` and `dotests.yml` (threshold 414 → 415); fixed Makefile escaping and workflow continuations.
- **Bootstrap fix (`04656ad9`):** Removed duplicate anonymous-namespace closing `}` in `src/api/library.cpp`.

### 8.14–8.16 Selective Backports & Build Blocker (2027-01-02)

- **Harness & correctness (`a255e2b8`, `8c967e69`):** Removed duplicate `case 75` in `posix.c`; fixed `-Wduplicated-branches` in `jit.cpp`; fixed submodule path (`tests/tests/jit/check.sh`); backported `arena().destroy(irf)` in `lower.cpp` and bounded `strings_at` snapshot/copy in `preprocess.cpp` from `lzcc` `86f21bdf`.
- **Frontend & interop (`5a591824`, `cf38ecd8`):** Fixed using-declaration overload lookup (`sema_overload.cpp`) and incomplete `is_base_of` base arg (`sema_templates.cpp`); selectively ported library-aware foreign-call/callback paths (`parser_impl.h`, `sema_funcptr.cpp`).
- **Build blocker:** Replaced stale `callback_address()` call with `fp_to_raw_arg()` in `sema_funcptr.cpp`.

### 8.17–8.24 `devel5` CI Failures, ICEs & External Bootstrap Audit (2027-01-02)

- **GCC 14 no-cache runs (`53221818046`, `53232488433`, `53234847430`):** Stage 1/2/3 and asset build succeeded (422/467 passed vs. 415 floor), but hard-gated suites failed:
  - **Signal-11 ICEs:** `src/unity.cpp` (with `-fPIC -shared -DLZCC_LIBRARY --allow-cross-tu-virtual -O2 FTLC_JOBS=4`, aborting JIT before runtime tests), `c_api_lib.c`, and `one.cpp`. Signal-interruption workarounds explicitly abandoned.
  - **Language/multi-TU:** 38 failures (e.g., `issues/10a`, `17c`, `25b`, `32g/h`, `41d`, `61b/c`).
  - **C++ object / glibc dlopen:** Missing `main` in object mode; missing `__ftl_glibc_bridge_start` and undefined `__ftl_by_address` wrappers (`__ftl_ld`/`__ftl_ldiv`).
- **Bootstrap & workflow fixes:** Removed empty-array assertions for `src/tools/train/*` (`Makefile`, `action.yml`); switched external bootstrap check to ELF + `--version` and made external compilers test-only (preventing mislabeled release assets, as seen in run `53227521116`). Attributed the `devel4` `lzcc` `mkembed.cpp` `__ftlc__...` failure to the prebuilt `devel4` binary, not `devel5`.
- **Missing `lzcc` backports (`bdf4b472`, `a32b6cf2` + fn-addr fix):** Added `Expr::is_fn_addr()`/`folded_var()` (`ast.h`, `parse_decls.cpp`, `parser_impl.h`, `sema_classes.cpp`) and `!library_mode` arena ownership guards (`preprocess.cpp`).

### 8.27–8.32 Reset to `devel6` & Workflow Hardening (2027-01-02)

- **Reset (`bd542030` base):** Created `devel6` from `devel4`, dropping speculative `devel5` runtime-forwarding, dynamic-loading, and API v3 changes. Kept `devel5`, `lzcc`, and `master` read-only.
- **JIT excluded:** Removed JIT helpers/steps from `Makefile` and `dotests.yml` (threshold reset to 414; `jit_suite=excluded`). Imported `src/api/jit.cpp` unlinked (`d6f4088d`).
- **Carried-forward fixes:** `!library_mode` guards (`1e0758d7`), `Expr::is_fn_addr()`/`folded_var()` (`b9c0a363`, `de78e01a`, `aa6a1f65`, `7877b759`). Added `BRANCH_NAME` metadata with safe `printenv` fallback (`07d597de`).
- **Baseline run (`53244870498`, `cacc64e5`):** Passed **414/466** (non-JIT baseline).
- **Workflow fixes (`311bb650` + follow-ups):** Escaped Markdown backticks in release-notes heredocs/summaries so values are not shell-executed; passed `SOURCE_BRANCH` explicitly to assemble/summary steps; added idempotent `--clobber` asset refresh, obsolete-asset cleanup, note refresh, and transient HTTP 5xx retries.
- **Deferred:** Ubuntu 24.04 `__ftl_glibc_bridge_entry` issue (not reproduced by original LZCC 0.5.10) remains deferred pending full bridge/core scoping.

### 8.33–8.34 Direct `devel6` vs. `devel5` Alignment & Four Backports (2027-01-02)

- **Comparison (`devel6` `0cc30bd7` vs. `devel5` `7fe47165`):** 620 blob paths each, 31 differing.
- **Applied to `devel6` (source-only, pending CI):**
  1. `b3360340` (`src/ir/lower.cpp`): `arena().destroy(irf)` in losing parallel-lowering path.
  2. `b47346c6` (`src/front/preprocess.cpp`): Bound worker string copy at `m.strings_at` and snapshot after `largest_first(...)` (kept `!library_mode` guards).
  3. `8ca5591b` (`src/front/sema_overload.cpp`): Using-declaration overload lookup in original namespace.
  4. `bd290273` (`src/front/sema_templates.cpp`): Skip eager completion of first arg in `is_base_of`/`is_base_of_v`.
- **Held separately:** Foreign/variadic fnptr dispatch, `dynamic_loading`/glibc bridge, libc forwarding, AArch64 native-object, API v3/JIT, and `posix.c` `case 75`.

### 8.35–8.38 Callback Alignment, Clang Host Support & C-Runtime Linkage (2027-01-02)

- **glibc bridge & callbacks (`02f6749b`):** Confirmed `glibc_bridge.c/.h`, `order.txt`, parser root registration, and `lower_jit_names()` already match `lzcc`. Backported `loads_libraries()`, `fp_to_raw_arg()` conversion for raw foreign calls, and callback runtime entry/validation in `parser_impl.h` and `sema_funcptr.cpp` (deferred `call_variadic_pointer()` and Windows `foreign_call()`).
- **Clang host toolchain (`37ca554c`, `4dffff58`):** Added `CXX_BANNER` compiler detection in `Makefile`; separated `HOST_WARN_FLAGS`/`HOST_CXX_STD` (Clang uses `-std=c++2b`, `-Wno-padded`, `-Wno-unused-private-field`) from FTLC flags. Corrected bridge note: Linux `-fdlopen` intentionally sets `glibc_bridge=true`, `dynamic_loading=false` on both branches.
- **C-runtime linkage (`64344870`, `4c8581c0`, `f1c68370`):**
  - Gated `__ftl_callback_{enter,prepare,other}` on `loads_libraries()` so non-dlopen builds avoid unneeded imports.
  - Initial `#ifdef __cplusplus` guard on `__ftl_libc_exit` in `stdio_out.c` (`7df8a779`) failed because `.c` runtime files preprocess as C; reverted in `f1c68370`.
  - **Actual fix (`4c8581c0`, `src/front/sema_overload.cpp`):** Set `f->c_linkage = 1` whenever `f->c_runtime` is true, so C-runtime declarations keep C linkage when parsed in C++ native-object builds.
- **Validation state:** Source-level inspection only; no local build, Clang 15 run, `make clean tests CXX=lzcc` retry, or post-change CI run has verified these latest commits[cite: 1].

## 9. Phase 4 — Build/Test and Release Hardening (2027-01-02)

### 9.1 Build/test pipeline reconciliation with upstream FTLC and original-author `lzcc` (2027-01-02)

- **Branch comparison:** `lzcc` remains a read-only comparison branch and has no Makefile, `ts/` tree, `tests` submodule, `dotests` workflow, or shared `.github/actions/build-compiler` action. Its release workflow is self-contained. These build/test additions belong to the FTLC-side integration and should be retained, but their responsibilities need consolidation.
- **Current build duplication:** `devel6` has compiler stage rules in `Makefile`, a second stage pipeline in `.github/actions/build-compiler/action.yml`, and the target/variant build matrix in `tools/build-release.sh`. The Makefile exposes mostly aggregate targets; release artefacts do not yet have individual filename targets. `all` currently invokes `tests` and then appends release binaries, mixing build, test, packaging, and release concerns.
- **FTL TS scope and missing assets:** `ts/` is a substantial independent TypeScript compiler written in C++, built by the FTLC compiler; it is not part of FTLC's own bootstrap compiler. Upstream read-only `master` provides the release recipe: stage2/cross compilers build the TS frontend, x64 uses the layout utility and embedded library image, and AArch64 Linux embeds libraries by running under QEMU. The published `z0.5.10` release has no `ftl-ts-*` assets, despite the TS README documenting binaries in each FTLC release. Port this as a separate group of Makefile output targets, not as compiler-core sources.
- **`dotests` release fallback:** A recent workflow run (`53246635750`, run 47) completed successfully and published its test release, so the workflow is not universally failing to create releases. However, the publish step is gated on `assemble.outputs.compiler_ready == 'true'`, while the assembler also has a fallback path to package diagnostic logs when a source-built compiler is unavailable. This condition prevents that fallback from being published. The gate is an existing logic issue (also present at the `z0.5.10` baseline), not proof of a new regression in every run. Make publication conditional on a validated external bootstrap when one was requested; include a compiler asset only when a compiler from this source HEAD was built and verified, but still permit diagnostics-only releases.
- **Alignment plan:**
  1. Make the Makefile the only build graph: named file targets for host tools/generated data, stage0/1/2/3, each compiler target/variant, and each `ftl-ts` target. Use target dependencies rather than embedding build chains in aggregate recipes.
  2. Define `all` as the complete set of build outputs only. Keep `tests` as the intentional action target: build its dependencies, run the regression suites, and create the local test package/logs. Keep release publication and GitHub-specific operations out of Make.
  3. Migrate `release.yml` and `dotests.yml` to invoke Make targets. Keep their workflow-specific orchestration (checkout, cache, permissions, tag/release creation, uploads, summaries) in YAML. Reduce or remove the parallel build logic in the composite action and `tools/build-release.sh` after no workflow depends on it.
  4. Correct the `dotests` diagnostics-only release gate and ensure external bootstrap binaries are never packaged as products built from the current source HEAD.
  5. Verify target naming and dependencies against upstream `master`'s TS release recipe and the existing release asset manifest; then run dry-run/static checks, the Makefile test target, and the full release workflow.
- **Review boundary:** this section records the intended plan before implementation. No files outside `devel6` are to be changed; keep each coherent change as a normal fast-forward commit.

### 9.2 Build/test pipeline implementation — Makefile as the single build graph (2027-01-02)

- **Build graph consolidated:** the compiler release recipes now live in `Makefile`: per-platform embedded-image generation, one cross compiler per non-native platform, then each normal/plugin binary as a separate output file. The normal and plugin outputs reuse the same platform cross compiler and generated image. The Makefile generates `plugins/ftlc_plugins.inc` when absent, matching the include list used by `plugins/build.sh`.
- **Single-file targets:** every compiler release filename is a Make target, with short filename aliases and directory-qualified targets. The five independent TS release outputs are also individual targets: `ftl-ts-x64-linux`, `ftl-ts-a64-linux`, `ftl-ts-a64-macos`, `ftl-ts-x64-windows`, and `ftl-ts-wasm32-wasi.wasm`. The Makefile derives target defines, architecture-specific hosted flags, prefixes and extensions centrally.
- **Aggregate semantics:** `all` now builds all compiler/TS outputs plus `latest.txt` and `checksums.txt`; it does not run tests, publish tags, or operate GitHub releases. `release` is a build-only alias for `all`. `tests` remains the intentional action target: build the x64 test compiler, execute the regression suites, and create its local test package/logs.
- **Removed parallel builder:** after moving all cross-target build steps into Make recipes, `tools/build-release.sh` was deleted. The GitHub composite action now delegates host tools, stages 1–3, and requested filename targets to Make; it preserves the established output interface and per-stage diagnostic logs. The release workflow installs QEMU user emulation when needed for the AArch64 `ftl-ts` library-embedding step, then uses the shared action's default `make all` path and verifies the aggregate checksum file.
- **`dotests` publication:** removed the unnecessary `compiler_ready` condition from the release step, while retaining validation of an explicitly requested external bootstrap. The emergency upload path now includes a compiler executable only when it is byte-identical to both stage2 and stage3. Thus build/test failures can still leave a diagnostics-only draft release, without packaging a cached or external bootstrap as a product of the current source HEAD.
- **Flag consistency:** release output recipes receive the same `FTLC_FLAGS` and `WARN_FLAGS` variables as the compiler stages.
- **Implementation commits (all on `devel6`):** diagnostics release gate `ef32cd9`; initial file targets/build-only aggregate `57be1ec`; Make recipe and bootstrap corrections `cde7dc8`, `3a86dfd`, `d22bdce`; Make-driven composite action and log preservation `364017d`, `51e6360`; direct in-Make release graph `093a614`; plugin/alias and native target corrections `978e0a3`, `14ef1ba`; removal of the old builder `1bed331`; QEMU/FTL TS release integration `06b401f`; dotests upload identity guard `d272c4c`; flag forwarding `17f33a2`, `cf857dc`; Make target documentation `7f48ac1`.
- **Static validation performed:** an isolated Make-rule harness exercised the actual generated rule structure for x64 normal, x64 plugins, AArch64 plugins and the TS WASI filename alias. The expanded recipes passed `bash -n`; the outputs showed one shared AArch64 cross compiler before the plugin asset build. Repository read-back confirmed no remaining Makefile/action references to `tools/build-release.sh`, no compiler-ready gate on the dotests release step, and presence of the QEMU release setup.
- **Not yet runtime-validated:** no complete compiler build, full regression suite, or GitHub Actions workflow execution was performed in this session. The dry-run harness validates Make expansion and shell syntax, not the underlying C++ cross-compilation, TypeScript outputs, QEMU embedding, or remote release publication. Those remain to be confirmed by the next real `dotests` and release workflow runs.

### 9.3 External stage-0 bootstrap, tested compiler packaging, and release identity (2027-01-02)

- **External bootstrap semantics corrected:** `dotests` no longer treats a downloaded compiler as the executable-under-test or skips the source build. The URL download is placed at `bootstrap/ftlc`, validated as x86-64 ELF and checked with `--version`, then passed to the shared build action as its `seed_compiler`. The built `build/ftlc` remains the executable-under-test.
- **Strict bootstrap enforcement:** the Makefile now has `BOOTSTRAP_REQUIRED`. When set to `1`, stage 0 fails if the selected bootstrap executable is missing or cannot compile the current source; it does not silently fall back to GCC. The composite action exposes `require_seed_compiler`, defaulting to the explicit string `"0"`; `dotests` passes `"1"` only when an external URL was supplied. This avoids treating the string `"false"` as a truthy boolean in workflow expressions. Ordinary release builds retain the original cached-seed/host-compiler fallback.
- **Test and release the same source-built compiler:** the build action always builds the requested x64-linux normal asset after a successful bootstrap. All regression suites require that asset build to succeed and run against `build/ftlc`, copied from `dist/lzcc-x64-linux`. The assembler and emergency upload path attach the compiler package only if that executable is byte-identical to both `build/stage2` and `build/stage3`. The downloaded bootstrap remains outside the release package and is never published as the compiler produced by this source HEAD.
- **Diagnostics and metadata:** the old external-test-only release-notes branch was removed. The test release notes now consistently describe the source-built compiler and identify the selected bootstrap source/path; the manifest records the requested URL separately from the bootstrap source.
- **Regular release identity:** the release workflow now sets the title to `lzcc <version> (<tag>)` when a tag was explicitly supplied or the workflow was triggered by a tag; when no tag was supplied it uses the seven-character source SHA, matching the test-release convention. Release notes include the complete `GITHUB_SHA` and the release tag. Existing releases are also updated in place with the new title and notes, not just newly created releases.
- **Phase numbering:** the previous build-pipeline sections are now `9.1` and `9.2` under the new Phase 4 heading; this section records the next release/test hardening step.
- **Implementation commits (all on `devel6`):** renumber Phase 4 `438da16`; strict Makefile bootstrap `3e54ad8`; composite-action strict mode `ae21ccc`; source-build/test/package correction `08a2740`; normalize and document bootstrap selection `c467f79`, `3fedb29`, `d5d7f2c`, `c431a5e`, `b531cd7`; release title/full-SHA metadata and refresh of existing releases `96d5965`, `7096156`.
- **Static verification:** read back the current Makefile, composite action, both workflows, and this log from GitHub. Confirmed strict mode defaults off, the composite action passes the numeric flag through its Make invocations, an external download is selected only as the stage-0 bootstrap, all six test suites and compiler preparation depend on a successful source asset build, package inclusion checks stage2/stage3 identity, and release metadata updates both existing and new releases. Confirmed the old external-test bypass is absent and sections 9.1/9.2 are present.
- **Runtime status:** no workflow run has yet been executed against this implementation. The most recent visible `dotests` run is `53300102093` on the previous `6cce463` HEAD; the current branch head is later. A current-head `dotests` run with a supplied bootstrap URL is still required to prove the strict bootstrap and packaged binary flow end-to-end, followed by a release workflow run to verify title/notes on a published release.


### 9.4 Direct compiler-as-CXX test build (2027-01-02)

- **Business logic:** download the external compiler as `bootstrap/ext-cpp`; invoke Make once with `CXX=bootstrap/ext-cpp` for `dist/lzcc-x64-linux`; run the existing regression suites against that exact target; upload/release the target with logs and metadata. When no external URL is supplied, the existing GCC-14 and optional cached-seed path remains.
- **Run 53301787932 diagnosis:** the workflow passed the downloaded compiler only as `BOOTSTRAP_COMPILER` while the Make action still set `CXX=g++-14`. The stage-3 Make recipe also used `"$memo"`; GNU Make expanded `$m` as a Make variable and left the literal suffix `emo`, so FTLC received a bogus input filename. Stage 1 and stage 2 had already succeeded; stage 3 failed before tests ran.
- **Focused correction:** `dotests` now skips restoring a cached seed when an external compiler is supplied, passes the downloaded executable directly as Make's `CXX`, and asks Make for the x64 Linux target in one invocation. Existing test suites, target identity checks, packaging, diagnostics upload, and draft/public release handling remain in place. The stage-3 recipe now escapes the shell variable as `"$$memo"`.
- **Scope:** the shared composite action and regular release workflow are unchanged. No compiler-core or test-suite sources were modified.
- **Validation status:** static source checks are recorded for this commit; a new `dotests` run with the external compiler URL is still needed for runtime confirmation.


### 9.5 Release-note metadata expansion fix (2027-01-02)

- **Run 53303554269 / release `tests-v0.5.10-a92048a`:** the build, test target, compiler package, manifest, and diagnostics archive completed successfully. The release body had correct stage/test counters but blank identity fields.
- **Root cause:** `artifacts/meta/release-notes.md` was generated by an unquoted shell heredoc. Dynamic values were wrapped in Markdown backticks, for example ``${VERSION}``. In an unquoted heredoc, the backticks invoke command substitution; the shell attempted to execute the expanded value and inserted empty output. This did not affect the separate identity/build-manifest files.
- **Correction:** removed shell-active backticks around dynamic values, labelled the supplied compiler as the external Make `CXX`, and added explicit checks for version, branch, full source SHA, and tested compiler in the generated notes. Corrected the manifest description so it no longer claims the compiler is strictly used as a stage-0 bootstrap.
- **Scope:** only `.github/workflows/dotests.yml` changed in this correction. Build rules, test execution, packaging, and release mechanics were not changed.
- **Validation:** source read-back and static checks verify no backtick command substitutions remain around release-note variables and the new required-field checks follow the heredoc. Runtime confirmation requires a new `dotests` run. The already-published release body is not changed by this workflow-source fix; it needs a separate release edit.
- **Upload-path safeguard:** because the release step runs with `always()`, it now validates the required identity lines immediately before the GitHub upload and refuses to publish an incomplete notes body. The emergency notes fallback now includes the same identity fields. Cache metadata records an actual cache hit, not merely the requested restore option; compiler metadata is labelled as the compiler selected for Make `CXX`.
- **Implementation:** workflow correction commits `1ed57ea` (heredoc expansion) and `09e49ec` (pre-upload validation and metadata accuracy). Runtime confirmation remains pending.
- **Final metadata accuracy pass:** the default Make `CXX` is recorded as `g++-14`, the external compiler path defaults to `not-provided`, and the release notes record an actual cache hit rather than the cache-restore input toggle. The emergency release-note fallback now uses the same fields and is checked before any GitHub release upload.
- **Follow-up commits:** `09e49ec` adds the final release-upload guard; `cbb9199` and `f21fd73` correct the Make compiler and cache defaults in the displayed metadata.


### 9.6 Diagnostic delivery correction (2027-01-02)

- **Run 53306035790 diagnosis:** the job built the normal `dist/lzcc-x64-linux` target with `make CXX="$CXX"`; neither the workflow nor the Make invocation selected `make asan` or supplied AddressSanitizer flags. The Makefile is unchanged from the preceding delivered run.
- **Compiler/build comparison:** runs 53303554269 and 53306035790 produced the same Stage 2/Stage 3 binary SHA-256, `5a1e9f152f97f08a3097a0e32581a93ee2f7d0eeaea2becbb67c64446481d1d4`. No compiler-source or Makefile regression is indicated by this run comparison.
- **Test reporting semantics:** both runs recorded failures in Language/issue/multi-file/reject, C ABI/compatibility, C++ object, and glibc dlopen, while the aggregate count was 416/466 against the 414 minimum. These suite results are diagnostics and must not prevent release delivery. The earlier workflow-level success did not mean every suite passed; the old evaluator only reported the aggregate threshold.
- **Delivery blocker:** the notes assembler emitted `External CXX compiler:`, while the new pre-upload guard required `Make CXX:`. This mismatch stopped the release before GitHub release creation/update, even though the diagnostics archive and package had been assembled.
- **Focused fix:** align the generated notes with the guard's `Make CXX` field; classify suite-level failures as `diagnostic-failures` without exiting the evaluator; retain the existing `always()` release path; and replace `grep | head` with bounded `awk` extraction to remove the broken-pipe warning.
- **Scope:** only `.github/workflows/dotests.yml` and this phase log changed. No Makefile, compiler source, or test source was modified.
- **Validation:** GitHub read-back confirms the release-note field matches its guard, the release step remains independent of suite outcomes, suite failures use a non-blocking diagnostic result, no ASan invocation is present, and the broken-pipe pipeline is gone. A new `dotests` run is still required for runtime confirmation of release delivery.
- **Implementation:** workflow fix `ceda37a` (`ci: preserve diagnostic release delivery`).


### 9.7 ARM64 FTL TS QEMU recipe escaping (2027-01-02)

- **Run 53312896604 diagnosis:** the ARM64 TS compiler itself cross-compiled. The final library-embedding recipe failed because GNU Make consumed `$q` in the shell references `"$qemu"`, leaving `"emu"` for Bash to execute.
- **Focused fix:** escape the two shell-variable references as `"$$qemu"` in the non-native TS embedding recipe. The existing `qemu=$$(command -v ...)` assignment was already correctly escaped.
- **Scope:** only the two missing dollar escapes in the ARM64 Linux TS recipe; no cross-compiler, QEMU installation, workflow, or other target changes.
- **Validation:** the Makefile was read back from GitHub with both escaped references present. A Make dry-run of the recipe is used to verify expansion; runtime QEMU embedding still requires a new release run.

### 9.8 Offline build target and persistent worker stack initialisation (2027-01-02)

- **Offline build path:** preserved the restored `tools/build-release.sh` (restored by `44fbca7`); the Makefile no longer describes it as removed/obsolete.
- **Make target:** added the explicit phony `x64-linux` alias to the existing `$(DESTDIR)/lzcc-x64-linux` file target. The output-file target and filename alias remain unchanged.
- **SIGSEGV investigation:** the uploaded trace shows the compiler running on the persistent large-stack worker and creating the parallel pool. The fault address is `0x1c5`; strace has no faulting instruction or stack trace, so it does not identify the exact invalid dereference.
- **Concrete race fixed:** `persistent_worker()` previously called `pthread_create()` before assigning `PersistentWorker::bytes`, while the new thread immediately reads that field to initialise its stack guard. It now stores the requested stack size before creating the thread; the unsynchronised post-start write is removed.
- **Validation:** source diff is limited to the target alias/comment and worker initialisation order. Static read-back can verify the edits, but the reported signal-11 reproduction and ASan run are still required before attributing the crash to this race or calling the crash resolved.

### 9.9 One-target release aliases (2027-01-02)

- **Make targets:** replaced the one-off `x64-linux` alias with static pattern rules for every normal release target. The `HTARGETS`, Windows, and WASI groups map to their existing output-file targets, including the `.exe` and `.wasm` suffixes.
- **Build behavior:** requesting one short target builds only its corresponding normal asset and dependency graph; it does not depend on `all` or the full release asset list. Existing filename aliases and output-file recipes are unchanged.
- **Validation:** tested the exact GNU Make static-pattern syntax against all six target names with `make -n`; each resolved to its intended single output-file target.

### 9.10 Futex/SIGSEGV trace audit (2027-01-02)

- **Trace interpretation:** the final futex syscalls are still blocked when the crashing thread invokes `exit_group(4)`; strace reports them as `?` because the process is terminating. Earlier `FUTEX_WAIT` returns of `EAGAIN` and `FUTEX_WAKE` returns of zero are valid outcomes, not on their own a wakeup failure.
- **Syscall ABI:** `src/rt/os/linux.c` uses matching `FUTEX_WAIT` (`op=0`) and `FUTEX_WAKE` (`op=1`) operations, without `FUTEX_PRIVATE_FLAG`. The unflagged operations are needed for process-shared pthread condition variables; this is not a mismatched wait/wake key.
- **Wait/notify review:** the compiler's C++ condition-variable path links stack waiter nodes under its condition mutex, detaches and marks them before waking, and rechecks waiter state after futex returns. No specific lifetime or lost-wakeup defect was established by source review.
- **Kernel correlation:** upstream commit `f35e3b5784221654f9cdbd6222275a7fa203f6c3` fixes a private-futex-hash resize race. This runtime uses unflagged shared futex operations, so that fix is not a direct explanation for the observed crash.
- **Status:** no futex code changed. The previous persistent-worker stack-size ordering fix is independent and is not considered a fix for this SIGSEGV. Isolation should compare `FTLC_JOBS=1`, `FTLC_THREADS=1`, and both together, with a GDB backtrace captured before the program's SIGSEGV handler exits.



### 9.11 Independent LZCC merge comparison and 2 MiB mmap/SIGSEGV investigation (2027-01-02)

- **Branch baseline:** `devel6` is at `f35068495e968f65cd5284259f51f26c74e83d66`. The independent `lzcc` branch is `c5f1817`; relative to `devel6`, Git reports the branches diverged from `b4d0130`, with 81 commits unique to `lzcc` and 456 unique to `devel6`. This is not a small cherry-pick range; compare by behavior and file intent.
- **Relevant worker difference:** `devel6` contains `5ea9917` (`fix: initialise compiler worker stack before start`): `PersistentWorker::bytes` is assigned before `pthread_create()`. The independent `lzcc` branch still starts the thread in the static initializer and assigns `w->bytes = bytes` only after thread creation. Keep the `devel6` ordering; do not port the older race.
- **Mmap/arena comparison:** the `Arena` allocator and its `map_aligned_chunks()`, `map_chunk()`, `new_arena_chunk()`, and `release_arena_chunk()` paths are identical in the two branches. No mmap implementation change from the independent branch is identified for porting.
- **Trace correlation:** `arena_chunk_size` is exactly 2 MiB. `release_arena_chunk()` calls `munmap(m, size)` for that chunk size. Its two direct callers are `Arena::~Arena()` and `Arena::refill_alloc()` when a previously retained chunk is replaced by a differently sized allocation after arena reuse. Therefore the three 2 MiB unmaps are consistent with arena chunk release, but strace alone does not distinguish teardown from chunk replacement or prove that a chunk was released twice.
- **Fault-address qualification:** the reported `SEGV_MAPERR` address `0x1c5` is not in any of the three unmapped high-address ranges. It indicates a near-null invalid access, not a direct instruction fetch/read/write at one of those unmapped chunk addresses. A stale pointer or allocator corruption could still be upstream of that invalid pointer, but that relationship is not established.
- **Investigation plan before changing allocator behavior:**
  1. Identify whether the release calls are from arena destruction or `refill_alloc()` chunk replacement, and record the releasing thread, chunk address, size, and arena epoch.
  2. Audit `bump_arena_epoch()` boundaries and the lifetime of arena-backed objects captured by or returned from worker jobs; verify that no pointer survives the epoch in which its owning arena can recycle storage.
  3. Obtain the faulting instruction and per-thread backtraces with the debugger stopping on SIGSEGV before FTLC's signal handler runs; correlate the faulting thread with the arena release events.
  4. Use the existing arena diagnostic/ASan build path where practical, and isolate with single-job/single-thread runs. Do not treat a clean ASan result as proof if the tested build bypasses the mmap arena.
  5. Commit an allocator or worker-pool fix only when the ownership/lifetime defect is identified. Do not disable `munmap()` or change the 2 MiB mapping strategy merely to suppress the symptom.
- **Status:** source comparison and syscall-to-allocator correlation are complete. No new compiler source fix is justified yet; the exact faulting instruction and the caller of the three unmaps remain unobserved.


### 9.12 LZCC executable-name isolation for internal backend re-entry (2027-01-02)

- **Maintainer clarification:** the same compiler binary works under the `ftlc` name but faults when invoked under the `lzcc` name. This directs the investigation to the basename-selected LZCC driver path, not to an independently established mmap defect.
- **Dispatch correction — `6f5f604`:** `main_on_large_stack()` now reads `LZCC_BACKEND` before applying basename detection. When the marker is present, `argv[0]` cannot set `invoked_lzcc`, `lzcc_cli_mode`, or `cli_display_name`. The backend marker still sets `lzcc_build_mode`, and the backend path still bypasses `lzcc_driver()`. A normal top-level invocation named `lzcc` continues to select the public GCC-compatible driver.
- **Subprocess identity correction — `3a9082f`:** `lzcc_run()` now launches the internal compiler with `argv[0] = "ftlc"`, regardless of the installed executable name. It continues to execute the same binary via `/proc/self/exe` and passes `LZCC_BACKEND=1` in the child environment. Thus the public driver's name is no longer propagated into its internal FTLC backend process; backend mode is conveyed explicitly by the environment marker.
- **Intended dispatch states:**
  - Top-level `lzcc`, without `LZCC_BACKEND`: public LZCC driver selected.
  - Internal child, with `LZCC_BACKEND=1`: FTLC compiler path selected, LZCC build mode retained, public wrapper bypassed, and neutral `argv[0]` used.
  - Top-level `ftlc`, without `LZCC_BACKEND`: original FTLC compiler path unchanged.
- **Static verification:** read back both changed files from the pushed branch. Confirmed the backend marker is checked before basename selection; the marker still enables `lzcc_build_mode`; it disables the public driver; internal subprocess arguments replace the parent `argv[0]` with `ftlc`; and the child environment still contains `LZCC_BACKEND=1`.
- **Runtime status:** no local compiler build or real-hardware reproduction was available during this source-edit session. The changes directly remove the inherited `lzcc` basename from internal backend dispatch, but the original signal-11 reproduction must still be rerun on the affected machine before marking the crash fixed. Do not infer that the mmap allocator itself was defective from the earlier unmaps.
- **Scope:** only `src/driver/main.cpp`, `src/driver/lzcc.cpp`, and this log were changed. No allocator, mmap, futex, or worker-pool behavior was altered.


### 9.13 Product-facing build, test and release identity (2027-01-02)

- **Runtime confirmation:** the maintainer confirmed that the executable-name/backend re-entry fix in `9.12` resolved the real-hardware SIGSEGV. The source change is accepted as the fix.
- **Product naming decision:** the native delivered compiler is LZCC. Native release binaries, test executables, bootstrap-cache executable names, and test packages should use the `lzcc` identity. Internal self-hosting stages (`stage0`–`stage3`) remain neutral stage names so they continue to invoke the FTLC compiler path while building the compiler itself.
- **WASM exception verified:** `src/driver/main.cpp` includes the LZCC driver only under `!defined(__wasi__)`; its WASI branch provides a stub that reports the LZCC driver is unavailable. Therefore WASI-hosted compiler artifacts must retain the `ftlc-*.wasm` prefix. The existing target-name logic in the Makefile, build action, and `tools/build-release.sh` already preserves this exception; add an explanatory comment and do not rename these assets.
- **Test split:** the general language/issue suite and LZCC compatibility, C++ object, dynamic-loading, and daemon suites should run against the actual `lzcc` executable. The existing `tests/driver.sh` specifically exercises FTLC-only command-line entry points such as `run` and `--facts`; keep that suite on the same product binary through an explicit `--driver=ftlc` launcher, rather than copying the binary to an `ftlc` filename and accidentally testing a different default personality.
- **Planned files:** Makefile; `.github/actions/build-compiler/action.yml`; `.github/workflows/dotests.yml`; `.github/workflows/release.yml`; `tools/build-release.sh` (WASM-prefix rationale); and `tools/jit-api-check.sh` (LZCC product invocation wording).
- **Expected end state:** native release outputs and their checksums remain `lzcc-<target>`; the dotests package is the exact `lzcc-x64-linux` product binary; bootstrap artifacts are cached as `seed/lzcc`; tests do not copy the product binary under the `ftlc` name; WASI assets remain `ftlc-wasm32-wasi.wasm` and `ftlc-wasm64-wasi.wasm`.


### 9.14 LZCC product identity changes committed (2027-01-02)

- **Maintainer confirmation:** the maintainer confirmed the executable-name/backend re-entry fix from `9.12` resolved the signal-11 failure on the affected real-hardware machine.
- **Makefile / local build:**
  - The default bootstrap executable and stage-2 cache copy are now `seed/lzcc`.
  - The native x64 test binary is materialized as `build/lzcc` from `lzcc-x64-linux`, and the test package copies that exact LZCC product binary.
  - Product-facing language, compatibility, C++ object, dynamic-loading, and daemon suites use the LZCC executable identity.
  - The FTLC-only `tests/driver.sh` cases exercise `run` and other FTLC CLI behavior. They now use a small `build/ftlc-driver` launcher that invokes the same LZCC binary with explicit `--driver=ftlc`; there is no misleading second compiler copy renamed to `ftlc`.
- **GitHub Actions:**
  - The shared build action identifies itself as the LZCC build action and defaults to `seed/lzcc`.
  - `dotests.yml` builds/tests/packages `build/lzcc`, explicitly checks its `lzcc` version banner, and uses the FTLC override launcher only for FTLC-specific driver tests.
  - The dotests cache prefix was changed to `lzcc-tests-` so a cache containing only the old `seed/ftlc` filename cannot be restored as the new LZCC seed.
  - `release.yml` now restores/saves the `lzcc-` cache namespace and materializes `seed/lzcc`.
- **Scripts:** `tools/build-release.sh` documents the WASI prefix exception; `tools/jit-api-check.sh` now documents `lzcc` as its compiler argument.
- **WASM decision, checked against source:** `main.cpp` excludes `driver/lzcc.cpp` under `__wasi__` and supplies an unavailable-driver stub instead. Consequently, WASI compiler assets deliberately remain `ftlc-wasm32-wasi*.wasm` and `ftlc-wasm64-wasi*.wasm`; native release targets use `lzcc-` names. The Makefile, shared build action, release script and release notes retain this distinction.
- **Static verification:** the pushed versions of the Makefile, both workflows, shared build action, release script, JIT API script, and WASI dispatch source were read back from `devel6`. The Makefile test recipe was checked for correct shell-variable escaping, including its daemon-test invocation. Remaining `ftlc` references in product build/test files are intentional: WASI artifact names, FTLC-specific `--driver=ftlc` test invocation, and descriptive text.
- **Runtime status:** GitHub Actions was not dispatched from this editing session. The source and workflow changes are committed and statically checked, but the updated `dotests` and release workflows still need their next normal execution to verify end-to-end build, tests, cache restore/save, and asset publication.


### 9.15 Complete LZCC public branding and WASI fallback (2027-01-02)

- **Maintainer direction:** `lzcc` is the public/product name across every release target, including WASI. `ftlc` remains the underlying compiler/personality name where it describes an explicit internal mode or implementation detail.
- **WASI behavior:** rename WASI release assets and all generated paths to `lzcc-wasm32-wasi.wasm` / `lzcc-wasm64-wasi.wasm`. The WASI build still lacks the GCC-compatible LZCC driver implementation. When invoked under an `lzcc` basename (or explicitly requested with `--driver=cc`), dispatch must print exactly `Warning: 'lzcc' driver unavailable, fallback to 'ftlc' mode` and continue through the normal compiler frontend; it must not exit with the old unavailable-driver error. Preserve the `lzcc` banner/program identity.
- **Mode separation:** for that WASI fallback, clear LZCC-specific backend mode while retaining LZCC product display identity. An explicit `--driver=ftlc` already requests fallback and should not produce a redundant warning.
- **User-visible naming:** update visible product names in the version/help/diagnostic paths where practical (not internal identifiers, environment variables, runtime symbols, generated manifest names, historical repository URLs, or the literal `--driver=ftlc` mode selector).
- **Build/release files:** make all target prefixes `lzcc-` in the Makefile, shared build action, release builder script and release notes. The WASI target extension remains `.wasm`; the WASI target is not dropped or hidden.
- **Shell-script audit:** inspect every tracked `.sh` in the compiler repository and the pinned `robang74/lzcc-tests` submodule. Change user-facing product defaults/output paths to LZCC. Keep `FTLC_*` environment variables and source/runtime identifiers unchanged. Tests that intentionally exercise FTLC-only command-line behavior must invoke the same LZCC executable with explicit `--driver=ftlc`, rather than relying on a filename rename.
- **Submodule synchronization:** update the test scripts in `robang74/lzcc-tests` and advance the compiler repository's pinned `tests` gitlink to the resulting test commit, on `devel6`.
- **Verification:** read back all changed shell scripts and workflow snippets, audit the full shell-script list for remaining product-facing `ftlc` defaults or artifact names, and record that runtime/WASI execution requires CI or a WASI runtime if unavailable in this session.
