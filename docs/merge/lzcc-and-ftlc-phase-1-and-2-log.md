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

### Update n.1

- `lzcc` branch contains now the lzcc v0.5.6 which in minimal part has already been integrated into `devel` branch. Before proceeding with the integration with `ftlc` a porting is necessary

- `master` now contains the realeas 0.5.9 from `ftlc`, therefore more potential changes have been introduced. The suggestion is to bring in `lzcc` v0.5.6 into `devel` and then proceed with `ftlc`

- `lzcc` is not going to proceed with the integration of `ftlc`, hence the suggestion above. Moreover, now the `release.yml` can support the building check currently broken on `devel`

### Update n.2

The conflicts between `devel` and `lzcc` v0.5.6 are inclusive also of the previous conflicts however the file n.1 is useful as long as that integration might have been left incomplete.

- 1. merge-conflicts-ftlc-057-in-lzcc-v055.txt (not fully completed)

- 2. merge-conflicts-devel-in-lzcc-v056.txt (yet to elaborate)

Hence is seems reasonable take n.2 as reference and n.1 when how to resolve a merge is doubt and then it is required to investigate back into the code eveolution.


## Integration progress — devel2

### Checkpoint 1: x86-64 backend conflict group

Committed directly to `devel2`:

- `src/arch/x64/att_asm.cpp`: retained the wider FTLC control/debug-register range while validating the `cr`/`dr` register prefix, preventing unrelated identifiers from being interpreted as control registers.
- `src/arch/x64/codegen.cpp`: retained FTLC's newer lambda-normalized code-cache key version and restored LZCC's target-ISA, optimization, stack-protector, frame-pointer and PIC inputs to the cache fingerprint.

Commit: `a4010befe0722333cc262001117befa325ededf0`.

The two committed file blobs were fetched back from GitHub and their SHA identifiers matched the created blobs. This is a source-level checkpoint; no compiler build or regression test has yet been run in this environment.

The next groups are the AArch64/backend integration, driver, front end, IR, runtime/prelude, and build/documentation integration. The original conflict inventory is retained unchanged as a reference; the code-level integration decisions and remaining items are tracked below.


### Checkpoint 2: architecture/backend review

The AArch64 `split_loops()` helper and Windows stack-reserve setting are already present on `devel2` and are not present in the corresponding LZCC snapshots. They are FTLC-side functionality, so they are retained without copying or duplicating code. The x86-64 register and code-cache conflicts are resolved in checkpoint 1.

The AArch64 and Windows-specific additions remain part of the source-level integration audit; they have not been independently built or tested here.


### Checkpoint 3: POSIX PTY and allocator-statistics compatibility

Ported the LZCC PTY helpers (`openpty` and `forkpty`) into the POSIX prelude, retaining FTLC's newer networking structures in the same section. Added `mallinfo` and `mallinfo2` runtime entry points backed by the allocator's current-thread live-byte counter, while preserving the existing FTLC `getlogin_r` implementation. The PTY helper uses the same Linux ioctl request values already used by this prelude's terminal-control implementation.

Commit: `5422a8707e5b3ff872a07b87f0d399adf6119c73`.

This is a source-level integration checkpoint; the project has not yet been built or runtime-tested in this session.


### Driver and daemon integration audit

No additional driver source commit was necessary in this pass. The LZCC and `devel2` versions of `src/driver/lzcc.cpp`, `src/api/library.cpp`, `src/driver/daemon.cpp`, and `src/driver/run.cpp` were compared: the daemon/library front-end is already shared, and `devel2` has the newer Windows-aware run paths and command-line handling. The LZCC alternatives would remove or duplicate these behaviors. The two LZCC allocator commits (daemon leak fixes and batched cross-thread frees) are also already represented in `devel2`'s parser exception handling and allocator pending-free implementation.


### Checkpoint 4: C-ABI host exports

