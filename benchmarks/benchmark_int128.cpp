// benchmark_int128.cpp
//
// Study: could mini-gmp-plus-plus get faster by using Boost.Int128
// (boost::int128::uint128 / int128, first shipped in Boost 1.93)?
//
// Every variant below implements the same algorithm; only the 128-bit
// arithmetic vehicle changes.  Sections:
//
//   A. Limb kernels (mpn_mul_1 / mpn_addmul_1 / mpn_submul_1 / 2x2 mpn_mul):
//        native   - unsigned __int128, verbatim the GCC/Clang code of mini-gmp.c
//        boost    - boost::int128::uint128
//        portable - the non-__GNUC__ branch of mini-gmp.c (what MSVC compiles
//                   today): umul_ppmm + compare-based carries.  On GCC/Clang
//                   umul_ppmm is a native 64x64->128 multiply, standing in
//                   for MSVC's _umul128.
//   B. 128/64 division:
//        B1. reciprocal of a normalized limb, floor((B^2-1)/d) - B:
//            mini-gmp's mpn_invert_limb vs hardware DIV (raw), Boost '/',
//            native __int128 '/'.
//        B2. n-limb by 1-limb division with quotient and remainder:
//            mini-gmp's invert + preinverted loop vs a DIV-per-limb loop
//            (raw, boost::int128::div, native __int128).
//   C. A "fits in 128 bits" fast path at the mpz level (what a 128-bit type
//      enables above the limb layer): signed det2 / orient2d and det3 with
//      small entries, current library calls vs native __int128 vs
//      boost::int128::int128.
//
// Build (from the repository root; Boost.Int128 is header-only):
//   cmake -Bbuild -DMINI_GMP_ENABLE_SIMD=OFF -DCMAKE_BUILD_TYPE=Release
//         -DMINI_GMP_PLUS_BOOST_INT128_INCLUDE_DIR=/path/to/int128/include
//   cmake --build build --target benchmark_int128
//   ./build/benchmark_int128 [--min-time-ms=N] [--reps=N]
//
// Each figure is the best of --reps runs (ns per call), so lower is better.

#include <boost/int128.hpp>

#include "mini-gmp.h"
#include "geometry_workloads.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#if defined(_MSC_VER)
#  include <intrin.h>
#endif

#if defined(_MSC_VER) && !defined(__clang__)
#  define BENCH_NOINLINE __declspec(noinline)
#  define BENCH_INLINE __forceinline
#else
#  define BENCH_NOINLINE __attribute__((noinline))
#  define BENCH_INLINE inline __attribute__((always_inline))
#endif

#if defined(__SIZEOF_INT128__) && !defined(_MSC_VER)
#  define BENCH_HAVE_NATIVE_INT128 1
#else
#  define BENCH_HAVE_NATIVE_INT128 0
#endif

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#  define BENCH_HAVE_HW_DIV 1
#elif defined(_M_X64) && defined(_MSC_VER) && !defined(__clang__) && _MSC_VER >= 1920
#  define BENCH_HAVE_HW_DIV 1
#else
#  define BENCH_HAVE_HW_DIV 0   // e.g. AArch64 has no 128/64 divide instruction
#endif

namespace {

using limb = std::uint64_t;
using bu128 = boost::int128::uint128;
using bi128 = boost::int128::int128;
#if BENCH_HAVE_NATIVE_INT128
using nu128 = unsigned __int128;
using ni128 = __int128;
#endif

// ---------------------------------------------------------------------------
// Harness
// ---------------------------------------------------------------------------

double g_min_ms = 200.0;
int g_reps = 5;
volatile limb g_sink = 0;

struct SplitMix64 {
    explicit SplitMix64(limb seed) : state(seed) {}
    limb next() {
        limb z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30U)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27U)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31U);
    }
    limb state;
};

// Runs body() (which performs ops_per_call operations) repeatedly and
// returns the best observed ns per operation.
template <class Body>
double measure(Body&& body, std::size_t ops_per_call) {
    using clk = std::chrono::steady_clock;
    std::size_t iters = 1;
    for (;;) {
        const auto t0 = clk::now();
        for (std::size_t i = 0; i < iters; ++i) body();
        const double ms = std::chrono::duration<double, std::milli>(clk::now() - t0).count();
        if (ms >= g_min_ms / 4.0 || iters > (std::size_t(1) << 30)) break;
        iters *= 2;
    }
    double best = std::numeric_limits<double>::infinity();
    for (int r = 0; r < g_reps; ++r) {
        const auto t0 = clk::now();
        for (std::size_t i = 0; i < iters; ++i) body();
        const double ns = std::chrono::duration<double, std::nano>(clk::now() - t0).count();
        best = std::min(best, ns / double(iters * ops_per_call));
    }
    return best;
}

