# Engineering report: Porting LZCC onto FTLC 0.5.7

**Subject:** Integration of LZCC 0.5.5 into FTLC 0.5.7
**Source:** `lzcc` branch of `robang74/ftlc`
**Integration target:** `devel` branch
**Reference WIP commit:** `c2bc2c4` — WIP: port lzcc changes onto FTLC 0.5.7
**Intended maintenance direction:** Keep LZCC aligned with future upstream FTLC releases.

<br>

## 1. Rationale

### 1.1 Why merge LZCC into a newer FTLC?

LZCC is a fork of FTLC, not an independent compiler implementation. Its original development started from FTLC 0.5.5, adding capabilities that were not available in the original upstream project. The motivation for upgrading LZCC to FTLC 0.5.7 is therefore twofold:

1. Benefit from upstream improvements, bug fixes, optimizations, architecture support and language implementation changes.
2. Preserve the additional functionality developed in LZCC, without turning the fork into an increasingly divergent and expensive-to-maintain compiler.

The integration must accomplish both objectives. Simply replacing LZCC's source files with the corresponding FTLC 0.5.7 files would defeat the purpose of the fork. Conversely, preserving every old implementation unchanged would prevent the fork from benefiting properly from upstream development. The appropriate strategy is to use the newest FTLC version as the foundation and port LZCC's additional functionality onto it.

> With lzcc, we can have FTLC’s extreme compile speed and its own runtime while still participating in the normal Unix toolchain world (objects, shared libraries, system linker, existing build systems, selective host-libc use). Without the native-object + driver + runtime-forwarding work, lzcc would just be “FTLC with a few extra language toys.” With it, you get a practical hybrid: use the fast closed-world mode when you want pure FTLC, and switch to the compatibility driver when you need to interoperate with the rest of the ecosystem. The language extensions and plugins are valuable, but they ride on top of a working interoperability foundation. Get the toolchain personality solid first; the rest becomes much easier to keep alive across future upstream FTLC bumps. That interoperability model is the difference that makes lzcc worth maintaining as a long-lived fork rather than a short-lived experiment.

---

### 1.2 What must the resulting compiler provide?

The intended result is one compiler implementation with two distinct operating personalities.

**FTLC personality**

Invoked as `ftlc`, it should retain the original FTLC model:

- Standalone compilation.
- Closed-world compilation of the supplied translation units.
- FTLC's own runtime and library.
- Static executable generation on Linux.
- No unnecessary dependency on the system linker or external compiler toolchain.
- The original FTLC command-line behavior and expected compatibility.

An upstream user should not be forced into the LZCC workflow merely because both personalities share the same source tree.

**LZCC personality**

Invoked as `lzcc`, or selected explicitly with `--driver=cc`, it should provide the fork's extended toolchain workflow:

- GCC/Clang-compatible command-line interface.
- Native object generation.
- Integration with the system linker.
- Shared libraries and position-independent code.
- Reusable FTLC runtime objects and shared runtime libraries.
- External runtime and module-object workflows.
- Runtime symbol forwarding to host libc or custom symbols.
- Function-pointer bridging across supported C ABI boundaries.
- Freestanding compilation without the hosted FTLC runtime.
- Daemonized compilation service.
- Compiler library API.
- Plugin extensions and generated-code support.
- Git-based include support and additional language/compiler extensions.

The two personalities must remain distinguishable. The normal FTLC invocation should not acquire unintended native-linking behavior merely because the LZCC driver is present.

---

### 1.3 Preserve the actual interoperability contract

One particularly important objective is not to confuse native object compatibility with complete C++ ABI compatibility.

LZCC adds interoperability with native C objects and system libraries, but this is a deliberately bounded contract.

For example:

- The native-object and SysV C ABI functionality is primarily implemented and tested on x86-64 Linux.
- C-compatible functions, pointers, scalars and supported aggregate types can cross the host boundary.
- LZCC-compiled C++ objects can share the LZCC C++ ABI, but the GCC/Clang C++ ABIs are not interchangeable.
- Exceptions must not be expected to unwind safely across C boundaries.
- Function-pointer bridging has limitations when pointers are stored through arbitrary data structures or pointer graphs.
- Cross-translation-unit virtual dispatch has limitations and must not silently become an assumed guarantee.

These distinctions are part of the design, not incidental shortcomings to be removed during an upstream merge.

The next maintainer must preserve documented limitations until the underlying ABI and runtime implementations are genuinely extended and tested.

The correct outcome is therefore:

**A newer FTLC compiler that remains recognizable and compatible as FTLC, while retaining LZCC's additional toolchain, runtime, interoperability and development capabilities.**

---

## 2. Work performed during the FTLC 0.5.7 integration

### 2.1 Establishing the integration direction

The repository contained three relevant lines of development:

- `master`: original FTLC 0.5.7.
- `lzcc`: the fork based on FTLC 0.5.5.
- `devel`: the designated integration branch, initially synchronized with `master`.

The shared ancestor identified for the integration was `04df8fc`.

The correct direction was:

```text
             FTLC 0.5.7
                 |
               master
                 |
               devel
                 |
          Port LZCC additions
                 |
                 v
          Integrated LZCC
```