Updated `src/ir/host_names.cpp` so functions already lowered with the C ABI are exported directly instead of being wrapped in the FTLC-to-host ABI adapter. Non-C-ABI exports retain the existing wrapper path, including AArch64 argument widening/narrowing behavior; host-import pointer narrowing is unchanged. This ports the relevant LZCC export distinction without replacing FTLC's newer host-import and pointer handling.

Commit: `41a7bf957306db2896b5d1a06a89da92a549239f`.


### Checkpoint 5: plugin transform attribute metadata

Updated `src/plugin/derive.cpp` to recognize registered plugin transform names during attribute validation and to populate the declaration source span (`src_begin` / `src_end`) already consumed by `src/plugin/view.cpp`. Retained the newer `devel2` deleted-attribute state and plugin ownership field; no rollback to the older LZCC plugin-attribute layout.

Commit: `06b7d0177ac927c5e68071f60a4140deeecd810d`.


### Checkpoint 6: System V variadic-call integration — investigation

The LZCC branch contains an additional x86-64 C-ABI variadic-call lowering path. `devel2` currently has the earlier System V return-value classifier (`sysv_classify` / `sysv_ret_pieces`) but lacks the argument-classification helpers and the call-site register/stack packing path. The LZCC implementation also changes the classifier to report invalid aggregate layouts explicitly and adds support for SSEUP and aggregate argument pieces. This cannot safely be treated as a small isolated hunk: it must be ported together with the updated classifier, parameter-register accounting, and call emission. It remains outstanding for a dedicated integration pass; no partial change has been made to `lower.cpp`.

### Current published state

- x86-64 backend cache/register fixes: `a4010befe0722333cc262001117befa325ededf0`.
- POSIX PTY and allocator statistics: `5422a8707e5b3ff872a07b87f0d399adf6119c73`.
- C-ABI host exports: `41a7bf957306db2896b5d1a06a89da92a549239f`.
- Plugin transform metadata: `06b7d0177ac927c5e68071f60a4140deeecd810d`.

All changes are committed directly to `devel2`; no force update has been used. No compiler build or regression suite has yet been run in this session.


### Checkpoint 7: standard-library quoted overloads

Ported the LZCC `quoted` overload set into `src/rt/prelude/type_traits.hpp`: string-derived types, mutable string-derived types (retaining the in-place unescape target), and character pointers. Kept the existing `string_view` overload and retained `devel2`'s integral constraints on `byte` conversions and shifts. Newer FTLC smart-pointer and stream-buffer constraints were left untouched.

Commit: `2163aabac0b13fef28c4fce946cbbe08fdb3975b`.


### Checkpoint 8: Darwin thread policy wrapper

Ported `thread_policy_set` into `src/rt/os/macos.c` and added the matching private Darwin symbol declaration in `src/rt/os/macos_sys.h`. This preserves the existing runtime/private-symbol wrapper pattern. The unrelated CoreFoundation time-zone declarations were not ported: the current `chrono.hpp` implementation still intentionally exposes UTC-only time-zone behavior and does not call those functions.

Commit: `7ecd94899d8ea0a9673b6da3a3bba27eaf71006d`.


### Platform integration audit

The Darwin `thread_policy_set` wrapper and private symbol declaration are now ported (checkpoint 8). The CoreFoundation time-zone declarations from LZCC were intentionally not added because the current `chrono.hpp` still implements UTC-only zones and has no corresponding call sites. The newer FTLC macOS runtime, ELF/Mach-O linkers, and AArch64 codegen changes were retained; no whole-file replacement was made.

### Remaining integration items

The following areas still require a dedicated port/review before declaring the merge complete:

