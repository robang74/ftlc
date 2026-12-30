# C and C++ interoperability compatibility

This page defines the tested compatibility contract for the native-object workflows.
It applies to `lzcc` object builds on x86-64 Linux (`lzcc`, `--native-object`,
`--external-runtime`, `--module-object`). Closed-world `ftlc` builds and
WebAssembly builds keep FTLC's internal runtime/function-pointer model and are not
covered by these host ABI claims.

The contract is split into three independent use cases. Passing one does not imply
all three are supported.

## 1. Exporting lzcc code to external callers

The public surface exposed by an lzcc shared library or object should be a C ABI:

- `extern "C"` functions and exported C symbols;
- C-compatible scalar, pointer and POD/value parameters and return values;
- opaque handles for lzcc-owned C++ or runtime objects;
- C-compatible callback signatures.

### Supported and tested

- A host C program can link and call an `lzcc -shared -fPIC` library:
  `tests/compat/c_api_lib.c` + `c_api_host.c`.
- A host C callback passed directly to an exported lzcc C function is called
  correctly (`c_api_host.c`).
- An lzcc C or C++ callback passed directly to a host C function works; the host
  may store that callback and invoke it later:
  `c_callback_direct.c`, `cpp_callback_direct.cpp`, `host_call.c`.
- Direct calls into libc/host libraries, including `qsort` comparators, work:
  `tests/compat/qsort.c`.
- C++ varargs forwarded to a C formatter work in object mode:
  `tests/compat/varargs_vsnprintf.cpp`.

### Known limitations

- **Host C++ ABI is not supported.** Host-compiled C++ code cannot call lzcc C++
  symbols and lzcc cannot consume host C++ objects. Use an `extern "C"` wrapper.
  Tested as a known link failure: `host_cpp_abi` in
  `tests/compat/check.sh` (`cpp_lib.cpp` + `cpp_host_main.cpp`).
- **C++ exceptions must not cross a C boundary.** A throwing lzcc callback called
  through a host C frame is not propagated to a C++ catch; current behavior drops
  the exception/returns without catching. Tested as a known limitation:
  `cpp_callback_exception.cpp`.
- **Function addresses stored in lzcc memory and handed to host code are not yet
  valid host addresses in C.** A C function address stored into a struct or static
  initializer by lzcc remains an internal FTLC ID (`0x10` in the reproducer), so a
  host caller dereferencing it crashes. This is issue #24; see the known-failure
  tests `issue24_dynamic` and `issue24_static` in `tests/compat/check.sh`.
  The tentative `bug2.patch` approach is a mitigation for some dynamic expressions
  and does not cover static initializers or mixed representations; it is not part
  of this contract.
- Callbacks hidden behind arbitrary pointer graphs, unions, or non-C-compatible
  signatures are not guaranteed. Passing a callback directly through a supported
  C call boundary is different from storing an FTLC ID in arbitrary memory.
- Values/structs whose layout or lifetime requires host C++ ABI support, variadic
  callbacks, and callback signatures returning non-trivial aggregates are not
  covered.

## 2. Consuming C and system libraries

lzcc objects can call C libraries using the SysV C ABI on x86-64 Linux.

### Supported and tested

- Direct calls into C libraries using scalar, pointer, C struct, and C varargs
  signatures, including C `qsort` callbacks (`tests/compat/qsort.c`).
- lzcc C and C++ callbacks passed directly to a host C function, including when
  the host stores the callback and calls it later (`host_call.c`,
  `c_callback_direct.c`, `cpp_callback_direct.cpp`).
- Host functions passed directly to host C libraries;
  `tests/cpp_object/callback.cpp` covers a host C callback imported by lzcc.
- C++ varargs forwarded to C runtime formatting (`vsnprintf`) in interop object
  mode (`tests/compat/varargs_vsnprintf.cpp`).
- `tests/native_object/function_address.sh` covers external function addresses in
  native data relocations for the native-object layout.
- `tests/native_object/check.sh` exercises C libraries, callbacks, threads and
  function pointers where the host SDKs are available.

### Known limitations

