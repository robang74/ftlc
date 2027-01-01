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
3. `devel4` is the sole authorized writable target. Re-fetch its head before each write and use ordinary fast-forward commits; do not force-push or rewrite history.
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

### 6.1 Baseline and branch discipline (2026-12-31)

- Historical target for this section: `devel3` only. These entries record the branch name used during the 2026-12-31 work; they are not current write instructions.
- Upstream source of changes: `master`, now carrying FTLC 0.5.10. The current authorized integration target is `devel4`.
- The branch comparison reports `devel3` and `master` as diverged, with their common ancestor at `b4d0130` (the FTLC 0.5.7-era baseline). This is an integration of upstream changes on top of the LZCC fork, not a fast-forward.
- The upstream release notes identify material changes in 0.5.8 (dynamic shared-library loading and callback bridging; multi-source TU static-entity handling), 0.5.9 (FTL TS tooling and source-based upgrades), and 0.5.10 (AArch64 code generation, register allocation/instruction selection, optimizer correctness, cache invalidation/reuse, and macOS thread-local destructors).
- The comparison also shows a large upstream-only `ts/` subtree introduced with FTL TS. It must be treated as an upstream feature with its own build/release implications, not copied blindly into the LZCC driver or assumed compatible.

### 6.2 Documentation review findings

- The previous heading and active-branch declaration incorrectly described `devel2` as the current integration branch. This log now identifies `devel3` as the sole active target and retains the old checkpoints as historical evidence pending tree-level audit.
- Upstream documentation has grown to include `docs/shared-libraries.md`, `docs/changes/v0.5.8.md` through `v0.5.10.md`, FTL TS installation/source-build instructions, and updated command-line and target documentation.
- LZCC-specific documentation must remain authoritative for the dual `ftlc` / `lzcc` personalities, native-object modes, host ABI limits, runtime forwarding, plugins, and freestanding behavior. Upstream documentation should be incorporated selectively where it describes capabilities that remain true in both personalities.
- The upstream README and the fork README are not interchangeable. The fork's `readme.md` describes LZCC features and should not be replaced by upstream `README.md` (which is not present at that path on the inspected branch).

### 6.3 Review sequence

1. Confirm the exact `devel3` and `master` heads and inventory all changed paths against the common ancestor.
2. Update the fork-facing documentation and this log in small commits, preserving LZCC-specific contracts and clearly marking upstream-only capabilities.
3. Review code by subsystem, prioritizing shared-library loading/callback ABI (0.5.8), multi-source/TU semantics (0.5.8), build/install/upgrade and FTL TS (0.5.9), then optimizer/codegen/cache/macOS changes (0.5.10).
4. For each subsystem, port upstream behavior into the LZCC architecture rather than mechanically replacing files. Keep upstream-only features isolated where the LZCC mode does not support them.
5. Record each committed change and any unverified assumptions here. Source inspection is not a substitute for a successful bootstrap, testsuite, and target CI run.

### 6.4 Verification status

No build, bootstrap, runtime/ABI test, or CI result is claimed by this log update. The first documentation checkpoint records branch/state corrections and the integration plan only.

### 6.5 First code-overlap inventory (2026-12-31)

A path-level SHA comparison between `devel3` and `master` gives the following initial classification. This is a fingerprint inventory, not a semantic review:

| File | Result | Integration implication |
|---|---|---|
| `src/backend/regalloc.cpp` | Identical blob | The 0.5.10 register-allocation implementation is already present verbatim on `devel3`; do not overwrite it. |
| `src/driver/cache.cpp` | Identical blob | The 0.5.10 cache implementation is already present verbatim; audit its callers and cache-key inputs in the LZCC driver. |
| `src/arch/a64/codegen.cpp` | Different blobs | High-priority semantic integration: upstream 0.5.10 adds extensive AArch64 allocation, register retention, data placement and vectorization changes, while LZCC has its own codegen modifications. |
| `src/arch/x64/codegen.cpp` | Different blobs | High-priority semantic integration: upstream 0.5.10 changes x86-64 instruction selection and register allocation; preserve LZCC native-object/ABI/PIC behavior. |
| `src/backend/funcalloc.h` | Different blobs | Shared allocator interface/algorithm divergence; review together with both architecture backends and `regalloc.cpp`. |
| `src/driver/main.cpp` | Different blobs | Review upstream cache/rebuild and command behavior against the LZCC driver personality and CLI dispatch. |
| `src/driver/upgrade.cpp` | Different blobs | Keep LZCC's self-update policy while assessing upstream 0.5.9/0.5.10 tool-install and source-upgrade changes. Do not copy upstream upgrade behavior wholesale. |
| `src/front/sema_funcptr.cpp` | Different blobs | Review the 0.5.8 callback/function-pointer work against LZCC's existing C-ABI bridge; this is a correctness-sensitive ABI boundary. |
| `docs/changes/v0.5.10.md` | Missing on `devel3` | Upstream release notes are not yet represented in the fork documentation. Port only applicable claims and distinguish upstream-only behavior. |
| `docs/shared-libraries.md` | Missing on `devel3` | Upstream `dlopen` documentation is not yet represented. LZCC already has separate native-object/shared-runtime support; document the distinction rather than conflating the two. |

The identical `regalloc.cpp` and `cache.cpp` blobs are evidence that some upstream work has already landed in the partial merge. They do not prove the integration is complete: callers, headers, architecture-specific consumers and build wiring may still differ.

### 6.6 Immediate review priorities

1. **AArch64 codegen + allocator interfaces:** inspect `funcalloc.h`, AArch64 backend changes, register retention across calls, PC-relative data access, stack-argument tail calls and vectorized routines as one connected change.
2. **x86-64 codegen + allocator interfaces:** inspect the optimizer/codegen correctness fix and instruction-selection changes without regressing SysV C ABI lowering, function-pointer bridges, PIC and native ELF relocation handling.
3. **Function-pointer semantics:** compare upstream shared-library callback behavior with LZCC's host callback conversion. Keep the two contracts explicit and test nested pointer/aggregate cases within the documented support boundary.
4. **Driver/cache:** verify that 0.5.10 cache invalidation and incremental reuse remain correct with LZCC-specific options, forwarding profiles, linker choice, runtime cache, plugins and native-object modes.
5. **Release/build:** upstream now ships FTL TS and source archives. Decide whether those artifacts are intentionally excluded from LZCC releases or should be integrated; do not silently advertise or package them.

No code change is implied by this inventory. Each item requires source-level semantic review before porting or declaring it complete.

### 6.7 Build-wiring correction: orphan x86 carry-pass include (2026-12-31)

- **Commit `25fddf6`:** Removed the `#include "ir/carries.cpp"` directive from `src/unity.cpp` on `devel3`.
- The directive was guarded for the x86-64 build, but the included file does not exist on `devel3`. The branch's IR definitions also do not contain the upstream `AddC`, `SubB`, or `Carry` operations, and its x86-64 backend does not contain the corresponding carry-flag lowering.
- Upstream 0.5.10 adds `src/ir/carries.cpp` as part of a larger optimization path. Copying that file alone would be incomplete and would introduce unresolved IR/API dependencies. Its integration is deferred until the operation definitions, IR verification/printing, code generation, and carry-flag dataflow are ported as a coherent subsystem.
- This change removes a guaranteed missing-include failure for x86-64 unity builds without disabling any carry-pass functionality that was actually implemented on `devel3`.
- **Verification:** Repository source inspection only. No compiler build or CI run was available from the GitHub file-editing workflow; a build on the branch is still required to confirm there are no other missing includes.

### 6.8 Reconnect upstream field-scaling optimization (2026-12-31)

- **Commit `a5c52d4`:** Added the missing `scale_fields_in_place(Function&)` declaration to `src/ir/passes.h`.
- **Commit `cbe4920`:** Added the x86-64 optimizer's `g_field` feature detection for `Shl` over `And` / `ZExt` and invoked `scale_fields_in_place(f_)` when such patterns occur.
- The implementation itself was already present in `src/ir/prepare_codegen.cpp` on `devel3` and is byte-identical to upstream 0.5.10. This was therefore a missing declaration/dispatch integration, not a missing algorithm.
- The pass is wired into the x86-64 backend, matching upstream's 0.5.10 location. No AArch64 invocation has been added.
- **Verification:** Source-level dependency and call-site inspection only. No compiler build or optimization regression tests have been run. In particular, test coverage should compare generated code and results for shifted-and-masked field extraction at `-O0` and optimized levels.

### 6.9 Restore the missing `Function::may_hang` state (2026-12-31)

- **Commit `ea8c992`:** Added `bool may_hang = true;` to `Function` in `src/ir/ir.h`, matching the upstream 0.5.10 data model.
- The already-present `src/ir/alias.cpp` analysis computes `may_hang` for functions with loops by checking whether every block can reach a terminal block, then propagates the property through calls. Before this field was added, those existing reads/writes referred to a nonexistent member and prevented compilation.
- The conservative default `true` is intentional: until the write-summary analysis has classified a function, optimizations must not assume it terminates. The analysis subsequently sets the value from the CFG for scanned functions.
- This is a data-model completion for code already present in the integration branch, not a new algorithmic change.
- **Verification:** Declaration and all visible analysis assignments were source-inspected. No build or optimizer regression tests have run yet.

### 6.10 Reconnect upstream local-field and NEON conversion passes (2026-12-31)

- **Commit `239f0fb`:** Declared `widen_local_fields(Function&)` and `clamp_conversions(Function&)` in `src/ir/passes.h`.
- **Commit `6e920a2`:** Reconnected both existing implementations to `src/ir/pipeline.cpp`:
  - `widen_local_fields(f)` runs after the first SROA pass, followed by dead-code elimination when it changes the function.
  - `clamp_conversions(f)` runs for up to two rounds on NEON targets before the next if-conversion round, with the regular pipeline cleanup after each successful transform.
- Both implementations were compared with upstream 0.5.10 and found byte-identical in their respective source files (`src/ir/memory.cpp` and `src/ir/ifconvert.cpp`). The gap was their declarations/dispatch, not their algorithms.
- The target guard for conversion clamping is preserved: it runs only when `target_has_neon`, as upstream intends.
- **Verification:** Source-level identity, declaration and pipeline-order inspection only. No compiler build or architecture regression tests have run. Validate local-allocation widening and AArch64 vector conversion cases, including no-change cases and repeated cleanup.

### 6.11 Remove artificial child-interval caps in the allocator (2026-12-31)

- **Commit `103498d`:** Removed the `max_children = 4096` early exits from loop-region and cold-region splitting in `src/backend/funcalloc.h`, and removed the `skip_dormant` shortcut for functions with more than 64 loop headers.
- This matches the upstream 0.5.10 change. The effect is to allow the allocator to split/promote additional live-range children in large functions instead of silently abandoning region processing at fixed thresholds.
- The surrounding LZCC changes to per-call clobber masks, kept argument registers, call-frequency weighting, frame splitting and allocation constraints were retained. No upstream allocator file replacement was performed.
- The change removes heuristic work limits; it does not change the register-class or ABI model. It may increase allocator time/memory on very large or deeply nested functions, so stress testing remains necessary.
- **Verification:** The remaining allocator diff against upstream was checked; `src/backend/regalloc.cpp` and `src/backend/regalloc.h` are already blob-identical to upstream 0.5.10. No build, compile-time benchmark, or codegen regression test has run yet.

### 6.12 Restore keyed function-pack cache calls (2026-12-31)

- **Commit `4094993`:** Updated the two LZCC branch call sites in `src/driver/main.cpp` to pass `pack_key` to `BuildCache::decode_pack(...)` and `BuildCache::encode_pack(...)`.
- The already-merged `src/driver/cache.cpp` is byte-identical to upstream 0.5.10 and changed the pack format to use a key-derived checksum. The older LZCC caller signatures no longer match that API and would fail to compile; even if compatibility overloads existed, an unkeyed call would not validate against the current keyed format.
- Both read and write now use the same `pack_key` computed by the existing LZCC cache-key logic. The build-result cache remains unchanged in this checkpoint.
- Upstream's larger cache additions (cross-command pack links, final-program reuse, and full-result verification) have **not** been copied. The current LZCC branch has additional driver modes and cache inputs; those features require separate key/behavior audits before enabling reuse.
- **Verification:** Call signatures were compared against the exact `cache.cpp` declarations. No build or cache regression tests have run yet.

### 6.13 Integrate upstream 0.5.10 SLP improvements while retaining LZCC unary nodes (2026-12-31)

- **Commit `f833197`:** Ported the upstream 0.5.10 `src/ir/slp.cpp` implementation, while retaining LZCC's `Node::Unary` support for `FSqrt` and `FAbs`.
- The port includes upstream's paired-product formation for NEON, multi-offset accumulator discovery, integer accumulator vectorization, paired store/load grouping refinements, twin-consumer extraction checks, and improved lane forwarding.
- The LZCC-only `FSqrt`/`FAbs` recognition and `Node::Unary` emission path were reintroduced on top of the upstream file. Upstream's direct `FNeg` shift/mask path is retained, replacing the older LZCC path's attempted `FNeg` handling inside the sign-mask branch.
- The AArch64 assembler helpers (`a64_asm.h`), NEON form definitions (`neon_form.h`), byte-vectorizer (`vectorize_bytes.h`) and `neon_vops.h` were already byte-identical to upstream 0.5.10, so no copies were needed for this SLP integration.
- **Verification:** The published file was fetched again and byte-compared with the authored result. No build, SLP tests, or AArch64 runtime tests have run; validate both floating-point and integer SLP, especially the retained unary cases.

### 6.14 Complete the AArch64 relocation-kind declarations (2026-12-31)

- **Commit `9fccb36`:** Added `A64Adr21` and `A64Literal19` to `Backend::RelocKind` in `src/backend/backend.h`.
- The existing `src/os/linux/elf.cpp` already contains both relocation kinds in its global-liveness scan and its static executable relocation writer, matching upstream 0.5.10. The shared enum was the missing declaration, so the ELF references otherwise referred to nonexistent enumerators.
- This checkpoint only completes the backend relocation data model. The AArch64 generator on `devel3` does **not yet emit** these relocation kinds; the upstream near-data ADR/literal optimization remains a separate integration task and is not claimed as enabled here.
- The x86-64 build should also compile the ELF writer's switch with the now-defined enum values; the A64 emitter's use remains guarded by target-specific code paths.
- **Verification:** Confirmed the two ELF references and their patching logic, and re-fetched the updated enum. No compile, link, AArch64 execution, or macOS test has run.

### 6.15 x86-64 constant-division quotient optimization (2026-12-31)

- **Commit `eb9b575`:** Ported the upstream 0.5.10 `divide_by_constant()` changes in `src/arch/x64/codegen.cpp`.
- The new `quot` path avoids saving/restoring the dividend in a scratch register when the operation is only `SDiv`/`UDiv`; remainder operations retain the original value where required.
- The change preserves LZCC's surrounding code-generator structure and uses the same helpers/register abstractions already present on the branch.
- **Verification:** Function body compared against upstream and re-fetched after commit. No arithmetic differential tests or build have run. Validate signed/unsigned quotient and remainder for 32/64-bit values, edge divisors, and optimization levels.

### 6.16 x86-64 spilled-load rematerialization scan (2026-12-31)

- **Commit `be26ea5`:** Ported upstream's writer-indexed `reloadable_load()` algorithm to `src/arch/x64/codegen.cpp`, adding per-block cached `writers_in_` / `writers_` state and resetting it at the start of `remat_spilled_loads()`.
- The upstream algorithm checks only memory-writing instructions between a spilled load and its last use, rather than rescanning every instruction in that interval for every candidate. Store overlap and alias/call checks are retained; the original reloadability conditions remain in place.
- The writer list is cached for the current block during one rematerialization pass and rebuilt on block change. It is reset before the pass so stale block pointers cannot leak across invocations.
- **Verification:** Function body and field/reset wiring were checked against upstream and the updated file was fetched back byte-for-byte. No build, allocator stress test or generated-code equivalence test has run.

### 6.17 Include the non-termination summary in function-cache fingerprints (2026-12-31)

- **Commit `75904cc`:** Added `f.may_hang` to `facts_key()` in `src/ir/pipeline.cpp`.
- The earlier integration added `Function::may_hang` and the existing alias/write-summary scan computes it from whether a function with loops can reach a terminal block. A function may therefore have different optimization-relevant facts even when its instruction IDs and the previously fingerprinted properties are unchanged.
- Upstream 0.5.10 packs this bit alongside `next_id` in the function facts hash. The same encoding is now used on `devel3`, preserving the existing hash layout without adding a separate hash word.
- **Verification:** Compared the exact upstream `facts_key()` change and updated the sole matching expression. No cache-hit/miss regression test or compile has run.

