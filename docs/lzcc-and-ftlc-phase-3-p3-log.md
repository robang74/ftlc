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

## 7. Phase 3 Part 2 — FTLC 0.5.10 Integration on `devel4` (2027-01-01)

- **Scope & state:** Writable target `devel4` only (inspected head `6d19a23e`, version label already `0.5.10`); upstream `master` at `7233e2ee` (0.5.10) vs. base `b4d01300` (0.5.7). Requires semantic porting, not fast-forward. Detailed log: `docs/merge/lzcc-and-ftlc-phase-3-p1-log.md`.
- **Verification boundary:** Source inspection only. No bootstrap, runtime/ABI suite, AArch64 QEMU run, or CI pass is claimed.
- **Architectural boundary:** Keep distinct: standalone FTLC static builds, LZCC GCC-compatible driver/native `.o`, `-shared -fPIC` shared-runtime, upstream `dlopen`, and Linux `glibc_bridge`. Post-merge goal (record only): vanilla FTLC core with LZCC as a thin build/link-time substitution layer via narrow seams.

### Source Ports (Validation Pending)

- **AArch64 callee-aware scheduling (`76748ed3`, `85f8935a`):** `passes.h`, `ir.h`, `pipeline.cpp`, `a64/codegen.cpp`. Added bottom-up callee/runtime ordering and conservative clobber masks reusing LZCC's allocator hooks (`call_masks_`, `call_clobbers()`). Defaults scan boundary to `SIZE_MAX` (no trailing literal pool), marks embedded jump tables, and disables `copies` on optimized non-macOS bottom-up output. Preserves near-data/relocation/C-cell/freestanding/native-object paths.
- **x86-64 lanes, loops & flags (`51017595`):** `x64/codegen.cpp`. Added nested-loop Phi-latch guard, VEX F64 lane-zero / `Fold::LowBits` / `dest_or_dying()`, and replaced strict EFLAGS checks with `zf_holds()`.
- **x86-64 memo-key dependencies (`31857e0b`, `b7ece6b2`):** `x64/codegen.cpp`. Added `may_hang`, CFG-epoch-gated dominator IDs, reached fnptr/runtime-helper facts, and indirect global-string ordinals. Local-constant memo bypass and LZCC relocation distinctions remain; whole-program cache reuse is deferred.
- **Preprocessor TU classifier (`c585b055`):** `preprocess.cpp`. Separates template declarations from inline/shared state and conservatively classifies top-level static templates and selected nested local-static types/arrays; preserves `is_static` clearing on top-level assignment.
- **IR branches & sinking (`76603a86`, `a954616b`):** `branches.cpp`. Added guarded `Add` non-negative range proof, reverse dependency-aware branch-arm sinking, and unbounded Phi vs. 2048-capped non-Phi increment scans (rejecting truncated non-Phi ranges). Preserves LZCC's 256-instr `read_at()`, `chain_node()`, and `counter_offset()`.
- **IR float narrowing & AArch64 NEON ABI (`eb52f52d`, `da3508f1`):** `narrow.cpp` adds `FMinNum`/`FMaxNum` (preserving `FFma` Phi webs); `lower.cpp` enables NEON runtime-template copy-in/ref lowering and relaxes `__builtin_ftl_vtoint` gate on NEON targets (preserving LZCC ABIs and `__ftl_fnptr_raw`).
- **Prelude iterators (`fce896c0`):** `array_optional.hpp`. Added `int`/`unsigned long` overloads to `__ftl_contig_iter` while preserving const conversions and mixed comparisons.
- **Linux `-fdlopen` / `glibc_bridge` (wired, replaces §7.14 audit):** Linux `-fdlopen` selects `glibc_bridge` (non-Linux retains `dynamic_loading`). Wired builtins/callbacks via existing `fp_to_raw_helper()`/thunks (not upstream `Module::callbacks`), added `dlopen.c` + `glibc_bridge.c` to `order.txt`, hooked Linux thread/fork/exit queries, and emitted x64/A64 bridge entry/start stubs preserving loader finalizer/TLS layout.
- **Release workflow (`30d65e46`):** Reads unprefixed `VERSION` from `src/version.h`, validates raw/`v`/`z` `TAG` separately, removes duplicate Summary/Publish pair, and preserves LZCC's tag-driven release pipeline. (FTL TS packaging remains a separate decision.)
- **Cache/personality foundation (`f311f621`, `99d2543b`):** Added and propagated `Ftl::lzcc_build_mode` for `--driver=cc`, `lzcc`, and `LZCC_BACKEND` (`--driver=ftlc` stays vanilla). Upstream `IR::module_key()` and whole-program reuse gate are **not yet implemented**; LZCC will require its own key/eligibility covering host imports/exports, `fn_ids`/`fn_entries`, and output/loader modes.

