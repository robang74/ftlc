# macOS (Apple silicon)

Experimental: macOS 11 or later on Apple silicon (no Intel Macs, no iOS).

- Output: a signed Mach-O executable.
- Programs see FTLC's own C library; Linux-only calls (`epoll`, `inotify`, ...) are compile errors.
- Apple's framework headers (AppKit, Foundation, `<dispatch/dispatch.h>`) do not compile.
- `int64_t` is `long` (Apple: `long long`); `long double` is 8 bytes.
- No `-S`, no other compilers' objects, and FTLC does not write dylibs. A program can use them: `-framework <name>` (with
  `-F<dir>`), a `.dylib` file, or `-l<name>` for a `lib<name>.dylib` in an `-L` directory.
- `--native-libc` takes functions that FTLC's library does not define from the system's instead.
- Install: `curl -fsSL https://ftlc.sh | bash`; `ftlc upgrade` works too. `ftlc` is not notarized: if you downloaded
  it with a browser, `xattr -d com.apple.quarantine ftlc` (curl sets no quarantine attribute).
- `-g` writes the symbol table and the types, but no function or line information yet.