- System V x86-64 variadic argument lowering in `src/ir/lower.cpp` (aggregate register/stack classification and variadic call packing).
- AArch64 SLP additions in `src/ir/slp.cpp` (unary and FMA vector nodes), coordinated with FTLC's newer SLP user tracking and placement logic.
- Remaining semantic/parser differences in `src/front/parse_decls.cpp`, `parser.cpp`, `parser_state.cpp`, `sema_classes.cpp`, `sema_exceptions.cpp`, `sema_exprs.cpp`, `sema_overload.cpp`, `sema_templates.cpp`, and `preprocess.cpp`; current FTLC-side fixes were retained where they supersede LZCC behavior.
- Remaining standard-library differences in `format.hpp`, `memory.hpp`, and `streambuf.hpp`; current FTLC implementations were retained where LZCC would remove constraints or newer formatting behavior.
- macOS CoreFoundation time-zone integration, if the UTC-only chrono implementation is to be expanded.
- Final build, compile-time tests, runtime tests, and CI verification on supported targets.

### Published commit sequence

- `a4010befe0722333cc262001117befa325ededf0` — x86-64 register and codegen cache inputs.
- `37daa9273089792dfade4bbab3ee205df00bf1fe` — x86-64 checkpoint documentation.
- `2dec0ccdca5b07827cc7629c847df31a2ee53c9a` — architecture/backend audit documentation.
- `5422a8707e5b3ff872a07b87f0d399adf6119c73` — POSIX PTY and allocator statistics.
- `bbffc534ea8538873cf1a2ef1f85f43b4e3976fe` — POSIX and driver checkpoint documentation.
- `41a7bf957306db2896b5d1a06a89da92a549239f` — C-ABI host exports.
- `06b7d0177ac927c5e68071f60a4140deeecd810d` — plugin transform metadata.
- `f8cd22f7932de0ec86a25d700ddfa5574622e97b` — host export/plugin checkpoint documentation.
- `17a08a782aba3e23a2d09af6e81faa6c36109b05` — variadic ABI investigation and remaining-work documentation.
- `2163aabac0b13fef28c4fce946cbbe08fdb3975b` — standard-library quoted overloads.
- `c42bbb43902870e37823567524d69683cd94edb4` — standard-library checkpoint documentation.
- `7ecd94899d8ea0a9673b6da3a3bba27eaf71006d` — Darwin thread policy wrapper.
- `0a538d0909709f782f96d8d99df16d5d4836d01d` — function-wrapper template arguments.
- `c3b9f798d6e03e315c5fb0f9cca3d884cc3030ff` — deferred function names and native-libc declarations.

No force push was used. The protected branches remain untouched.


### Checkpoint 9: function-wrapper template arguments

Ported the LZCC fallback that resolves unqualified `function` and `move_only_function` names as the compiler's internal function-wrapper templates when they occur as template-template arguments. Added the corresponding parser declaration and helper, preserving the existing `hook_template` path and lookup rules in `devel2`.

Commit: `0a538d0909709f782f96d8d99df16d5d4836d01d`.


### Checkpoint 10: parser and IR no-change audit

The nested-template `>>` close case is already handled by `devel2` template parsing and does not need the older LZCC hunk. The exception-lowering differences were retained: the current implementation preserves wider offset encoding and library-base handling that the LZCC version removes. The AArch64 SLP `Unary`/`Fma` node additions remain a coordinated port item because they affect node construction, dependency traversal, emission and profitability scoring; no partial SLP edit was made. System V variadic argument lowering remains outstanding as recorded in checkpoint 6.


### Checkpoint 11: deferred function names and native-libc declarations

Updated `Parser::func_name()` to use `defer_home(fn_)`, so diagnostics and function-name reporting inside deferred closures identify the enclosing function. Added the LZCC native-libc redeclaration rule: preserve FTLC runtime and builtin symbols plus core memory/math routines, while allowing ordinary C-library declarations to become user entries when native libc is selected. The newer `devel2` overload visibility and translation-unit logic remains intact.

Commit: `ddbcfae93712a497ec2cb917f811e26627ddee0a`.


### Checkpoint 12: duplicate declaration cleanup

Removed the duplicate `function_wrapper_template(bool)` declaration from `src/front/parser_impl.h`. The declaration already existed in the `devel2` baseline, so the template-wrapper integration needed only the implementation and call site; this follow-up keeps the parser interface clean.

Commit: `227c086e774f92043c74a145acc6c513c8352d7f`.