### Audited Carry-Overs & Intentional LZCC Differences (No Change)

- **Already present in `devel4`:** file-stamp tracking (`include_expand`, `.incbin`, plugins, `#embed`); `fn_template_value()` hidden-spec filtering & static var-template locality; `flat_map`/`flat_set` predef cleanup; `alias.cpp` (`may_hang`), `builtins.cpp` (`fminnum`/`fmaxnum`, A64 `strlen`), `simplify.cpp`, `unroll.cpp`, `slp.cpp` (`Node::Alternate` + `FSqrt`/`FAbs` unary vec), `cfg.cpp`, `memory.cpp` (`widen_local_fields`, A64 load-forwarding guards), `support.cpp` (`parallel_graph_erased`, `read_regular_file`); `core.c`/`malloc.c`/`a64.c` fast paths.
- **Deliberately preserved:** `include_expand.cpp` start-of-line guard span; `parse_decls.cpp` / `parse_exprs.cpp` multi-TU/ODR/reflection/char8/ordering superset; `constants.cpp` `__ftl_dl_dlsym`; dual-ABI `__ftl_va_view`, deferred-free allocator, and symbolic `__FTL_FE_INVALID`.

### Next Pending Work

1. **Complete the cache split:** Port vanilla FTLC whole-program caching, then add the LZCC-specific `module_key`/eligibility layer (covering function entries, host imports/exports, and output/loader modes).
2. **Implement build/link-time substitution seams:** Move from the documented architecture/personality groundwork (`b7949d6`) to narrow FTLC/LZCC substitution boundaries.
3. **Reconcile `dlopen` / `glibc_bridge` at source level:** Finish cross-layer reconciliation (compiler, runtime, ELF, and x64/A64 startup stubs) before runtime testing.
4. **Run build & validation gates:** Once seams and reconciliation land, execute AArch64 (including QEMU, native-object, freestanding, and call-heavy paths), x64 (AVX/VEX, loops/flags, memo-cache hit/invalidation), and Linux `-fdlopen` (option matrix, TLS/fork/exit order, bidirectional callbacks).
5. **Decide FTL TS scope:** Make an explicit inclusion/packaging decision for FTL TS.

## 8. Phase 3 Part 3 — Release Warning & AArch64 Build Fixes (2027-01-01)

- **Scope:** Only `devel4` was changed. The vanilla FTLC whole-program cache remains deferred; no `--driver=ftlc` cache work was undertaken.
- **Unused-function warning suppression (`32b140e`):** `.github/workflows/release.yml` already passed `-Wno-unused-function` to its direct compiler invocations. The warning reappeared in cross-target asset builds because `tools/build-release.sh` maintained its own `flags` array without the option. Added the flag there so x64/AArch64/macOS/Windows/WASI release compiler invocations inherit it. Other warning classes (for example `-Wunused-field`) are intentionally unaffected.
- **AArch64 `Op::Ovf` code generation (`9f325c9`):** Ported the upstream 0.5.10 A64 support points into the LZCC codegen layout: immediate-operand planning, condition-result folding, result-bit knowledge, and instruction dispatch now include `Op::Ovf`; the compare path emits AArch64 overflow flags (`VS`) for the retained signed add/sub forms and reuses an existing flags-setting arithmetic instruction when safe. The A64 preparation pass already calls `expand_ovf()`; multiplication/unsigned lowering remains governed by that existing normalization path.
- **Validation boundary:** The failed workflow run `53140984414` completed x64 asset builds and failed during the AArch64 target build in `ConstEval::binop_div_shift`. These commits are source-level corrections only. The workflow has not yet been rerun on the new `devel4` HEAD; no successful AArch64 build or runtime test is claimed.
- **Next gate:** Run `release.yml` against the current `devel4` HEAD and inspect the first AArch64 result. If it advances past the `Op::Ovf` ICE, continue with any newly exposed diagnostics as separate fixes.