- **Callbacks stored through lzcc-owned memory into host code have the issue #24
  limitation.** If an lzcc object writes a C function address into a struct and a
  non-lzcc object later reads/calls it, the value may be an FTLC ID. Tested as
  `issue24_dynamic` and `issue24_static` (expected SIGSEGV / `cb = 0x10`).
- C++ libraries compiled by GCC/Clang are not consumable through their C++ ABI;
  only libraries exposing a C ABI are supported.
- C++ exceptions must not unwind through C frames.
- Unsupported C callback shapes (variadic callbacks, non-trivial aggregate returns,
  non-C-compatible calling conventions) are not covered by tests and should not
  be relied on.
- There is not yet a single raw-function-address ABI for all external objects;
  issue #24 remains open until function addresses are represented consistently in
  data, static initializers, and expressions.

## 3. lzcc C++ objects to lzcc C++ objects

lzcc's C++ ABI is for lzcc-compiled C++ objects only.

### Supported and tested

- Multi-TU classes, methods, overloads, constructors/destructors, static data,
  inline functions/variables, templates, global init/fini, RTTI and function
  pointers (`tests/cpp_object/check.sh`; function pointers via `Ops`/`apply`).
- Shared-library plugin load/init/fini with lzcc-compiled C++ objects
  (`tests/cpp_object/plugin*.cpp`).
- Static base/derived dispatch across translation units without virtual calls:
  `tests/compat/static_a.cpp` + `static_b.cpp`.
- Cross-TU exceptions for primitives, pointers, rethrow, and the same exception
  type (`tests/compat/exc_same_*` and `tests/cpp_object/exc_*`).
- C++ callbacks passed directly to host C libraries (`cpp_callback_direct.cpp`).

### Known limitations

- **Host libstdc++/libc++ ABI is not supported**; only lzcc-compiled C++ objects
  participate in this C++ ABI.
- **Cross-TU virtual dispatch is disabled by default.** The compiler rejects
  virtual calls on non-local polymorphic classes in object mode
  (`virtual_cross` known-failure test in `tests/compat/check.sh`).
  `--allow-cross-tu-virtual` is an explicit expert override for cases where the
  hierarchy is sufficiently closed/unity-built; it is not a guarantee. Hidden
  derived classes can still misdispatch or hit pure-virtual behavior. The
  `tests/cpp_object` virtual test currently uses this override explicitly.
- **Cross-TU exception class hierarchy matching is limited.** Catching a derived
  exception as a base class across TUs is not supported (`exception_base` known
  failure in `tests/compat/check.sh`). Use same-type catches or keep the relevant
  hierarchy in a unity build.
- **RTTI across independent objects has the same class-identity limitations** as
  virtual dispatch; avoid depending on cross-TU `dynamic_cast`/`typeid` for
  independently compiled hierarchies.
- Exceptions must not cross C ABI boundaries (`cpp_callback_exception.cpp` shows
  the known loss of propagation).
- For exception-, RTTI-, or virtual-heavy C++, prefer a unity build or closed-world
  `ftlc` build. Prefer non-virtual static base/derived dispatch, CRTP, tags/enums,
  or explicit dispatch tables for cross-TU C++ designs.

## Non-goals

- Calling host GCC/Clang C++ libraries through C++ symbols or exceptions.
- Matching libstdc++/libc++ class layouts, allocators, RTTI or exception tables.
- Transparent C++ virtual dispatch across independently compiled lzcc libraries
  before a vtable/type-descriptor ABI exists.
- Arbitrary C callback graphs whose function addresses are stored in lzcc memory
  until the raw function-address representation is implemented (issue #24).

## Test coverage

Run the compatibility contract on x86-64 Linux with:

```sh
tests/compat/check.sh /path/to/lzcc
tests/cpp_object/check.sh /path/to/lzcc
tests/native_object/function_address.sh /path/to/lzcc
tests/native_object/check.sh /path/to/lzcc
```

`tests/compat/check.sh` contains both supported checks and expected-failure checks
for known limitations. If a known-failure test starts passing, update this page and
the corresponding limitation entry before changing the test.