This is a port of fork functionality onto the newer upstream implementation.

It is not a request to replace upstream FTLC with the older fork.

Both original branches must remain available as reference points.

### 2.2 Repository and change analysis

The first substantial task was identifying which changes belonged to which development line.

Files were classified into four practical groups:

1. Changed only in FTLC: retain the newer upstream implementation.
2. Changed only in LZCC: port the fork additions.
3. Changed independently in both: investigate and merge.
4. Removed, renamed or reorganized: locate the functionality in the new source structure before deciding what to port.

This distinction proved particularly important because the two versions did not always retain the same source-file organization.

A functionality originally implemented in one file could have been moved or split into several files upstream.

Consequently, a missing matching filename did not necessarily mean that the functionality had been removed.

### 2.3 Porting the fork-specific components

The following substantial components were brought into the integration:

**Driver and runtime infrastructure**

- LZCC command-line driver.
- Daemon implementation and associated interfaces.
- Public compiler API.
- Runtime-object and external-runtime support.
- Native-object and module-object functionality.
- Runtime forwarding profiles.
- Freestanding prelude and compilation support.

**Additional functionality**

- Git include plugin.
- Interpolation and OpenMP-related plugin support.
- Plugin-generated code and pragma integration.
- Additional compiler headers and runtime library support.
- Target-specific build and installation support.

**Project integration**

- Documentation.
- Build instructions.
- Target descriptions.
- Licensing information.
- Release and installation workflow changes.
- Compiler entry-point and unity-build integration.

The important lesson is that adding files to a repository is not equivalent to integrating their functionality.

Every new component needs to be connected to the appropriate build, runtime, command-line and compiler-initialization paths.

### 2.4 Front-end integration

The front end was one of the most demanding areas.

The two versions had both evolved in parser and semantic-analysis code.

The integration required examining:

- AST structures and declaration metadata.
- Translation-unit boundaries.
- Class and member lookup.
- Template-member lookup.
- Function references and lazy definitions.
- Virtual-method completion.
- Header and declaration visibility.
- Name-resolution exceptions.
- Parser finalization.

In several cases, upstream had introduced a newer implementation of an existing mechanism, while LZCC had additional functionality built around the older implementation.

The appropriate solution was to preserve the newer mechanism and reintroduce the fork's additional behavior where compatible.

An important example was function-reference tracking.

Where the new version had changed the relevant bookkeeping, old fork code could not simply be copied unchanged. The additional reference-completion behavior had to be adapted to the current function metadata and parser lifecycle.

This is a general principle for future upgrades: preserve behavior, not obsolete implementation details.

### 2.5 Translation-unit and object-file handling

The fork's object-file functionality introduced additional requirements into translation-unit processing.

In particular, object generation may require definitions that would not be necessary in the original closed-world standalone compilation model.

The integration therefore considered:

- Address-taken functions defined in other translation units.
- Lazy function-body completion.
- Inline virtual methods needed by object compilation.
- Static initialization and destruction.
- Template instantiation.
- Assembly definitions that need to survive into generated objects.

The newer upstream virtual-method and completion algorithms had to be retained while incorporating the additional object-oriented requirements.

This is an area that deserves special attention during future upgrades because changes to translation-unit processing can affect both ordinary compilation and the object-file ABI.

### 2.6 Preprocessor and architecture-specific definitions

The preprocessing work highlighted another important class of merge problems.

Both branches contained architecture-dependent system-header constant tables.

The upstream version had updated and reorganized these tables, while the fork contained additional aliases and definitions.

Concatenating the old and new tables would have been unsafe because some symbols could already exist with different target-specific values.

The tables therefore had to be compared by architecture and symbol name.

The adopted rule was:

- Preserve upstream values for symbols already defined.
- Add fork-only symbols to the corresponding architecture table.
- Avoid transferring definitions from one architecture into another.
- Retain independent macro and system-header improvements.

This approach is more reliable than selecting one complete table or merging the textual contents indiscriminately.

### 2.7 Backend and architecture integration

The backend required attention to multiple architectures and calling conventions.

The integration covered changes involving:

- x86-64 assembly parsing.
- Segment-register handling.
- AArch64 code generation.
- Inline assembly support.
- Backend declarations and code-generation interfaces.
- Native-object and linker-related functionality.

Here, upstream changes frequently represented architectural improvements rather than merely different formatting.

It was therefore necessary to distinguish additional fork behavior from backend implementation changes that had already been superseded.

The same applies to IR optimization and vectorization: an older fork implementation should not displace a newer upstream algorithm simply because both versions changed the same file.

### 2.8 Runtime, standard library and platform support

A significant amount of work involved the runtime and library headers.

The fork contributed additional runtime and prelude functionality, while the upstream version had evolved existing implementations.

The integration examined POSIX support, math functions, input/output, threading, time handling and standard-library components.

Platform-specific differences also required attention:

- Linux.
- macOS.
- Windows.
- WebAssembly/WASI.

The lesson is that a new platform implementation must be examined together with its build conditions, runtime dependencies and entry points.

A source file that compiles on Linux is not necessarily integrated for macOS or WASI.