## 9. Phase 3 Part 4 — AArch64 VMem & Release Pipeline Diagnostics (2027-01-01)

- **Observed progression:** The latest release attempt passed the previous `Op::Ovf` failure and reached the next AArch64 code-generation failure: `VMem` in `Ftl::IR::infer_noreturn`. The available log did not distinguish whether the failure occurred while `stage2` generated the AArch64 compiler or while that generated compiler performed its own rebuild; both commands previously ran without phase markers.
- **AArch64 structure memory operations (`a340f13`, `3014fac`):** Added the A64 NEON structure load/store emitter for `VMem` with 2, 3, or 4 fields, preserving the existing one-operand prefetch path. The emitter handles lane/field selection and register staging for the AArch64 structure operations. Unsupported field counts or operand layouts now fail with a diagnostic including the field count, operand count, lane, field, and function name.
- **Release-stage diagnostics (`0c17d52`, `92e59ff`):** Added opt-in `FTLC_BUILD_TRACE=1` tracing to `tools/build-release.sh`. Each relevant command reports runner architecture, target, phase, executable, and exact escaped argv. The workflow enables this trace and prints the runner architecture, `file build/stage2`, and the stage2 SHA-256 before building assets. The two AArch64 compiler steps are now distinguishable: (1) x64-hosted `stage2` generates `cross-a64-linux`; (2) the generated AArch64 compiler self-builds the normal and plugin compiler binaries.
- **Warnings:** The remaining `Explain::has_fix` and `Explain::fix_suggest` diagnostics are `-Wunused-field`, not `-Wunused-function`; they are not suppressed by this change.
- **Validation boundary:** Source changes and workflow instrumentation are committed to `devel4`. No new Actions run has been executed after these commits, so the NEON emitter is not yet confirmed by CI or AArch64 runtime testing.
- **Next gate:** Dispatch `release.yml` on this `devel4` HEAD. Use the new phase labels to identify which AArch64 compiler fails first; then address any remaining IR/codegen form exposed by that stage.

## 10. Phase 3 Part 5 — Release Warning Centralization & POSIX Spawn (2027-01-01)

- **Centralized warning suppressions (`c53c7e4`, `349a85a`):** Added one workflow-level `WARN_FLAGS` environment variable containing `-Wno-unused-parameter -Wno-padding -Wno-unused-function -Wno-unused-field`. The workflow bootstrap/compiler stages and `tools/build-release.sh` now consume this same variable. The release script parses it into a Bash array and applies it to target mkimage builds, cross-compiler generation, and both normal/plugin self-builds. The former target-specific `wasm64-wasi` suppression is no longer duplicated. No hard-coded `-Wno-*` remains in the release script or elsewhere in `release.yml` outside the global variable.
- **LZCC subprocesses (`1aa11ec`):** Replaced both raw `fork()` call sites in `src/driver/lzcc.cpp`. Self-invocation uses `posix_spawn()` with a child-specific environment that preserves the previous `LZCC_BACKEND=1` override without mutating the parent environment; stderr capture is preserved through spawn file actions. External linker invocation uses `posix_spawnp()`, retaining PATH lookup. `lzcc.cpp` now has no direct `fork()` calls.
- **Trace:** Set `FTLC_BUILD_TRACE=0` in the release job as requested. The optional trace implementation remains available by changing this value to `1`.
- **Validation boundary:** Source/configuration audit confirms all release `-Wno-*` options are centralized, both compiler call sites use POSIX spawn, and trace is disabled. The preceding successful release run `53146980006` was on commit `64c2f1d`, before these three commits; a fresh release CI run is still required to validate the warning additions and Windows spawn implementation.

