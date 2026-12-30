// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant

#pragma once
inline constexpr char freestanding_prelude[] = R"FTL(
// SPDX-License-Identifier: LGPL-3.0-or-later
// Copyright (c) 2026 karurochari
// Copyright (c) 2026 lazy-eggplant
//
// Minimal C/C++ freestanding declarations. Kept in sync with src/rt/runtime/core.c
// but without pulling in the hosted runtime or OS/stdio/POSIX APIs.
typedef unsigned long size_t;
typedef long ptrdiff_t;
typedef long          intptr_t;       typedef unsigned long  uintptr_t;
typedef signed char   int8_t;         typedef short          int16_t;
typedef int           int32_t;        typedef long           int64_t;
typedef unsigned char uint8_t;        typedef unsigned short uint16_t;
typedef unsigned int  uint32_t;       typedef unsigned long  uint64_t;
typedef signed char   int_least8_t;   typedef short          int_least16_t;
typedef int           int_least32_t;  typedef long           int_least64_t;
typedef unsigned char uint_least8_t;  typedef unsigned short uint_least16_t;
typedef unsigned int  uint_least32_t; typedef unsigned long  uint_least64_t;
typedef signed char   int_fast8_t;    typedef long           int_fast16_t;
typedef long          int_fast32_t;   typedef long           int_fast64_t;
typedef unsigned char uint_fast8_t;   typedef unsigned long  uint_fast16_t;
typedef unsigned long uint_fast32_t;  typedef unsigned long  uint_fast64_t;
typedef long          intmax_t;       typedef unsigned long  uintmax_t;
typedef signed char   __int8_t;       typedef short          __int16_t;
typedef int           __int32_t;      typedef long           __int64_t;
typedef unsigned char __uint8_t;      typedef unsigned short __uint16_t;
typedef unsigned int  __uint32_t;     typedef unsigned long  __uint64_t;
typedef char* va_list;
typedef char* __builtin_va_list;
struct __ftl_i128 { _Alignas(16) unsigned long lo; long hi; };
struct __ftl_u128 { _Alignas(16) unsigned long lo; unsigned long hi; };
struct __ftl_ld { _Alignas(16) unsigned long m; unsigned long se; };
struct __ftl_f128 { _Alignas(16) unsigned long lo; unsigned long hi; };
struct __ftl_f16 { unsigned short v; };
struct __ftl_bf16 { unsigned short v; };
typedef __WCHAR_TYPE__ wchar_t;
typedef unsigned int wint_t;
typedef unsigned char char8_t;
typedef unsigned short char16_t;
typedef unsigned int char32_t;
#ifndef __cplusplus
typedef __typeof__(nullptr) nullptr_t;
#if defined(__APPLE__)
typedef long double max_align_t;
#else
typedef struct { long long __ll; _Alignas(16) long double __ld; } max_align_t;
#endif
typedef _Atomic _Bool         atomic_bool;         typedef _Atomic char               atomic_char;
typedef _Atomic signed char   atomic_schar;        typedef _Atomic unsigned char      atomic_uchar;
typedef _Atomic short         atomic_short;        typedef _Atomic unsigned short     atomic_ushort;
typedef _Atomic unsigned char atomic_char8_t;      typedef _Atomic unsigned short     atomic_char16_t;
typedef _Atomic unsigned int  atomic_char32_t;     typedef _Atomic __WCHAR_TYPE__     atomic_wchar_t;
typedef _Atomic int           atomic_int;          typedef _Atomic unsigned int       atomic_uint;
typedef _Atomic long          atomic_long;         typedef _Atomic unsigned long      atomic_ulong;
typedef _Atomic long long     atomic_llong;        typedef _Atomic unsigned long long atomic_ullong;
typedef _Atomic long          atomic_intptr_t;     typedef _Atomic unsigned long      atomic_uintptr_t;
typedef _Atomic unsigned long atomic_size_t;       typedef _Atomic long               atomic_ptrdiff_t;
typedef _Atomic long          atomic_intmax_t;     typedef _Atomic unsigned long      atomic_uintmax_t;
typedef _Atomic long          atomic_int_fast32_t; typedef _Atomic _Bool              atomic_flag;
typedef int memory_order;
#endif
#ifndef NULL
#ifdef __cplusplus
#define NULL nullptr
#else
#define NULL ((void*)0)
#endif
#endif
#ifndef offsetof
#define offsetof(type, member) __builtin_offsetof(type, member)
#endif
int __builtin_clzll(unsigned long x) {
    int n = 0;
    if (!x) return 64;
    while (!(x & (1UL << 63))) { x <<= 1; n++; }
    return n;
}
int __builtin_ctzll(unsigned long x) {
    int n = 0;
    if (!x) return 64;
    while (!(x & 1UL)) { x >>= 1; n++; }
    return n;
}
int __builtin_popcountll(unsigned long x) {
    int n = 0;
    while (x) { n += (int)(x & 1UL); x >>= 1; }
    return n;
}
int __builtin_clzl(unsigned long x) { return __builtin_clzll(x); }
int __builtin_clz(unsigned int x) { return __builtin_clzll((unsigned long)x) - 32; }
int __builtin_ctzl(unsigned long x) { return __builtin_ctzll(x); }
int __builtin_ctz(unsigned int x) { return __builtin_ctzll((unsigned long)x); }
int __builtin_popcountl(unsigned long x) { return __builtin_popcountll(x); }
int __builtin_popcount(unsigned int x) { return __builtin_popcountll((unsigned long)x); }
unsigned long __builtin_ftl_mulhi_u64(unsigned long a, unsigned long b) {
    unsigned long a0 = (unsigned int)a, a1 = a >> 32;
    unsigned long b0 = (unsigned int)b, b1 = b >> 32;
    unsigned long p0 = a0 * b0, p1 = a0 * b1, p2 = a1 * b0, p3 = a1 * b1;
    unsigned long mid = (p0 >> 32) + (unsigned int)p1 + (unsigned int)p2;
    return p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
}
unsigned long __ftl_divlu(unsigned long u1, unsigned long u0, unsigned long v, unsigned long* r) {
    const unsigned long b = 1UL << 32, lo = b - 1;
    int s = __builtin_clzll(v);
    v <<= s;
    unsigned long vn1 = v >> 32, vn0 = v & lo;
    unsigned long un32 = s ? (u1 << s) | (u0 >> (64 - s)) : u1, un10 = u0 << s;
    unsigned long un1 = un10 >> 32, un0 = un10 & lo;
    unsigned long q1 = un32 / vn1, rhat = un32 - q1 * vn1;
    while (q1 >= b || q1 * vn0 > b * rhat + un1) {
        q1--;
        rhat += vn1;
        if (rhat >= b) break;
    }
    unsigned long un21 = un32 * b + un1 - q1 * v;
    unsigned long q0 = un21 / vn1;
    rhat = un21 - q0 * vn1;
    while (q0 >= b || q0 * vn0 > b * rhat + un0) {
        q0--;
        rhat += vn1;
        if (rhat >= b) break;
    }
    *r = (un21 * b + un0 - q0 * v) >> s;
    return q1 * b + q0;
}
struct __ftl_u128 __ftl_u128_mk(unsigned long lo, unsigned long hi) {
    struct __ftl_u128 r;
    r.lo = lo;
    r.hi = hi;
    return r;
}
struct __ftl_u128 __ftl_u128_from(long v, int sgn) {
    return __ftl_u128_mk((unsigned long)v, -(unsigned long)((sgn != 0) & (v < 0)));
}
struct __ftl_u128 __ftl_u128_wrap(struct __ftl_u128 a, int bits, int sgn) {
    int sh = 128 - bits;
    unsigned long hi = a.hi << sh;
    return __ftl_u128_mk(a.lo, sgn ? (unsigned long)((long)hi >> sh) : hi >> sh);
}
struct __ftl_u128 __ftl_u128_add(struct __ftl_u128 a, struct __ftl_u128 b) {
    unsigned long lo = a.lo + b.lo;
    return __ftl_u128_mk(lo, a.hi + b.hi + (lo < a.lo));
}
struct __ftl_u128 __ftl_u128_sub(struct __ftl_u128 a, struct __ftl_u128 b) {
    return __ftl_u128_mk(a.lo - b.lo, a.hi - b.hi - (a.lo < b.lo));
}
struct __ftl_u128 __ftl_u128_mul(struct __ftl_u128 a, struct __ftl_u128 b) {
    unsigned long hi = __builtin_ftl_mulhi_u64(a.lo, b.lo) + a.lo * b.hi + a.hi * b.lo;
    return __ftl_u128_mk(a.lo * b.lo, hi);
}
struct __ftl_u128 __ftl_u128_and(struct __ftl_u128 a, struct __ftl_u128 b) { return __ftl_u128_mk(a.lo & b.lo, a.hi & b.hi); }
struct __ftl_u128 __ftl_u128_or(struct __ftl_u128 a, struct __ftl_u128 b) { return __ftl_u128_mk(a.lo | b.lo, a.hi | b.hi); }
struct __ftl_u128 __ftl_u128_xor(struct __ftl_u128 a, struct __ftl_u128 b) { return __ftl_u128_mk(a.lo ^ b.lo, a.hi ^ b.hi); }
struct __ftl_u128 __ftl_u128_not(struct __ftl_u128 a) { return __ftl_u128_mk(~a.lo, ~a.hi); }
struct __ftl_u128 __ftl_u128_neg(struct __ftl_u128 a) { return __ftl_u128_sub(__ftl_u128_mk(0, 0), a); }
struct __ftl_u128 __ftl_u128_shl(struct __ftl_u128 a, int s) {
    s &= 127;
    if (s == 0) return a;
    if (s >= 64) return __ftl_u128_mk(0, a.lo << (s - 64));
    return __ftl_u128_mk(a.lo << s, (a.hi << s) | (a.lo >> (64 - s)));
}
struct __ftl_u128 __ftl_u128_lshr(struct __ftl_u128 a, int s) {
    s &= 127;
    if (s == 0) return a;
    if (s >= 64) return __ftl_u128_mk(a.hi >> (s - 64), 0);
    return __ftl_u128_mk((a.lo >> s) | (a.hi << (64 - s)), a.hi >> s);
}
struct __ftl_u128 __ftl_u128_ashr(struct __ftl_u128 a, int s) {
    s &= 127;
    if (s == 0) return a;
    long h = (long)a.hi;
    if (s >= 64) return __ftl_u128_mk((unsigned long)(h >> (s - 64)), (unsigned long)(h >> 63));
    return __ftl_u128_mk((a.lo >> s) | (a.hi << (64 - s)), (unsigned long)(h >> s));
}
int __ftl_u128_ucmp(struct __ftl_u128 a, struct __ftl_u128 b) {
    if (a.hi != b.hi) return a.hi < b.hi ? -1 : 1;
    if (a.lo != b.lo) return a.lo < b.lo ? -1 : 1;
    return 0;
}
int __ftl_u128_scmp(struct __ftl_u128 a, struct __ftl_u128 b) {
    if (a.hi != b.hi) return (long)a.hi < (long)b.hi ? -1 : 1;
    if (a.lo != b.lo) return a.lo < b.lo ? -1 : 1;
    return 0;
}
static struct __ftl_u128 __ftl_u128_divmod_to(struct __ftl_u128 a, struct __ftl_u128 b, struct __ftl_u128* rem) {
    if (a.hi == 0 && b.hi == 0) {
        *rem = __ftl_u128_mk(a.lo % b.lo, 0);
        return __ftl_u128_mk(a.lo / b.lo, 0);
    }
    if (b.hi == 0) {
        unsigned long qh = 0, u1 = a.hi, r;
        if (u1 >= b.lo) qh = u1 / b.lo, u1 %= b.lo;
        unsigned long ql = __ftl_divlu(u1, a.lo, b.lo, &r);
        *rem = __ftl_u128_mk(r, 0);
        return __ftl_u128_mk(ql, qh);
    }
    int n = __builtin_clzll(b.hi);
    unsigned long r1, q = __ftl_divlu(a.hi >> 1, a.lo >> 1 | a.hi << 63, __ftl_u128_shl(b, n).hi, &r1) >> (63 - n);
    if (q) q--;
    struct __ftl_u128 r = __ftl_u128_sub(a, __ftl_u128_mul(__ftl_u128_mk(q, 0), b));
    if (__ftl_u128_ucmp(r, b) >= 0) q++, r = __ftl_u128_sub(r, b);
    *rem = r;
    return __ftl_u128_mk(q, 0);
}
struct __ftl_u128 __ftl_u128_udiv(struct __ftl_u128 a, struct __ftl_u128 b) {
    struct __ftl_u128 r;
    return __ftl_u128_divmod_to(a, b, &r);
}
struct __ftl_u128 __ftl_u128_urem(struct __ftl_u128 a, struct __ftl_u128 b) {
    struct __ftl_u128 r;
    __ftl_u128_divmod_to(a, b, &r);
    return r;
}
struct __ftl_u128 __ftl_u128_sdiv(struct __ftl_u128 a, struct __ftl_u128 b) {
    int na = (long)a.hi < 0, nb = (long)b.hi < 0;
    struct __ftl_u128 r;
    struct __ftl_u128 q = __ftl_u128_divmod_to(na ? __ftl_u128_neg(a) : a, nb ? __ftl_u128_neg(b) : b, &r);
    return na != nb ? __ftl_u128_neg(q) : q;
}
struct __ftl_u128 __ftl_u128_srem(struct __ftl_u128 a, struct __ftl_u128 b) {
    int na = (long)a.hi < 0, nb = (long)b.hi < 0;
    struct __ftl_u128 r;
    __ftl_u128_divmod_to(na ? __ftl_u128_neg(a) : a, nb ? __ftl_u128_neg(b) : b, &r);
    return na ? __ftl_u128_neg(r) : r;
}
static long __ftl_u128_top(struct __ftl_u128 a, int sgn, int* scale) {
    int neg = sgn && (long)a.hi < 0;
    if (neg) a = __ftl_u128_neg(a);
    unsigned long top = a.lo;
    *scale = 0;
    if (a.hi) {
        int n = __builtin_clzll(a.hi);
        top = n ? a.hi << n | a.lo >> (64 - n) : a.hi;
        top |= (n ? a.lo << n : a.lo) != 0;
        *scale = 64 - n;
    }
    if (top >> 63) top = top >> 1 | (top & 1), ++*scale;
    return neg ? -(long)top : (long)top;
}
double __ftl_u128_to_f64(struct __ftl_u128 a, int sgn) {
    int k;
    double d = (double)__ftl_u128_top(a, sgn, &k);
    union { unsigned long u; double d; } p = {(unsigned long)(1023 + k) << 52};
    return d * p.d;
}
float __ftl_u128_to_f32(struct __ftl_u128 a, int sgn) {
    int k;
    float f = (float)__ftl_u128_top(a, sgn, &k);
    union { unsigned u; float f; } p = {(unsigned)(127 + k) << 23};
    return f * p.f;
}
static unsigned long __ftl_u64_from_f64(double d) {
    if (d < 0.0) return 0;
    if (d >= 18446744073709551616.0) return ~0UL;
    if (d >= 9223372036854775808.0) return (unsigned long)(long)(d - 9223372036854775808.0) + 9223372036854775808UL;
    return (unsigned long)(long)d;
}
struct __ftl_u128 __ftl_u128_from_f64(double d, int sgn) {
    if (d < 0) return __ftl_u128_neg(__ftl_u128_from_f64(-d, 0));
    double h = d / 18446744073709551616.0;
    unsigned long hi = __ftl_u64_from_f64(h);
    double rem = d - (double)hi * 18446744073709551616.0;
    if (rem < 0) rem = 0;
    (void)sgn;
    return __ftl_u128_mk(__ftl_u64_from_f64(rem), hi);
}
size_t strlen(const char* s) {
    const char* p = s;
    while (*p) p++;
    return (size_t)(p - s);
}
void* memcpy(void* d, const void* s, size_t n) {
    unsigned char* dp = (unsigned char*)d;
    const unsigned char* sp = (const unsigned char*)s;
    for (size_t i = 0; i < n; i++) dp[i] = sp[i];
    return d;
}
void* memmove(void* d, const void* s, size_t n) {
    unsigned char* dp = (unsigned char*)d;
    const unsigned char* sp = (const unsigned char*)s;
    if (dp < sp) for (size_t i = 0; i < n; i++) dp[i] = sp[i];
    else for (size_t i = n; i > 0; i--) dp[i - 1] = sp[i - 1];
    return d;
}
void* memset(void* d, int c, size_t n) {
    unsigned char* p = (unsigned char*)d;
    for (size_t i = 0; i < n; i++) p[i] = (unsigned char)c;
    return d;
}
int memcmp(const void* a, const void* b, size_t n) {
    const unsigned char* x = (const unsigned char*)a;
    const unsigned char* y = (const unsigned char*)b;
    for (size_t i = 0; i < n; i++) if (x[i] != y[i]) return (int)x[i] - (int)y[i];
    return 0;
}
void* memchr(const void* s, int c, size_t n) {
    const unsigned char* p = (const unsigned char*)s;
    for (size_t i = 0; i < n; i++) if (p[i] == (unsigned char)c) return (void*)(p + i);
    return 0;
}
#ifdef __cplusplus
using nullptr_t = decltype(nullptr);
#if defined(__APPLE__)
using max_align_t = long double;
#else
struct max_align_t { long long __ll; alignas(16) long double __ld; };
#endif
namespace std {
using ::size_t;
using ::ptrdiff_t;
using ::nullptr_t;
using ::max_align_t;
using ::int8_t; using ::int16_t; using ::int32_t; using ::int64_t;
using ::uint8_t; using ::uint16_t; using ::uint32_t; using ::uint64_t;
using ::intptr_t; using ::uintptr_t; using ::intmax_t; using ::uintmax_t;
using ::int_least8_t; using ::int_least16_t; using ::int_least32_t; using ::int_least64_t;
using ::uint_least8_t; using ::uint_least16_t; using ::uint_least32_t; using ::uint_least64_t;
using ::int_fast8_t; using ::int_fast16_t; using ::int_fast32_t; using ::int_fast64_t;
using ::uint_fast8_t; using ::uint_fast16_t; using ::uint_fast32_t; using ::uint_fast64_t;
}
#endif
)FTL";
