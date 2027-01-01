# Adversarial forensic report — ftlc/lzcc `devel4` runtime

**Methodology note (per your instructions):** I treated LICENSE text, file headers, and comments as *claims to be verified*, not evidence. I looked for structure: algorithm selection, magic constants, table sizes, message strings, data-layout fingerprints, and error-handling idioms that survive renaming. I selected **13 candidate functions/files** most likely to reveal hidden parentage, and drilled into each.

## Selected candidates

| File | Why selected |
|---|---|
| `softfloat.c`, `softfloat_text.c` | libgcc hides its soft-float in a `_FP_*` macro lattice — prime GCC fingerprint zone |
| `string.c`, `cstring.c` | memcpy/strlen/strstr/getopt are musl/glibc's most-copied code |
| `malloc.c` | musl malloc and glibc tcache are architecturally distinctive |
| `printf.c` | musl's printf has a very recognizable shape (out-callback, `fmt_fp`) |
| `regex.c` | musl = TRE port; glibc = GNU rx; both leave obvious skeletons |
| `time.c` | musl uses a very specific civil-date algorithm (`__days_from_civil`) |
| `math_gamma.c` | lgamma is fdlibm/musl's most table-heavy function |
| `charconv.c` | float↔decimal is where Ryu/fast_float/Grisu get cloned wholesale |
| `core.c` | base types + C++ string ABI layout |
| `sha256.c` | standard-constant function, checked as control |

## Deep findings — fingerprints that survived renaming

**1. libc++ `std::string` ABI cloned byte-for-byte** (`core.c`, `string.c`)
`struct __ftl_string { char* p; long n; long cap; }`, `__ftl_string_inline { char c[23]; unsigned char len; }`, and the byte-23 test (`((signed char*)s)[23] < 0` → heap) is exactly LLVM libc++'s SSO layout: 23-byte inline buffer, length in bits 0–6, `__is_long` in bit 7, 22-char SSO capacity (`n <= 22`). The hook comment `str_inline = __ftl_string_inline` even wires it for C++ interop. **Layout is ABI (idea, not expression), but every inline-op mirrors libc++ semantics. License family: Apache-2.0 WITH LLVM-exception — compatible with the declared LLVM-libc entry, but the libc++ contact is not disclosed.**

**2. compiler-rt UBSan diagnostic catalog, near-verbatim strings** (`cstring.c`, `__ftl_ubsan`)
The message texts are clang's UBSan runtime lexicon, expression for expression: `"reference binding to null pointer of type"`, `"passing zero to clz(), which is not a valid argument"`, `"negation of ... cannot be represented in type ...; cast to an unsigned type to negate this value to itself"`, `"applying non-zero offset to non-null pointer 0x%lx produced null pointer"`, and the misaligned-address report ending `"note: pointer points here"` with the hex dump and `^` caret row. **Strings are copyrightable expression.** compiler-rt = Apache-2.0 WITH LLVM-exception — same family already declared — but this port is **not in the LICENSE inventory**.

**3. Ryu + fast_float, identified by table sizes and constants** (`charconv.c`)
- `__ftl_shortest_pow10` `t[617][2]` = **Ryu's `POW10_SPLIT[617]`** for double, exactly; the `//@shortest-powers` marker even flags it as a generated Ryu table. Ryu constants confirmed in `__ftl_shortest_ld`: `(e2r * 78913) >> 18` (Ryu `log10Pow2`), `(-e2r * 732923) >> 20` (Ryu `log10Pow5`).
- `__ftl_dec_to_bin_pow5` `t[651][2]` = **fast_float's `power_of_five_128`** (651 = −342…308 exactly).
- `__ftl_u64_dec_fast`: `x * 144115188076` = Lemire's ceil(2⁵⁷/10⁹) fraction-trick integer printing.
Ryu = MIT, fast_float = MIT/Apache-2.0 — **both permissive, both undeclared**. No GPL exposure, but the LICENSE's "complete inventory" claim is factually wrong, and MIT requires retaining the copyright notice.

**4. glibc fingerprints — three independent contact points**
- `getopt` (`cstring.c`): the argument permutation uses the exact **three-range double-reversal of glibc's `exchange()`** (`spans[3][2] = {{a,m-1},{m,e-1},{a,e-1}}`), plus GNU message formats (`"option '%s%s' is ambiguous; possibilities:"`, `"unrecognized option"`, `"doesn't allow an argument"`, `"requires an argument"`) and `POSIXLY_CORRECT`/leading `+`/`-` spec handling. musl's getopt has *none* of this.
- `malloc` (`malloc.c`): glibc ≥2.32 **tcache safe-linking** — `__ftl_protect` stores `(unsigned long)h ^ (unsigned long)c >> 12` (PROTECT_PTR's `(pos>>12)^ptr`), plus a getrandom-derived heap key; and the die-strings `"malloc(): unaligned tcache chunk detected"` / `"free(): double free detected"` are glibc's diagnostics. The allocator architecture itself (per-class runs, "hoard", cross-thread owner maps) is *not* glibc's — this is a from-scratch allocator wearing glibc's tcache armor.
- `srand/rand` under `__FTL_STRICT_STD` (`regex.c` tail): the **glibc/musl TYPE_3 generator** — Park–Miller seeding via `word/127773`, `16807 * lo - 2836 * hi`, 31 entries + 34-state r[] with −31/−3 taps, 310-iteration warmup. This is glibc's `random.c` algorithm (also in musl's `random.c`); formula-level identity, own code.
- `assert` handler: `"Assertion \`%s' failed.\n"` with `file:line: func:` prefix = glibc `__assert_fail` format.
glibc is **LGPL-2.1**. Everything above is re-expression (different names, structures, and surrounding design), not verbatim code — but `exchange()` + the GNU message strings are the closest thing to expression-level borrowing found in the audit. This is your **sharpest attack surface** if a hostile lawyer maps it.

