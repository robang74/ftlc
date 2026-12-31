# LZCC-on-FTLC Integration Guide (Condensed)

**Repo:** `robang74/ftlc` | **Goal:** Maintain LZCC as a low-divergence fork on top of upstream FTLC releases.
**Active Integration Branch:** `devel3` (the current writable integration line; earlier `devel` / `devel2` work is historical input and checkpoint evidence).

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

1. `master` branch `HEAD` has been aligned with v0.5.8 also because the previous versions remain available on the same branch within the same repository.
2. `lzcc` and `master` branches are human-only changes, AI should leave that branches untouched because they work as codebases references.
3. `develop` branch, as its name indicates, can be continued, AI should perform `git pull --rebase` before doing a `git push` and avoid (unless human operator asked for and ok-go granted) using the `--force` option.
4. A local off-line repository made by the human operator is providing a back-up for the project in all their branches, so far adding more commits in `devel` branch is not going to destroy information even when `--force` option is granted to be used.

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

The checkpoints below document the earlier integration work. They are not, by themselves, proof that every item is present and correct on `devel3`; the active branch must be audited against its own tree before treating them as current implementation facts.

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



## 6. Integration of upstream FTLC 0.5.8–0.5.10 into `devel3`

### 6.1 Baseline and branch discipline (2026-12-31)

- Active target: `devel3` only. Do not write to `master`, `lzcc`, `devel`, or `devel2`.
- Upstream source of changes: `master`, currently carrying FTLC 0.5.10.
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