### 2.9 Driver and unity-build integration

The compiler uses a unity-build arrangement, making the integration of new translation units particularly important.

The LZCC driver must be compiled and reachable from the correct entry point.

The intended behavior is:

- Invoking the executable as `ftlc` selects the standalone personality.
- Invoking it as `lzcc` selects the compatibility driver.
- `--driver=ftlc` and `--driver=cc` provide explicit selection.
- Daemon commands are dispatched through the appropriate driver path.
- WebAssembly-hosted builds must retain the appropriate unsupported-driver fallback.

This was a useful reminder that build inclusion, conditional compilation and command-line dispatch are part of the functional integration, not merely packaging details.

### 2.10 Publication of unfinished work

The integration was deliberately published before completion.

The first WIP commit was:

`c2bc2c4` — `WIP: port lzcc changes onto FTLC 0.5.7`

It was published to `devel` using a fast-forward update.

Neither `master` nor `lzcc` was targeted.

This was appropriate because the integration was substantial and needed to remain inspectable as a sequence of development changes.

The WIP commit should not be interpreted as proof that every feature was already verified.

A published candidate is a useful review point, not necessarily a release-ready compiler.

---

## 3. Obstacles encountered and lessons learned

### 3.1 Source-code evolution is not a simple three-way textual merge

The largest obstacle was the amount of upstream refactoring between the two versions.

Some conflicts were genuine competing implementations.

Others were simply two independent modifications near the same source location.

Still others were consequences of code moving into different files.

A line-based merge can identify possible conflicts, but it cannot determine whether two pieces of compiler code remain semantically compatible.

The correct procedure is to examine the surrounding functionality, data structures and call sites.

### 3.2 Old structures may have disappeared or changed meaning

An old field, class member or helper can disappear because upstream has renamed it, replaced it or moved its responsibility elsewhere.

Restoring the old field or implementation without investigation can create duplicated state or bypass newer invariants.

The next agent should establish the current data model before porting code that depends on it.

### 3.3 Compiler semantics are especially sensitive

Changes to parser lookup, overload resolution, template instantiation and translation-unit finalization can produce a compiler that builds successfully but generates incorrect programs.

A successful textual merge is therefore weak evidence of correctness.

The same applies to function-pointer bridging, calling conventions, virtual dispatch and ABI handling.

These mechanisms require behavioral tests, not just compilation checks.

### 3.4 Architecture tables require semantic reconciliation

System constants and syscall definitions are target-dependent.

Two definitions with the same name are not necessarily interchangeable.

Always compare both the symbol and the architecture before adding an entry.

### 3.5 Integration points can be forgotten

New functionality can exist in the source tree without ever being reached.

Typical examples are:

- Missing unity-build inclusion.
- Incorrect conditional compilation.
- An unconnected command-line option.
- A driver that is present but not selected.
- Runtime code that is never linked.
- A new API that is not exported by the library build.

A dedicated integration-point audit is therefore essential.

### 3.6 Passing one build does not prove multi-target compatibility

The different compiler personalities and output modes exercise different code paths.

A normal hosted Linux build cannot validate native-object interoperability, freestanding generation, Windows support or the WASI fallback.

Testing must be organized by capability and target.

---

## 4. Suggested procedure for future upstream upgrades

The following is the proposed reusable workflow for an AI agent asked to port LZCC onto a future FTLC version.

It deliberately describes the reasoning process rather than prescribing the exact changes made during the 0.5.7 integration.

### Step 1 — Establish a safe repository baseline

Before modifying anything:

1. Inspect all relevant branches.
2. Record their current commit identifiers.
3. Identify the latest upstream version and the current LZCC version.
4. Identify their common ancestor.
5. Confirm the designated integration branch.
6. Ensure the original branches remain untouched.

Use a separate working branch or a designated development branch.

Never assume that a previous integration branch is still based on the same upstream revision.

### Step 2 — Understand the intended product

Read the fork documentation before reading individual conflicts.

At minimum:

- `docs/fork.md`
- `docs/interoperability.md`
- `docs/library-api.md`
- `docs/command-line.md`
- `docs/targets.md`
- `docs/build.md`

Also inspect the current README and test suites.

Build a capability inventory containing:

| Area | What must be preserved |
|---|---|
| Compiler personality | Original FTLC and additional LZCC driver |
| Native objects | Object generation, linking and relocation behavior |
| Runtime | Static, external and shared runtime modes |
| Interoperability | Supported C ABI and callback bridging |
| Forwarding | Profiles and explicit symbol mappings |
| Freestanding | Runtime-free compilation |
| Daemon | Server operation and client dispatch |
| API | In-process compiler interface |
| Plugins | Loading, hooks and generated code |
| Targets | Existing platform-specific functionality |

Do not assume that every feature is equally supported on every target.

Record current limitations alongside the features themselves. They are part of the compatibility contract.

### Step 3 — Compare histories and source organization

Use the common ancestor as the reference for a three-way analysis.

For every changed path, determine:

- Whether upstream changed it.
- Whether LZCC changed it.
- Whether both changed it.
- Whether it was renamed, moved, split or removed.
- Whether the old functionality already exists elsewhere in the new source tree.