int g_failures = 0;
void check(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "MISMATCH: %s\n", what);
        ++g_failures;
    }
}

void print_header(const char* title, const std::vector<std::string>& cols) {
    std::printf("\n%s\n", title);
    std::printf("%-26s", "case");
    for (const auto& c : cols) std::printf("%14s", c.c_str());
    std::printf("\n");
}

void print_row(const std::string& name, const std::vector<double>& values) {
    std::printf("%-26s", name.c_str());
    for (double v : values) {
        if (v < 0) std::printf("%14s", "n/a");
        else std::printf("%14.2f", v);
    }
    std::printf("\n");
}

// ---------------------------------------------------------------------------
// 64x64 -> 128 helper for the portable (MSVC-shaped) kernels
// ---------------------------------------------------------------------------

BENCH_INLINE limb umul_ppmm(limb u, limb v, limb* hi) {
#if BENCH_HAVE_NATIVE_INT128
    const nu128 p = (nu128)u * v;
    *hi = (limb)(p >> 64);
    return (limb)p;
#elif defined(_M_X64)
    return _umul128(u, v, hi);
#elif defined(_M_ARM64)
    *hi = __umulh(u, v);
    return u * v;
#else
#  error "no 64x64->128 multiply available"
#endif
}

// ---------------------------------------------------------------------------
// A. Limb kernels
// ---------------------------------------------------------------------------

#if BENCH_HAVE_NATIVE_INT128
// Verbatim shape of the __GNUC__ branches of mini-gmp.c.
BENCH_INLINE limb mul_1_native_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        nu128 product = (nu128)(*up++) * vl + cl;
        *rp++ = (limb)product;
        cl = (limb)(product >> 64);
    } while (--n != 0);
    return cl;
}
BENCH_INLINE limb addmul_1_native_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        nu128 product = (nu128)(*up++) * vl + *rp + cl;
        *rp++ = (limb)product;
        cl = (limb)(product >> 64);
    } while (--n != 0);
    return cl;
}
BENCH_INLINE limb submul_1_native_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        nu128 product = (nu128)(*up++) * vl + cl;
        limb rl = *rp;
        limb lpl = (limb)product;
        cl = (limb)(product >> 64);
        lpl = rl - lpl;
        cl += lpl > rl;
        *rp++ = lpl;
    } while (--n != 0);
    return cl;
}
BENCH_NOINLINE limb mul_1_native(limb* rp, const limb* up, long n, limb vl) { return mul_1_native_i(rp, up, n, vl); }
BENCH_NOINLINE limb addmul_1_native(limb* rp, const limb* up, long n, limb vl) { return addmul_1_native_i(rp, up, n, vl); }
BENCH_NOINLINE limb submul_1_native(limb* rp, const limb* up, long n, limb vl) { return submul_1_native_i(rp, up, n, vl); }

BENCH_NOINLINE limb mul_2x2_native(limb* rp, const limb* up, const limb* vp) {
    const nu128 p00 = (nu128)up[0] * vp[0];
    const nu128 p01 = (nu128)up[0] * vp[1];
    const nu128 p10 = (nu128)up[1] * vp[0];
    const nu128 p11 = (nu128)up[1] * vp[1];
    const nu128 sum1 = (p00 >> 64) + (limb)p01 + (limb)p10;
    const nu128 sum2 = (p01 >> 64) + (p10 >> 64) + (limb)p11 + (sum1 >> 64);
    rp[0] = (limb)p00;
    rp[1] = (limb)sum1;
    rp[2] = (limb)sum2;
    rp[3] = (limb)((p11 >> 64) + (sum2 >> 64));
    return rp[3];
}
#endif

// Same kernels written with boost::int128::uint128.
BENCH_INLINE limb mul_1_boost_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        const bu128 product = bu128(*up++) * vl + cl;
        *rp++ = product.low;
        cl = product.high;
    } while (--n != 0);
    return cl;
}
BENCH_INLINE limb addmul_1_boost_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        const bu128 product = bu128(*up++) * vl + *rp + cl;
        *rp++ = product.low;
        cl = product.high;
    } while (--n != 0);
    return cl;
}
BENCH_INLINE limb submul_1_boost_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        const bu128 product = bu128(*up++) * vl + cl;
        limb rl = *rp;
        limb lpl = product.low;
        cl = product.high;
        lpl = rl - lpl;
        cl += lpl > rl;
        *rp++ = lpl;
    } while (--n != 0);
    return cl;
}
BENCH_NOINLINE limb mul_1_boost(limb* rp, const limb* up, long n, limb vl) { return mul_1_boost_i(rp, up, n, vl); }
BENCH_NOINLINE limb addmul_1_boost(limb* rp, const limb* up, long n, limb vl) { return addmul_1_boost_i(rp, up, n, vl); }
BENCH_NOINLINE limb submul_1_boost(limb* rp, const limb* up, long n, limb vl) { return submul_1_boost_i(rp, up, n, vl); }