### 6.18 Audit the partially merged dynamic-loader / callback subsystem (2026-12-31)

The 0.5.8 loader integration is present only in fragments on `devel3`:

- `src/rt/runtime/order.txt` already lists `dlopen.c` and Linux-only `glibc_bridge.c`, but neither source file exists on the branch. The runtime embedder (`Embed::library_text` in `src/tools/embed.h`) explicitly fails when a file named in `order.txt` is missing. This is therefore a deterministic runtime-embedding/build blocker, not just an absent optional implementation.
- The driver still parses `-fdlopen` / `-fno-dlopen` into `LinkFlags::dlopen`, sets the shared `dynamic_loading` state, and exposes `__builtin_ftl_dlopen()`. `threads.c` also has LZCC-specific native-object and dynamic-loading handling.
- Upstream 0.5.10 has since evolved this path into the Linux `glibc_bridge` mechanism and the general `target_loads_libraries` callback path. The current branch lacks the bridge state/builtins, `Program::callbacks` / `Module::callbacks` metadata, callback-entry generation/reachability, `GlibcBridge` ELF layout, and the two runtime sources.
- LZCC's existing `raw_callback_thunk`, `fp_to_raw_helper`, variadic trampolines, `lower_host_names` and native C-ABI validation are distinct functionality. They must be preserved and composed with (not replaced by) upstream's callback-entry mechanism, which also enters FTLC runtime state when a host-created thread calls back into the program.
- No partial runtime source copy is made in this checkpoint: the new source files call compiler builtins and depend on backend/ELF/runtime state that is not yet present. Adding only the C files would move the failure from embedding to compilation or, worse, leave invalid callback/thread behavior.
- **Next integration unit:** port callback metadata and frontend conversion; then runtime builtins and thread-entry handling; then x86-64/AArch64 backend entry stubs and Linux ELF interpreter/dynamic-segment support. Preserve the existing `dynamic_loading` and native-object semantics while mapping the Linux path onto upstream's `glibc_bridge` state.
- **Verification:** Source and tool implementation inspection only. The missing ordered files were confirmed by fetch, and the embedder's explicit missing-file error was inspected. No build was run.

### 6.19 Restore a buildable unsupported-loader fallback (2026-12-31)

The follow-up repair was published in small commits:

- **Commit `6f57dec`:** Restored the pre-0.5.8 fallback implementations of `dlopen`, `dlsym`, `dlclose`, `dlerror` and `dladdr` in `src/rt/runtime/posix_more.c`. Their behavior remains explicit: dynamic loading is unsupported and `dlerror()` reports that state.
- **Commit `28b6236`:** Removed the absent `dlopen.c` and `glibc_bridge.c linux` entries from `src/rt/runtime/order.txt`, so runtime embedding no longer fails on those missing ordered files.
- **Commit `fe13665`:** Set `target_has_dlopen = false` until the full loader and callback bridge is integrated. The parser therefore rejects `-fdlopen` instead of allowing an unsupported output path.
- **Commit `cd7fb49`:** Removed the stale `-fdlopen` entry from the target-specific command-line help.
- **Commit `b3cd90f`:** Updated `docs/targets/x64-linux.md` to state that dynamic loading is currently unavailable in this fork.

The LZCC runtime-forwarding profile remains separate: it forwards selected symbols at the native-object/shared-runtime boundary and does not enable FTLC's standalone `-fdlopen` loader. That profile and its documentation were intentionally left intact.

**Verification:** The old fallback block was copied from the exact FTLC 0.5.7 baseline; the missing runtime manifest entries were removed; the capability flag, CLI help and target documentation were re-fetched from `devel3`. No runtime embedding, compiler build, or tests were run in this session. A clean bootstrap remains necessary to confirm that this removes the original missing-file failure and to reveal any other partially merged runtime source gaps.

### 6.20 NEON reciprocal-division safety and deferred strlen inlining (2026-12-31)

- **Commit `bbb3aaa`:** Updated the candidate predicate in `src/ir/constants.cpp::reciprocal_invariant_divisions()` to skip signed division/remainder (`SDiv` / `SRem`) on NEON targets, matching upstream 0.5.10. Unsigned operations remain eligible.
- This is a target-specific safety guard around the existing reciprocal transform; the transform's arithmetic and loop analysis were not changed.
- **Commit `ab117ed`:** Updated the two deferred-`strlen` paths in `src/ir/inline.cpp` to check `may_copy_body()`. A runtime `strlen` marked `noinline` is no longer counted as copied inline code or selected for deferred expansion.
- Other `inline.cpp` differences were deliberately retained: LZCC's `CvaRegs`/varargs frame pinning is required by its variadic lowering, and its runtime-object / external-runtime reachability rules and function-address relocation handling are distinct from upstream's dynamic-loader callback model.
- **Verification:** The reciprocal predicate and both `strlen` conditions were compared with upstream and applied at their unique call sites. No compiler build, NEON arithmetic tests, or noinline regression test has run.

### 6.21 Preserve BMI1 bit-mask idioms in x86-64 test folding (2026-12-31)

- **Commit `fd23c28`:** Added the upstream `bmi_and()` pattern check to `src/arch/x64/codegen.cpp` and excluded those patterns from `Fold::TestReg`.
- The helper identifies an AND operand that is `~x`, `-x`, or `x - 1` in the forms used by BMI1 bit-manipulation idioms. Leaving the pattern intact allows the later `BLS*` lowering path to emit the intended instruction instead of first consuming it as a generic register test.
- The change is guarded by `bmi_`; it does not affect non-BMI1 targets. LZCC's existing `BlsOperand` representation and emitter were already present and are reused.
- Runtime manifest audit: every source file still listed in `src/rt/runtime/order.txt` was fetched successfully in batches; the target-specific `src/rt/arch/x64.c`, `src/rt/os/linux_sys.h`, and `src/rt/os/linux.c` also exist. No additional missing runtime source was found after removing the incomplete loader entries.
- **Verification:** The helper and guard were compared against upstream 0.5.10 and inserted at the corresponding x86-64 codegen point; all manifest file existence checks succeeded. No build, assembly inspection, or BMI1 runtime test has run.

### 6.22 Track the opened file identity for `#embed` cache correctness (2026-12-31)

- **Commit `1d0b853`:** Updated the `#embed` reader in `src/front/preprocess.cpp` to call `fstat(fileno(f), &opened)` after opening the file, derive a `Track::read_stamp(opened)`, and pass that stamp to `Track::read(path, bytes, stamp)`.
- This matches the upstream 0.5.10 cache-tracking fix. It records the identity/metadata of the file actually read, rather than relying only on a pre-open path `stat()` and content digest; this makes cache validation robust to link retargeting and path replacement races during `#embed`.
- The existing file-reading, `limit()`, and token-emission logic is unchanged.
- **Verification:** Compared the exact upstream patch and added it at the matching `#embed` call site. No build or cache regression tests have run; validate symlink replacement, hard-link identity changes, and ordinary `#embed` with and without `limit()`.


### 6.23 Remove obsolete concept-shadowing lookup helper (2026-12-31)

The upstream 0.5.10 frontend cleanup was ported as a coherent three-file change:

- **Commit `fc200eb`:** Removed the only `concept_hides_outer()` call from `Parser::is_type_start()` in `src/front/parse_decls.cpp`.
- **Commit `0e215f5`:** Removed the now-unused helper implementation from `src/front/sema_templates.cpp`.
- **Commit `5e773bc`:** Removed its declaration from `src/front/parser_impl.h`.

The helper had exactly one caller on `devel3`, at the same site removed upstream. This does not touch LZCC's function-wrapper template support (`function_wrapper_template`, `__ftl_function_t`, `__ftl_move_only_function_t`) or the associated parser behavior; those remain fork-specific and intentionally retained.

**Verification:** Searched all affected frontend translation units and confirmed that the helper's only call/declaration/definition were removed. The three commits are published separately for review. No parser build or concept/template regression suite has run.

### 6.24 Post-change source cross-check and branch relation (2026-12-31)

- Re-fetched the current `devel3` versions of `src/ir/passes.h`, `src/ir/pipeline.cpp`, `src/ir/ir.h`, `src/targets.h`, `src/arch/x64/codegen.cpp`, `src/rt/runtime/posix_more.c` and `src/rt/runtime/order.txt`. The expected declarations, pass call sites, `may_hang` fingerprint bit, BMI1 guard, keyed writer cache, fallback `dlopen` stubs, and loader-free runtime manifest are present.
- Compared `src/ir/slp.cpp` to upstream 0.5.10 after the port: the only substantive difference is the retained LZCC `Node::Unary` handling for `FSqrt` and `FAbs`; the rest of the upstream SLP file is aligned.
- Compared the concept-shadowing helper removal: `parse_decls.cpp`, `sema_templates.cpp`, and `parser_impl.h` no longer contain the helper, while LZCC's function-wrapper template support remains present in `sema_templates.cpp`.
- The current `devel3` versus `master` comparison is still **diverged**, with common ancestor `b4d0130` (FTLC 0.5.7). GitHub reports 3 commits on the `master` side and 113 commits on the `devel3` side relative to that ancestor. This confirms that the target branch retains its own integration history; it is not a fast-forward from the current upstream line.
- **Verification:** This is a source/branch metadata audit only. No local checkout, compiler bootstrap, testsuite, or CI run has been completed. The merge remains an integration-in-progress, not a release-ready validation.

### 6.25 Guarded BMI2 right-shift lowering (2026-12-31)

- **Commit `0786947`:** Added the upstream `low_bits_read(const Inst*, int)` use-analysis helper to `src/arch/x64/codegen.cpp` and enabled the BMI2 `RORX` lowering for constant logical right shifts when the shifted result's upper bits are not observed.
- The guard checks consumers of the shift result (`i`), not the source operand. This is correct: `RORX` differs from `SHR` only in the wrapped upper bits; the use analysis proves those bits are unobserved before selecting the rotate instruction.
- The helper and emitted condition were compared against the exact upstream 0.5.10 implementation and confirmed identical. Existing LZCC-specific shift-count folding, BMI2 variable-shift handling, and flag tracking remain unchanged.
- **Verification:** Source-level identity and use-def reasoning only. No compiler build, emitted-instruction inspection, or BMI2 runtime differential test has run; test consumers that use only low bits, and negative cases that inspect upper bits.

### 6.26 AArch64 near-data addressing and far-range fallback (2026-12-31)

The upstream 0.5.10 near-data optimization was ported to the existing LZCC AArch64 emitter in three code checkpoints:

- **Commit `c5b4e1f`:** Added the conservative `DataSpan` estimate, string/global placement estimates, per-function `text_after` estimates, the thread-local `code_after` state, and `near_data()`. Non-PIE `mov_addr()` now emits an `A64Adr21` relocation for nearby data; the existing PIE `ADRP+LO12` and absolute MOV-pair paths remain unchanged.
- **Commit `bd6467c`:** Extended the address descriptor with a `near` form, added literal-load eligibility for suitably aligned globals, and taught memory access emission to use `A64Adr21` or `A64Literal19` for nearby globals. Global-address values used exclusively by eligible loads are folded into that path.
- **Commit `a697fd4`:** Added the final link-layout safety pass. If the estimated data span indicates that an `A64Adr21` or `A64Literal19` reference may exceed ADR's range, the linker-side code stream is extended with an absolute MOV pair (and, for a literal load, the corresponding register load), and the relocation is changed to `A64MovAbs32`.

The implementation deliberately does not import upstream's separate `codegen_after` / callee-first scheduling or register-retention optimization. Those depend on a wider call-graph scheduling and allocator contract and remain separate work. The LZCC `DataFix::func` field, native-object/function relocation support, macOS PIE behavior, and the freestanding early-return path are retained.

**Verification:** Each code update was re-fetched and byte-compared with the authored content. The existing ELF writer's `A64Adr21`, `A64Literal19`, and `A64MovAbs32` patch cases were inspected. No AArch64 build, generated-code test, large-data stress test, or runtime test has run. The fallback's estimate and the ADR/literal relocation encodings require validation by an actual build and tests before this optimization can be considered verified.

### 6.27 Restore the missing Linux glibc bridge header (2026-12-31)

- **Commit `41d5c41`:** Restored `src/os/linux/glibc_bridge.h` from the upstream `master` branch to `devel3`. The restored file is byte-identical to the upstream FTLC 0.5.10 header (blob `c6de23f09ddbec2407c8b023c97fdd61e8636529`).
- **Root cause:** `src/os/linux/elf.cpp` on `devel3` unconditionally includes `"os/linux/glibc_bridge.h"` and uses `GlibcBridge` in the static ELF writer: it reserves bridge data, fills the dynamic linker metadata, emits PT_INTERP/PT_DYNAMIC/PT_TLS segments, and chooses the architecture-specific thread-pointer offset. The header was missing from the target branch.
- **Correct fix:** Restore the missing source header. Do **not** remove the include, suppress the ELF bridge code, or change the workflow's compiler fallback. The workflow invokes `src/unity.cpp`; it does not name this header itself. Both the cached seed compiler and the g++ fallback compile the same translation unit, so changing the YAML would only mask or move the source-tree defect.
- **Compatibility check:** The restored upstream header exposes the exact `GlibcBridge` members and method signatures consumed by the existing `devel3` ELF writer. The include is not listed separately in `src/unity.cpp` because `elf.cpp` includes it directly.
- **Verification:** Confirmed the file was absent on `devel3`, present on `master`, and the restored `devel3` blob now matches `master` exactly. Re-inspected the include and all bridge call sites. No compiler bootstrap or CI rerun has been performed in this session; the reported Stage 1 failure should be rerun to verify the compile proceeds beyond this missing-header error.

### 6.28 Keep the restored ELF helper separate from deferred `dlopen` support (2026-12-31)

The restored header does **not** complete or enable the deferred callback / dynamic-loading subsystem recorded in CP18 and sections 6.17–6.19.

- `src/targets.h` still sets `target_has_dlopen = false`; `src/driver/main.cpp` rejects `-fdlopen` for this target.
- `src/rt/runtime/order.txt` still contains no `dlopen.c` or `glibc_bridge.c` entries, and the previous fallback implementations in `src/rt/runtime/posix_more.c` remain in place.
- The restored `GlibcBridge` type is needed because the current `src/os/linux/elf.cpp` static ELF writer references it unconditionally at compile time. Its runtime bridge emission remains conditional on the existing `glibc_bridge` state. Merely providing the type definition does not add the missing callback builtins, runtime entry stubs, or dynamic-loader feature.
- Therefore no YAML change, `target_has_dlopen` change, runtime-manifest change, or new callback source is part of this fix.

### 6.29 Carried-forward integration and verification queue

The remaining work recorded by this log and the preceding integration checkpoints is still open unless a later checkpoint explicitly closes it:

1. **Build validation (highest priority):** rerun the `release.yml` Stage 1 bootstrap after commit `41d5c41`; then continue through stages 2/3 and compare their output. This header restoration is source-verified but not yet CI-verified.
2. **Full behavioral validation:** run the `ftlc` and `lzcc` personalities, runtime/native-object/shared-runtime tests, host C-ABI and function-pointer tests, and target CI. This remains the largest confidence gap: most 0.5.10 ports have only source-level checks recorded.
3. **Callback / dynamic loader subsystem:** callback metadata and frontend conversion, runtime builtins/thread entry, x86-64/AArch64 entry stubs, and Linux ELF interpreter/dynamic-segment support remain deferred as a coherent feature. Keep `-fdlopen` disabled until the entire path is implemented and tested.
4. **Remaining frontend/preprocessor and stdlib differences:** finish the carried-forward review of parser/sema/preprocessor differences and `format.hpp`, `memory.hpp`, `streambuf.hpp`, preserving LZCC-specific behavior and upstream constraints.
5. **Architecture-specific validation:** exercise AArch64 near-data relocation estimates and far-range fallback; validate AArch64 SLP/FMA behavior and x86-64 BMI1/BMI2, divide-by-constant, and spilled-load rematerialization changes with generated-code and runtime tests.
6. **Cache correctness:** validate keyed pack read/write behavior and LZCC-specific cache keys across native-object, runtime-forwarding, plugin, and other driver modes; do not enable upstream's broader cross-command/final-program reuse without separate key audits.
7. **Documentation and release policy:** decide whether upstream FTL TS and source archives are intentionally excluded from LZCC releases, and document only capabilities actually available in both compiler personalities.