Do not equate changed filenames with changed functionality.

The most useful question is:

**Where is this functionality implemented in the new upstream architecture?**

Only after answering this question should the fork-specific implementation be ported.

### Step 4 — Port changes in dependency order

A useful general order is:

1. Common data structures and compiler interfaces.
2. AST and parser infrastructure.
3. Semantic analysis and name resolution.
4. Translation-unit and template processing.
5. IR and optimization.
6. Architecture-specific code generation.
7. Runtime and standard-library support.
8. Native-object and ABI support.
9. Driver and daemon integration.
10. Public API, plugins and build system.
11. Documentation and release workflows.

This is a dependency-oriented order, not a rigid rule.

An actual upstream release may require a different sequence.

The important point is to avoid integrating high-level functionality before understanding the lower-level interfaces it depends upon.

### Step 5 — Resolve conflicts according to intent

Use a three-way merge wherever possible.

For each conflict:

1. Identify the behavior implemented by upstream.
2. Identify the additional behavior implemented by LZCC.
3. Determine whether upstream already provides an equivalent mechanism.
4. Preserve newer upstream algorithms and interfaces.
5. Re-express the fork functionality using the current upstream structures.
6. Check all affected call sites and dependent code.
7. Verify that neither behavior has been duplicated unintentionally.

Prefer small, reviewable changes.

Avoid whole-file replacement unless the file is genuinely fork-specific and has no meaningful upstream changes.

When a conflict involves compiler semantics, do not resolve it solely according to which version appears newer. Understand the intended behavior first.

### Step 6 — Audit integration points

After porting a component, inspect its complete integration path.

For example:

```text
Feature
  |
  +-- Public interface
  |
  +-- Parser / compiler state
  |
  +-- IR / backend
  |
  +-- Runtime
  |
  +-- Linker / driver
  |
  +-- Build configuration
  |
  +-- Tests
```

Not every feature uses every stage, but the responsible AI agent must identify all stages that apply.

Particular attention should be paid to:

- Unity-build inclusion.
- Target-specific preprocessor conditions.
- Driver selection.
- Symbol visibility.
- Runtime linking.
- Build-generated files.
- ABI boundaries.
- Error handling and cleanup.

### Step 7 — Test the actual behavior

Testing should be incremental.

**First: bootstrap and self-hosting**

- Build with the documented host compiler.
- Build the compiler using the resulting compiler.
- Build it once more.
- Compare stage 2 and stage 3 where reproducible self-hosting is an established project requirement.

**Second: original FTLC personality**

Test ordinary C and C++ projects with the original standalone workflow.

Verify that the upstream behavior has not been unintentionally changed by the fork integration.

**Third: LZCC driver**

Test representative commands:

```sh
lzcc hello.c -o hello
lzcc -c module.c -o module.o
lzcc -shared -fPIC module.cpp -o libmodule.so
```

Check system linker invocation, output files, diagnostics and runtime dependencies.

**Fourth: runtime and ABI**

Exercise:

- Static and shared runtime modes.
- Runtime-object and external-runtime modes.
- Forwarding profiles.
- Host C functions and callbacks.
- Exported functions and globals.
- Function-pointer handling.
- Multi-translation-unit objects.
- Known interoperability limitations.

**Fifth: freestanding and service functionality**

Check runtime-free output, entry-point selection, daemon operation, socket handling and local fallback behavior.

**Sixth: plugins and additional interfaces**

Build and exercise the plugin-enabled compiler, Git includes, pragma hooks, generated-code functionality and public library API.

**Seventh: architecture and operating system coverage**

Run the tests available for every supported target.

Separate actual test results from successful cross-compilation and from untested targets.

A compiler that builds for a target is not automatically a compiler whose runtime and generated programs have been verified there.

### Step 8 — Maintain a meaningful development history

The integration should progress through small, independently reviewable WIP commits.

A reasonable sequence could be:

```text
WIP: integrate upstream compiler infrastructure
WIP: port parser and semantic-analysis extensions
WIP: integrate LZCC IR and backend changes
WIP: port runtime and interoperability support
WIP: integrate driver and daemon
WIP: integrate build, targets and plugins
WIP: resolve regressions and complete tests
```

The exact number of commits is not important.

The history should make the reasoning and evolution of the port inspectable.

Do not hide failed approaches by rewriting the entire development history. When reverting an experiment, preserve the history that explains why it was reverted.

Publish to the integration branch, never to the original upstream or fork branch without explicit authorization.

### Step 9 — Final acceptance review

Before declaring an upgrade complete, prepare a capability matrix comparing:

- Previous LZCC behavior.
- New integrated behavior.
- Tests performed.
- Known regressions.
- Remaining limitations.
- Unsupported targets or configurations.

A feature should be classified as:

- Preserved and tested.
- Preserved but not yet tested.
- Intentionally changed.
- Temporarily unavailable.
- Removed with an explicit design justification.

Do not silently reclassify an old feature as unsupported merely because it was difficult to port.

Likewise, do not claim that a feature works because its source code was successfully merged.

---

## 5. Advice for future AI agents: expect different knots