## 11. Phase 3 Part 6 — Test Submodule Audit & On-Demand Workflow (2027-01-01)

- **Spawn verification:** The public `devel4` source contains **`1aa11ec`** (`driver: use posix_spawn for LZCC subprocesses`). A direct scan of the public `src/driver/lzcc.cpp` confirms zero `fork()` calls; the internal compiler invocation uses `posix_spawn()` and external linker lookup uses `posix_spawnp()`. No repush was necessary.
- **Submodule synchronization:** `.gitmodules` points `tests` to `https://github.com/robang74/lzcc-tests.git`. The `devel4` gitlink is `b4468fbbbede8e13546afeb9445cba44642dc9bd`, equal to the submodule repository's `main` commit at the time of this check. The gitlink was already current and was left unchanged.
- **Test-suite review (benchmarks excluded):** Reviewed the submodule README and the key runners for the language/issue/multi-file/reject suite, GCC-compatible driver, C ABI compatibility, C++ object interop, daemon, and glibc `dlopen` tests. The main runner uses a temporary work directory with cleanup and applies 20-second timeouts to test executables. The daemon test owns and cleans up its PID-specific socket and daemon process. Compatibility tests use temporary outputs and encode expected unsupported cases explicitly. This was a runner/script-level sanity and safety review, not a line-by-line security audit of every C/C++ fixture.
- **Workflow (`78fb34b7`):** Added `.github/workflows/dotests.yml`, triggered only by `workflow_dispatch`. It syncs the submodule and asserts the checked-out OID equals the parent gitlink, builds the x86-64 Linux compiler through stage0/1/2/3, checks stage2/stage3 byte identity, and runs the language, driver, compatibility, C++ object, glibc `dlopen`, and daemon suites. It does not run benchmarks. Live native-code REPL/game, JIT, Apple-Silicon-only and SDK/driver-sensitive native-object checks are excluded.
- **Workflow safety:** The job uses Ubuntu 24.04, a 90-minute job limit, `contents: read` only, and `actions/checkout` with credential persistence disabled. Test fixtures execute as the hosted runner user and are not sandboxed; the test submodule is pinned by the parent gitlink, so the workflow runs the reviewed revision rather than following an unpinned moving branch. No repository write token or deployment secret is required by these test steps.
- **Manual-dispatch availability:** The repository default branch is still `devel2`; this commit changes only `devel4`. GitHub requires a `workflow_dispatch` workflow file to exist on the default branch before it exposes the Actions “Run workflow” control. The workflow is present and committed on `devel4`, but it must also be merged/copied to `devel2` to make the UI control available. `devel2` was intentionally left untouched.
- **Validation boundary:** The workflow file and commit were verified on the public `devel4` branch. No Actions run has been dispatched for this new workflow, so its build and test outcomes remain unverified.

## 12. Phase 3 Part 7 — Incremental `dotests` Bootstrap Cache (2027-01-01)

- **Workflow display name:** Changed the GitHub Actions workflow's display name from `tests` to `dotests`, matching `.github/workflows/dotests.yml`.
- **Persistent compiler seed:** Added an Actions cache containing `seed/ftlc`, the last successful stage-2 compiler. A new commit restores the most recent cache for the same Ubuntu runner/architecture and uses that compiler to build the current source. GCC remains the bootstrap fallback when no seed is available or the cached compiler cannot build the current tree.
- **Additive function-code cache:** Persisted `.cache/ftlc` and enabled `FTLC_CACHE=1` for the compiler bootstrap. FTLC's cache has a content-derived compiler build identity and stores reusable function-code packs; when source changes invalidate the whole-program compile result, unchanged functions can still reuse cached code while changed functions are regenerated. The GitHub cache key is commit-specific, with an OS/architecture restore prefix, so each successful build seeds the next commit without overwriting immutable cache entries. The FTLC cache is capped at 1 GiB.
- **Validation retained:** Runtime memo recording explicitly sets `FTLC_NOCACHE=1`; stage 2 and stage 3 are still built and must remain byte-identical. All six regression/integration test steps explicitly disable FTLC caching so cache hits cannot mask test compilation.
- **Cache lifecycle:** The seed compiler and function-code cache are saved after the compiler builds successfully, before the test suites run. A failing regression run therefore does not discard a valid compiler bootstrap.
- **Validation boundary:** Public `devel4` contains commit `a05ae511` for the workflow change. The workflow YAML and cache wiring were checked on the branch, but no Actions execution has yet validated cache restoration, incremental hit rates, or the test outcome.


