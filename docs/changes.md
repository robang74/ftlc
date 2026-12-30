# Changes (Upstream)

## 0.5.7 (2026-12-30)

- **Breaking, wasm32-wasi:** pointer parameters and return values of exported and imported functions are `i32`, no longer `i64`. JavaScript passes and receives them as Number: remove `BigInt(...)` around pointers and the `n` of pointer literals. `long long` values stay BigInt, and wasm64-wasi is unchanged (#542).
- Several source files in one command: headers, macros, unnamed namespaces, statics and templates of one file no longer leak into another or get lost (#214, #247, #288, #386, #388, #389, #405, #406, #443, #456, #497, #518, #519, #520, #578, #680, #682, #698, #883, #884, #885, #917, #922, #923, #953, #955, #957, #1006, #1063, #1074, #1082, #1083, #1087, #1090, #1092, #1094, #1105, #1106, #1110, #1152, #1153).
- More loops and straight-line code are vectorized, and many library functions are faster: byte loops, reductions, `!=` exits, `std::clamp`, `memmove`, `strcspn`, `ranges::copy`, `split`, `list::merge`, wide strings (#231, #233, #234, #483, #526, #539, #556, #797).
- More Linux, macOS and Windows names: all arm64 `SYS_` numbers, `<linux/joystick.h>`, `mount`, source-specific multicast, AVX-512 intrinsics (#85, #279, #280, #281, #283, #294, #710, #744, #872, #875, #911, #931, #939, #940, #971, #1076, #1113, #1159).
- Feature-test macros have the values of the features that the library provides (#701).
- Where GCC and the C++ standard disagree, FTLC follows the standard. New in this release: a bit-field in `?:` is promoted first, so with `unsigned a : 3`, `c ? b.a : -1` is an `int`; `a[i++] += i` evaluates the right side first; `std::format_to_n` with a negative size writes nothing; a negative duration's sign comes before the first conversion of its format; a failed `osyncstream::emit` sets `badbit`; `layout_stride::is_exhaustive`; `variant::swap` with a valueless side. `-fstrict-std` keeps libstdc++'s library behavior (#755, #756, #809, #826, #828, #850, #860, #985, #988).
- Invalid programs that compiled before and are now errors: copying a class whose copy is deleted, as in `H b = std::move(a);` with a destructor and a `std::unique_ptr` member (#1167); a missing `;` after a default member initializer, reported when the class is used (#979); an ambiguous unqualified `swap` (#983); `decltype` and `sizeof` of an overloaded function (#414); `std::variant` access by a type it holds twice (#1003); a concept defined as `a ? b : c` without parentheses (#488); `-mno-sse` on x86-64 (#84).
- Fixed from 0.5.6: iterators of strings and vectors of a program's own character or element type no longer pick up the program's operator templates.
- A class with a deleted copy constructor is passed and returned in memory; a delegating constructor that throws destroys a virtual base once; `[[assume(e)]]` inside a lambda keeps its captures; `std::format` of `stack`, `queue` and `priority_queue`.
- Plugins that share a function tell themselves apart by `out.plugin` or `in.plugin`; `.userdata` holds their own data.
- `remainder`, `remquo`, `ilogb`, `logb`, `ldexp` and their `float` forms are 1.5 to 3 times faster, and `fmod` with a large exponent gap 1.6 times.
- Various bug fixes and performance improvements (#54, #88, #96, #99, #113, #260, #307, #315, #316, #344, #367, #369, #374, #419, #464, #465, #481, #489, #517, #525, #606, #617, #629, #637, #643, #647, #648, #655, #656, #658, #677, #712, #735, #740, #745, #747, #751, #752, #753, #760, #763, #764, #765, #766, #767, #768, #775, #778, #779, #780, #804, #805, #807, #808, #820, #825, #827, #830, #833, #835, #844, #845, #848, #878, #888, #904, #907, #908, #909, #913, #915, #916, #921, #924, #926, #933, #935, #948, #949, #951, #954, #958, #959, #962, #963, #974, #975, #977, #978, #981, #982, #990, #991, #992, #993, #994, #997, #998, #1000, #1001, #1002, #1032, #1034, #1035, #1036, #1042, #1043, #1044, #1045, #1046, #1047, #1048, #1049, #1050, #1052, #1053, #1054, #1056, #1058, #1060, #1064, #1068, #1070, #1071, #1073, #1075, #1078, #1079, #1080, #1081, #1084, #1085, #1086, #1088, #1091, #1093, #1095, #1097, #1100, #1104, #1107, #1108, #1109, #1112, #1116, #1117, #1118, #1119, #1120, #1121, #1122, #1124, #1125, #1126, #1127, #1128, #1129, #1130, #1131, #1132, #1133, #1136, #1137, #1139, #1141, #1142, #1143, #1144, #1145, #1146, #1149, #1151, #1158, #1160, #1161, #1163).

## 0.5.6 (2026-12-30)

- `std::string` (every character type) and `std::vector` members are ordinary overloaded member functions: a derived class's own overloads, `using` declarations, conversions and constraints choose as in GCC and Clang.
- Their iterators are class types, no longer pointers: `char* p = s.begin();` becomes `char* p = s.data();`, and `v.erase(v.data() + i)` becomes `v.erase(v.begin() + i)`. Rebuild objects and libraries that exchange iterators.
- `rbegin()` returns `std::reverse_iterator<iterator>` for every container (#32).
- A false or ill-formed `static_assert` condition outside a template is an error (some were skipped) (#410). A condition FTLC cannot evaluate is still only a warning, `-Wstatic-assert-unchecked`; `-Werror=static-assert-unchecked` makes it an error.
- Fewer copies when containers grow, insert and move; `std::cbrt` of the largest `long double` (#853); `wcwidth` and `wcswidth` give glibc 2.39's widths in UTF-8 locales.
- A deleted member of a class derived from `std::vector` or `std::string` is an error when called; a string built from a range of class elements converts each one.
- `-MF -` works with the build cache.
- Various bug fixes and performance improvements.

## 0.5.5 (2026-12-29)

- Many more Linux library names: the `<linux/input.h>`, netlink, capability and `<linux/hidraw.h>` definitions, the extended-attribute calls, `dup3`, `waitid`, `copy_file_range`, `setns`, `unshare`, the `*64` file functions and others. `__has_include` finds the Linux headers the library provides.
- `__builtin_clear_padding`, `__cxa_demangle`.
- `std::print` and `std::println` are declared only with `<print>`.
- A `switch` on a floating-point or pointer value is an error, as in GCC and Clang (it was a warning).
- The release has FTLC itself as a WebAssembly module (experimental): `ftlc-wasm64-wasi.wasm` and `ftlc-wasm32-wasi.wasm`.
- Various bug fixes and performance improvements.

## 0.5.4 (2026-12-29)

- `musttail` (`__attribute__((musttail))`, `[[gnu::musttail]]`, `[[clang::musttail]]`): the call is a jump when all its arguments are passed in registers, at `-O0` too on x86-64 and WebAssembly; any other `musttail` call gets a `-Wmusttail` warning that says why.
- An explicit `-O` on a command that links object files is the level of that link.
- Various bug fixes and performance improvements.

## 0.5.3 (2026-12-28)

- More Linux library names: `close_range`, `mkdirat`, `fchmodat`, `preadv`, `pwritev`, `splice`, `sendfile`, `<linux/openat2.h>` and others.
- Various bug fixes and performance improvements.

## 0.5.2 (2026-12-28)

- Various bug fixes and performance improvements.

## 0.5.1 (2026-12-28)

- Various bug fixes and performance improvements.

## 0.5.0 (2026-12-28)

- Static position-independent executables with `-pie`.
- The C++17 Bessel functions (`std::cyl_bessel_j` and the others).
- `[[likely]]` and `[[unlikely]]` on `case` labels, and `__builtin_expect` on a `switch` value, are honored.
- arm64 Linux: `ftlc` and the programs it builds run on ARMv8.0 CPUs (Raspberry Pi 3 and 4); inline assembly for hints, barriers and system registers.
- Various bug fixes and performance improvements.

## 0.4.28 (2026-12-27)

- Various bug fixes and performance improvements.

## 0.4.27 (2026-12-27)

- An executable for x64-windows.
- Various bug fixes and performance improvements.

## 0.4.26 (2026-12-26)

- Various bug fixes and performance improvements.

## 0.4.25 (2026-12-26)

- Various bug fixes and performance improvements.

## 0.4.24 (2026-12-26)

- Various bug fixes and performance improvements.

## 0.4.23 (2026-12-26)

- Executables for a64-linux and a64-macos.
- Various bug fixes and performance improvements.

## 0.4.22 (2026-12-25)

The first release.

- A C23 and C++23 compiler with its own C and C++ libraries, in one static binary.
- C23 with GNU extensions by default; C99, C11 and C17 with `-std=`. C++23; older `-std=c++` values compile as
  C++23.
- x86-64 Linux; arm64 Linux, macOS, Windows and WebAssembly (WASI) are experimental and built from source.

News and later releases: https://rysana.com/ftlc/news