This queue is consolidated from the earlier "Remaining Work Before Complete" section and the later per-checkpoint verification notes. It is intentionally not a claim that the items above have been newly tested or completed.

### 6.30 Actions status after the header repair (2026-12-31)

- The latest two `release.yml` dispatch runs on `devel3` are runs **#36** (`53007846503`, head `52639eef`) and **#35** (`53002076293`, head `a697fd4f`); both completed with failure before the `glibc_bridge.h` restoration commit.
- The current branch head is **`853e4d8c`**, after both the source repair and the documentation checkpoints. Neither existing failed run tests this head.
- This branch's `release.yml` is configured for tag pushes and manual `workflow_dispatch`, not ordinary branch pushes. The source fix therefore needs a fresh manual release-workflow dispatch against the current `devel3` head to verify Stage 1 and continue through the bootstrap.
- The earlier failed runs must not be rerun as-is: rerunning them would rebuild their original pre-fix commits and reproduce the missing-header failure.
- **Status:** correction committed and source-verified; post-fix compiler/CI verification remains pending.

### 6.31 Re-analysis after upstream new-file checkpoint `0f74e46` (2026-12-31)

#### Checkpoint facts

- **Commit `0f74e46719b84482b8e5c61c08d997d76c7eaba6`** (`merge: partial merge of ftlc v0.5.10 in lzcc (new files)`) is now the `devel3` head. Its parent is `6836b8e802c781b51763eb5cefa40b5119f09f23`.
- Parent-to-checkpoint comparison: **212 files added, no modifications and no deletions**. The added paths are distributed as `.gitattributes` (1), `docs/` (19), `src/` (3), and `ts/` (189: 183 source files under `ts/src/` plus project documentation and licensing files).
- All 212 new paths also exist on upstream `master` (`7233e2ee3a1d51f7301efe9fee13c26480c48b9e`). A recursive tree/blob comparison finds **211 byte-identical files**. The remaining file, `docs/changes/v0.5.7.md`, uses the fork's `# Changes (Upstream)` framing and should be preserved rather than replaced mechanically.
- This commit repairs the presence of files that the partial merge previously omitted. It does **not** by itself wire those files into the unity build, runtime manifest, compiler feature gates, or release workflow, because it changes no existing files.
- The earlier `src/os/linux/glibc_bridge.h` repair remains valid and is separate from the newly restored runtime implementation `src/rt/runtime/glibc_bridge.c`.

#### Integration audit: what is present versus what is connected

**1. x86-64 carry-flag optimization (`src/ir/carries.cpp`) — source restored, feature not wired.**

- The new file implements `CarryFormer` and refers to `Op::AddC`, `Op::SubB`, and `Op::Carry`.
- Current `devel3` `src/ir/ir.h` does not define those IR operations; `src/ir/passes.h` does not declare `form_carries`; and `src/unity.cpp` does not include `ir/carries.cpp`.
- Current `devel3` x86-64 code generation has no handling for those operations. Upstream's corresponding integration touches the IR operation list, pass declaration, unity inclusion, and x86-64 code generator.
- Therefore the restored file is currently an orphan source file. Re-adding only the old `#include` would recreate a compile failure; the feature must be ported with its IR and backend dependencies as one coherent unit. The optimization is x86-64-specific in upstream and should remain gated accordingly.

**2. Dynamic loading / callback bridge (`src/rt/runtime/dlopen.c`, `src/rt/runtime/glibc_bridge.c`) — sources restored, feature intentionally disabled.**

- Current `src/rt/runtime/order.txt` still omits both files. Upstream's manifest adds `dlopen.c` and the Linux-specific `glibc_bridge.c` entry.
- Current `src/targets.h` still sets `target_has_dlopen = false`, and the CLI rejects `-fdlopen`. The previous failure stubs in `src/rt/runtime/posix_more.c` remain present.
- `dlopen.c` calls the glibc-bridge and callback builtins/entry points; `glibc_bridge.c` implements the low-level Linux bridge. Adding the manifest entries alone would be incomplete and risks duplicate `dlopen`-family definitions while the fallback stubs remain.
- The previously recorded missing work is still applicable: frontend builtin/callback metadata and conversion, runtime thread-entry and lifecycle integration, architecture entry stubs, ELF interpreter/dynamic-segment support, and safe coexistence with LZCC's native-object/shared-runtime modes.
- Keep `target_has_dlopen` false and the runtime manifest unchanged until the end-to-end path is integrated and tested. Restore file presence is not feature enablement.

**3. FTL TS (`ts/`, 189 files) — independent component, not part of compiler bootstrap.**

- The added tree contains the standalone TypeScript compiler source, libraries, documentation, notices and licenses. Its build documentation expects an already working `ftlc` executable.
- The current LZCC `.github/workflows/release.yml` does not build FTL TS, publish `ftl-ts` target binaries, create the upstream source archive, or add TS installation/update commands. The new files are therefore present but not connected to the LZCC build/release product.
- This component should be treated as an optional product-integration decision, not a prerequisite for fixing the C/C++ compiler bootstrap. Preserve its licenses and notice files if it is retained.

**4. Upstream documentation and metadata — present, but not all statements describe current LZCC behavior.**

- The 18 `docs/changes/` files are upstream release notes; they describe upstream FTLC 0.4.22–0.5.10 and must not be interpreted as a checklist of features already available in LZCC.
- `docs/shared-libraries.md` describes the upstream experimental `dlopen` feature, including Linux `-fdlopen`; this currently contradicts the LZCC feature gate. It needs an explicit fork-status notice or a fork-specific adaptation before being presented as supported LZCC documentation.
- The new `.gitattributes` marks the TS library data files as generated. Retain this metadata with the TS component.

#### Proposed integration plan (review checkpoint; no feature port started here)

1. **Establish the post-checkpoint build baseline.** Keep `devel3` as the only target. Run a fresh `release.yml` dispatch at the current head to confirm that the restored `glibc_bridge.h` clears the reported Stage 1 error and expose any subsequent bootstrap failure. Do not rerun runs from pre-fix commits.
2. **Close documentation truth gaps first.** Mark the upstream release notes as upstream history; add a clear LZCC status note to `docs/shared-libraries.md` while `-fdlopen` remains disabled. Keep the customized 0.5.7 note intact.
3. **Port the carry optimization as one homogeneous x86-64 feature group.** Compare upstream changes and port the IR op definitions (`AddC`, `SubB`, `Carry`), pass declaration/wiring, unity inclusion, x86-64 lowering and required validation/test support together. Inspect verifier, IR utilities and optimizer interactions before enabling the pass. Do not touch AArch64 codegen unless the source audit proves a dependency.
4. **Integrate dynamic loading as a separate, larger feature group.** First map every builtin, callback conversion, runtime symbol, entry stub, thread/lifecycle hook, and ELF path used by the restored C sources. Then port frontend and backend dependencies, resolve the `posix_more.c` fallback/stub ownership, and update the runtime manifest in the same deliberate sequence. Keep the feature disabled until Linux x86-64 end-to-end tests pass; expand to AArch64, macOS and Windows only with their corresponding implementations and tests.
5. **Decide the FTL TS product boundary.** If retained as source-only, explicitly keep it out of LZCC's release/install promises. If integrated, add a separate build/release/install path, target artifact and checksum handling, and license/notice packaging; do this only after the compiler bootstrap is reliable.
6. **Verify by feature and then across the full matrix.** Build after each homogeneous commit group; exercise the x86-64 carry transformations with generated-code and arithmetic tests; test dynamic loading, callbacks (including foreign-created threads), error paths and loader/runtime combinations before enabling flags; finally run stage2/stage3 reproducibility and all supported target workflows.

#### Decision requested from the maintainer

Should FTL TS be integrated into LZCC's supported release/install flow, or should its newly restored source tree remain present but explicitly out of scope for LZCC releases for now?

**Scope of this checkpoint:** analysis and plan only. No `unity.cpp`, IR operation list, runtime manifest, target feature gate, release workflow, or TS build target has been changed in this checkpoint.

### 6.32 First repair pass against Stage 1 diagnostics (2026-12-31)

Input: maintainer-provided GCC/Clang Stage 1 build log attached in the 2026-12-31 integration session. The failures are cross-file dependency mismatches left by the partial 0.5.10 port, not isolated missing includes.

#### Commits published on `devel3`

- **`c6a4bb3` — `ir: restore missing upstream IR operations and vector flags`** (`src/ir/ir.h`): added `FMinNum`/`FMaxNum`, `AddC`/`SubB`/`Carry`, `carry_looped`/`carry_seed`, `VToIntKind::SumLanes32`/`SumLanes32To64`, and `Block::short_tail`. These declarations satisfy the existing uses in `util.h`, `simplify.cpp`, `builtins.cpp`, `ifconvert.cpp`, `vectorize.cpp`, and `unroll.cpp`. Existing LZCC IR operations and block metadata were preserved.
- **`ab66b73` — `runtime: add distinct glibc bridge state`** (`src/support/common.h`): declared the upstream global `glibc_bridge` separately from LZCC's existing `dynamic_loading`. This satisfies `parser.cpp` and the ELF writer without conflating the new FTLC bridge mode with the fork's older loader state.
- **`85f1bfb` — `runtime: preserve TLS globals for glibc bridge mode`** (`src/backend/backend.h`): extended `add_tcb_global()` so TLS globals are not stripped when either LZCC's existing `dynamic_loading` or the new `glibc_bridge` mode is active. The existing external-runtime and clone exceptions remain intact.
- **`f7f2cc5`, `bf7fa08`, `3e7e12d` — `build: use standard maybe_unused attribute placement`** (`src/ir/host_names.cpp`, `src/ir/jit_names.cpp`, `src/driver/upgrade.cpp`): moved GCC-incompatible trailing GNU attributes to standard C++ `[[maybe_unused]]` declaration placement. This resolves the reported GCC errors while retaining the unused-code intent.
- **`3fed65b` — `x64: define allocator target policy traits`** (`src/arch/x64/codegen.cpp`): added `FuncGen::frameless_outside` and `FuncGen::freq_weights`, both `false`, matching the upstream x86-64 policy and satisfying the new `FuncAlloc` template requirements. The existing `follow_outer_part = false` is retained.
- **`7b2f7f8` — `elf: reject AArch64-only relocations in legacy writer`** (`src/os/linux/elf.cpp`): added explicit `A64Adr21` and `A64Literal19` cases to the legacy executable writer's unsupported-relocation group. The static ELF writer already handles both relocation kinds; the legacy writer must reject them deliberately rather than leave switch cases unhandled.

#### Diagnostic-to-fix map

| Reported diagnostic | Repair |
|---|---|
| `glibc_bridge` undeclared in `parser.cpp` and `elf.cpp` | Added the distinct global state to `common.h`; adjusted TLS retention in `backend.h`. |
| `FMinNum` / `FMaxNum` absent from `Op` | Added both operations to `FTL_IR_OPS`. |
| `Carry` absent from `Op` | Added `AddC`, `SubB`, `Carry` and their carry flags/constants. |
| `short_tail` absent from `Block` | Added the missing block bitfield. |
| `SumLanes32` / `SumLanes32To64` absent | Added the missing `VToIntKind` enumerators. |
| GCC rejects trailing `__attribute__((__unused__))` on definitions | Repositioned as `[[maybe_unused]]` on function/method declarations. |
| `FuncGen::frameless_outside` / `freq_weights` absent | Added the two static allocator policy constants with upstream x64 values (`false`). |
| A64 ADR/literal relocation enum cases not handled by legacy switch | Explicitly route these A64-only relocations to the legacy writer's unsupported-relocation fatal path. |

#### Intentionally not activated in this repair pass

- `src/ir/carries.cpp` now exists in the source tree, but `devel3` still does **not** include it from `unity.cpp`, declare/call `form_carries()`, or port the x86-64 carry-flag lowering/flag-preservation implementation. The new IR enum entries resolve the reported compile-time references; they do not enable the optimization. Wiring the pass before its complete backend path is integrated would risk runtime code-generation failures.
- `glibc_bridge` is declared but is not enabled by the existing LZCC driver. `target_has_dlopen` remains false. The new runtime manifest sources and callback bridge are still a separate feature-integration task; this repair does not turn on `-fdlopen`.
- `FMinNum`/`FMaxNum` are now valid IR opcodes because existing code already references them. A separate target/backend audit is still required before claiming that every LZCC target emits them correctly; the AArch64 backend has explicit scalar/vector cases, while the current x86-64 code generator has no direct `FMinNum`/`FMaxNum` case. Determine whether x86-64 lowering can produce these operations before deciding whether to add a lowering or backend implementation.

#### Verification status and next action

- All files touched by the repair commits were fetched again from `devel3` during this session. The content changes correspond to the attached diagnostics and preserve LZCC-specific state/behavior.
- No local compiler build could be run through the GitHub file-editing connection, and the available GitHub integration here can inspect Actions but cannot dispatch `workflow_dispatch`. Therefore it is **not yet claimed** that Stage 1 passes.
- Next validation: run a fresh `release.yml` manual dispatch at the current `devel3` head. Do not retry the earlier pre-repair Actions runs. Use the next compiler diagnostics to identify any remaining missing declarations, APIs or semantic integration gaps.
- After Stage 1, continue to stages 2/3 and their byte-for-byte comparison, then run `ftlc`/`lzcc` personality, runtime, native-object, callback-disabled, and supported-target tests.

### 6.33 FTL TS project scope and the separate runtime memo process (2026-12-31)

The maintainer clarified that FTL TS is part of the overall FTLC/LZCC project and its release artifacts/build procedure should be retained. This supersedes the open product-scope question in section 6.31: FTL TS is **in scope for the project and release pipeline**, but is **not a dependency of the LZCC compiler-source integration**.

Keep these two upstream release mechanisms distinct:

1. **FTLC runtime memo / training (`src/tools/train/`):** the upstream `release.yml` step named `Runtime memo` uses Stage 1 to compile each runtime training source at `-O0` and `-O3`, records the generated runtime code under `build/rtmemo/`, and runs `mkembed --rtmemo` to generate `build/gen/rtmemo.inc`. This is a build-time code-generation memo for runtime functions. It is not machine-learning training on general source-code idioms or a database teaching the parser to recognize common patterns.
2. **FTL TS (`ts/`):** this is a standalone TypeScript compiler written in C++ and built by FTLC. Its source, documentation, licenses and notices are part of the project. Its release build is downstream of a working FTLC compiler. For the ARM64 Linux artifact, upstream's release workflow runs the built ARM64 FTL TS executable under QEMU to perform its `--embed-libs` operation; that is an execution step for producing the self-contained TS artifact, not FTLC runtime training.

**Integration consequence:** preserve `ts/` and its licenses/notices and plan a separate FTL TS build/package path in the LZCC release workflow, including the ARM64 QEMU execution needed by `--embed-libs`. Do not mix TS compiler sources into `src/unity.cpp`, the LZCC frontend/IR/backend port, or the runtime memo source list. The TS release path can be wired after the core compiler bootstrap is reliable, but it remains an intended project deliverable—not an optional scope decision.

### 6.34 AArch64 lowering for restored minnum and integer lane reductions (2026-12-31)

- **Commit `a8f77e8`:** Updated `src/arch/a64/codegen.cpp` as a single AArch64 backend feature group, after section 6.32 restored the IR data-model values used by the already-merged vectorizer.
- Added scalar `Op::FMinNum` / `Op::FMaxNum` lowering using the AArch64 `FMINNM` / `FMAXNM` instruction encodings (`0x1E207800` / `0x1E206800`, with the existing scalar-width bit and operand fields).
- Added vector `Op::FMinNum` / `Op::FMaxNum` lowering using the NEON `FMINNM` / `FMAXNM` encodings (`0x4EA0C400` / `0x4E20C400`, with the vector-width bit and operands). These are separate from the existing `FMin` / `FMax` compare/select path because min-number and min/max have different NaN semantics.
- Added `VToIntKind::SumLanes32` and `SumLanes32To64` lowering: the NEON horizontal add sequence followed by `FMOV` to a 32-bit or 64-bit general-purpose register. This closes the missing AArch64 consumer side for the vectorizer's restored integer-lane reductions.
- **Upstream comparison:** The scalar minnum/maxnum lowering and the two reduction sequences were compared against `master` and match the corresponding instruction forms. The vector minnum branch uses the same upstream instruction encodings, inserted into the existing LZCC vector emission chain without replacing the surrounding LZCC-specific min/max and FMA handling.