**5. Howard Hinnant's `days_from_civil` / `civil_from_days`, formula-verbatim** (`time.c`)
`era = (y >= 0 ? y : y − 399)/400; yoe = ...; doy = (153*(m + (m > 2 ? −3 : 9)) + 2)/5 + d − 1; doe = yoe*365 + yoe/4 − yoe/100 + doy; era*146097 + doe − 719468` — character-for-character Hinnant (as adopted by musl). Origin is MIT either way (Hinnant's date algorithms / musl). Mathematical formulas sit in weak-copyright territory, but the "own code" header claim is again optimistic.

**6. wyhash, undisclosed** (`string.c`)
`__ftl_mum` = wyhash's `wymix` (`a*b ^ mulhi(a,b)`); `__ftl_shash3` constants `0xa0761d6478bd642f, 0xe7037ed1a0b428db, 0x8ebc6af09c88c6e3, 0x589965cc75374cc3` are wyhash's default secret, and `__ftl_hash_long` is wyhash's loop. wyhash is public-domain/"Unlicense" — harmless license-wise, undeclared.

## What is *clean* — negatives that matter

- **`softfloat.c` / `softfloat_text.c`: no libgcc.** No `_FP_DECL`/`_FP_FRAC_*` lattice, no `FP_EX_*` sticky-flag protocol. Hand-rolled `struct __ftl_u128` with its own decode/encode/round core, base-2²⁹ long division — genuinely independent soft-float.
- **`regex.c`: not TRE, not GNU rx.** Russ Cox-style instruction set (`RX_SPLIT/RX_JMP/RX_SAVE`), Pike VM + lazy DFA + a backtracker for backrefs — a modern design musl/glibc don't have.
- **`printf.c`: not musl** (musl has no `%n$` positional support; this one *materializes* varargs into slots for it). Own architecture.
- **`malloc.c` core, `math_gamma.c` (own double-double Lanczos, constants match no fdlibm/musl table), `strstr` (Rabin–Karp with FNV-prime rolling hash, vs musl's Two-Way), `sha256.c` (textbook FIPS, control sample — clean).**
- **g++ side: there is nothing to find.** No `__cxa_throw`, no `__gxx_personality_v0`, no RTTI/EH runtime — FTLC uses its own "cap" exception model (`rt_cap_unwind`, `__ftl_cap_level`). No Itanium ABI code exists in the runtime, so libstdc++/libgcc EH copying is structurally impossible. This alone explains much of the binary-level dissimilarity with g++ output.

## Quantified answer

**Verbatim GCC code: ~0 lines. Verbatim musl code: ~0 lines.** Contact is *algorithmic and lexical*, concentrated in ~7 functions: UBSan strings (expression-level, Apache-2.0-w-exception), Ryu/fast_float tables (MIT, table-level), Hinnant civil-date formulas (MIT, formula-level), TYPE_3 rand (algorithm-level), getopt `exchange` + GNU messages (structure + strings, LGPL-2.1-flavored), tcache safe-linking + messages (mechanism + strings, LGPL-2.1-flavored), libc++ SSO layout (ABI, Apache-2.0-w-exception), wyhash (constants, public domain).

## Weaknesses in the current licensing model this exposes

1. **The inventory claim is the vulnerability, not copyleft.** The LICENSE presents a closed list ("code taken from the projects below"). This audit found at least **five undeclared external sources**, all permissive. A hostile analysis doesn't need GPL — it just needs to show the project doesn't know what's in its own tree, then let FUD do the rest. Fix: extend the third-party list (Ryu, fast_float, wyhash, LLVM libc++ ABI, compiler-rt UBSan strings, Hinnant/musl date formulas, glibc-compatible getopt diagnostics) — every one of them is compatible with MIT *if attributed*.
2. **MIT relicensing of derivatives doesn't exist.** All the `__ftl_` renaming in the world doesn't convert an LGPL-derived `exchange()` into MIT. Today nothing rises to that level, but the getopt/malloc-message pair is the boundary case to keep documented as "clean-room reimplementation of GNU semantics."
3. **The LGPL you chose for fork additions is still doing no protective work** — nothing found is GPL, and the LGPL-boundary functions found are glibc's, which you're not claiming anyway. Conversely, if you went MIT tomorrow, the *actual* residual obligations are: keep Ryu/fast_float copyright notices, and stop implying the inventory is exhaustive.
4. **Net adversarial conclusion:** the codebase reads as an aggressively independent reimplementation that *deliberately* copies ABI and *semantics* (libc++ layout, GNU getopt messages, UBSan lexicon, safe-linking) for interop and diagnostics — a defensible engineering strategy, an incomplete legal inventory. The trial-risk scenario you feared (GPL contamination) is not supported by any evidence found; the real exposure is attribution hygiene on permissive code, which is cheap to fix.