BENCH_NOINLINE limb mul_2x2_boost(limb* rp, const limb* up, const limb* vp) {
    const bu128 p00 = bu128(up[0]) * vp[0];
    const bu128 p01 = bu128(up[0]) * vp[1];
    const bu128 p10 = bu128(up[1]) * vp[0];
    const bu128 p11 = bu128(up[1]) * vp[1];
    const bu128 sum1 = bu128(p00.high) + p01.low + p10.low;
    const bu128 sum2 = bu128(p01.high) + p10.high + p11.low + sum1.high;
    rp[0] = p00.low;
    rp[1] = sum1.low;
    rp[2] = sum2.low;
    rp[3] = p11.high + sum2.high;
    return rp[3];
}

// The non-__GNUC__ branches of mini-gmp.c (compiled by MSVC today).
BENCH_INLINE limb mul_1_portable_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        limb hpl, lpl, ul = *up++;
        lpl = umul_ppmm(ul, vl, &hpl);
        lpl += cl;
        cl = (lpl < cl) + hpl;
        *rp++ = lpl;
    } while (--n != 0);
    return cl;
}
BENCH_INLINE limb addmul_1_portable_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        limb hpl, lpl, rl, ul = *up++;
        lpl = umul_ppmm(ul, vl, &hpl);
        lpl += cl;
        cl = (lpl < cl) + hpl;
        rl = *rp;
        lpl = rl + lpl;
        cl += lpl < rl;
        *rp++ = lpl;
    } while (--n != 0);
    return cl;
}
BENCH_INLINE limb submul_1_portable_i(limb* rp, const limb* up, long n, limb vl) {
    limb cl = 0;
    do {
        limb hpl, lpl, rl, ul = *up++;
        lpl = umul_ppmm(ul, vl, &hpl);
        lpl += cl;
        cl = (lpl < cl) + hpl;
        rl = *rp;
        lpl = rl - lpl;
        cl += lpl > rl;
        *rp++ = lpl;
    } while (--n != 0);
    return cl;
}
BENCH_NOINLINE limb mul_1_portable(limb* rp, const limb* up, long n, limb vl) { return mul_1_portable_i(rp, up, n, vl); }
BENCH_NOINLINE limb addmul_1_portable(limb* rp, const limb* up, long n, limb vl) { return addmul_1_portable_i(rp, up, n, vl); }
BENCH_NOINLINE limb submul_1_portable(limb* rp, const limb* up, long n, limb vl) { return submul_1_portable_i(rp, up, n, vl); }

// mini-gmp.c's non-__GNUC__ mini_gmp_mpn_mul_2x2.
BENCH_NOINLINE limb mul_2x2_portable(limb* rp, const limb* up, const limb* vp) {
    rp[2] = mul_1_portable_i(rp, up, 2, vp[0]);
    rp[3] = addmul_1_portable_i(rp + 1, up, 2, vp[1]);
    return rp[3];
}

typedef limb (*kernel_1_fn)(limb*, const limb*, long, limb);
typedef limb (*kernel_2x2_fn)(limb*, const limb*, const limb*);

constexpr std::size_t kPool = 1024;
constexpr long kMaxLimbs = 16;