**Verification:** Source-level instruction encoding and branch comparisons only. No AArch64 compiler build, emitted assembly inspection, QEMU execution, NaN payload/zero-sign tests, or vector reduction differential tests have run. Validate scalar and vector FMinNum/FMaxNum with NaNs, signed zero, infinities and ordinary values; validate SumLanes32 and SumLanes32To64 against scalar sums and overflow/truncation expectations.

**Remaining target audit:** Upstream x86-64 codegen also has no direct `FMinNum`/`FMaxNum` switch case, and the loop vectorizer's min-number path is target-feature-sensitive. Keep the LZCC x64 backend unchanged for now; before claiming all targets support the builtin, audit the exact declarations/call sites that can lower `__builtin_ftl_fminnum` / `__builtin_ftl_fmaxnum` on x86-64. Do not copy AArch64 instruction semantics into the x64 backend.

**Integration boundary:** This does not wire `src/ir/carries.cpp`, `form_carries()`, or the x86-64 carry-flag pass. The carry operations remain data-model declarations only; the pass stays disabled until the full x64 code-generation and flag-lifetime implementation is ported as a coherent unit.

### 6.35 Review of the next Stage 2/3 build diagnostics (2026-12-31)

Input: maintainer's latest build log. It shows the x86-64 Linux compiler and plugin artifacts get through their build stage; the AArch64 compiler stage then fails in the backend, while the x86-64 native-object path emits narrowing warnings. The log contains warnings but no complete final Stage 2/3 result, so no successful end-to-end build is claimed.

#### Fixes committed

- **`ff76b95` — `a64: complete allocator traits and missing NEON fixups`** (`src/arch/a64/codegen.cpp`): added the AArch64 allocator's upstream policy values `frameless_outside = !target_os_macos` and `freq_weights = true`; implemented `NeonForm::ShiftNarrow` and `NeonForm::NarrowFloats` in the `vec_op` switch. These are actual missing consumers for the AArch64 allocator and vector lowering, not warning suppressions.
- **`ee5ec60` — `elf: make symbol-info narrowing explicit`** (`src/os/linux/native.h`): explicitly converts `ELF64_ST_INFO(...)` to `u8` at the four dynamic symbol-construction sites flagged by GCC/Clang. ELF `st_info` is an 8-bit field; the macro expression is promoted to `int`, so list-initialization diagnosed a narrowing conversion even though the encoded value is intentionally one byte. Other constant `ELF64_ST_INFO` sites did not trigger the diagnostic.
- **`f138c26` — `ir: restore nested minimum folding in optimization pipeline`** (`src/ir/pipeline.cpp`): restored the call to `fold_nested_minimums(f)` after `merge_select_diamonds()`, followed by DCE when it changes the IR. This pass is present in `ifconvert.cpp` and upstream invokes it at the corresponding stage; in `devel3` it was otherwise unreferenced, so its implementation and its helper functions were compiled but never executed.

#### Warning classification

- `ELF64_ST_INFO` narrowing: fixed as above; genuine type-cleanliness issue in native ELF generation.
- AArch64 missing `frameless_outside` / `freq_weights`: genuine incomplete allocator integration; fixed.
- AArch64 missing `NeonForm::ShiftNarrow` / `NeonForm::NarrowFloats`: genuine incomplete backend lowering; fixed.
- `extremum`, `split_carried_extremum`, `fold_nested_minimums` unused: revealed a missing optimizer pipeline call; fixed by `f138c26`.
- `vectorize_records()` unused: this is a genuine missing AArch64 optimization integration. Upstream calls it only when the function was fully unrolled (`full`) and the compilation is not optimizing for size (`!small`). `devel3` has a different unrolling path and currently has no equivalent `full` state. Do not call this unconditionally. Add it only after introducing an equivalent, verified full-unroll state or otherwise proving the required preconditions.
- `BuildCache::discard_program`, `lookup_program`, `discard_results` unused: these are currently compiled inline helper functions in the cache implementation and have no call sites in `devel3`; the same definitions are present upstream. This does not indicate a merge regression by itself. Audit the intended cache integration and build configuration separately before removing or wiring them.
- The remaining unused-function warning count (17) is an aggregate compiler diagnostic. The named items include passes/branches intentionally compiled into the unity translation unit but not selected by this target/configuration. Do not silence the whole group with `[[maybe_unused]]`: first distinguish genuinely omitted pipeline calls from target-specific dead code. `fold_nested_minimums` is the concrete omission fixed here; `vectorize_records` remains pending with its upstream gating condition.
- `Plugin::Explain` missing-field initializer and the `Layout` missing-field warning: compare against upstream `master`; these are also present there and are not introduced by the LZCC merge. Leave them alone unless the project chooses a separate warning-cleanup policy.

#### Updated integration plan and remaining work

1. **Re-run Stage 2/3 on the current `devel3` head.** The current log's hard AArch64 failures have source-level repairs, but only the CI build can establish whether the next set of target-specific errors is clear.
2. **Finish AArch64 backend parity.** The allocator traits and the two reported NEON forms are now present. Continue reviewing the remaining `CodeFix`/`FixKind` handling and compare the entire AArch64 backend delta with upstream, including spill/rematerialization, register allocation, fixup resolution, table-base handling and ABI/frame policy. Avoid bulk replacement of the LZCC AArch64 backend.
3. **Restore AArch64 record vectorization correctly.** First map `unroll_loops()` return values and the optimization-level/size gates in the LZCC pipeline. Then introduce a precise equivalent of upstream's `full && !small` condition and call `vectorize_records()` only under that condition, with dominance/DCE checks. This is a semantic optimization integration, not required to compile.
4. **Audit all optimizer declarations that remain unused.** For each, compare call sites in upstream and `devel3`, target/feature gates, and whether LZCC intentionally omitted the feature. Fix actual omissions; do not blanket-annotate or delete functions to silence warnings.
5. **Complete carry optimization as a separate coherent group:** `carries.cpp`, pipeline declaration/call, x64 `AddC`/`SubB`/`Carry` lowering, condition-code lifetime and clobber analysis, plus tests. It remains disabled.
6. **Complete `glibc_bridge` / dynamic loading separately:** driver option and target gate, runtime source manifest, callback bridge, TLS/global handling, ELF writer and runtime tests. The declaration/TLS preservation repair does not enable the feature.
7. **Finish compiler personality and release integration:** verify `ftlc` and `lzcc` names, bootstrap stages and byte identity, static/dynamic link fallback, native object/plugin behavior, runtime memo generation, and FTL TS packaging including ARM64 QEMU `--embed-libs`.
8. **Run semantic regressions after the build passes:** scalar/vector minnum/maxnum (NaN, signed zero, infinities), lane reductions, AArch64 shift-narrow and float narrowing, ELF weak/global/TLS symbol metadata, plugin fix-it behavior, and LZCC-specific runtime/ABI tests.

#### Current verification boundary

All three fixes above were committed after inspecting the relevant source and comparing the AArch64/optimizer paths with upstream. They have not yet been validated by a fresh CI build or runtime tests. The `vectorize_records` pass remains deliberately unwired until its full-unroll precondition is represented faithfully in the LZCC pipeline.

### 6.36 Declare restored nested-minimum pass in the shared IR interface (2026-12-31)

- **Commit `da9ddecb`:** Added `bool fold_nested_minimums(Function& f);` to `src/ir/passes.h`, immediately after `merge_select_diamonds()`.
- **Root cause of the follow-up Stage 1 error:** section 6.35 restored the call in `src/ir/pipeline.cpp` and the implementation already existed in `src/ir/ifconvert.cpp`, but the common pass declaration had not been ported from upstream. Since unity includes `pipeline.cpp` before `ifconvert.cpp`, the later definition is not visible at the call site without the header declaration.
- **Upstream parity:** `master` declares `fold_nested_minimums(Function&)` beside `merge_select_diamonds(Function&)`; `devel3` was missing only this declaration. The implementation and unity inclusion were already present.
- **Fix boundary:** no build-script or compiler-flag change is warranted. The `-Wno-padding` note is a GCC option-recognition message after the compile failure, not the cause of the failure. Keep the existing warning policy unchanged for this repair.
- **Verification:** confirmed the declaration is now present on `devel3` and matches the upstream interface. A fresh Stage 1 build is still required; no local bootstrap was executed here.

### 6.37 Full recursive source-tree comparison: current `devel3` versus upstream `master` (2026-12-31)

After the nested-minimum declaration repair, a recursive Git tree/blob comparison was performed against the current branch heads:

- Upstream `master`: `7233e2ee3a1d51f7301efe9fee13c26480c48b9e`.
- Integration branch `devel3`: `75ea534ea991335895b8044d88a730890506d422` at the time of this comparison (the subsequent log/source commits are on the same line).
- Tree inventory: 576 upstream blobs, 608 `devel3` blobs; 446 identical paths/blobs; 129 paths with differing presence/content; 1 upstream-only path (`docs/apache-2.0.txt`); 33 LZCC-only paths.
- The 129 differing paths include documentation/release material as well as compiler code. The source-code divergence is concentrated in AArch64/x86-64 code generation, backend allocation, driver/cache, frontend semantic analysis, IR/optimizer, Linux ELF, plugin code, runtime/prelude and shared target metadata. The 33 LZCC-only paths are fork-specific API, driver, runtime, plugin, tooling and documentation content and must be retained.
- This full recursive comparison supersedes the earlier limited path fingerprint inventory in section 6.5. In particular, `src/backend/regalloc.cpp` and `src/driver/cache.cpp` are divergent from current `master`; the earlier note that these blobs were identical is not a valid current completion claim. Both need semantic comparison, not wholesale replacement.

#### Integration policy

Do not aim for byte-identical source trees: LZCC has intentional compiler-driver, API, runtime, plugin, native-object, freestanding and release differences. The goal is to account for every upstream 0.5.8–0.5.10 change as one of: (a) already integrated; (b) ported with an explicit LZCC adaptation; (c) intentionally deferred/unsupported with its gate and docs; or (d) still missing and scheduled. No upstream change should remain unclassified.

#### Remaining comparison and port sequence

1. **IR/optimizer contract:** audit `ir.h`, `passes.h`, `pipeline.cpp`, `ifconvert.cpp`, `vectorize.cpp`, `slp.cpp`, `unroll.cpp`, `unroll_jam.cpp`, `memory.cpp`, `target_ops.cpp`, `prepare_codegen.cpp`, `simplify.cpp`, and supporting alias/range/CFG files. Close missing declarations and pipeline call sites only after checking pass preconditions, target gates and dominance invariants. `fold_nested_minimums` is now declared and wired. `vectorize_records` remains missing from the pipeline because LZCC has not yet mapped upstream's `full && !small` precondition. Carry conversion (`carries.cpp`) remains a source-only feature until the complete x64 backend contract is ported.
2. **x86-64 backend and carry flags:** compare `arch/x64/codegen.cpp` and `x64_asm.h` against upstream for carry flag preservation (`AddC`/`SubB`/`Carry`), the `form_carries` invocation, flags-held tracking, BMI2/field scaling, AVX lane folds and register constraints. Integrate `carries.cpp`, its public pass declaration and unity inclusion together with these consumers. Include all required allocator interfaces and condition-code clobber reasoning; do not activate the pass in isolation.
3. **AArch64 backend:** complete a semantic review of `a64/codegen.cpp`, `a64_asm.h`, `neon_form.h`, `vectorize_bytes.h`, and `rt/arch/a64.c`. The reported allocator traits and missing `ShiftNarrow`/`NarrowFloats` forms have source repairs. Still audit upstream additions for spill/rematerialization, table-base retention, code-fix kinds, far-address fallbacks, register lifetimes, ABI/frame policy, and runtime assembly. Keep LZCC-specific changes.
4. **Shared allocator/regalloc:** reconcile `backend/funcalloc.h`, `regalloc.cpp`, and `regalloc.h` as one contract. Upstream adds per-call clobber masks, kept argument registers, frame joins, target frequency weighting and interval-following constraints. Check every architecture's `FuncGen` implementation (`call_clobbers`, policy constants, kept args) before deciding which pieces are portable and which are target-specific. The current x64/A64 policy constants are not proof that the full allocator contract is integrated.
5. **Driver/cache/build:** compare `driver/main.cpp`, `cache.cpp`, `run.cpp`, `upgrade.cpp`, `xmake.lua`, `tools/build-release.sh` and `release.yml`. Retain the LZCC executable naming, forwarding and no-self-update policy while accounting for upstream cache invalidation/reuse, seed/bootstrap requirements, source archive, runtime memo and FTL TS package steps. FTL TS remains part of the project and its own release build, including ARM64 QEMU `--embed-libs`, but is downstream of the core compiler integration.
6. **Frontend/function pointers/shared libraries:** audit the 0.5.8 `sema_funcptr.cpp`, `sema_library.cpp`, `parser.cpp`, `parser_impl.h`, `predef.cpp`, and `targets.h` changes. Separate ordinary function-pointer/C-ABI improvements from the experimental glibc callback/dlopen bridge. The latter remains intentionally deferred and `target_has_dlopen` remains false until frontend conversion, runtime bridge, thread lifecycle, ELF loader and tests are coherent.
7. **Runtime, prelude and target metadata:** compare all changed `rt/runtime/*.c`, `rt/prelude/*.hpp`, `rt/os/*`, `targets.h`, `support/common.h`, containers/parallel/track code and platform files. Preserve LZCC's freestanding/static-runtime constraints and verify the external-runtime and glibc bridge modes do not alter default binaries.
8. **Plugin and host interoperability:** compare plugin load/derive/collect/view code, host/JIT symbol lowering, native ELF object metadata, WASI/macOS/Windows paths and plugin ABI. Preserve the existing LZCC plugin set and public library API.
9. **Release/docs/licenses:** reconcile all upstream release notes, supported target docs, shared-library docs, Apache attribution, checksums and FTL TS license/notice files. Update the release workflow only after the compiler bootstrap and artifacts are stable.
10. **Final validation pass (after integration audit closes):** build stages 1–3; compare bootstrap artifacts; test `ftlc` and `lzcc`; run native-object/shared-runtime, C ABI, plugins, freestanding, runtime memo, FTL TS (including QEMU ARM64), and the x64/AArch64/WASM/macOS/Windows target matrix. Then fix residual compiler warnings/errors and run semantic regression suites.

#### Completion criterion

Integration is considered complete only when each current upstream code/release change is accounted for in the classification above, LZCC-only behavior has been preserved, and all intentionally deferred capabilities remain explicitly gated/documented. Only then should the final compile/test cleanup pass be treated as the remaining task. The current work is still in the comparison/integration phase.

### 6.38 Carry optimizer source wiring (2026-12-31)

- **Commit 1:** Declared `form_carries(Function&)` in `src/ir/passes.h`, alongside the related x64 IR transformation declarations.
- **Commit 2:** Added `#include "ir/carries.cpp"` inside the existing `#if defined(FTL_ARCH_X64)` unity-build branch, immediately before `arch/x64/codegen.cpp`, matching upstream's architecture gate and declaration/definition order.
- This makes the already-restored `src/ir/carries.cpp` a real x64 build component while keeping it out of AArch64/WASM/other targets. It is not yet invoked: x64 codegen's carry-flag tracking and `AddC`/`SubB`/`Carry` lowering must be ported before calling `form_carries()`.
- The next homogeneous change group is the x64 backend carry contract: IR-forming invocation, flag-liveness analysis, carry reload/seed handling, carry arithmetic emission, and flag-preserving instruction selection. Do not enable the pass until those pieces land together.

### 6.39 Port x64 carry flag tracking and arithmetic helpers (2026-12-31)

- **Commit `c2841da`:** Added the x64 backend's carry-state support as a self-contained helper group in `src/arch/x64/codegen.cpp`.
- Extended `Fold::Kind` with `CarryFlag = 31` and excluded this marker from `reads_operands()`, matching upstream's special treatment for carry values consumed directly from EFLAGS rather than materialized as ordinary data.
- Added `flag_pass_`, `flags_pass_`, `FlagKeep`/`FlagUse`, `hold_flags()`, `carry_in()`, and included `flag_pass_` in the reusable `FuncGen::spares()` bundle.
- Added `zf_holds()` using the existing `Asm::flags_held()` tracking already present in the LZCC x64 assembler.
- Ported the upstream `is_carry_arith`, `keeps_flags`, `keep_carries_in_flags`, `carry_around`, `load_carry`, and `carry_arith` helpers. These cover local and loop-carried flag lifetimes, carry seeding/reloading and ADC/SBB lowering.
- This commit deliberately does **not** call `form_carries()` or enable carry operations in the emitter. The next group must wire the pass trigger, folded carry compare detection, instruction-emission flag windows, compare reuse and `AddC`/`SubB`/`Carry` opcode cases together.
- **Verification:** source comparison and dependency checks only; no x64 compiler build or machine-code execution has been run.