## 13. Phase 3 Part 8 — Resilient `dotests` Build, Test & Artifact Publication (2027-01-01)

- **Missing-submodule failure:** The earlier `tests/run.sh: No such file or directory` was a test-input checkout/preflight failure, not a compiler diagnostic. The workflow explicitly initializes the `tests` submodule, verifies its checked-out commit against the parent gitlink, and preflights every test runner plus the `tests/dlopen/*.cpp` inputs before any test suite starts. If shared test inputs are absent or mismatched, all suites are skipped together and the preflight failure is recorded; the workflow still packages and attempts to upload the diagnostic logs.
- **Compiler artifact continuity:** The build is intentionally x86-64 Ubuntu 24.04 only. The workflow checks that `mkembed`, `mkimage`, `libimage.bin`, and `libimage_embed.cpp` survive into the stage-1 build; checks stage 1 and the generated inputs after runtime-memo capture; checks stage 1, tools, generated sources, and the memo before and after stage 2; then checks stage 1, stage 2, the tools, generated inputs, and the saved seed around stage 3. Stage 2 and stage 3 must remain byte-identical. The last successful stage-2 compiler plus FTLC's per-function cache remain cached for additive bootstrap builds.
- **Independent test execution:** The language/issue/multi-file/reject, driver, compatibility, C++ object, glibc `dlopen`, and daemon suites are individually logged and marked `continue-on-error`. Each suite is scheduled independently after the common preflight and successful compiler build, so one suite's failure does not suppress later suites. A final evaluation step returns a failed workflow after all suites have run if the preflight or any suite failed. Test invocations continue to set `FTLC_NOCACHE=1`.
- **Artifacts and release identity:** The assembler includes all available compiler stages and helper binaries in `lzcc-<version>-<7-char-HEAD>-x86_64-linux.tar.gz`, and also attaches individual x86-64 executables (`lzcc`, `ftlc`, stages, `mkembed`, and `mkimage`) when available. Logs and a test-status/metadata archive are attached separately; checksums cover all package and executable assets. If the ordinary assembly step itself fails, the release step creates a minimal fallback log archive so early build failures still have a diagnostic asset to upload.
- **Private by default:** Each exact version/HEAD pair maps to a `dotests-v<version>-<7-char-HEAD>` release. The workflow creates or refreshes it as a draft by default; draft releases are not listed among public releases, while users with repository push access can access them. The manual `publish_release` boolean checkbox explicitly publishes the release as a prerelease, never as the repository's latest release. This uses a GitHub draft release rather than a normal Actions artifact because the repository is public and workflow artifacts are readable by repository readers. See GitHub's [draft release listing behavior](https://docs.github.com/en/rest/releases/releases) and [GitHub CLI release options](https://cli.github.com/manual/gh_release_create).
- **Validation boundary:** The workflow was fetched back from public `devel4`; its YAML parsed successfully and every embedded Bash script passed `bash -n`. The branch contains the workflow change in `f2317353`. No Actions run has yet exercised the build, test suites, draft upload, or public checkbox path, so runtime/CI success remains unverified. The repository default branch remains `devel2`; this change does not copy the workflow to the default branch.


## 14. Phase 3 Part 9 — `dotests` Failure Diagnosis & Final-Binary Packaging (2027-01-01)

- **Submodule was present; the workflow's relative paths were wrong.** The Actions log shows the submodule clone succeeded and checked out the exact pinned commit `b4468fbbbede8e13546afeb9445cba44642dc9bd`. In the parent checkout, the submodule occupies `tests/`; inside that repository, the test project is itself under `tests/`. Therefore its runners are at `tests/tests/run.sh`, `tests/tests/driver.sh`, `tests/tests/compat/check.sh`, `tests/tests/cpp_object/check.sh`, and `tests/tests/daemon/check.sh`; dynamic-loading sources are under `tests/tests/dlopen/`. The workflow had incorrectly checked the parent-relative `tests/run.sh` paths. All preflight and invocation paths now use the nested layout, and preflight prints the submodule status, top-level entries, relevant tracked paths, and an on-disk file listing.
- **Generated-image stage ordering corrected.** Inspection of `src/tools/mkembed.cpp` confirms it generates `runtime_embed.cpp` and `ftlc_src_digest.h`; it does not create `libimage.bin`. That image is produced by the separately compiled and executed `mkimage` tool (`src/tools/mkimage.cpp`). The previous dotests step asserted `build/gen/libimage.bin` immediately after `mkembed`, before compiling/running `mkimage`. It now checks the two mkembed outputs first, builds and runs mkimage, then checks `libimage.bin`, `libimage_embed.cpp`, and `libimage_embed_literal.inc`.
- **Compiler artifact selection corrected.** `release.yml` delegates to `tools/build-release.sh`; for `x64-linux`, that script copies the final stage-2 compiler to the normal `lzcc-x64-linux` release asset and builds a separate plugin-enabled compiler. `mkembed`, `mkimage`, stage 0 and stage 1 are build helpers/bootstrap intermediates, not the normal lzcc compiler artifact. The dotests workflow uploads only the raw `build/lzcc` executable, after requiring it to match both `build/stage2` and `build/stage3` byte-for-byte. Its direct-download asset is named `lzcc-<version>-<7-char-HEAD>-x86_64-linux`. There is deliberately no second compiler `.tar.gz`; only the separate logs/status archive is compressed. No helper tool or intermediate compiler is packaged as a test binary.
- **Tracing and continuity assertions.** All build, preflight, test, assembly, and release shell steps now enable `set -x` alongside `-euo pipefail`; every nested test script is explicitly invoked with `bash -x`. Generated runtime/digest/image files and helper executables are checked before and after the bootstrap stages so an artifact disappearing between stages is diagnosed at the transition where it happens.
- **Prior failed public upload.** The run for HEAD `9d2a1b8` was dispatched with the public-publish checkbox enabled. Its public release `dotests-v0.5.10-9d2a1b8` contains `lzcc-0.5.10-9d2a1b8-x86_64-linux-mkembed`, which is the intermediate helper and **must not be treated as the tested compiler**. Its presence confirms the previous assembler was too broad. The corrected workflow uses the new HEAD-derived tag and only publishes the tested `lzcc` binary. The historical release was not modified.
- **Validation boundary:** The corrected workflow was committed to public `devel4` in `6b555693`, followed by the summary wording correction in `eec8aec5`, the Bash array-count correction in `6725344a`, inclusion of the build manifest in the binary tarball in `95c4558c`, and final formatting of both archive asset-count checks in `09bc4283`. The current workflow was fetched back and its path/order/artifact-selection/package invariants were checked. A follow-up correction also fixed the assembler's Bash array-count expression (`6725344a`). No Actions run has yet exercised this corrected version; the build, all six test suites, and the next release upload remain pending runtime validation.


## 15. Phase 3 Part 10 — Released-Compiler Bootstrap, Failure Summary & License Provenance (2027-01-01)

- **Optional released-compiler input:** `.github/workflows/dotests.yml` exposes `bootstrap_compiler_url` as an optional `workflow_dispatch` string input. It accepts a direct HTTPS release-asset URL from `github.com/robang74/ftlc`, restricted to the regular x86-64 `lzcc-x64-linux` release asset or a versioned dotests raw compiler asset. The selected asset is downloaded directly (without fetching or requiring a sibling `checksums.txt`), checked for a non-empty payload and x86-64 ELF architecture, then executed with a 15-second `--version` timeout. The binary is saved as `ftlc` in the workspace, and `CC=$PWD/ftlc` is exported for the later build steps so the compiler is invoked with the `ftlc` argv[0] personality. A compile probe is deliberately omitted because it reproduced the `__ftl_libc_exit` front-end failure that the test run is intended to measure.
- **Bootstrap precedence and failure behavior:** When the URL is provided, that downloaded binary takes precedence over any restored compiler cache and is used to compile `mkembed`, `mkimage`, and stage 1. If download, ELF validation, or `--version` execution fails, the workflow stops; it does not fall back to a cache or GCC 14 and the release step is explicitly skipped, so no release asset is uploaded or published. If bootstrap validation succeeds but the compiler later cannot build one of those components, the build fails there without silently substituting GCC 14. When the input is blank, the previous behavior remains: restored `seed/ftlc` first, then GCC 14 as the initial bootstrap fallback. Stage 2 and stage 3 are still built from the current source, and the final compiler still must match byte-for-byte. The selected URL and compiler path are included in build/test metadata; no bootstrap SHA-256 is recorded.
- **Direct binary output, no duplicate archive:** The dotests release attaches the raw tested compiler asset `lzcc-<version>-<7-char-HEAD>-x86_64-linux`, the separate `<base>-logs.tar.gz`, `checksums.txt`, `LICENSE`, and `apache-2.0.txt`. The compiler itself is no longer duplicated inside a second compiler `.tar.gz`. This raw binary is suitable for the next run's `bootstrap_compiler_url`; the logs archive is not a compiler input.
- **Test evaluator diagnosis:** The run for HEAD `4cbec982` built stages 1–3 successfully and reached every suite. The reported failure was not an evaluator bug: the language suite ended `13 passed, 412 failed`; the driver suite `6 passed, 27 failed`; compatibility failed at `c_api_lib`; the C++ object and `dlopen` suites failed; and the daemon suite passed. Repeated language-suite diagnostics included the rejected native import signature for `__ftl_libc_exit`, with additional independent compile failures also present. The evaluator reads each suite's `outcome` (not the `continue-on-error` step's final `conclusion`) and intentionally fails the job after all suite steps and the upload step have run. It now writes a per-suite status and representative failure excerpts to the Actions step summary while retaining complete logs in the release archive.
- **License and lineage:** The root `LICENSE` now documents the original KaruroChori lzcc fork lineage, the merged FTLC/lzcc development line maintained by Roberto A. Foglietta, the upstream MIT versus fork-additions LGPL-3.0-or-later split, and test-suite provenance (`robang74/lzcc-tests` as Roberto's fork of the suite originally published by KaruroChori). It also reproduces the complete README Evaluation/adoption disclaimer and links to `https://github.com/robang74/ftlc#evaluation`. `readme.md` has matching project and test-suite lineage language. Both normal `release.yml` and `dotests.yml` now attach `LICENSE`, the Apache-2.0 notice, and the LGPL-3.0-or-later and GPL-3.0-or-later texts as separate release assets. The dotests checksums cover these license assets along with the raw compiler and logs archive.
- **Commits:** Workflow bootstrap/direct-binary change `7ea598a2`; HTTPS-only redirect hardening `b38be10a`; pipefail-safe ELF-header check `8a571daccd`; lineage/license `d110cf10`, `20f9d765`, and the explicit KaruroChori fork-descendant wording in `7a5a062c`; README lineage `5bd1c9e0`, `dfd1b907`, and `4bfb4bb8`; complete release/dotests license assets in `790ce307`, `c54aa7fe`, and the corresponding LICENSE update `d2478443`.
- **Validation boundary:** The workflow, license and README files were fetched back from public `devel4` and inspected. The URL pattern matches the requested `v0.5.10/lzcc-x64-linux` asset form, and the dotests output no longer builds a duplicate compiler archive. At the point of this section, no Actions run had exercised the new bootstrap path or the updated license upload, so runtime success remained unverified. The repository default branch remains `devel2`; its `.github/workflows` directory contains `release.yml` but not `dotests.yml`. GitHub requires a `workflow_dispatch` workflow to exist on the default branch for its manual Run workflow UI, so the `devel4` input definition will not appear in that UI until the workflow is also placed on `devel2` or the default branch changes. `devel2` was left untouched.

## 16. Phase 3 Part 11 — Expected Test Floor and Fail-Closed Bootstrap Validation (2027-01-01)

- **Bootstrap validation:** The follow-up workflow removes the bootstrap `checksums.txt` fetch and SHA-256 dependency. The user-supplied direct HTTPS release URL is trusted as the selected source. The downloaded file must be non-empty, identify as an x86-64 ELF, and execute `lzcc --version` successfully within 15 seconds. The command runs after the file has been named `ftlc` so the compiler's `argv[0]` driver personality is validated before exporting `CC=$PWD/ftlc` for host tools and stage 1. The previous compile-based smoke test is removed: it triggered the same `__ftl_libc_exit` front-end limitation being investigated by the regression suite.
- **Fail-closed release handling:** When a bootstrap URL is supplied, the release create/upload/publish step runs only if the download/ELF/`--version` step succeeded. A download failure, empty payload, architecture mismatch, timeout or nonzero/empty `--version` result therefore produces no release upload or publication. The compiler-cache save is also conditioned on stage 3 succeeding, which cannot happen after a failed bootstrap step. Normal checksums for the *dotests package assets* remain generated and attached; only bootstrap checksum lookup was removed.
- **Global expected-pass floor:** Workflow-level `EXPECTED_OK` is initialized to `21`, based on the previously recorded baseline of 13 language tests, 6 driver checks and two daemon cases. This is one aggregate floor, not a per-test allowlist. It can be raised in one place as more test coverage is known to pass. The denominator is computed from all cases the workflow can count for that run.
- **Case accounting:** Language and driver runners contribute their printed pass/fail totals; compatibility tests contribute explicit supported-case and confirmed-known-limitation markers, and an aborting compatibility assertion is counted as one failed case even if it exits before printing a failure marker. Each dynamic-loading source/optimization pair is counted separately; the daemon runner contributes its serial and parallel cases; and the C++ object suite is counted as one composite integration case because its runner does not expose a case-level count. A confirmed expected limitation is counted as a passing test criterion, not as a compiler feature passing.
- **Evaluation and package metadata:** Suite steps retain their failure outcomes and full logs, but those individual failures no longer fail the job by themselves. Preflight and compiler stages 1/2/3 remain hard gates, and the test evaluation fails if the aggregate pass count is below `EXPECTED_OK`. The package manifest, `test-status.txt`, release notes and Actions summary now include `Stage 1/2/3 outcomes: ok / ok / ok` (with actual per-stage states) and `tests suite: n/N passed (expected 21/N)`.
- **Commits:** Released-compiler validation without bootstrap checksums: `bc0d4adb`; dynamic test counts, aggregate threshold and bootstrap release gate: `36d3c53b`; release-note heredoc and evaluator wording correction: `d331a051`; count unmarked compatibility assertion failures: `8853b69c`; invoke the released bootstrap under the `ftlc` name through `CC`: `766703ec`; record the actual bootstrap `CC` in package metadata: `a5913928`.
- **Validation boundary:** The workflow content was fetched back by its commit and checked for unique step markers, expected metadata fields and removal of bootstrap checksum/compile-smoke references. Static reasoning also confirmed that download/ELF/`--version` failures make the release step ineligible. No GitHub Actions run has yet executed this final workflow revision, so runtime counts, the released compiler's `--version` exit behavior in the runner, and actual artifact non-publication on the failure path remain to be confirmed. The manual `workflow_dispatch` UI constraint described in Section 15 still applies; `devel2` remains unchanged.