The first integration provides useful experience, but future upstream upgrades must be approached as new engineering work.

The next upstream release can introduce changes that did not exist in FTLC 0.5.7.

For example:

- A new IR representation may invalidate assumptions used by native-object generation.
- A redesigned parser may change where LZCC's translation-unit logic must be inserted.
- A new backend may change the best location for function-pointer bridging.
- A runtime refactor may introduce different initialization or shutdown requirements.
- New platform support may affect the build architecture.
- A formerly independent fork feature may become partially available upstream.
- Conversely, an upstream optimization may introduce behavior that conflicts with a previous fork extension.

These situations cannot be solved by repeating old conflict resolutions.

The next agent should reuse the *method*, not the *patches*.

There are three particularly important recommendations.

**1. Re-evaluate the purpose of each fork change.**

A fork-specific implementation may no longer be necessary if upstream has developed the same functionality.

In that case, retain the required behavior while using the upstream implementation.

This reduces divergence.

**2. Treat compiler interfaces as moving contracts.**

Changes to function metadata, AST representations, parser state, ABI descriptions and IR operations may affect many distant components.

Do not rely solely on changed-file lists.

Search for callers, definitions, invariants and tests.

**3. Keep the compatibility goals more stable than the implementation.**

The objective is to continue offering the LZCC workflow on top of current FTLC, not to preserve every internal implementation detail from a particular LZCC release.

An older implementation can be discarded when its functionality is safely reproduced by a newer upstream mechanism.

However, a fork capability must not disappear merely because its old implementation no longer fits.

---

## 6. Final perspective

The integration of LZCC 0.5.5 onto FTLC 0.5.7 demonstrated that a compiler fork of this size cannot be maintained reliably through blind file copying or conventional conflict resolution alone.

The work requires understanding the original design, tracking the evolution of upstream interfaces, and preserving the additional behavior through deliberate adaptation.

The most valuable result of the first integration is therefore not a set of conflict resolutions.

It is a repeatable engineering discipline:

1. Understand what the fork is supposed to provide.
2. Use the newest upstream as the foundation.
3. Identify the functionality that must survive.
4. Adapt that functionality to the new internal architecture.
5. Verify the resulting behavior independently.
6. Publish incremental work so it remains inspectable.

The desired long-term arrangement is a relatively small divergence from upstream FTLC, with LZCC-specific functionality maintained as a clearly identifiable extension.

**The success criterion is not that LZCC 0.5.5 code survives inside FTLC 0.5.7. It is that the resulting LZCC continues to provide its original capabilities while benefiting from FTLC's subsequent development.**

That is the objective future upgrade agents should preserve.

---
---

## Continue the merge with v0.5.7 or finish with the v0.5.8?

The live repository differs slightly from the state recorded in our previous session:

| Branch   | Current head |
| -------- | ------------ |
| `master` | `b4d0130`    |
| `devel`  | `2899a0a`    |
| `lzcc`   | `9747c94`    |

`devel` is five commits ahead of `master`, with no commits behind it. The unfinished port is therefore still isolated from `master` and `lzcc`.

The significant discovery is that the upstream `v0.5.8` commit you linked, `5028e2f`, has `b4d0130`**—the exact current&#x20;**`robang74/ftlc`**&#x20;master head—as its parent**. In other words, upstream `0.5.8` is a direct continuation of the foundation already present in your repository, not a release based on some unrelated later history.

That changes the decision materially: we may be able to move the unfinished port to the newer baseline without first importing `0.5.8` into `master`. I’ll check the actual `0.5.8` change set and the current `devel` documentation before making the recommendation.

---

## **Recommendation: move the integration baseline to FTLC 0.5.8 now**

I would **not spend time completing the 0.5.7 port first and then immediately upgrade it**. I recommend incorporating `0.5.8` into the integration work now, while preserving the existing `devel` history and treating the current port as unfinished.

There are three reasons.

### **1. The 0.5.8 update is directly relevant to LZCC**

The upstream release was published on December 30, 2026. Its notes identify several changes that matter particularly to this port:

- Experimental shared-library loading through `dlopen`, `dlsym`, `dlclose`, `dlerror` and `dladdr`.
- Callbacks from loaded libraries into the application, including a new function-pointer conversion builtin.
- Improved handling of calls into external code and their arguments and return values.
- More precise ownership of static variables, local classes, lambdas and function-template addresses across multiple translation units.
- C++ library improvements involving `std::flat_map` and `std::flat_set`.

These are not peripheral improvements. They overlap with LZCC's shared-library integration, native ABI interoperability, function-pointer bridging and multi-translation-unit processing. [Upstream 0.5.8 release notes](https://github.com/rysana-os/ftlc/releases/tag/0.5.8?utm_source=chatgpt.com).

### **2. There is substantial source-level overlap**

I compared the changes between `master` and `devel` with the upstream `0.5.8` commit.

DEVEL vs MASTER

# **5**

commits ahead

UPSTREAM 0.5.8 vs MASTER

# **1**

commit ahead

# **29**

**Changed paths shared by the two developments**

21 are compiler source files; the others include documentation and release workflow files.

Some important overlaps include:

| Area                      | Shared files                                                |
| ------------------------- | ----------------------------------------------------------- |
| Function pointers and ABI | `src/front/sema_funcptr.cpp`                                |
| Driver                    | `src/driver/main.cpp`                                       |
| Architecture              | `src/arch/x64/codegen.cpp`, `src/arch/a64/codegen.cpp`      |
| Parsing                   | `src/front/parser_impl.h`, `parser.cpp`, `parse_exprs.cpp`  |
| Semantic analysis         | `src/front/sema_library.cpp`                                |
| Backend and IR            | `src/backend/backend.h`, `src/ir/ir.h`, `src/ir/inline.cpp` |

The particularly important collision is `sema_funcptr.cpp`: LZCC has substantial changes there, and upstream 0.5.8 also makes a substantial change. The driver and both architecture backends are also affected.

That means finishing the 0.5.7 port and then importing 0.5.8 would require revisiting exactly the same delicate areas. Resolving those differences once, against 0.5.8, is the more economical engineering path.

### **3. The Git history makes the transition straightforward**

The most useful finding is that upstream commit `5028e2f` has this parent:

`b4d0130073301882fcef1bbd54048f210fa94761`

That is exactly the current `robang74/ftlc` `master` head.

So the history is particularly clean:

```plaintext
                    b4d0130
                  FTLC 0.5.7
                   /      \
                  /        \
             devel          upstream 0.5.8
               |                  |
       LZCC integration        5028e2f
               |
          current WIP
```

We do not need to import 0.5.8 into `master` first. We can integrate that upstream commit into the development work while leaving `master` and `lzcc` untouched.

## **Is the previous merge report reliable enough?**