### 6.40 Wire carry formation and EFLAGS preservation through x64 code generation (2026-12-31)

- **Commit `955aac1`:** Connected the carry pass to the x64 backend in `src/arch/x64/codegen.cpp`.
- The pre-codegen transform scan now requests `form_carries(f_)` for unsigned less/greater comparisons and overflow operations, plus 64-bit add/sub followed by shifts by 32 or 63, matching upstream's candidate gate. It runs after the other existing x64 IR transforms and before division pairing.
- After load/operand folding, the backend detects whether `AddC`/`SubB` operations need flag propagation and computes the per-instruction `FlagKeep`/`FlagUse` windows.
- Wired carry flag windows into block and instruction emission with `hold_flags()`, including entry carry state, per-instruction EFLAGS preservation, and frame restoration via LEA when flags must survive.
- Added compare-flag reuse (`compare_held()`), zero-flag hold checks, and the x64 emitter cases for `AddC`, `SubB` and `Carry` (including ADC/SBB and SETC-based materialization).
- This is the first source-level end-to-end wiring of the feature, but it remains unverified. The next comparison pass must review the entire carry-related upstream diff and ensure all EFLAGS-clobbering paths (especially branches, calls, edge moves, wrapped frames, debug/CFI paths, and split allocation regions) obey the carry window. Then add focused IR-to-machine-code tests before relying on the optimization.
- **Verification:** no local build, disassembly comparison, runtime arithmetic test or CI run has been performed. The user's stated policy remains to complete the source integration audit before the final compile/test cleanup pass.

### 6.41 Complete carry-aware operand folding, allocation and frame policy (2026-12-31)

- **Commit `ea3c995`:** Ported the carry-specific x64 allocator/operand rules adjacent to the flag-window implementation.
- Load folding now recognizes `AddC`/`SubB` safely, including operand order and avoiding folding the incoming carry operand itself.
- `AddC`/`SubB` are recognized as two-address operations. Their def/use hints avoid destructive operand overlap; a following `Carry` result gets a soft interference hint against live phis.
- The x64 `needs_gpr_register()` value classification now accounts for carry arithmetic and `Carry` extraction.
- Restored the upstream `reads_wide_in_place()` analysis and used it, together with the existing folded-index proof, when allowing zero-extended 32-bit values to remain in a 64-bit register. Carry-fused compares are excluded from this shortcut.
- Frame wrapping now refuses to create a wrapper whose entry carries live EFLAGS state. This prevents a generated prologue from silently clobbering a carry chain.
- **Verification:** source-level comparison only. The remaining EFLAGS-sensitive scalar operations and assembler rewind bookkeeping are the next emitter review group; no build or runtime tests have been run.

### 6.42 Preserve EFLAGS across ordinary x64 instruction selection and assembler rollback (2026-12-31)

- **Commit `c2fedd5`:** Completed additional flag-preserving scalar lowering paths in `src/arch/x64/codegen.cpp` and assembler state maintenance.
- While `hold_flags()` is active, integer addition now prefers LEA forms (including `add -1` via INC) so it does not overwrite the carry chain. Low-bit zero-extension operands are simplified before selecting the LEA operands.
- ANDN lowering now handles a folded memory operand and marks the result's zero flag for later reuse; BLS AND likewise records its ZF-producing operation.
- Small left shifts by 1–3 can use LEA even when the source needs to be copied into the destination, allowing the operation to preserve EFLAGS during a carry window.
- Rewinding an unparked move now resets `Asm::moves_to`; otherwise `flags_held()` could incorrectly treat discarded move bytes as still present and claim EFLAGS survived.
- The existing `x64_asm.h` move tracking was already identical to upstream, so this change updates only its rollback consumer.
- **Verification:** source-level parity with upstream for the selected hunks. No emitted instruction/flag-lifetime tests have run.

### 6.43 Correct an accidental placeholder in the x64 BLS lowering edit (2026-12-31)

- **Commit `3a96934`:** Restored the existing `BlsOperand` AND/XOR code-generation branch in `src/arch/x64/codegen.cpp`. During the EFLAGS-preservation edit, a temporary placeholder had been inserted in place of that original branch. The placeholder is removed and the original BLS instruction selection, `finish()`, and AND zero-flag tracking are restored.
- This was an editing mistake, not an upstream integration change. The correction is kept as its own commit so the transient broken state remains visible and the repair is explicit.
- **Verification:** re-fetched the current file and confirmed the placeholder text is absent and the original BLS branch is present. No compiler build has been run.

### 6.44 Restore the upstream full-unroll gate for AArch64 record vectorization (2026-12-31)

- **Commit 1:** Declared `vectorize_records(Function&)` in `src/ir/passes.h`; the implementation is in `src/ir/vectorize.cpp`, already included by the unity build.
- **Commit 2:** In `src/ir/pipeline.cpp`, moved the `full` unroll-result state to the enclosing optimization-function scope and defined `small = m.optimize_size || (f.attrs & FnAttr::Cold)`. The later AArch64 pass now runs only when `target_has_neon && full && !small`, then simplifies, eliminates dead code and checks dominance, matching upstream's feature gate.
- **Root cause:** `vectorize_records()` and its implementation were present but the pipeline call and pass declaration were missing. The existing LZCC unroller already returns `2` for the full-unroll case, so no change to the unroller itself was needed; only the state lifetime and invocation were missing.
- This closes the unused `vectorize_records()` warning as an integration omission rather than silencing it. It also brings the AArch64 optimizer sequence closer to upstream while preserving LZCC's own unroll implementation.
- **Verification:** source-level inspection only; no AArch64 bootstrap, record-vectorized output, or runtime equivalence test has been executed.

### 6.45 Correction to the path-level classification in section 6.37 (2026-12-31)

A renewed direct blob-SHA comparison of the current `devel3` and `master` versions corrects several statements in section 6.37. The following files are **byte-identical** to current upstream `master`, and should not be listed as pending integration merely because related callers differ:

| File | `devel3` blob SHA | `master` blob SHA | Result |
|---|---|---|---|
| `src/backend/regalloc.cpp` | `b9747abff85ffa761c837a0d724e677022334d57` | same | Identical |
| `src/backend/regalloc.h` | `4c6d49f8f951e6b3f962a071da8c3865e6eb6d3d` | same | Identical |
| `src/driver/cache.cpp` | `34e7abb5e4cf1f1e2530ca13ca9a80d29a899831` | same | Identical |
| `src/driver/run.cpp` | `620e1c943c5e61c447c6f84ceff8016abd43849d` | same | Identical |

Therefore the earlier statement in section 6.37 that `regalloc.cpp` and `cache.cpp` were divergent is withdrawn. The remaining allocator-level divergence is in `src/backend/funcalloc.h` (devel blob `03ed1443abfb912fd096732f26154c8799db19e1`, upstream `f2268447b09e8e82214f3226b0c908bd809ec1da`). The driver-level divergence is primarily `src/driver/main.cpp` (devel blob `726d0375d46ab9bad022d5c5d3d55d88d79df8c2`, upstream `d701963704573484c00d00a9468b68be98b3e514`).

Other directly confirmed divergent paths include `src/front/preprocess.cpp`, `src/front/libimage.cpp`, `src/plugin/plugin.h`, `src/plugin/plugin.cpp`, `src/front/sema_funcptr.cpp`, `src/front/sema_library.cpp`, `src/targets.h`, `src/rt/runtime/order.txt`, and `src/os/linux/elf.cpp`. These require semantic review because they contain LZCC-specific behavior; their divergence does not mean they should be replaced wholesale.

Warning interpretation update: the unused `BuildCache::discard_program`, `lookup_program`, and `discard_results` functions in `cache.cpp` are present identically upstream. Their absence from current driver call sites is not a missing upstream code port. Keep them pending only as a decision about whether LZCC should adopt the corresponding whole-program cache path; do not label them merge omissions.

This correction supersedes the inaccurate file-level classifications in section 6.37. The high-level subsystem plan remains valid, but future work will prioritize only verified, semantically relevant deltas.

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
- At this historical checkpoint no changes were made to `master` or any branch other than `devel3`. No build/test result was claimed in this entry.

### 6.47 Fix two bootstrap compile errors (2026-12-31)

- **Commit 4cf1c6b:** Removed the second declaration of `small` in `src/ir/pipeline.cpp`. The earlier declaration already covers the vectorization and unroll gates, so the duplicate local was unnecessary and caused the stage-1 bootstrap compilation failure.
- **Commit a1fca33:** Made `FuncGen::all_folded_index_uses` accept `const Inst*` and iterate its use list as `const Inst*`. The caller's range predicate receives `const Inst*`; the helper only reads instruction IDs, opcodes and operands, so const-correctness is the appropriate fix without weakening the caller's type.
- These are the two actionable C++ errors shown in the supplied log. The `-Wno-padding` note is a compiler-option diagnostic, not the cause of the nonzero exit; it is not changed here.
- **Verification:** source-level edits and GitHub commits only. No local build or CI rerun has been performed; the user should rerun the failing stage-1 workflow to expose any subsequent diagnostics.


### 6.48 Correct the GCC padded-warning option in the release workflow (2026-12-31)

- **Commit d504871:** Replaced all seven occurrences of `-Wno-padding` with GCC's actual option `-Wno-padded` in `.github/workflows/release.yml`. GCC names this warning `-Wpadded`; the `-Wno-padding` spelling is unrecognized and therefore had no effect.
- This accounts for the non-fatal `cc1plus` note in the supplied build log. It was not responsible for the exit status, which came from the two C++ errors fixed in 6.47.
- **Verification:** confirmed seven replacements in the workflow source. No CI rerun has been performed.


### 6.49 Restore FTLC padding-warning suppression and isolate x86 intrinsics on AArch64 (2026-12-31)

- **Commit `8dcc5d4`: Restored the seven `-Wno-padding` occurrences in `.github/workflows/release.yml`. This is FTLC's own warning option (`[-Wpadding]`), not GCC's unrelated `-Wpadded` spelling. The top-level `FLAGS` covers the self-hosted stages; the explicit occurrences cover generated-tool, GCC fallback and runtime-memo commands.
- **AArch64 root-cause repair:** the x86 intrinsic section of `src/rt/prelude/intrinsics.hpp` was gated only by `__x86_64__`, while the AArch64 section is gated by `__aarch64__`. Make the x86 gate explicitly exclusive: `#if defined(__x86_64__) && !defined(__aarch64__)`. This prevents a mixed host/target predefined-macro environment from exposing x86-only declarations such as `__builtin_ftl_vtoint` while the selected target is AArch64. It does not change x86 builds, where `__aarch64__` is absent.
- The `free(): double free detected` / signal 6 is downstream of the frontend error during compiler error recovery; it should be re-evaluated after the unsupported intrinsic path is removed. No independent memory-management fix is justified from this log alone.
- **Verification:** confirmed the release workflow has seven `-Wno-padding` occurrences and the AArch64/x86 intrinsic guards are mutually exclusive. Source-level check only; no AArch64 bootstrap rerun has been performed.

### 6.50 Correct release-asset warning flags and cross-target intrinsic gating (2026-12-31)

- **Commit `a2e953a`:** Added `-Wno-padding` to the `flags` array in `tools/build-release.sh`. The seven occurrences in `.github/workflows/release.yml` covered the bootstrap and helper commands, but the release-asset builder has its own independent flags array. Its x64, AArch64, macOS, Windows and WASI target compilations therefore still emitted FTLC's `[-Wpadding]` diagnostic. This closes the missing propagation path rather than changing the structure of `LzccOpts`.
- **Commit `24c0f0f`:** Changed the x86 intrinsic prelude guard to `#if defined(__x86_64__) && !defined(FTL_ARCH_A64)`. During cross compilation, the stage compiler is still an x86-64 host process, so `__x86_64__` remains defined even when the requested FTLC target is AArch64. The target-selection macro is `FTL_ARCH_A64`; testing `__aarch64__` was therefore insufficient. The new condition keeps x86 declarations such as `__builtin_ftl_vtoint` out of AArch64 target prelude processing.
- **Correction to 6.49:** Its explanation that `__aarch64__` would exclude the x86 section in the mixed host/target case was incomplete. The observed failure confirms that FTLC's target macro, not the host compiler's architecture macro, must control this exclusion.
- The reported double-free / signal 6 remains unclassified. It may be a secondary failure during diagnostic recovery, but only a successful rerun after the intrinsic fix can establish whether it persists independently.
- **Verification:** source-level checks confirm the release-asset flags now include `-Wno-padding` and the x86 prelude condition excludes `FTL_ARCH_A64`. No release workflow or AArch64 build has been executed in this session.



---

## 7. Phase 3 part 2 — FTLC 0.5.10 integration on `devel4` (2027-01-01)

### 7.1 Active baseline and branch discipline

- **Only writable branch:** `devel4`. Its inspected head at the start of this phase was `6d19a23e1af51f4d96d7a2de50c34804f050985c`.
- **Upstream reference:** `master`, at `7233e2ee3a1d51f7301efe9fee13c26480c48b9e`, tagged/reported as FTLC 0.5.10. This branch is read-only.
- **Common ancestor:** `b4d0130073301882fcef1bbd54048f210fa94761`, FTLC 0.5.7. The upstream line has three release commits after this base (0.5.8, 0.5.9, 0.5.10); the LZCC integration line has its own independent history. This is a semantic integration, not a fast-forward.
- The version declaration in `devel4/src/version.h` already reads `0.5.10`. A version string alone does not demonstrate that all 0.5.8–0.5.10 behavior is integrated.
- The comparison between `devel4` and `master` reports 300 changed paths. That set includes differences in both directions, LZCC-only implementation, upstream-only FTL TS, documentation, build/release tooling, and files modified on both sides. It must not be interpreted as 300 unported upstream files.
- Keep the 2026-12-31 `devel3` entries above as historical checkpoint records. Do not silently change their branch names or commit provenance.

### 7.2 Documentation corrections and source-of-truth policy

- This document preserves the detailed rationale, integration playbook, and checkpoint history. The condensed companion `docs/lzcc-and-ftlc-phase-3-p2-log.md` is a navigation/handover summary, not an independent authority: keep its current branch, completion status, and pending-work summary consistent with this file.
- The old handover text contained stale active-branch instructions and repeated a `devel3` handover after later checkpoints. The active target is now unambiguously `devel4`.
- `docs/fork.md` is the primary description of the LZCC personality, native-object workflows, runtime forwarding, plugins, and freestanding behavior. `docs/interoperability.md` defines the ABI boundaries and limitations. `docs/build.md` describes the self-hosted build and Xmake entry points. Preserve these distinctions while integrating upstream docs.
- Upstream shared-library loading (`dlopen`) is not the same feature as LZCC's native shared-library output (`-shared -fPIC`) or its shared FTLC runtime. Keep those three concepts separate in code and documentation.

### 7.3 First current-state classification

The following is an initial scope classification, not a declaration that these items have passed review:

| Area | Current interpretation | Integration rule |
|---|---|---|
| FTLC 0.5.8–0.5.10 compiler core | Several upstream changes have already been ported in the carried-forward checkpoints, while substantial AArch64, x86-64, IR, driver, runtime, and frontend differences remain. | Re-audit the actual `devel4` files and their call sites; do not infer completion from an old commit note or blob-level equality. |
| x86-64 carry / EFLAGS | The carry pass and EFLAGS preservation work in checkpoints 6.38–6.43 are recorded as source-level ports. | Treat this as a connected IR-to-emitter change. Validate all flag-clobbering paths and arithmetic results before calling it complete. |
| x86-64 low-bit / BMI2 and vector lanes | Checkpoint 6.25 ports `low_bits_read()` and guarded constant-shift `RORX`; commit `5101759` adds the guarded F64 lane-0 VEX optimization and its dying-register destination selection. | Source-level changes only; validate generated instructions, liveness and numerical semantics, particularly F64 scalar/vector lane boundaries. Continue auditing remaining codegen and cache/runtime changes. |
| AArch64 codegen ordering / call preservation | Checkpoint 6.26 records near-data addressing, 6.44 record vectorization, and commits `76748ed` / `85f8935` now port callee-first ordering plus AArch64 emitted-register clobber summaries. | Source-level port only. Validate the conservative decoder against the LZCC emitter, native-object/freestanding modes, direct/indirect calls, recursion, setjmp and jump tables; no build/runtime pass is claimed. |
| Dynamic loading and glibc bridge | The 6.18–6.19 checkpoints deliberately restored an unsupported-loader fallback rather than activating an incomplete loader. | Reconcile the 0.5.10 loader, callback-entry, ELF, and runtime work as one dependency group; do not copy runtime files without the compiler-side metadata and target gates. |
| Driver / runtime forwarding | LZCC's native-object driver and symbol-forwarding profiles are distinct from FTLC's standalone dynamic loader and from the `glibc_bridge` mechanism. | Keep command-line behavior, runtime selection, linker invocation, and ELF layout consistent across both compiler personalities. |
| FTL TS | Upstream introduces a substantial separate `ts/` tree. | Treat it as a separate product/tooling decision with independent build, license, distribution, and release consequences. Do not blend it into the C/C++ compiler core by default. |
| Build and release | `devel4` already contains LZCC-specific release/build work; upstream also changed release, source-upgrade, docs, and packaging behavior. | Compare workflow semantics and asset names; preserve LZCC outputs and ensure every warning/flag change reaches the actual asset builder as well as CI commands. |