void section_a() {
    SplitMix64 rng(0xA11CEULL);
    std::vector<limb> u(kPool * kMaxLimbs), v(kPool), r(kPool * (kMaxLimbs + 1));
    for (auto& x : u) x = rng.next();
    for (auto& x : v) x = rng.next();
    for (auto& x : r) x = rng.next();

    struct Kind { const char* name; kernel_1_fn native, boost, portable; };
    const Kind kinds[] = {
#if BENCH_HAVE_NATIVE_INT128
        {"mul_1", mul_1_native, mul_1_boost, mul_1_portable},
        {"addmul_1", addmul_1_native, addmul_1_boost, addmul_1_portable},
        {"submul_1", submul_1_native, submul_1_boost, submul_1_portable},
#else
        {"mul_1", nullptr, mul_1_boost, mul_1_portable},
        {"addmul_1", nullptr, addmul_1_boost, addmul_1_portable},
        {"submul_1", nullptr, submul_1_boost, submul_1_portable},
#endif
    };

    print_header("A. limb kernels, ns per call (lower is better)",
                 {"native", "boost", "portable"});

    for (const Kind& k : kinds) {
        // Cross-check: all variants produce identical limbs and carries.
        for (long n : {1L, 3L, 16L}) {
            std::vector<limb> r1(r.begin(), r.begin() + kMaxLimbs), r2 = r1, r3 = r1;
            const limb c2 = k.boost(r2.data(), u.data(), n, v[0]);
            const limb c3 = k.portable(r3.data(), u.data(), n, v[0]);
            check(c2 == c3 && r2 == r3, k.name);
#if BENCH_HAVE_NATIVE_INT128
            const limb c1 = k.native(r1.data(), u.data(), n, v[0]);
            check(c1 == c2 && r1 == r2, k.name);
#endif
        }
        for (long n : {1L, 2L, 3L, 4L, 8L, 16L}) {
            std::vector<double> row;
            for (kernel_1_fn f : {k.native, k.boost, k.portable}) {
                if (!f) { row.push_back(-1); continue; }
                row.push_back(measure([&] {
                    limb acc = 0;
                    for (std::size_t i = 0; i < kPool; ++i)
                        acc += f(&r[i * (kMaxLimbs + 1)], &u[i * kMaxLimbs], n, v[i]);
                    g_sink = g_sink + acc;
                }, kPool));
            }
            print_row(std::string(k.name) + " n=" + std::to_string(n), row);
        }
    }

    {
        limb a[4], b[4], c[4];
        b[0] = c[0] = 0;
        mul_2x2_boost(b, &u[0], &u[2]);
        mul_2x2_portable(c, &u[0], &u[2]);
        check(std::memcmp(b, c, sizeof b) == 0, "mul_2x2");
#if BENCH_HAVE_NATIVE_INT128
        mul_2x2_native(a, &u[0], &u[2]);
        check(std::memcmp(a, b, sizeof a) == 0, "mul_2x2");
#else
        (void)a;
#endif
        std::vector<double> row;
#if BENCH_HAVE_NATIVE_INT128
        const kernel_2x2_fn fns[] = {mul_2x2_native, mul_2x2_boost, mul_2x2_portable};
#else
        const kernel_2x2_fn fns[] = {nullptr, mul_2x2_boost, mul_2x2_portable};
#endif
        for (kernel_2x2_fn f : fns) {
            if (!f) { row.push_back(-1); continue; }
            row.push_back(measure([&] {
                limb acc = 0;
                for (std::size_t i = 0; i < kPool; ++i)
                    acc += f(&r[i * (kMaxLimbs + 1)], &u[i * kMaxLimbs], &u[i * kMaxLimbs + 2]);
                g_sink = g_sink + acc;
            }, kPool));
        }
        print_row("mul 2x2", row);
    }
}

// ---------------------------------------------------------------------------
// B. Division
// ---------------------------------------------------------------------------

#if BENCH_HAVE_HW_DIV
BENCH_INLINE limb udiv_2by1_hw(limb u1, limb u0, limb d, limb* r) {
#  if defined(_MSC_VER) && !defined(__clang__)
    return _udiv128(u1, u0, d, r);
#  else
    limb q;
    __asm__("divq %[d]" : "=a"(q), "=d"(*r) : [d] "r"(d), "a"(u0), "d"(u1) : "cc");
    return q;
#  endif
}
#endif

// mini-gmp.c's gmp_udiv_qrnnd_preinv.
BENCH_INLINE limb udiv_qrnnd_preinv(limb* r, limb nh, limb nl, limb d, limb di) {
    limb qh, ql, rr, mask;
    ql = umul_ppmm(nh, di, &qh);
    {
        const limb sl = ql + nl;
        qh = qh + (nh + 1) + (sl < ql);
        ql = sl;
    }
    rr = nl - qh * d;
    mask = limb(0) - (limb)(rr > ql);
    qh += mask;
    rr += mask & d;
    if (rr >= d) {
        rr -= d;
        qh++;
    }
    *r = rr;
    return qh;
}

BENCH_INLINE int clz64(limb x) {
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long idx;
    _BitScanReverse64(&idx, x);
    return 63 - (int)idx;
#else
    return __builtin_clzll(x);
#endif
}

// --- B1: reciprocal of a normalized limb ---------------------------------
// mini-gmp: mpn_invert_limb(d) == mpn_invert_3by2(d, 0), an exported
// out-of-line library function; every other variant is noinline too, so each
// costs one call.
BENCH_NOINLINE limb inv_boost(limb d) { return (bu128(~d, ~limb(0)) / d).low; }
#if BENCH_HAVE_NATIVE_INT128
BENCH_NOINLINE limb inv_native(limb d) { return (limb)((((nu128)~d) << 64 | ~limb(0)) / d); }
#endif
#if BENCH_HAVE_HW_DIV
BENCH_NOINLINE limb inv_hw(limb d) { limb r; return udiv_2by1_hw(~d, ~limb(0), d, &r); }
#endif
limb inv_minigmp(limb d) { return mpn_invert_3by2(d, 0); }