The `sema_funcptr.cpp` comparison did not identify a safe standalone LZCC-only change to port. The `preprocess.cpp` implementation on `devel2` already carries broader architecture and feature-query tables than the LZCC snapshot; it was retained without replacement.


### Checkpoint 13: validated System V aggregate classification

Reworked the x86-64 System V classifier in `src/ir/lower.cpp` to report invalid aggregate layouts explicitly and to expose reusable argument-class and piece-conversion helpers. This rejects aggregates that exceed the two-eightbyte register classification, contain invalid virtual/misaligned layout, or require unsupported X87/MEMORY handling. The existing FTLC class-merge precedence and vector/`__ftl_f128` handling were retained rather than copying the older LZCC merge rule verbatim. Return-piece classification and the existing `sysv_words` interface now use the validated path.

Commit: `ddbcfae93712a497ec2cb917f811e26627ddee0a`.


### Checkpoint 14: System V ABI function metadata

Connected the validated classifier to `make_ir_function`: functions now carry the correct C-ABI/C-variadic flags, aggregate return pieces, aggregate parameter register pieces or stack-aggregate descriptors, and native-libc variadic metadata. Preserved FTLC's existing non-C++ aggregate-copy-in path and added the weak-definition metadata used by the current IR/link pipeline. The backend and `pass_in_registers_c` already consume these structures, so no duplicate backend implementation was introduced.

Commit: `79c09622c7369cf36c3c7562997ffdbe65549054`.


### Checkpoint 15: System V variadic call lowering

Ported the LZCC x86-64 variadic call path into the current `devel2` call lowering while retaining the current branch's call sequencing, exception handling, and raw function-pointer ABI. Fixed arguments are classified first; variadic scalar and aggregate arguments are then placed into the remaining GP/SSE argument slots or the stack area, with the required register-save-area padding and ABI vector-count handling delegated to the existing x64 backend. Native-libc host function references retain their existing address conversion path. The unrelated `other_type_arms` trap branch and LZCC-only `__ftl_fnptr_raw_wide` name were not imported.

Commit: `94a1d8a5d66c5a92b40f6e95a5f941ac3e768925`.


### Checkpoint 16: AArch64 floating-point unary SLP

Added a dedicated SLP `Unary` node for paired floating-point `FSqrt`, `FAbs`, and `FNeg` operations. The node builds the scalar operand dependency once and emits the corresponding vector IR operation, allowing the AArch64 NEON backend to select its native instruction rather than routing `FNeg` through the x86-specific vector bitwise path. Unary operations are gated to paired-vector mode, and the profitability model accounts for the higher scalar cost of square root. Existing `devel2` FMA recognition and its three-input dependency construction were retained unchanged.

Commit: `b0e90fd080cc0f90df638ee6609c2a7ec1c4ba05`.


### Checkpoint 17: host C-ABI type validation

Extended `lower_host_names` to accept aggregate/by-value-reference and function-pointer types only when the C ABI is enabled, and to validate nested function-pointer signatures before exposing them across the host boundary. Native-object variadic exports/imports are rejected unless the C variadic ABI path is active. Replaced the previous AArch64 stack-size shortcut with the LZCC Darwin slot/alignment accounting. Preserved `devel2`'s narrower-pointer import/export conversions and its existing wrapper strategy for non-C-ABI exports.

Commit: `a150373246bc8686eeee237c14b619f8ccb7412b`.


### Checkpoint 18: Mach-O host library and raw-symbol imports

Ported the Darwin host-library selection logic while preserving the current Mach-O relocation and object-file layout. The linker now includes explicitly requested dylibs, resolves default host imports against the matching host-prefix module, supports loader-lookup (`*`) and raw-symbol (`*raw`) imports using the special dyld ordinal, and emits the corresponding bind opcodes and symbol ordinals. Non-call relocations that also carry a function pointer are no longer incorrectly treated as global/string references. The implementation uses the existing `macos_dylibs` configuration and does not change other platform linkers.