### 7.4 LZCC's contribution: structure and user-facing surface

The integration must preserve more than isolated code patches. The LZCC contribution is also a product and architecture model:

1. **Two compiler personalities in one source tree.** Invocation name and explicit `--driver=ftlc` / `--driver=cc` selection separate the standalone FTLC path from the GCC/Clang-compatible LZCC driver. Upstream improvements must not accidentally force LZCC behavior onto standalone FTLC users.
2. **A real toolchain boundary.** LZCC adds command-line parsing and dispatch, native-object emission, linker orchestration, runtime-object and external-runtime modes, shared-runtime construction, host-symbol forwarding, and platform-specific ELF/Mach-O handling. Those features form a workflow, not a bag of independent patches.
3. **A documented interoperability contract.** The supported C ABI and its limits, function-pointer trampolines, variadic handling, aggregate classification, and C++ ABI isolation are part of the product contract. A patch that changes one side of the boundary must be reviewed against the others.
4. **Extension and service surfaces.** Plugins/generated code, Git includes, the library API, daemon operation, freestanding mode, and Xmake integration affect how users consume and extend the compiler. Their dispatch and build wiring matter as much as their implementation files.
5. **Command-line UX is part of the architecture.** Executable naming, driver selection, help text, option validation, mode conflicts, diagnostics, output naming, and linker selection are stable user-facing interfaces. Integrating upstream parser/driver changes must preserve those behaviors intentionally.

### 7.5 Post-merge patch-and-injection direction (record only; do not implement during this merge)

After the 0.5.10 integration is complete, the intended maintenance model is to keep upstream FTLC as the clean baseline and reapply LZCC capabilities through a small number of documented, dependency-ordered patch groups plus explicit injection points.

The key design pressure is output-mode selection. FTLC's default whole-program path is static and self-contained; LZCC needs relocatable object and shared-library workflows. Those modes should be selected at stable compiler seams (for example, backend/object emission, symbol and relocation handling, runtime selection, and driver/link orchestration), not by fragile path-string rerouting scattered through the source.

Candidate mechanisms include compile-time feature gates (`#if / #else / #endif`), target/mode traits, narrowly scoped overloads or adapter functions, and explicit backend/driver interfaces. The final choice should follow the actual dependency graph uncovered during this merge. Avoid designing a generic injection framework prematurely.

For the later phase, maintain an inventory with: (a) LZCC behavior/capability, (b) current implementation locations, (c) upstream files/functions it must interact with, (d) stable injection seam, (e) mode/target conditions, and (f) tests proving both FTLC-default and LZCC-compatible behavior. No code change for this future model is authorized by this note; finish and verify the current merge first.

### 7.6 Verification boundary and next sequence

- The branch/document/source comparisons above are repository inspections only. No bootstrap, runtime test, ABI test, cross-target execution, or CI success is claimed here.
- Continue in small commits, and update this log with the precise files, semantic rationale, verification performed, and any unverified assumptions in each commit.
- Review next in dependency order: (1) finish source-level reconciliation of the now-wired Linux glibc bridge (§7.24), including any remaining loader/ELF/ABI/driver mismatches; (2) separate vanilla FTLC whole-program cache reuse from an LZCC cache/key path that accounts for `fn_entries`, host imports/exports and output mode, keeping both compile-time paths maintainable; (3) continue remaining frontend/backend/IR diffs only where direct source inspection confirms missing behavior; (4) shape the post-merge build/link substitution seams so selected functions/runtime/driver implementations turn vanilla FTLC into LZCC without duplicating the compiler core; (5) validate the release workflow without publishing and decide FTL TS packaging; (6) once integration is complete, run staged bootstrap, `-fdlopen` system-library/callback/thread tests, native-object/shared-runtime, ABI, cache, parser and target validation.
- Never write to `master`, `lzcc`, `devel3`, `devel2`, or any other branch. All writes for this phase are to `devel4` only.


### 7.7 AArch64 callee-aware call preservation and codegen scheduling (2027-01-01)

**Code commits:** `76748ed399a55b8f900c779a4cf9b0d6976e2819` and the follow-up `85f8935a429aeadf1d69e52f7bf7a8fe16023211`.

This is a dependency-complete source port of the upstream 0.5.10 AArch64 call-preservation path, adapted to the LZCC AArch64 emitter rather than replacing that emitter:

- `src/ir/passes.h`: adds the opt-in `FunctionSink::bottom_up` flag.
- `src/ir/ir.h`: adds per-function `codegen_after` ordering metadata. Existing LZCC fields (`link_name`, aliases, section, native-object metadata, etc.) remain untouched.
- `src/ir/pipeline.cpp`: ports `callees_first()`, which builds a dependency graph from direct calls and the shared runtime helpers, records the selected generated-before dependencies, and uses the existing parallel graph scheduler. The bottom-up path is selected only when the sink opts in; all other backends keep the existing scheduling path.
- `src/arch/a64/codegen.cpp`: adds `FuncCode::clobbers`, a jump-table marker, and a code-scan boundary; adds `generated_before()`, the AArch64 `call_clobbers()` trait hook, the instruction-word register-write decoder, recursive callee-clobber aggregation, and the per-function summary assignment in `Executable::take()`.
- The existing LZCC `FuncAlloc` implementation already has `call_masks_`, `call_clobbers` detection, and kept-argument support. Those hooks were verified in the current branch and reused; no redundant allocator rewrite was made.
- The AArch64 backend opts into bottom-up order only for optimized non-macOS output, matching the upstream gate. Unknown instruction encodings, undefined functions, setjmp-sensitive functions, naked assembly, empty code, and unavailable callee summaries conservatively produce `all_clobbers`.
- The current LZCC AArch64 emitter materializes floating constants into instructions and has no terminal inline literal pool. Therefore `FuncCode::pool` defaults to `SIZE_MAX`, meaning the decoder scans the complete generated word stream. Inline jump-table emission sets `tables` so the decoder can account for its embedded table data.
- The second commit sets `copies = !bottom_up`: the upstream bottom-up pipeline returns before the identical-function copy pass, and upstream AArch64 does not expose the LZCC `take_copy` / `same_code` hooks. This avoids computing duplicate-function groups that the selected pipeline cannot consume, while retaining LZCC's existing copy behavior when bottom-up scheduling is disabled (including the macOS and non-optimized paths).

**Integration rationale:** call-site allocation now uses a known generated callee's actual clobber set instead of always assuming every caller-saved register is lost. Argument registers that the callee does not overwrite are retained through the existing kept-argument mechanism. The call graph scheduling is essential: a summary is trusted only when the callee is in the caller's recorded `codegen_after` set and its code is already available. All other calls fall back conservatively.

**LZCC-specific preservation:** this change leaves the fork's near-data placement, far-range relocation fallback, freestanding entry selection, native-object relocation records, function extraction / C-cell output, `DataFix::func`, handwritten runtime emitters, and macOS-specific paths in place. The code generator was not replaced by the upstream AArch64 file. The `FuncCode` metadata was adapted to this branch's no-literal-pool emitter.

**Verification boundary:** fetched and re-read all four modified source files from `devel4`; checked the expected scheduler, interface flag, Function metadata, AArch64 trait, decoder, summary assignment, jump-table marker, and retained LZCC entry/object paths. The two commits are visible on `devel4`. No local compiler build, AArch64 QEMU execution, native-object link test, ABI test, or passing workflow run is claimed. The GitHub push-workflow query returned no runs for the code commit.

**Required validation before treating this as complete:** build the AArch64 target; compare generated code and runtime behavior for leaf calls, direct calls to generated callees, indirect calls, recursion, external/undefined calls, setjmp/naked-assembly functions, and jump tables; exercise Linux static, LZCC native-object/shared-runtime, freestanding, and macOS/non-optimized fallback paths. Check that unknown emitted words always select the conservative mask. Only after these checks should the optimization be marked verified.


### 7.8 x86-64 F64 lane lowering and loop/flag safety (2027-01-01)

**Code commit:** `51017595e24b79ef77a56b03ec920a6b995a190f`.

This small x64 codegen group ports three upstream refinements that were not yet present in the devel4 file:

- **Nested-loop latch ordering safety:** `rotate_joined_latches()` no longer rejects every latch beginning with a Phi. It permits the general case but refuses to move such a latch ahead of a block in a deeper nested loop dominated by the loop header. This retains the upstream code-layout optimization without reordering a Phi-bearing latch across nested-loop structure.
- **F64 lane-0 lowering under VEX:** when optimized VEX codegen is active, a lane-zero `VLane` of type `F64` is marked `Fold::LowBits` only if all its non-empty uses are same-block `FAdd`, `FSub`, `FMul`, or `FDiv` instructions which are not themselves folded. The arithmetic emitter then consumes the original vector value's low lane directly.
- **Dying-register destination selection:** `dest_or_dying()` chooses a dead source register for the result when safe, avoiding an extra copy in the VEX three-operand path. The source register is reused only after checking its interval occupancy at the instruction position.
- **EFLAGS preservation:** two remaining zero-comparison fast paths now use `zf_holds()`, consistent with the previously ported `Asm::flags_held()` tracking for harmless register moves. A strict equality check against the last emitted byte was too conservative after a move that does not alter flags.

**LZCC integration boundary:** the VLane optimization is gated by `opt_ && vex()`; the existing non-SSE2 soft-float branch remains unchanged and is taken before this SSE/VEX lowering. No LZCC runtime helper, native-object relocation, callback, linker, or cache serialization code was replaced by this commit.

**Related upstream delta still under review:** the remaining x64 codegen patch changes local-constant/code-pool serialization and adds generated callback and `glibc_bridge` helper entry sequences. LZCC continues to bypass per-function memoization for functions with `local_consts`; those serialization changes are therefore not needed for this isolated memo-key correction. The callback/bridge sequences still require reconciliation with LZCC's host-entry, ELF, runtime, and driver contracts.

**Verification boundary:** re-fetched the committed `src/arch/x64/codegen.cpp` and checked that the nested-loop Phi guard, F64 low-lane analysis and emission, `dest_or_dying()`, and `zf_holds()` fast paths are present. No build, executable comparison, AVX/VEX hardware test, numerical regression test, or passing workflow is claimed.

**Required validation:** build x86-64 with and without AVX/VEX enabled; test F64 lane-zero arithmetic with same-block and cross-block/mixed uses, both commutative and non-commutative operations, register pressure/spills and aliasing; compare results around NaNs/signed zero; exercise nested loops with Phi latches and verify dominance; test flag-dependent branches after register moves. Then validate normal LZCC executable and native-object/shared-runtime builds.


### 7.9 x86-64 function-memo dependency and analysis-epoch correctness (2027-01-01)

**Code commits:** 31857e0b617b131da492a7279c84de4b44b17b33 and b7ece6b2745db7578b7851803296cbd8a3b18451.

**File:** src/arch/x64/codegen.cpp.

This ports the upstream 0.5.10 cache-key dependencies which affect whether a previously generated function body may safely be reused:

- key_callee_facts() now includes Function::may_hang, a property that can affect optimizer/codegen behavior.
- Portable function-code keys now record whether dominator, RPO, loop, and reachability analyses are valid for the current CFG epoch. A dominator ID is included only when the dominator epoch is current; otherwise the key records the absence of trusted dominance data. This prevents a cache key from treating stale analysis metadata as current.
- The exact memo dependency closure now records facts for function-pointer table targets reachable from callees and for the relevant runtime helper functions. This supplements the prior function-pointer-table size/name summary.
- The immutable-global relocation traversal now adds reached string references to the CodeRefs ordinal table and hashes each resulting ordinal into the memo key. This both preserves the encoder/decoder reference map and makes those indirectly reached string dependencies part of cache identity.
- The change deliberately leaves the LZCC !f.local_consts.empty() memo bypass intact. The upstream local-constant/code-pool serialization changes are not needed while these functions are not eligible for memoization, and must be considered separately if that policy changes.
- LZCC-specific relocation identity remains in the key/codec path, including GOT, GOTTP, TLS-GD, local, code, and image relocation distinctions. The edit did not replace LZCC's SymReloc representation or its encoder/decoder.

**Whole-program cache decision — deferred intentionally:** upstream adds IR::module_key() and uses BuildCache::lookup_program() to skip optimization/link work for an identical whole program. LZCC's BuildCache already contains the generic lookup/store primitives, but its main.cpp does not use this path. Upstream's module key returns false for non-empty host imports/exports and hashes its own callback map; the LZCC module additionally carries fn_entries, host_imports, host_exports, and native-object/runtime state. Do not copy the upstream module key or activate program reuse until all output-affecting LZCC state is included and the eligibility rules exclude unsupported modes. This is a product-level cache policy choice, not a missing cache.cpp port.

**Callback / glibc bridge decision — defer to one end-to-end group:** upstream x64 emits __ftl_glibc_bridge_* entries alongside raw function-pointer trampolines. LZCC has its own function-entry map and host import/export contracts, and the current fork intentionally keeps upstream dlopen support disabled pending runtime/manifest/target integration. Do not copy those machine-code byte sequences alone. Review the driver option, sema metadata, src/os/linux/elf.cpp, runtime order/embedding, native-object/shared-runtime output, and ABI entry/exit behavior together.

**Verification boundary:** re-fetched the committed file and checked that the new may_hang fact, portable CFG epoch fields, dominance validity guard, hashed reached-global string ordinals, and transitive callee/runtime facts are present. The upstream comparison contains the same dependency rules. LZCC relocation tags and the local_consts memo exclusion remain present. No build, cache-hit/miss replay, cache corruption test, or runtime equivalence test has been executed.

**Required validation:** test cache keys before/after changes to a function-pointer table target's attributes/body facts, runtime helper signatures/flags, immutable global relocation strings, and CFG analysis invalidation; verify a cached portable body does not reuse stale dominator state. Exercise cache pack and disk memo encode/decode with local/ordinary/global/string/GOT/TLS relocation forms. Then run x64 build and compile/cache replay tests before marking the change complete.


### 7.10 C++ preprocessor translation-unit state for static templates and local-static types (2027-01-01)

**Code commit:** c585b05558e15963a0c895ab62265b8ac235ba96.

**File:** src/front/preprocess.cpp.

The upstream 0.5.10 classifier change was ported into LZCC's existing token_state() logic:

- Track whether the current declaration is a template in addition to the existing shared/inline state, resetting that flag at the same declaration boundaries.
- Conservatively classify a file as requiring a separate translation unit when a static template declaration ends at the relevant top-level boundary.
- Inside a function-local static context in C++, conservatively classify nested struct/class/enum/union and selected array-type syntax as requiring separate handling. This avoids incorrectly treating these declarations as safely shareable when preprocessing/parallel TU state is partitioned.
- Preserve the existing LZCC transition: if (parens == 0 && t == Tok::Assign) is_static = false. It is not in the upstream hunk and remains part of the fork's current classifier behavior.
- The upstream #embed input-tracking/fstat-stamp change was already present in devel4 (Track::read(path, bytes, stamp)); it was inspected and intentionally not duplicated.

**Integration rationale:** this is a preprocessing/unit-boundary correctness rule, not a compiler backend optimization. It belongs alongside LZCC's unit partitioning and incremental input tracking, and should not be mixed into linker or native-object work.

**Verification boundary:** re-fetched the modified file and checked that the template flag is initialized/reset, template tokens update it, both new conservative classification guards are present, the LZCC assignment reset remains, and #embed tracking remains unchanged. No preprocessing test, multi-TU C++ build, cache replay test, or compiler build has been run.