// --- B2: n-limb by 1-limb division, quotient + remainder -----------------
// Faithful copy of mini-gmp.c's mpn_div_qr_1_invert + mpn_div_qr_1_preinv
// (qp != NULL path): normalize, compute the reciprocal, shift the dividend,
// then one preinverted 2/1 step per limb.
BENCH_NOINLINE limb divrem_1_minigmp(limb* qp, const limb* np, long nn, limb d) {
    const int shift = clz64(d);
    const limb d1 = d << shift;
    const limb di = mpn_invert_3by2(d1, 0);
    limb r;
    if (shift > 0) {
        const int tnc = 64 - shift;
        r = np[nn - 1] >> tnc;
        for (long i = nn - 1; i > 0; --i) qp[i] = (np[i] << shift) | (np[i - 1] >> tnc);
        qp[0] = np[0] << shift;
        for (long i = nn - 1; i >= 0; --i) qp[i] = udiv_qrnnd_preinv(&r, r, qp[i], d1, di);
        return r >> shift;
    }
    r = 0;
    for (long i = nn - 1; i >= 0; --i) qp[i] = udiv_qrnnd_preinv(&r, r, np[i], d1, di);
    return r;
}

BENCH_NOINLINE limb divrem_1_boost(limb* qp, const limb* np, long nn, limb d) {
    const bu128 dd(d);
    limb r = 0;
    for (long i = nn - 1; i >= 0; --i) {
        const auto qr = boost::int128::div(bu128(r, np[i]), dd);
        qp[i] = qr.quot.low;
        r = qr.rem.low;
    }
    return r;
}

#if BENCH_HAVE_NATIVE_INT128
BENCH_NOINLINE limb divrem_1_native(limb* qp, const limb* np, long nn, limb d) {
    limb r = 0;
    for (long i = nn - 1; i >= 0; --i) {
        const nu128 n = ((nu128)r << 64) | np[i];
        qp[i] = (limb)(n / d);
        r = (limb)(n % d);
    }
    return r;
}
#endif

#if BENCH_HAVE_HW_DIV
BENCH_NOINLINE limb divrem_1_hw(limb* qp, const limb* np, long nn, limb d) {
    limb r = 0;
    for (long i = nn - 1; i >= 0; --i) qp[i] = udiv_2by1_hw(r, np[i], d, &r);
    return r;
}
#endif

void section_b() {
    SplitMix64 rng(0xB0B0ULL);
    std::vector<limb> dn(kPool), du(kPool);
    for (auto& x : dn) x = rng.next() | (limb(1) << 63);              // normalized
    for (auto& x : du) x = (rng.next() >> (rng.next() % 62)) | 1U;    // 2..64-bit

    typedef limb (*inv_fn)(limb);
    inv_fn inv_fns[4] = {inv_minigmp, nullptr, nullptr, inv_boost};
#if BENCH_HAVE_HW_DIV
    inv_fns[1] = inv_hw;
#endif
#if BENCH_HAVE_NATIVE_INT128
    inv_fns[2] = inv_native;
#endif
    for (std::size_t i = 0; i < 64; ++i)
        for (inv_fn f : inv_fns)
            if (f) check(f(dn[i]) == inv_minigmp(dn[i]), "reciprocal");

    const std::vector<std::string> cols = {"mini-gmp", "hw DIV", "native /", "boost /"};
    print_header("B1. reciprocal floor((B^2-1)/d)-B of a normalized limb, ns per call", cols);
    {
        std::vector<double> thr, lat;
        for (inv_fn f : inv_fns) {
            if (!f) { thr.push_back(-1); lat.push_back(-1); continue; }
            thr.push_back(measure([&] {
                limb acc = 0;
                for (std::size_t i = 0; i < kPool; ++i) acc += f(dn[i]);
                g_sink = g_sink + acc;
            }, kPool));
            lat.push_back(measure([&] {
                limb x = dn[0];
                for (std::size_t i = 0; i < kPool; ++i) x = f((x ^ dn[i]) | (limb(1) << 63));
                g_sink = g_sink + x;
            }, kPool));
        }
        print_row("throughput", thr);
        print_row("latency (dependent chain)", lat);
    }

    typedef limb (*div_fn)(limb*, const limb*, long, limb);
    div_fn div_fns[4] = {divrem_1_minigmp, nullptr, nullptr, divrem_1_boost};
#if BENCH_HAVE_HW_DIV
    div_fns[1] = divrem_1_hw;
#endif
#if BENCH_HAVE_NATIVE_INT128
    div_fns[2] = divrem_1_native;
#endif

    std::vector<limb> np(kPool * kMaxLimbs), qp(kPool * kMaxLimbs);
    for (auto& x : np) x = rng.next();

    for (const std::vector<limb>* divs : {&dn, &du}) {
        for (std::size_t i = 0; i < 64; ++i) {
            limb q0[kMaxLimbs], q1[kMaxLimbs];
            const limb r0 = divrem_1_minigmp(q0, &np[i * kMaxLimbs], 5, (*divs)[i]);
            for (div_fn f : div_fns) {
                if (!f) continue;
                const limb r1 = f(q1, &np[i * kMaxLimbs], 5, (*divs)[i]);
                check(r0 == r1 && std::memcmp(q0, q1, 5 * sizeof(limb)) == 0, "divrem_1");
            }
        }
        print_header(divs == &dn
                         ? "B2. n-limb / 1-limb (quotient+remainder), normalized divisor, ns per call"
                         : "B2. n-limb / 1-limb (quotient+remainder), random 2..64-bit divisor, ns per call",
                     cols);
        for (long n : {1L, 2L, 3L, 4L, 8L, 16L}) {
            std::vector<double> row;
            for (div_fn f : div_fns) {
                if (!f) { row.push_back(-1); continue; }
                row.push_back(measure([&] {
                    limb acc = 0;
                    for (std::size_t i = 0; i < kPool; ++i)
                        acc += f(&qp[i * kMaxLimbs], &np[i * kMaxLimbs], n, (*divs)[i]);
                    g_sink = g_sink + acc;
                }, kPool));
            }
            print_row("n=" + std::to_string(n), row);
        }
    }
}