Commit: `32aa7e6d0e8980e6a4a9445c994d394b12bfb446`.


### Checkpoint 19: Darwin backtrace symbol ownership

Hardened `backtrace_symbols` by validating its inputs, checking allocation-size overflow, copying the system-owned symbol strings into one FTLC-allocated block, and always releasing the Darwin-owned source list. This ensures the returned pointer array and strings can be released with the runtime's normal `free()` without depending on allocator compatibility between libSystem and FTLC. Other Darwin signal and pthread implementations were retained.

Commit: `9c33600927ec5412a78a05432ed0129d27085a47`.


### Checkpoint 20: OpenRead aggregate initializer

Fixed the compile error in `src/front/preprocess.cpp`: the `OpenRead` structure in `devel2` includes the additional `unsure` set, so its aggregate initializer now supplies seven empty container initializers before the scalar read metadata. Confirmed this is the only `open_reads.push_back` aggregate initializer in the file. The default-initialized `state_from` and `was` members remain unchanged.

Commit: `36a49e5a24ec666885515c667edcf7d8be37c434`.


### Checkpoint 21: translation-unit and lazy-instantiation audit

The newer `devel2` translation-unit logic was retained instead of replacing it with the older LZCC implementation. It queues both address-evaluated and externally address-used lazy functions, batches lazy draining, revisits newly discovered virtual methods, and reaches a fixed point across static destructors and referenced lazy functions. It also preserves per-translation-unit header-static copies, ODR body comparison, and translation-unit visibility tracking. The LZCC path's immediate per-function draining and narrower `addr_evaluated` checks would regress these cases; no code rollback was made for this area.

### Checkpoint 22: static-range materialization and declaration metadata

Ported the LZCC compile-time `define_static_string` and `define_static_array` call hooks, the scalar/aggregate static-range decoder, and conversion of decoded values into a compiler-owned `std::array` global. The existing `devel2` vector-range decoder and parser declarations were reused. Also populated `Func::param_names` during declaration processing and populated `Program::asm_names` for explicitly labeled functions on both first declaration and compatible redeclaration paths; the Darwin driver already consumes this map for raw-symbol host imports.

Commit: `7f2cd2eba6b6931cc45a0b6350a07fdac7505daa`.


### Checkpoint 23: member-template default-argument lookup

Corrected default-argument lookup for member-function-template specializations. Class scope is now established before the member template's own bindings are introduced, so member-template parameters correctly hide class members. Lambda-captured default-argument names are restored in their own nested scope and both temporary scopes are popped before parser state restoration. Reused the existing `bound_by_class` and `lambda_dflt_names_` support already present in `devel2`.

Commit: `ab2506fb532d7bb4880b7035bf8322120ad6fdaf`.


### Checkpoint 24: field-initializer recovery state

Ported two related LZCC fixes in the class field-initializer probe. The probe now saves and restores `init_class_` around the temporary class-member lookup, and catches `SoftFail` inside the `setjmp` recovery region so the parser's C++ exception-based soft-failure path cannot escape the probe. Existing `devel2` class-scope and SFINAE recovery behavior is otherwise unchanged.

Commit: `a3a71565d51075f8f04f839dba6b68cd65710b99`.


### Checkpoint 25: remaining backend and driver integration audit

The remaining architecture and driver comparison did not justify further source replacement. `devel2` already implements System V aggregate classification and variadic call lowering, x86-64 variadic register-save handling, and AArch64 NEON floating-point unary/FMA lowering. The LZCC SLP FMA node is an alternate representation of functionality already recognized and emitted by the current SLP; its broader user-tracking and placement changes are coupled to a substantially different pass implementation. The older AArch64 backend also removes current code-layout, mixed-update, and page-boundary loop optimizations, so it was not copied. The current driver already supports Windows `--stack` parsing and executable suffixing, native-object/external-runtime modes, dylib imports, and Darwin raw-symbol imports. Its newer include-plan and plugin-input contracts were retained. No further code changes were needed for this audit.