**Required validation:** test static template definitions at namespace and local scopes; nested local-static classes/structs/enums/unions and array declarations in C++; verify files classified into the conservative state do not get merged/parallelized incorrectly; verify ordinary inline/template declarations remain correctly shareable; exercise #embed input tracking and incremental cache invalidation.


### 7.11 IR branch reasoning and dependency-aware branch-arm sinking (2027-01-01)

**Code commit:** 76603a863f10b613820f02005b1603dcff353203.

**File:** src/ir/branches.cpp.

Two upstream 0.5.10 refinements were integrated while retaining LZCC's additional branch-chain and counter-offset logic:

- **Non-negative range proof:** in addition to an existing direct non-negative range and the subtraction proof, an Add with a constant right operand may be proven non-negative when signed wraparound cannot invalidate the threshold. The check guards the -c calculation against the signed minimum for the operation width, and uses the existing range facts for the left operand.
- **Branch-arm dependency classification:** the slot-building pass now scans branch blocks backwards. A movable instruction receives a unique slot only when it has not already been marked as a dependency of a later non-movable/already-slotted instruction. Otherwise its slot is cleared and same-block operands are marked as dependencies. This prevents a producer from being treated as an independently movable candidate when its use/ordering relationship cannot safely move with it.
- Adds the upstream empty-candidate guard before constructing the indexed use table.
- Preserved LZCC's chain_node() check, counter_offset() handling, and its insertion-order logic. The change does not replace the fork's branch structure policy.

**Integration rationale:** branch sinking and range-based simplification are coupled to dominance, use indexing, and instruction ordering. The upstream slot logic was adopted inside the LZCC implementation rather than replacing the function wholesale, so LZCC's extra branch-chain protections remain active.

**Verification boundary:** re-fetched src/ir/branches.cpp and checked the signed-minimum guard, reverse scan, dependency slot marking, empty-candidate guard, plus continued presence of chain_node() and counter_offset(). No IR unit test, optimizer differential test, compiler build, or executable runtime comparison has been run.

**Required validation:** exercise Add-based non-negative proofs at I32/I64 boundary constants (including signed minimum), with/without nsw; branch-arm sinking with movable producers consumed by non-movable ops, Phi users, multiple arms, chain nodes, and counter-offset loops; compare optimized output and runtime results against a build with the pass disabled.

### 7.12 IR increment-sinking scan bounds and safety (2027-01-01)

**Code commit:** a954616bd059d3fb1a6650a45982619f99a430bd.

**File:** src/ir/branches.cpp.

The upstream increment-sinking scan was adapted to retain LZCC's conservative read_at() probe while fixing the candidate search horizon:

- Removed the blanket skip for blocks with more than 2048 instructions. Large blocks can now be considered.
- Phi-based recurrences scan to the end of the block, because all recurrence uses must be considered before moving the increment. Non-Phi cases use the upstream 2048-instruction lookahead.
- If the non-Phi search reaches its bounded horizon before the block end, the candidate is rejected instead of being moved on incomplete use information.
- Kept LZCC's bounded 256-instruction read_at() follow-up when tracing a single-use address calculation to its load/store. That is a narrower secondary probe and remains conservative.
- Preserved LZCC's extra loop-induction special case, compare rewrite, and sink_to_successor() call.

**Integration rationale:** the important change is not merely searching farther; it is refusing an increment movement if the bounded dependency scan stops before all relevant uses are known. This makes the longer scan safe while avoiding the old whole-block exclusion.

**Verification boundary:** re-fetched src/ir/branches.cpp; verified full Phi scan, bounded 2048 non-Phi scan, truncated-window rejection, the retained 256-step read_at() limit, and LZCC's induction special case. No optimizer unit tests, large-block stress tests, build, or executable comparison have run.

**Required validation:** test blocks below/above 2048 instructions; Phi recurrences with uses late in the block; non-Phi additions with uses before/after the 2048 horizon; ensure candidates at a truncated horizon are not moved; test load/store address chains, overflow/compare patterns, and nested/self-loop induction.


### 7.13 Frontend carry-over audit — existing upstream behavior and intentional LZCC divergence (2027-01-01)

A direct file-content comparison was used for this check; cumulative compare patches against the shared v0.5.7 base must not be interpreted as a list of changes absent from devel4.

**Confirmed already present in devel4:**
- include expansion's file stamp/identity tracking, including tracked reads and canonical include identities;
- .incbin source tracking from the opened file stamp;
- plugin-load dependency tracking from the opened file stamp;
- preprocessing #embed input stamp tracking;
- fn_template_value() skips hidden template specializations while selecting the primary and alternate function-template candidates;
- static variable-template declarations are added to tu_local_ for the relevant non-main translation-unit locations;
- the predef table already omits the flat_map/flat_set feature claims found in the older baseline.

**Intentional adaptation:** include_expand.cpp's guard_of() records the branch-opening line with the line-start offset (start), whereas the corresponding upstream code records the inner directive position (pos). In the LZCC scanner, the line start is the intended source span boundary. The existing assignment was retained; no redundant or behavior-changing replacement was made.

**Remaining frontend review:** parse_exprs.cpp and parse_decls.cpp carry substantial LZCC-specific expression, C++ lookup, reflection, char8, owning-container, ordering, and declaration logic. Some upstream parser hunks are already equivalent, while others interact with those fork-specific paths. In particular, do not transplant upstream runtime throw handling or static-member-template paths without validating LZCC's exception/runtime and member-template semantics. Continue reviewing each divergent function and its tests rather than applying a file-level replacement.

**Verification boundary:** fetched both branch versions of include_expand.cpp, parse_decls.cpp, plugin/load.cpp, parse_exprs.cpp, sema_templates.cpp, and predef.cpp. Confirmed the listed tracking/template behaviors in the devel4 source. No frontend test or compiler build has been run.


### 7.14 parse_decls translation-unit and ODR logic — intentional LZCC superset (2027-01-01)

A direct semantic review of `src/front/parse_decls.cpp` was performed against upstream `master`. The current file is longer and differs in many places, but the differences are primarily LZCC's expanded translation-unit model rather than missing v0.5.10 code:

- `unit_defines_tag()` and `tu_unit_defines_same()` track tag definitions with namespace context, anonymous/inline namespaces, class-versus-enum identity, template heads, and TU-specific visibility. The upstream implementation is narrower and cannot simply replace this logic.
- The TU/ODR comparison path (`tu_first_difference()`, `tu_same_class()`, and associated helpers) accounts for fork-specific differences such as standard-library binding renames, `__FILE__`/source spelling, nested class bodies, friend/thread-local cases, and layout-relevant attributes. These are inputs to whether declarations across translation units can safely be coalesced.
- Enum parsing and tag registration also carry C/C++-specific forward-declaration, namespace, and unit-local tracking not represented by a mechanical upstream hunk.
- The file additionally contains LZCC-specific file-scope assembly, declaration attributes, reflection and lazy-template machinery. Those paths are coupled to its CLI/target/runtime personality.

**Decision:** no wholesale `parse_decls.cpp` replacement and no isolated upstream hunk were justified by this comparison. Preserve the LZCC TU/ODR model and continue with function-level review only when a concrete behavior/test demonstrates a missing upstream guarantee. This avoids regressing namespace-aware ODR handling in the name of reducing textual diff.

**Related parser distinctions:** `parse_exprs.cpp` has LZCC-specific ordering-name lookup, `no_char8()` behavior, static-member-template references, and runtime `throw` handling; those are not equivalent to a missing upstream code block. `sema_templates.cpp` already contains static variable-template TU-locality and hidden-specialization handling. These should be treated as carried or deliberately extended behavior.

**Verification boundary:** fetched both complete branch versions of `parse_decls.cpp` and compared the tag/TU/ODR helper paths. No parser unit tests, multi-TU ODR suite, compiler build, or executable test was run.

### 7.15 LZCC build/release contract and workflow corrections (2027-01-01)

**Workflow code commit:** `30d65e46c364b762363d298e23b826e9550a46d2`.

The branch's release system is intentionally not a copy of upstream's `master` release workflow:

- LZCC is released from a matching version tag (including the supported raw, `v`, and `z` forms) or a manual dispatch. The workflow bootstraps through the previous release compiler, builds stage 1, records the runtime memo, verifies stages 2 and 3 are identical, then delegates the target builds to `tools/build-release.sh`.
- The LZCC builder emits normal and plugin-enabled compiler variants for x64-linux, a64-linux, a64-macos, x64-windows, wasm32-wasi, and wasm64-wasi. Desktop assets use the `lzcc-` identity; WASI-hosted compiler assets use `ftlc-`. It creates `latest.txt` and a checksum list for the generated assets.
- The upstream release workflow instead triggers on pushes to `master`, creates a deterministic source archive, and packages FTL TS assets from the separate `ts/` product. That release contract must not replace the LZCC tag/asset contract mechanically.
- Root `checksums.txt` and `src/tools/mkembed.cpp` are already byte-identical between `devel4` and upstream v0.5.10. The FTL TS prebuilt entries in the tracked checksum file therefore remain a packaging/product-scope question; the current LZCC asset builder does not create the upstream TS artifacts.
- `docs/build.md` on devel4 deliberately adds the argv[0] personality distinction, xmake bootstrap/install, and LZCC release procedure to the upstream staged/cross-build information. Keep these additions; do not replace the document with the shorter upstream version.

**Workflow defects fixed in 30d65e4:**
1. The check job already accepted raw, `v`, and `z` tag forms, but the release job re-derived `VERSION` from the supplied tag and therefore exported the tag string as the version for tag-triggered builds. It now always reads the unprefixed version from `src/version.h`, validates the tag independently against all three supported forms, and exports `VERSION` and `TAG` separately.
2. A second `Summary` and `Publish` pair was duplicated after seed-cache creation. The redundant pair was removed, leaving one verification/summary/publish sequence.

The workflow keeps the existing `-Wno-padding` / `-Wno-unused-function` settings and `tools/build-release.sh` invocation. Static content checks after the edit confirmed one Summary step, one Publish step, version parsing from `src/version.h`, all supported tag forms, and preservation of the asset-builder invocation.

**Verification boundary:** the modified workflow was re-fetched from `devel4` and checked structurally. No GitHub Actions run was started (the workflow can publish a release), and no YAML parser, hosted runner, release upload, or cross-target build result is claimed.

**Follow-up:** test raw/`v`/`z` tags using a non-publishing validation workflow or a safe dry-run harness before the next release. Decide separately whether FTL TS artifacts should be built/published by LZCC, remain upstream-only, or be exposed as an optional package.


### 7.16 IR float narrowing for `FMinNum` / `FMaxNum` (2027-01-01)

**Code commit:** `eb52f52d36451de82630cd788979a7ed7e77b1e0`.

**File:** `src/ir/narrow.cpp`.

The direct `devel4...master` diff showed that the upstream 0.5.10 support for the number-preferring floating minimum/maximum operations was not fully present in the narrowing pass, despite the operations already being lowered from their builtins in `builtins.cpp`.

The port adds `Op::FMinNum` and `Op::FMaxNum` to:
- the `floatish()` operand-recursion classification;
- the switch that recursively narrows operands;
- the `narrow_float_candidate()` bitmask for F64 candidates;
- the arithmetic set used when identifying floating Phi webs.

**Integration correction:** `alias.cpp` already contains the full upstream `may_hang` analysis and propagation; `builtins.cpp` already lowers `__builtin_ftl_fminnum` / `__builtin_ftl_fmaxnum` and folds AArch64 literal `strlen`. Those are verified carry-overs and were not changed. The actual missing IR support was the downstream float-narrowing classification.

**LZCC behavior retained:** the existing `FFma` member of the floating Phi-web arithmetic classifier remains in place. The update adds the two operations without replacing the fork's extra arithmetic case.

**Verification boundary:** re-fetched `narrow.cpp` from `devel4`; checked two switch cases per new operation, the candidate bitmask, Phi-web arithmetic recognition, and retention of `FFma`. No IR unit test, numerical optimizer test, compiler build, or runtime comparison has been executed.

**Required validation:** test FMinNum/FMaxNum at F32/F64 types, with constants, NaNs, signed zero, mixed F32/F64 Phi webs, and casts/bitcasts; verify both narrowing enabled and disabled produce equivalent results and preserve the intended minimum/maximum-number NaN semantics.


### 7.17 AArch64 NEON runtime-template ABI and vector-to-integer intrinsic gate (2027-01-01)

**Code commit:** da3508f19c1a4150a59b4a758e37ff9a7d7cb58b.

**File:** src/ir/lower.cpp.

Two related upstream 0.5.10 lowerer changes were adapted into LZCC's ABI and intrinsic checks:

- Runtime template instantiations on NEON targets are now eligible for the reference/copy-in argument-piece lowering. The gate remains disabled for other runtime functions, variadic functions, and dispatchers. Existing ftlc_cxx and normal body handling remain as before.
- The __builtin_ftl_vtoint intrinsic is now rejected on non-x86 targets only when NEON is also unavailable. The AArch64 backend already has Op::VToInt lowering for low-lane extraction, lane extraction, and vector reductions, so the prior unconditional rejection was unnecessarily broad.

**LZCC behavior preserved:** this does not change c_abi selection, the special LZCC C++ ABI, runtime_c_abi, host imports, host naming, function-pointer thunk IDs, or the exact __ftl_fnptr_raw helper identity. Upstream's starts_with("__ftl_fnptr_raw") handling was not copied because this branch does not define the upstream __ftl_fnptr_raw_wide helper; the fork's current raw-call adaptation is retained.

**Verification boundary:** re-fetched lower.cpp; checked the runtime-template/NEON gate, NEON-sensitive VToInt condition, and preservation of the LZCC C++ ABI, C runtime ABI, host-import, and x86-vector feature checks. The AArch64 emitter's Op::VToInt cases were inspected. No build, template ABI executable, AArch64 runtime, or intrinsic test was run.

**Required validation:** test an AArch64 runtime template with copy-in reference parameters, including aggregate and scalar reference types; compare caller/callee argument layout and ensure non-template runtime functions remain unchanged. Exercise every VToIntKind supported by the lowering on AArch64, alongside rejection of the same intrinsic where NEON is absent and the x86 vector path is unavailable.


### 7.18 IR/backend optimizer carry-overs and intentional divergence (2027-01-01)

Direct reads of the complete `devel4` and `master` source files were used to distinguish present behavior from textual/branch-diff noise. No additional code changes were justified in this audit:

- `src/ir/alias.cpp`: the current LZCC file already contains `has_endless_loop()`, initialization of `Function::may_hang`, propagation through write summaries, and the fixed-point update. This was rechecked after the earlier compare-patch output appeared to suggest the code was missing.
- `src/ir/builtins.cpp`: already lowers `__builtin_ftl_fminnum` / `__builtin_ftl_fmaxnum` and performs the AArch64 literal `strlen` fold. The matching downstream narrow-pass support was the actual missing piece ported in §7.16.
- `src/ir/simplify.cpp`: the current file already contains the relevant `Op::Carry` boolean classification, known-zero facts for zero extensions and unsigned byte/word loads, FMinNum-related ARM simplification, bit-mask combination, Add-constant difference canonicalization, and AArch64 reciprocal-invariant division sequence. Keep the LZCC extra simplification rules rather than transplanting the upstream file.
- `src/ir/unroll.cpp`: the short-tail guard and AArch64 loop-vectorization paths are already present. The LZCC version adds `v2f64` vector-width/loop handling beyond the upstream file; do not replace it with the shorter upstream implementation.
- `src/ir/slp.cpp`: product-pairing and integer-sum passes are already present. LZCC additionally has `Node::Alternate` lane pairing and retains `Node::Unary` vectorization for `FSqrt`/`FAbs`, which is absent from the current upstream file; it also has additional target-specific costing/selection. Preserve these fork capabilities rather than replacing the SLP implementation with upstream.
- `src/ir/cfg.cpp`: branch-weight and cold/likely path handling are already in the current file; the remaining line-level divergence is mixed into LZCC's own CFG policy and was not a safe candidate for mechanical patching.
- `src/ir/constants.cpp`: upstream's glibc bridge dlsym special case maps to LZCC's `__ftl_dl_dlsym` runtime symbol. The upstream `__ftl_glibc_bridge_dlsym` name is not applicable to this branch's disabled bridge/dlopen contract. The reciprocal-division/NEON machinery is already present.