// ---------------------------------------------------------------------------
// C. "Fits in 128 bits" fast path above the limb layer
// ---------------------------------------------------------------------------

// Operand is a single limb below 2^63 (or zero), so it fits in an int64.
BENCH_INLINE bool small63(mpz_srcptr x) {
    return x->_mp_size == 0 || ((x->_mp_size == 1 || x->_mp_size == -1) && (x->_mp_d[0] >> 63) == 0);
}
BENCH_INLINE std::int64_t get_small(mpz_srcptr x) {
    if (x->_mp_size == 0) return 0;
    const std::int64_t m = (std::int64_t)x->_mp_d[0];
    return x->_mp_size < 0 ? -m : m;
}

BENCH_INLINE void store_u128(mpz_ptr r, bool negative, limb lo, limb hi) {
    mp_limb_t* rp = mpz_limbs_write(r, 2);
    rp[0] = lo;
    rp[1] = hi;
    const mp_size_t n = hi ? 2 : (lo ? 1 : 0);
    mpz_limbs_finish(r, negative ? -n : n);
}

// det2 = a*d - b*c, all four in [-(2^63-1), 2^63-1]  =>  |det2| < 2^127.
BENCH_NOINLINE void det2_library(mpz_ptr r, mpz_srcptr a, mpz_srcptr b, mpz_srcptr c, mpz_srcptr d) {
    mpz_mul_sub_mul(r, a, d, b, c);
}

BENCH_NOINLINE void det2_boost(mpz_ptr r, mpz_srcptr a, mpz_srcptr b, mpz_srcptr c, mpz_srcptr d) {
    if (small63(a) && small63(b) && small63(c) && small63(d)) {
        const bi128 v = bi128(get_small(a)) * get_small(d) - bi128(get_small(b)) * get_small(c);
        const bool neg = v < 0;
        const bu128 m = neg ? bu128(-v) : bu128(v);
        store_u128(r, neg, m.low, m.high);
        return;
    }
    mpz_mul_sub_mul(r, a, d, b, c);
}

#if BENCH_HAVE_NATIVE_INT128
BENCH_NOINLINE void det2_native(mpz_ptr r, mpz_srcptr a, mpz_srcptr b, mpz_srcptr c, mpz_srcptr d) {
    if (small63(a) && small63(b) && small63(c) && small63(d)) {
        const ni128 v = (ni128)get_small(a) * get_small(d) - (ni128)get_small(b) * get_small(c);
        const bool neg = v < 0;
        const nu128 m = neg ? -(nu128)v : (nu128)v;
        store_u128(r, neg, (limb)m, (limb)(m >> 64));
        return;
    }
    mpz_mul_sub_mul(r, a, d, b, c);
}
#endif

// orient2d-style predicate: only the sign of det2 is needed.
BENCH_NOINLINE int sign2_library(mpz_ptr scratch, mpz_srcptr a, mpz_srcptr b, mpz_srcptr c, mpz_srcptr d) {
    mpz_mul_sub_mul(scratch, a, d, b, c);
    return mpz_sgn(scratch);
}
BENCH_NOINLINE int sign2_boost(mpz_ptr scratch, mpz_srcptr a, mpz_srcptr b, mpz_srcptr c, mpz_srcptr d) {
    if (small63(a) && small63(b) && small63(c) && small63(d)) {
        const bi128 v = bi128(get_small(a)) * get_small(d) - bi128(get_small(b)) * get_small(c);
        return (v > 0) - (v < 0);
    }
    return sign2_library(scratch, a, b, c, d);
}
#if BENCH_HAVE_NATIVE_INT128
BENCH_NOINLINE int sign2_native(mpz_ptr scratch, mpz_srcptr a, mpz_srcptr b, mpz_srcptr c, mpz_srcptr d) {
    if (small63(a) && small63(b) && small63(c) && small63(d)) {
        const ni128 v = (ni128)get_small(a) * get_small(d) - (ni128)get_small(b) * get_small(c);
        return (v > 0) - (v < 0);
    }
    return sign2_library(scratch, a, b, c, d);
}
#endif

