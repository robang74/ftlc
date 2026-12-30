I’m following your proposed direction:

`lzcc (0.5.5) → devel (0.5.7)`

The integration work has produced an unpublished candidate tree containing substantial changes, including:

- The `lzcc` driver, daemon and public API.
- Runtime-object, native-object and freestanding support.
- Parser and translation-unit improvements.
- Template-member lookup and object-file handling.
- Host function-pointer bridging and raw-jump support.
- Merged architecture-specific syscall definitions.
- macOS and Windows support additions.

**However, the merge is not finished.**

The remaining work includes template overload resolution, IR lowering/vectorization, macOS linking and runtime code, and several standard-library headers.

I have deliberately not published a partial result.

**Repository status:**

- `master`: untouched.
- `lzcc`: untouched.
- `devel`: untouched.
- No merge commit published.
- Full compilation and regression testing: not yet completed.

I will consider the work ready for publication only after the remaining conflicts are reconciled and the build is checked. The intended publication target remains exclusively `devel`.