**Important process correction:** the GitHub compare patch can show upstream's cumulative commit delta, but it does not by itself prove that a line is absent from the current `devel4` file. For each candidate integration, fetch both current branch files and verify the actual implementation and call sites before editing. The direct content checks above supersede the earlier provisional classification of some of these IR items as pending.

**Verification boundary:** fetched both complete branch copies of alias.cpp, builtins.cpp, simplify.cpp, unroll.cpp, slp.cpp, cfg.cpp, and constants.cpp; checked the feature markers listed above. No optimizer unit tests, backend build, assembly inspection, or runtime differential test has been executed.


### 7.19 Memory pass and support I/O/parallel primitives — upstream behavior already carried (2027-01-01)

A direct fetch of both complete branch files confirmed that the relevant upstream changes are already present in the current LZCC tree:

- `src/ir/memory.cpp`: `widen_local_fields()` is present, including its access scan, field merge/store construction, overlap flush and final alloca promotion. The load-forwarding logic includes the AArch64 missing-predecessor allowance, back-edge-store/trap guard, and the 64-RPO scan/call barriers. The implementation is present in `devel4`; no second copy was added.
- `src/support/support.cpp`: `parallel_graph_erased()` is present, as is `read_regular_file()` opening unknown-kind paths with `O_NONBLOCK` unless `any_kind` is explicitly requested. This prevents a special file from blocking the compiler when the caller expects a regular input. The LZCC file also contains additional support functions beyond upstream.

**Decision:** these are carried-over upstream correctness/performance changes, not pending integration. Do not copy their cumulative compare-patch additions into the fork a second time. No code change was required.

**Verification boundary:** fetched both complete branch versions and confirmed the named functions and key conditions by exact source inspection. No special-file runtime test, memory-pass test, parallel graph stress test, or build was run.


### 7.20 Linux glibc bridge / dlopen runtime — initial infrastructure audit (superseded by §7.24)

A direct comparison of current `devel4` and upstream `master` confirms that the bridge is not a missing file-port:

- `src/rt/runtime/dlopen.c`, `src/rt/runtime/glibc_bridge.c`, and `src/os/linux/glibc_bridge.h` are byte-identical to upstream v0.5.10.
- `src/os/linux/elf.cpp` already contains the `GlibcBridge` segment/thread-pointer integration, dynamic ELF metadata writer, and A64 literal relocation handling. The file is much larger in LZCC because it also handles native objects, legacy/static output variants, richer section/symbol metadata, and LZCC image/link modes; do not replace it with upstream's smaller writer.
- At this audit snapshot, `src/targets.h` set `target_has_dlopen = false`; the driver recognized `-fdlopen` but rejected it for Linux and disallowed mixing it with `--native-object`. This was the pre-integration state, not the current branch status.
- At this audit snapshot, `src/rt/runtime/order.txt` omitted `dlopen.c` and `glibc_bridge.c`. Those files were present but not yet part of the composed runtime.
- LZCC's dynamic-loading path has additional mode/driver and ABI dependencies; its executable writer can construct dynamic output, but that is not sufficient to make the glibc bridge callable from the compiled program.

**Historical decision at this point:** do not enable the bridge until the frontend/IR callback and host-entry metadata, function-entry layout, AArch64/x64 call ABI, Linux ELF dynamic sections and symbol/relocation behavior, runtime order, startup/exit/thread hooks, and driver constraints are integrated together. The subsequent work recorded in §7.24 carries out that source integration using LZCC's existing raw callback/function-slot machinery rather than adding upstream's `Module::callbacks` representation. Tests remain pending.

**Verification boundary:** fetched both complete branch copies of the three bridge files and the current `targets.h`, `order.txt`, `main.cpp`, and `elf.cpp`; confirmed the byte identities, disabled target flag, driver rejection, runtime omission, and ELF writer bridge path. No `-fdlopen` build or system-library runtime test was run.


### 7.21 Contiguous prelude iterator arithmetic overloads (2027-01-01)

**Code commit:** `fce896c00f2b5d49b8fb0df195e19a8ddc1dd65a`.

**File:** `src/rt/prelude/array_optional.hpp`.

The upstream 0.5.10 contiguous iterator change adds the missing integral offset overloads to `__ftl_contig_iter`. The LZCC version already had the `long` overload set, so this port adds the corresponding `int` and `unsigned long` overloads without replacing or duplicating the existing declarations.

For each of `int` and `unsigned long`, the iterator now provides:
- indexed access `operator[]`;
- compound offset operations `operator+=` and `operator-=`;
- offset results `operator+` and `operator-`;
- the symmetric friend `n + iterator`.

The existing `long` operations remain unchanged. The iterator's const-conversion constructor and mixed const/non-const comparison/difference templates are also retained.

**Integration rationale:** `__ftl_contig_iter` is the lightweight contiguous iterator used by the fork's prelude string/array views. Providing the common signed and unsigned offset types avoids forcing callers through a narrower conversion and keeps iterator arithmetic pointer-like for algorithms instantiated with different integral difference/size expressions. This is a prelude/API completeness fix, not a backend optimization.

**Related runtime differences deliberately preserved:** `src/rt/runtime/core.c` retains LZCC's expanded `__ftl_va_view` to support the fork's dual C/C++ ABI needs; `malloc.c` retains the LZCC deferred-free allocator strategy; `posix_more.c` retains the explicit unsupported dynamic-loading stubs while `target_has_dlopen` is disabled. The inspected `math.c` difference is only the use of `__FTL_FE_INVALID` instead of the upstream literal `1` / `0x01` exception constant. Keep the symbolic macro so target-specific floating-point exception definitions remain centralized.

**Verification boundary:** re-fetched the committed file and checked that all six `int` operators, all six `unsigned long` operators, the six existing `long` operators, and the const conversion/comparison support are present. No C++ prelude build, iterator concept test, ranges algorithm test, or cross-target runtime test has been executed.

**Required validation:** instantiate mutable and const contiguous iterators; test all three offset types in both addition orders, subtraction and indexing; test mixed const/non-const comparisons and differences; compile representative string-view and array-view range algorithms under the supported C++ language mode. Include boundary tests for signed and unsigned offsets within valid pointer ranges.


### 7.22 Runtime support delta recheck — carry-over versus LZCC ABI/allocator choices (2027-01-01)

A second, narrower pass checked the exact upstream runtime declarations against the current files, correcting a preliminary reading of the cumulative compare patch:

- `src/rt/runtime/core.c` already contains `__FTL_WIDE_MEM`; the AArch64/non-AArch64 capability selection is not a missing port. The file also retains LZCC's expanded `__ftl_va_view` and corresponding argument access to preserve its dual C/C++ ABI behavior.
- `src/rt/runtime/malloc.c` already declares the AArch64 `__ftl_find_u64` helper. Its different allocator/free strategy is intentional LZCC behavior; do not replace the deferred-free implementation with the upstream allocator as a side effect of this merge.
- `src/rt/arch/a64.c` already contains the AArch64 fast string/memory routines. The NEON string search/equality routines previously thought to be outstanding are carried in the current branch.
- `src/rt/runtime/math.c` retains the LZCC symbolic `__FTL_FE_INVALID` exception code instead of an upstream literal. Keep the symbolic definition so target-specific floating-point exception encoding stays centralized.
- Before §7.24, `posix_more.c`, `stdio_out.c`, `threads.c`, `order.txt`, and `src/rt/os/linux.c` lacked the complete bridge wiring. §7.24 now records the source integration: runtime composition, Linux exit/thread/fork hooks and bridge dispatch are in place. Do not reinstate the old unsupported stubs; the new path still requires compiler and runtime validation.
- The only confirmed missing runtime-prelude behavior from this comparison was the contiguous iterator integral-offset overload set ported in §7.21.

**Correction to the preliminary runtime scope note:** the wide-memory macro and `__ftl_find_u64` declaration were described as candidates for attention before direct current-file inspection. Both are already present, and no new change was made to either file. The same applies to the AArch64 string fast paths.

**Verification boundary:** re-fetched the named runtime/prelude files from `devel4` and inspected the exact macro, helper declaration, string routine and symbolic exception definitions. This is source inspection only; no runtime build, allocator stress test, va_arg ABI test, FP exception test or AArch64 execution has been run.

### 7.24 Linux `-fdlopen` bridge — compiler, runtime, ELF and backend path wired (2027-01-01)

This section supersedes the earlier disabled-gate snapshot in §7.20. The user has clarified that dynamic loading is central to LZCC's value, so the bridge is now the selected Linux `-fdlopen` implementation, not a feature to leave disabled.

**Integration commits on `devel4`:**
- `0e091687275dddd8316603f2b3e5761cd938fded` — target loader capabilities: Linux selects the glibc bridge; macOS/Windows retain their native library-loader path.
- `e8d105f4a5635fdf06bfaadcdeacbda3f600f13a` — raw function-pointer classification includes bridge mode.
- `070fb42eda8d9dd033024800a1ea151fff9052e8` — driver maps Linux `-fdlopen` to `glibc_bridge` while keeping the legacy `dynamic_loading` path distinct.
- `faee20b9fa8167896b1478a577387fce4a181e27` — legacy x64 `__ftl_dl_call` / `__ftl_dl_entry` specializations are gated only by the legacy loader mode.
- `77408d8eeef73b14b9f31f10d55a75bfacfe6ca7` and `9708619b731b3e1751d0fbf3a226db7791708c7f` — remove duplicate unsupported `dlopen` stubs and compose `dlopen.c` plus Linux-only `glibc_bridge.c` into the runtime.
- `7457fa0ce1091afa4e4aa67dc10e3ff10ed68564` — frontend bridge query, callback builtin, and runtime bridge-hook dispatch.
- `98027de1104b3e0a84f947211ccf9fa23f9b1464` — use LZCC's raw callback thunk/function-slot path for bridge callbacks, prepare before exposing the callback, enter bridge thread/TLS state on callback entry, and reject unsupported foreign callback IDs.
- `450394745607f2621fafb45e7f3e9f6817e787cb`, `85ed1b41834a51abd38d8f7b6835458a02e666d5`, and `334e619029452135c7e80388b9833498dec274d7` — Linux thread exit/create/release/fork, pthread self/stack/tid queries, and process exit now delegate to bridge runtime hooks when bridge mode is active.
- `b64bb6e1c4df1cbce3c09e689d90ac35e31b3ab2` and `e6bb2d833bce223c4ca4adf63c5d532d3b81eca8` — x86-64 and AArch64 bridge call/entry/main-entry/start-main stubs plus startup handoff.

**Current path selection:**
- Linux `-fdlopen` sets `glibc_bridge = true` and `dynamic_loading = false`. Native platform library loading on non-Linux targets retains `dynamic_loading`.
- `target_has_dlopen` is now true for Linux bridge targets and for the macOS/Windows native loader targets. The old loader and the bridge remain separate implementation modes; the x64 legacy loader stubs continue to use only `dynamic_loading`.
- `dlopen.c` on Linux dispatches `dlopen`, `dlsym`, `dlclose`, `dlerror`, and `dladdr` to the new bridge wrappers when `__builtin_ftl_glibc_bridge()` is true. Runtime composition includes the bridge files.
- Frontend bridge builtins map runtime requests to the existing bridge functions. The LZCC callback path does not import upstream's `Module::callbacks` map: it uses the fork's function IDs, `fp_to_raw_helper()`, `raw_callback_thunk()`, relocation-backed raw slots, and `host_imports` / `host_exports` model.
- Linux thread lifecycle and pthread queries call bridge helpers for foreign-thread entry, bridge-owned stack/thread handles, and fork; ordinary LZCC and native-object paths remain separate.
- Both machine backends emit the bridge trampolines. Startup preserves the loader-supplied finalizer parameter, avoids replacing glibc's thread pointer with the LZCC TCB, and calls the runtime's `__ftl_glibc_bridge_start`. The AArch64 path also expands its TLS bound for the bridge-owned layout.
- The existing Linux ELF writer already emits the bridge interpreter, dynamic section, TLS segment and bridge data/relocation records when `glibc_bridge` is active. It was retained rather than replaced by the smaller upstream ELF writer.

**LZCC-specific behavior retained:** separate legacy `dynamic_loading`, native-object / external-runtime paths, raw function-slot relocations, function-ID mapping, callback thunks, C/C++ ABI handling, environment setup, CPU feature gate, freestanding early return, x64/A64 relocation machinery, and ELF symbol/section handling. The integration avoids making upstream's callback map a prerequisite for the LZCC compiler.

**Current status:** the bridge source path is wired through target selection, driver, runtime, frontend callback conversion, Linux thread/process hooks, both backends and the existing ELF writer. This is a source-integration milestone, not a verified working release. No compiler build, `-fdlopen` run, real glibc shared-library load, system callback, foreign thread, fork, or AArch64 execution is claimed yet.

**Remaining source review before moving to broad testing:**
1. Reconcile all `-fdlopen` option conflicts/diagnostics and ensure `--native-object`, freestanding, runtime-object and external-runtime modes are rejected or dispatched intentionally.
2. Check bridge runtime startup/exit/finalizer ownership, TLS setup, callback entry/exit, thread cleanup, fork, error handling and dlsym symbol set against the compiler-generated stubs.
3. Ensure the callback conversion path covers all LZCC-supported pointer-to-function contexts, including nested function pointers and callback-taking system APIs, while preserving ABI limits and the existing diagnostic path for unsupported signatures.
4. Review x64/A64 image startup and ELF conditions together; confirm Linux only and preserve non-Linux native loader behavior.
5. Keep whole-program cache paths separated by FTLC/LZCC personality as detailed in the next integration phase; do not make vanilla FTLC depend on LZCC-only module state.
### 7.25 Cache/personality separation and FTLC→LZCC build seam — checkpoint (2027-01-01)

**Commits on `devel4`:**
- `f311f6218418f076e1fc132daca378479121406d` — introduce explicit `Ftl::lzcc_build_mode` personality state.
- `99d2543bf85e4a7e88a8166c163b818f7ccee21e` — set that state for `--driver=cc`, an `lzcc` invocation and the internal `LZCC_BACKEND` compiler subprocess; `--driver=ftlc` remains vanilla.

**What the source audit established:**
- `BuildCache` already provides result caching and program-image storage primitives (`lookup_program()`, `store()` with an optional program key, plus function-code packs).
- Upstream `master` has `IR::module_key()` in `src/ir/pipeline.cpp` and calls it from the compile pipeline. That module key rejects open modules with host imports/exports and has no knowledge of LZCC's `fn_entries` representation.
- Current `devel4` does not contain `IR::module_key()` or the whole-program reuse gate. LZCC adds `host_imports`, `host_exports`, `fn_ids`, `fn_entries`, native-object/PIC/external-runtime modes, glibc bridge mode and legacy loader mode. Reusing the vanilla key unchanged would be incomplete.
- The explicit personality flag is preparatory plumbing only: no module key, program lookup/reuse, or personality-specific cache namespace is implemented yet. Do not describe whole-program cache reuse as active in either personality.

**Required design:**
- Vanilla FTLC should retain the upstream whole-program cache algorithm and its conservative eligibility rules.
- LZCC should have a separate key/eligibility path. At minimum it must account for host import/export identity and names, `fn_ids`, every `fn_entries` slot including null slots and function identity, plus output personality/mode (normal executable, native object, PIC/shared, external runtime, module/runtime object, glibc bridge and legacy dynamic loading as applicable). Function-code cache reuse and whole-program executable reuse must have independently safe keys.
- Cache data must not cross-hit between FTLC and LZCC personalities. Prefer a versioned personality namespace/key salt rather than relying on command-line spelling alone, and preserve the ability to reuse neutral function code only when its key proves the ABI and lowering context equivalent.

**Target build/link architecture:**
- Keep one smoothly merged FTLC source tree and common compiler/IR/backend core.
- Make vanilla FTLC the default implementation set. LZCC should be assembled as a thin personality layer that substitutes selected driver, runtime, ABI/lowering, target-output and policy functions/objects at build/link time, rather than maintaining a second compiler core or scattering `if (lzcc)` branches throughout generic code.
- Expose narrow, explicit substitution seams (stable function/object boundaries and shared contracts). The build composition should make the selected implementation set obvious; avoid duplicate symbol ambiguity or link-order-dependent accidental overrides.
- The GCC-like LZCC driver remains a front-end/use-case layer over the common compiler, not a reason to fork the vanilla FTLC program-cache and output architecture.

**Next work:** implement vanilla `module_key()` and the upstream driver reuse gate first, then add a separate LZCC module key and mode-aware eligibility. Only after those paths compile should the build/link substitution seams be factored. No cache tests or compiler build have been run in this checkpoint.