// det3 with |entries| < 2^40: minors < 2^81, terms < 2^121, |det3| < 2^123.
BENCH_INLINE bool small40(mpz_srcptr x) {
    return x->_mp_size == 0 || ((x->_mp_size == 1 || x->_mp_size == -1) && (x->_mp_d[0] >> 40) == 0);
}

using mini_gmp_plus_geometry::Matrix3;

template <class I>
BENCH_INLINE I det3_int(const Matrix3& m) {
    const I a = I(get_small(m[0].get_mpz())), b = I(get_small(m[1].get_mpz())), c = I(get_small(m[2].get_mpz()));
    const std::int64_t d = get_small(m[3].get_mpz()), e = get_small(m[4].get_mpz()), f = get_small(m[5].get_mpz());
    const std::int64_t g = get_small(m[6].get_mpz()), h = get_small(m[7].get_mpz()), i = get_small(m[8].get_mpz());
    // 2x2 minors fit in int64*int64 -> 81 bits.
    const I m0 = I(e) * i - I(f) * h;
    const I m1 = I(d) * i - I(f) * g;
    const I m2 = I(d) * h - I(e) * g;
    return a * m0 - b * m1 + c * m2;
}

BENCH_NOINLINE void det3_library(MiniMPZ& out, const Matrix3& m) {
    out = mini_gmp_plus_geometry::determinant3(m);
}
template <class I, class U, class Split>
BENCH_INLINE void det3_fast(MiniMPZ& out, const Matrix3& m, Split split) {
    bool ok = true;
    for (const MiniMPZ& x : m) ok &= small40(x.get_mpz());
    if (!ok) {
        out = mini_gmp_plus_geometry::determinant3(m);
        return;
    }
    const I v = det3_int<I>(m);
    const bool neg = v < 0;
    const U mag = neg ? U(-v) : U(v);
    limb lo, hi;
    split(mag, lo, hi);
    store_u128(out.get_mpz(), neg, lo, hi);
}
BENCH_NOINLINE void det3_boost(MiniMPZ& out, const Matrix3& m) {
    det3_fast<bi128, bu128>(out, m, [](const bu128& x, limb& lo, limb& hi) { lo = x.low; hi = x.high; });
}
#if BENCH_HAVE_NATIVE_INT128
BENCH_NOINLINE void det3_native(MiniMPZ& out, const Matrix3& m) {
    det3_fast<ni128, nu128>(out, m, [](const nu128& x, limb& lo, limb& hi) { lo = (limb)x; hi = (limb)(x >> 64); });
}
#endif

MiniMPZ random_signed(SplitMix64& rng, unsigned bits) {
    const limb mag = rng.next() >> (64 - bits);
    mpz_t t;
    mpz_init_set_ui(t, 0);
    mp_limb_t* p = mpz_limbs_write(t, 1);
    p[0] = mag;
    mpz_limbs_finish(t, (rng.next() & 1) ? -(mp_size_t)(mag != 0) : (mp_size_t)(mag != 0));
    MiniMPZ out;
    mpz_set(out.get_mpz(), t);
    mpz_clear(t);
    return out;
}