Yes, as an engineering guide. The report currently present at [`docs/lzcc-merge.md`](https://github.com/robang74/ftlc/blob/devel/docs/lzcc-merge.md?utm_source=chatgpt.com) contains useful information that I would retain:

- The intended two compiler personalities.
- The distinction between native C ABI interoperability and full C++ ABI compatibility.
- The parser, semantic-analysis, translation-unit and backend integration areas.
- The need to preserve newer upstream mechanisms while adapting LZCC functionality.
- A reasonable dependency-oriented order for carrying out the port.
- The integration and regression-test checklist.

The report is useful because it records the *intent* behind the integration, not just a collection of changed files.

However, I would make one qualification explicit: **the report is not evidence that the integrated features have been successfully tested.** I found no GitHub Actions workflow run for the WIP commit's push event. That does not rule out local testing, but I cannot verify it from the repository's available CI history.

I would also update the report's baseline from 0.5.7 to 0.5.8, and clearly distinguish work already integrated from work merely brought into the source tree but still awaiting validation.

---

## **Proposed way forward**

I would use the following approach:

1. Preserve the current `devel` head, `2899a0a`, as an immutable recovery point. Do not rewrite or discard its WIP history.
2. Integrate upstream commit `5028e2f` into a separate working line based on the existing `devel` work. Keep the merge ancestry visible.
3. Resolve the overlapping compiler changes, paying particular attention to function-pointer bridging, translation-unit handling, native objects, driver dispatch and both architecture backends.
4. Update the integration report to describe FTLC 0.5.8 as the new foundation.
5. Continue publishing incremental WIP commits to the development line.
6. Build and test both personalities and the additional LZCC capabilities. Do not label the port complete merely because the merge is clean.

The key is to avoid treating the 0.5.8 changes as something to copy wholesale. Some upstream improvements may already solve problems LZCC previously implemented itself. In those cases, the preferred result is to preserve the LZCC capability using the newer upstream mechanism.

**I would leave&#x20;**`master`**&#x20;at 0.5.7 and&#x20;**`lzcc`**&#x20;at 0.5.5 throughout this work.** No branch needs to be moved or rewritten as part of this decision. That avoids spending effort completing an intermediate version which we already know we would have to revisit.

---

## Human decisions

1. `master` branch `HEAD` has been aligned with v0.5.8 also because the previous versions remain available on the same branch within the same repository

2. `lzcc` and `master` branches are human-only changes, AI should leave that branches untouched because they work as codebases references.

3. `develop` branch, as its name indicates, can be continued, AI should perform `git pull --rebase` before doing a `git push` and avoid (unless human operator asked for and ok-go granted) using the `--force` option.

4. a local off-line repository made by the human operator is providing a back-up for the project in all their branches, so far adding more commits in `devel` branch is not going to destroy information even when `--force` option is granted to be used

### Update

- `lzcc` branch contains now the lzcc v0.5.6 which in minimal part has already been integrated into `devel` branch. Before proceeding with the integration with `ftlc` a porting is necessary

- `master` now contains the realeas 0.5.9 from `ftlc`, therefore more potential changes have been introduced. The suggestion is to bring in `lzcc` v0.5.6 into `devel` and then proceed with `ftlc`

- `lzcc` is not going to proceed with the integration of `ftlc`, hence the suggestion above. Moreover, now the `release.yml` can support the building check currently broken on `devel`



---

## LZCC 0.5.6 port checkpoint (2026-12-31)

**Source baseline:** LZCC 0.5.6, tag `825858951bcc5445ef3fbf75196cb153b28b83dc`  
**Previous LZCC baseline:** LZCC 0.5.5, tag `04df8fc49ed89a7cdd3d308a9ba25953f9fbec10`  
**Integration branch:** `devel`  
**Purpose:** Record the file-by-file 0.5.6 port audit before starting FTLC 0.5.9 integration.

### Scope and method

The 0.5.5-to-0.5.6 comparison contains 71 changed paths. The current `devel` tree was compared against the 0.5.6 result, with particular attention to whether each 0.5.6 change remained present, had been adapted to later code, or had been superseded. This was a source/history audit through the GitHub repository interface; it was not a local checkout, compilation, or runtime test.

Nine files were found byte-for-byte identical between LZCC 0.5.6 and the audited `devel` tree:

- `plugins/regex/re.cpp`
- `plugins/sql/sql.cpp`
- `src/arch/x64/x64_asm.h`
- `src/front/explain_overload.cpp`
- `src/front/hooks.h`
- `src/ir/dse.cpp`
- `src/rt/prelude/coroutine.hpp`
- `src/rt/prelude/map_set.hpp`
- `src/rt/runtime/string.c`

For the remaining relevant paths, the 0.5.6 functionality was checked against the later `devel` implementation. The result is not necessarily a byte-for-byte port: where `devel` had evolved, the release behavior was checked for retention or adaptation in the newer implementation.

### Representative adaptations verified in source

- `src/front/parse_decls.cpp`: static-assert warning behavior is refined to exclude pattern contexts.
- `src/front/parser_impl.h`: constructor visibility is further refined for deduction-guide handling.
- `src/front/sema_library.cpp`: vector copy-assignment handling uses the correct destination expression.
- `src/rt/prelude/alloc_containers.hpp` and `array_optional.hpp`: iterator operations are adapted to wrapper-iterator and conversion rules.
- `src/rt/prelude/regex.hpp` and `streambuf.hpp`: operations are adapted to wrapper iterators and underlying data/offset helpers.
- `src/rt/prelude/type_traits.hpp`: the owning-container semantic interface remains, with class iterator types and reverse-iterator definitions.
- `src/front/sema_owning.cpp`: the `owning_member_call()` body matches the 0.5.6 implementation.
- The `wcwidth()` implementation and `__ftl_x87_cbrtl()` implementation match the 0.5.6 bodies.

### Functional areas covered

The source audit included ordinary overloaded members for `std::string` and `std::vector`; class-type string/vector iterators and `std::reverse_iterator<iterator>`; static-assert failure handling; deleted inherited container members; range-based string/container construction and `from_range`; `-MF -` with the build cache; `wcwidth`/`wcswidth`; and long-double `cbrt`.

### Superseded release artefacts

- `checksums.txt` from the 0.5.6 release is not present in `devel`; it described release binaries and is not source functionality to carry forward.
- `src/version.h` in `devel` identifies the later 0.5.7 baseline, rather than reporting 0.5.6.

### Checkpoint conclusion and remaining work

The audited `devel` source already contains the 0.5.6 changes either unchanged or adapted to the later source state. This checkpoint therefore records and makes reviewable the port audit; it does **not** claim that this audit created new source edits, that all 71 changed paths were independently modified, or that the compiler has passed a build or runtime test. No local build was available during this audit.

The next engineering step is to make the port independently reviewable file by file: compare each 0.5.6-touched path with the current `devel` counterpart, record its disposition (identical, adapted, superseded, or still requiring a change), and commit any actual missing adaptation separately. Only after that checkpoint should FTLC 0.5.9 changes be integrated. The `master` and `lzcc` reference branches remain out of scope and must not be modified.


### File-by-file comparison inventory

The following inventory compares each path in the 0.5.5-to-0.5.6 release diff against the current `devel` tree at checkpoint commit `66789bc`. “Identical” means the complete fetched file contents match byte-for-byte. “Evolved” means the file differs from the 0.5.6 snapshot; that fact alone does not establish whether the 0.5.6 behavior was retained, adapted, or accidentally regressed. Those cases require semantic review of the relevant hunks and tests.

| Path | Comparison |
|---|---|
| `checksums.txt` | Removed — release artefact |
| `docs/changes.md` | Evolved |
| `docs/differences.md` | Evolved |
| `plugins/regex/re.cpp` | Identical |
| `plugins/sql/sql.cpp` | Identical |
| `src/arch/x64/x64_asm.h` | Identical |
| `src/driver/main.cpp` | Evolved |
| `src/front/ast.h` | Evolved |
| `src/front/diagnose.cpp` | Evolved |
| `src/front/explain_overload.cpp` | Identical |
| `src/front/hooks.h` | Identical |
| `src/front/lexer_raw.cpp` | Evolved |
| `src/front/lifetime.cpp` | Evolved |
| `src/front/lint.cpp` | Evolved |
| `src/front/parse_decls.cpp` | Evolved |
| `src/front/parse_exprs.cpp` | Evolved |
| `src/front/parse_init.cpp` | Evolved |
| `src/front/parse_stmts.cpp` | Evolved |
| `src/front/parser_impl.h` | Evolved |
| `src/front/parser_state.cpp` | Evolved |
| `src/front/preprocess.cpp` | Evolved |
| `src/front/sema_arith_ext.cpp` | Evolved |
| `src/front/sema_classes.cpp` | Evolved |
| `src/front/sema_consteval.cpp` | Evolved |
| `src/front/sema_deduce.cpp` | Evolved |
| `src/front/sema_exceptions.cpp` | Evolved |
| `src/front/sema_exprs.cpp` | Evolved |
| `src/front/sema_funcptr.cpp` | Evolved |
| `src/front/sema_library.cpp` | Evolved |
| `src/front/sema_overload.cpp` | Evolved |
| `src/front/sema_owning.cpp` | Evolved |
| `src/front/sema_templates.cpp` | Evolved |
| `src/front/type_display.cpp` | Evolved |
| `src/front/warnings.cpp` | Evolved |
| `src/ir/builtins.cpp` | Evolved |
| `src/ir/constants.cpp` | Evolved |
| `src/ir/dse.cpp` | Identical |
| `src/ir/inline.cpp` | Evolved |
| `src/ir/lower.cpp` | Evolved |
| `src/ir/mem2reg.cpp` | Evolved |
| `src/ir/simplify.cpp` | Evolved |
| `src/rt/prelude/algorithm.hpp` | Evolved |
| `src/rt/prelude/algorithm_more.hpp` | Evolved |
| `src/rt/prelude/alloc_containers.hpp` | Evolved |
| `src/rt/prelude/array_optional.hpp` | Evolved |
| `src/rt/prelude/chrono.hpp` | Evolved |
| `src/rt/prelude/coroutine.hpp` | Identical |
| `src/rt/prelude/exceptions.hpp` | Evolved |
| `src/rt/prelude/filesystem.hpp` | Evolved |
| `src/rt/prelude/format.hpp` | Evolved |
| `src/rt/prelude/iostream.hpp` | Evolved |
| `src/rt/prelude/map_set.hpp` | Identical |
| `src/rt/prelude/mdspan_flat.hpp` | Evolved |
| `src/rt/prelude/memory.hpp` | Evolved |
| `src/rt/prelude/random.hpp` | Evolved |
| `src/rt/prelude/ranges.hpp` | Evolved |
| `src/rt/prelude/regex.hpp` | Evolved |
| `src/rt/prelude/regex_wide.hpp` | Evolved |
| `src/rt/prelude/sequences.hpp` | Evolved |
| `src/rt/prelude/streambuf.hpp` | Evolved |
| `src/rt/prelude/threads.hpp` | Evolved |
| `src/rt/prelude/type_traits.hpp` | Evolved |
| `src/rt/prelude/unordered.hpp` | Evolved |
| `src/rt/prelude/utility.hpp` | Evolved |
| `src/rt/runtime/core.c` | Evolved |
| `src/rt/runtime/math.c` | Evolved |
| `src/rt/runtime/string.c` | Identical |
| `src/rt/runtime/wchar.c` | Evolved |
| `src/rt/runtime/x87_bits.c` | Evolved |
| `src/unity.cpp` | Evolved |
| `src/version.h` | Evolved |

This inventory establishes the exact file-level comparison state, not semantic acceptance of every evolved file. The next review pass should prioritize the large compiler-semantic files (`sema_library.cpp`, `sema_funcptr.cpp`, `parse_decls.cpp`, `parser_impl.h`, `sema_owning.cpp`) and runtime/library changes, then commit any concrete corrections separately.


---

## Baseline correction — LZCC 0.5.6 versus FTLC 0.5.6

**Correction to the preceding audit entries:** the commit `825858951bcc5445ef3fbf75196cb153b28b83dc` is the upstream **FTLC 0.5.6** release commit (its commit message is `ftlc 0.5.6`). It is not the LZCC 0.5.6 baseline. The earlier 71-path comparison from that commit's parent to this commit therefore describes FTLC 0.5.6 changes, not the LZCC-specific port. The earlier sections that label that tag as LZCC 0.5.6 are superseded by this correction.

The correct LZCC reference in this repository is the `lzcc` branch at:

- LZCC branch head: `b490250d72d489292904b265adb81b5372ddc58e`
- `src/version.h` at that ref: `ftlc_public_version = "0.5.6"`
- Audited `devel` checkpoint: `f0530bd014cb86f5a00151f386726470fe814eef`

The GitHub compare result establishes that `devel` is a descendant of the LZCC branch head: 14 commits ahead, 0 behind, with the LZCC head itself as the merge base. Consequently, the LZCC 0.5.6 branch history is already included in `devel`; the remaining difference is subsequent development on `devel`, not an unmerged LZCC branch. This is stronger evidence of integration than a file-content comparison against the unrelated FTLC 0.5.6 tag.

### Engineering consequence

Do not blindly cherry-pick or copy the LZCC branch files into `devel`: that would replay changes already in its ancestry and risk overwriting later FTLC development. The next valid porting work is a semantic review of the LZCC branch's source changes against the current `devel` descendants, identifying regressions or missing adaptations and committing only concrete corrections. The earlier 71-path FTLC release inventory must not be used as the LZCC port checklist.
