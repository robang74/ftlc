# x86-64 Linux

Stable: the main target, the most optimized and the most tested.

- Output: a static ELF executable; with `-pie` a static PIE, which the kernel loads at a random address.
  Dynamic loading with `-fdlopen` is currently unavailable in this fork while the upstream loader/callback bridge is being integrated.
- The default CPU is Haswell (AVX2). `-march=x86-64` targets any x86-64 CPU, `-march=native` this one; AVX-512
  intrinsics compile under every `-march`, so code that uses them runs only on AVX-512 CPUs.
- A program checks at start that the CPU has the instruction sets its `-march` enables, up to the default's (AVX2);
  on a CPU without, it says so and exits 1, not SIGILL. Newer sets (`-mavx512f`, `-march=znver4` ...) are not
  checked: code that uses them often asks the CPU itself. `-march=x86-64` programs have no check.
- Inline asm (AT&T syntax) and the `<immintrin.h>` intrinsics up to AVX-512 work. Inline asm takes no x87
  constraints (`t`, `u`).
- `-S`, `-g`, `ftlc run` and `--diff-opt` work. With `-g -O0`, gdb breaks at functions and at `file:line`, `bt`
  shows names and lines, and locals, arguments and class members print; library types such as `std::vector` show
  their raw fields.

## Linking with C libraries (`--native-object`, experimental)

`--native-object` compiles a whole program, all its source files together, into one ELF object that the system's linker
links with prebuilt C libraries:

```sh
ftlc --native-object main.cpp -o main.o
cc -no-pie -pthread main.o -lSDL3 -lvulkan -o app
```

- An undefined function with C linkage comes from the libraries. Numbers, pointers and C structs go both ways by value;
  a function that takes `...` cannot be called.
- So does an undefined C variable. An undefined weak function's address is null.
- Function pointers work both ways, also in structs and arrays: the program can call one that a library returns or
  stores, and a library, or code made at run time, can call the program's. Not callable: a function that takes `...`, or
  takes or returns by value a class that is not trivially copyable or a 32- or 64-byte vector. Such a call ends the
  program with a message. So does an exception that leaves a function a library called.
- For this the program maps eight bytes per function whose address it takes, from address 0x10000 on. Where the system
  does not allow that (`vm.mmap_min_addr` above 65536), it says so when it starts, and libraries cannot call it.
- A library that looks a function up by name finds one with `__attribute__((export_name("name")))` when the program is
  linked with `-Wl,--export-dynamic-symbol=name`.
- `-Wl,--export=NAME` lets the libraries call the program's `extern "C"` function `NAME` by its name.
- The build cache (`--cache`) keeps the object. Make archives with `ar`'s `D`: with time stamps in them, rebuilding them
  makes the next link miss.
- Threads and `dlopen` are the system's. The option does not go with `-fdlopen`, `-c`, `-S` or `-E`.

## Shared libraries (`-fdlopen`, experimental)

With `-fdlopen` the executable starts through glibc's loader, so `dlopen`, `dlsym`, `dlclose`, `dlerror` and `dladdr`
work and a program can use libraries that exist only as binaries, such as a Vulkan driver. FTLC's own C and C++
libraries are still built in; glibc is there for the loaded libraries.

- The program needs glibc at run time (not musl).
- A call through a pointer from `dlsym` to a function that takes `...`, or takes or returns by value a class that is not
  trivially copyable, ends the program with a message.
- A loaded library cannot call back into the program: a function pointer holds a small number, not an address, so
  passing one (a Vulkan debug callback, a `qsort` comparison) crashes when the library calls it.
- Memory from a loaded library's `malloc` must go back to that library's `free`; the two heaps are separate.
- `fork` does not go through glibc: in the child, use loaded libraries only after `exec`.
- Exit handlers that a loaded library registers do not run, and glibc's `stdout` is not flushed at exit.