void section_c() {
    SplitMix64 rng(0xC0DEULL);
    constexpr std::size_t n = kPool;

    for (unsigned bits : {31U, 62U}) {
        std::vector<MiniMPZ> a, b, c, d;
        for (std::size_t i = 0; i < n; ++i) {
            a.push_back(random_signed(rng, bits));
            b.push_back(random_signed(rng, bits));
            c.push_back(random_signed(rng, bits));
            d.push_back(random_signed(rng, bits));
        }
        MiniMPZ r0, r1;
        for (std::size_t i = 0; i < n; ++i) {
            det2_library(r0.get_mpz(), a[i].get_mpz(), b[i].get_mpz(), c[i].get_mpz(), d[i].get_mpz());
            det2_boost(r1.get_mpz(), a[i].get_mpz(), b[i].get_mpz(), c[i].get_mpz(), d[i].get_mpz());
            check(mpz_cmp(r0.get_mpz(), r1.get_mpz()) == 0, "det2 boost");
#if BENCH_HAVE_NATIVE_INT128
            det2_native(r1.get_mpz(), a[i].get_mpz(), b[i].get_mpz(), c[i].get_mpz(), d[i].get_mpz());
            check(mpz_cmp(r0.get_mpz(), r1.get_mpz()) == 0, "det2 native");
#endif
        }

        typedef void (*det2_fn)(mpz_ptr, mpz_srcptr, mpz_srcptr, mpz_srcptr, mpz_srcptr);
        typedef int (*sign2_fn)(mpz_ptr, mpz_srcptr, mpz_srcptr, mpz_srcptr, mpz_srcptr);
#if BENCH_HAVE_NATIVE_INT128
        const det2_fn dfns[] = {det2_library, det2_native, det2_boost};
        const sign2_fn sfns[] = {sign2_library, sign2_native, sign2_boost};
#else
        const det2_fn dfns[] = {det2_library, nullptr, det2_boost};
        const sign2_fn sfns[] = {sign2_library, nullptr, sign2_boost};
#endif
        const std::string tag = std::to_string(bits) + "-bit entries";
        print_header(("C. det2 = a*d - b*c, " + tag + ", ns per call").c_str(),
                     {"library", "native i128", "boost int128"});
        std::vector<double> row;
        for (det2_fn f : dfns) {
            if (!f) { row.push_back(-1); continue; }
            row.push_back(measure([&] {
                for (std::size_t i = 0; i < n; ++i)
                    f(r1.get_mpz(), a[i].get_mpz(), b[i].get_mpz(), c[i].get_mpz(), d[i].get_mpz());
                g_sink = g_sink + (limb)mpz_sgn(r1.get_mpz());
            }, n));
        }
        print_row("det2 -> mpz", row);
        row.clear();
        for (sign2_fn f : sfns) {
            if (!f) { row.push_back(-1); continue; }
            row.push_back(measure([&] {
                int acc = 0;
                for (std::size_t i = 0; i < n; ++i)
                    acc += f(r1.get_mpz(), a[i].get_mpz(), b[i].get_mpz(), c[i].get_mpz(), d[i].get_mpz());
                g_sink = g_sink + (limb)acc;
            }, n));
        }
        print_row("sign(det2) (orient2d)", row);
    }

    {
        std::vector<Matrix3> mats(n);
        for (auto& m : mats)
            for (auto& x : m) x = random_signed(rng, 40);
        MiniMPZ r0, r1;
        for (const auto& m : mats) {
            det3_library(r0, m);
            det3_boost(r1, m);
            check(mpz_cmp(r0.get_mpz(), r1.get_mpz()) == 0, "det3 boost");
#if BENCH_HAVE_NATIVE_INT128
            det3_native(r1, m);
            check(mpz_cmp(r0.get_mpz(), r1.get_mpz()) == 0, "det3 native");
#endif
        }
        typedef void (*det3_fn)(MiniMPZ&, const Matrix3&);
#if BENCH_HAVE_NATIVE_INT128
        const det3_fn fns[] = {det3_library, det3_native, det3_boost};
#else
        const det3_fn fns[] = {det3_library, nullptr, det3_boost};
#endif
        print_header("C. det3 (cofactor expansion), 40-bit entries, ns per call",
                     {"library", "native i128", "boost int128"});
        std::vector<double> row;
        for (det3_fn f : fns) {
            if (!f) { row.push_back(-1); continue; }
            row.push_back(measure([&] {
                for (const auto& m : mats) f(r1, m);
                g_sink = g_sink + (limb)mpz_sgn(r1.get_mpz());
            }, n));
        }
        print_row("det3 -> mpz", row);
    }
}

}  // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg.rfind("--min-time-ms=", 0) == 0) g_min_ms = std::atof(arg.c_str() + 14);
        else if (arg.rfind("--reps=", 0) == 0) g_reps = std::max(1, std::atoi(arg.c_str() + 7));
        else {
            std::printf("usage: %s [--min-time-ms=N] [--reps=N]\n", argv[0]);
            return 2;
        }
    }
#if defined(__clang__)
    const char* compiler = "Clang " __clang_version__;
#elif defined(__GNUC__)
    const char* compiler = "GCC " __VERSION__;
#elif defined(_MSC_VER)
    const char* compiler = "MSVC";
#else
    const char* compiler = "unknown compiler";
#endif
    std::printf("benchmark_int128 (%s): native __int128 %s, hardware 128/64 DIV %s\n", compiler,
                BENCH_HAVE_NATIVE_INT128 ? "yes" : "no", BENCH_HAVE_HW_DIV ? "yes" : "no");
    section_a();
    section_b();
    section_c();
    if (g_failures) {
        std::printf("\n%d cross-check failure(s)\n", g_failures);
        return 1;
    }
    std::printf("\nall variants cross-checked equal\n");
    return 0;
}
