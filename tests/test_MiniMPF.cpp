// Most checks in this file are assert()-based.  CI builds Release and
// RelWithDebInfo, which define NDEBUG and would compile them all away, so
// keep assert() active whatever the build type.  Must precede every include.
#undef NDEBUG

#include "../MiniMPF.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>

namespace {

bool almost_equal(double a, double b, double eps = 1e-12) {
    return std::fabs(a - b) <= eps;
}

void test_default_and_sign() {
    MiniMPF z;
    assert(z.IsZero());
    assert(!z.IsPositive());
    assert(!z.IsNegative());
    assert(z.Sign() == 0);

    MiniMPF p(MiniMPZ(7L), 0);
    assert(p.IsPositive());
    assert(!p.IsNegative());
    assert(p.Sign() == 1);

    MiniMPF n(MiniMPZ(-11L), 0);
    assert(!n.IsPositive());
    assert(n.IsNegative());
    assert(n.Sign() == -1);

    n.FlipSign();
    assert(n.IsPositive());

    std::cout << "Default/sign tests passed\n";
}

void test_construction_and_normalization() {
    MiniMPF x(MiniMPZ(8L), -1);
    assert(x.Mantisse() == MiniMPZ(1L));
    assert(x.Exponent() == 2);
    assert(almost_equal(x.Estimate(), 4.0));

    MiniMPF y(1.5);
    assert(!y.IsZero());
    assert(almost_equal(y.Estimate(), 1.5));

    MiniMPF n(-1.5);
    assert(n.IsNegative());
    assert(almost_equal(n.Estimate(), -1.5));

    std::cout << "Construction/normalization tests passed\n";
}

void test_copy_move_and_swap() {
    MiniMPF a(MiniMPZ(5L), 3);
    MiniMPF b(a);
    assert(a == b);

    MiniMPF c(std::move(b));
    assert(c == a);

    MiniMPF d(MiniMPZ(3L), 1);
    MiniMPF e(MiniMPZ(9L), -2);
    const double d_before = d.Estimate();
    const double e_before = e.Estimate();
    d.swap(e);
    assert(almost_equal(d.Estimate(), e_before));
    assert(almost_equal(e.Estimate(), d_before));

    std::cout << "Copy/move/swap tests passed\n";
}

void test_comparison() {
    MiniMPF a(MiniMPZ(10L), 0);
    MiniMPF b(MiniMPZ(3L), 0);
    MiniMPF c(MiniMPZ(10L), 0);

    assert(a.compare(b) > 0);
    assert(b.compare(a) < 0);
    assert(a.compare(c) == 0);

    assert(a > b);
    assert(b < a);
    assert(a >= c);
    assert(a <= c);
    assert(a == c);
    assert(a != b);

    std::cout << "Comparison tests passed\n";
}

void test_arithmetic_same_exponent() {
    MiniMPF a(MiniMPZ(7L), 0);
    MiniMPF b(MiniMPZ(5L), 0);

    MiniMPF s = a + b;
    MiniMPF d = a - b;
    MiniMPF m = a * b;

    assert(almost_equal(s.Estimate(), 12.0));
    assert(almost_equal(d.Estimate(), 2.0));
    assert(almost_equal(m.Estimate(), 35.0));

    MiniMPF c(MiniMPZ(9L), 0);
    c += MiniMPF(MiniMPZ(1L), 0);
    assert(almost_equal(c.Estimate(), 10.0));
    c -= MiniMPF(MiniMPZ(4L), 0);
    assert(almost_equal(c.Estimate(), 6.0));
    c *= MiniMPF(MiniMPZ(3L), 0);
    assert(almost_equal(c.Estimate(), 18.0));

    std::cout << "Arithmetic (same exponent) tests passed\n";
}

void test_unary_minus_and_fma() {
    MiniMPF a(MiniMPZ(4L), 0);
    MiniMPF b = -a;
    assert(b == MiniMPF(MiniMPZ(-4L), 0));

    MiniMPF x(MiniMPZ(3L), 0);
    MiniMPF y(MiniMPZ(6L), 0);
    MiniMPF z(MiniMPZ(-5L), 0);
    MiniMPF r = fma(x, y, z);
    assert(almost_equal(r.Estimate(), 13.0));

    std::cout << "Unary minus/FMA tests passed\n";
}

void test_conversion_bounds_size_log() {
    MiniMPF a(MiniMPZ(3L), 4);
    double v = 0.0;
    int e = 0;
    a.ConvertToDouble(v, e);
    assert(almost_equal(v, 3.0));
    assert(e == 4);
    assert(almost_equal(a.Estimate(), 48.0));

    const double lb = a.LowerBound();
    const double ub = a.UpperBound();
    const double est = a.Estimate();
    assert(lb <= est);
    assert(est <= ub);
    assert(a.size() > 0U);
    assert(almost_equal(a.GetLog2(), std::log2(48.0)));

    std::cout << "Conversion/bounds/size/log tests passed\n";
}

void test_exactness_beyond_double_precision() {
    const MiniMPZ two_pow_53 = MiniMPZ(2L).pow(53);
    const MiniMPZ two_pow_53_plus_one = two_pow_53 + MiniMPZ(1L);
    MiniMPF a(two_pow_53_plus_one, 0);
    MiniMPF b(two_pow_53, 0);

    assert(a > b);
    assert(a.compare(b) > 0);

    MiniMPF c(MiniMPZ(1L), 200);
    MiniMPF d(MiniMPZ(1L), 0);
    MiniMPF e = c + d;
    assert(e > c);
    assert(e.compare(c) > 0);

    MiniMPF x(MiniMPZ(1L), 100);
    MiniMPF y(MiniMPZ(1L), 100);
    MiniMPF z = x - y;
    assert(z.IsZero());

    std::cout << "Exactness-beyond-double tests passed\n";
}

void test_bounds_non_degenerate() {
    const MiniMPZ base = MiniMPZ(2L).pow(100);
    const MiniMPZ base_plus_one = base + MiniMPZ(1L);
    MiniMPF v(base_plus_one, 0);

    const double est = v.Estimate();
    const double lb = v.LowerBound();
    const double ub = v.UpperBound();

    assert(lb <= est);
    assert(est <= ub);
    assert(lb < ub);

    MiniMPF z;
    const double zlb = z.LowerBound();
    const double zub = z.UpperBound();
    assert(zlb < 0.0);
    assert(zub > 0.0);
    assert(zlb < zub);

    std::cout << "Bounds non-degenerate tests passed\n";
}

void test_hash_and_visu() {
    MiniMPF a(MiniMPZ(9L), -1);
    MiniMPF b(MiniMPZ(9L), -1);
    MiniMPF c(MiniMPZ(9L), 0);

    const std::size_t ha = a.hash();
    const std::size_t hb = b.hash();
    const std::size_t hc = c.hash();

    assert(ha == hb);
    assert(ha != hc);

    const std::string s = a.Visu();
    assert(!s.empty());
    assert(s.find("2^") != std::string::npos);

    std::hash<MiniMPF> hasher;
    assert(hasher(a) == ha);

    std::cout << "Hash/Visu tests passed\n";
}

void test_zero_stability() {
    MiniMPF z;
    MiniMPF a(MiniMPZ(17L), 0);

    assert(almost_equal((a + z).Estimate(), a.Estimate()));
    assert(almost_equal((a - z).Estimate(), a.Estimate()));
    assert((a * z).IsZero());

    MiniMPF t(MiniMPZ(5L), 0);
    t -= MiniMPF(MiniMPZ(5L), 0);
    assert(t.IsZero());
    assert(t.Exponent() == 0);

    std::cout << "Zero stability tests passed\n";
}

// ---------------------------------------------------------------------------
// dot_product_fused / dot_product_simd4
//
// Both helpers are exact, so they must equal the plain operator chain
// a[0]*b[0] + a[1]*b[1] + ... exactly (operator== aligns exponents and
// compares mantissas, no rounding).  These checks are counted rather than
// assert()-based, so a wrong result also fails Release (NDEBUG) builds.
// ---------------------------------------------------------------------------

int g_failures = 0;
int g_checks = 0;

// The reference: the left-to-right operator chain.
template <std::size_t N>
MiniMPF dot_operator_chain(const std::array<MiniMPF, N>& a, const std::array<MiniMPF, N>& b) {
    MiniMPF sum = a[0] * b[0];
    for (std::size_t i = 1; i < N; ++i) {
        sum = sum + a[i] * b[i];
    }
    return sum;
}

bool check_same(const MiniMPF& got, const MiniMPF& expected, const char* what, bool verbose) {
    ++g_checks;
    if (got == expected) {
        return true;
    }
    ++g_failures;
    if (verbose) {
        std::cout << "FAIL " << what << ": got " << got.Visu() << " (~" << got.Estimate()
                  << "), expected " << expected.Visu() << " (~" << expected.Estimate() << ")\n";
    }
    return false;
}

void check_double(double got, double expected, const char* what) {
    ++g_checks;
    if (got != expected) {
        ++g_failures;
        std::cout << "FAIL " << what << ": got " << got << ", expected " << expected << "\n";
    }
}

// dot_product_simd4 only exists for N == 4.
template <std::size_t N>
int check_simd4(const std::array<MiniMPF, N>&, const std::array<MiniMPF, N>&, const MiniMPF&,
                const char*, bool) {
    return 0;
}

int check_simd4(const std::array<MiniMPF, 4>& a, const std::array<MiniMPF, 4>& b,
                const MiniMPF& expected, const char* label, bool verbose) {
    if (check_same(dot_product_simd4(a, b), expected, label, verbose)) {
        return 0;
    }
    if (verbose) std::cout << "     (dot_product_simd4)\n";
    return 1;
}

// Checks dot_product_fused<N>, and dot_product_simd4 when N == 4, against
// the operator chain.  Returns the number of helpers that disagreed.
template <std::size_t N>
int check_dot_helpers(const std::array<MiniMPF, N>& a, const std::array<MiniMPF, N>& b,
                      const char* label, bool verbose) {
    const MiniMPF expected = dot_operator_chain(a, b);
    int failed = 0;
    if (!check_same(dot_product_fused(a, b), expected, label, verbose)) {
        if (verbose) std::cout << "     (dot_product_fused<" << N << ">)\n";
        ++failed;
    }
    return failed + check_simd4(a, b, expected, label, verbose);
}

// splitmix64: fixed algorithm and seed, so the sequence is identical on
// every platform and compiler (unlike std:: distributions).
std::uint64_t splitmix64(std::uint64_t& state) {
    std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// A full-precision double in [1, 2), with a random sign, scaled by 2^binade.
// Every value of one binade gets the same MiniMPF(double) exponent.
double random_double_in_binade(std::uint64_t& state, int binade) {
    const double significand = 1.0 + std::ldexp(static_cast<double>(splitmix64(state) >> 12), -52);
    const double sign = (splitmix64(state) & 1U) ? -1.0 : 1.0;
    return sign * std::ldexp(significand, binade);
}

// Uniform integer in [lo, hi].
int random_int(std::uint64_t& state, int lo, int hi) {
    return lo + static_cast<int>(splitmix64(state) % static_cast<std::uint64_t>(hi - lo + 1));
}

void test_dot_product_fused_reproducer() {
    // 2*1 + 1*1: the two products have different exponents, so the
    // accumulator must be realigned.
    const std::array<MiniMPF, 2> c{MiniMPF(2.0), MiniMPF(1.0)};
    const std::array<MiniMPF, 2> d{MiniMPF(1.0), MiniMPF(1.0)};
    const MiniMPF r = dot_product_fused(c, d);
    check_same(r, MiniMPF(3.0), "dot_product_fused({2,1},{1,1})", true);
    check_double(r.Estimate(), 3.0, "dot_product_fused({2,1},{1,1}).Estimate()");

    // Same thing with the larger exponent last.
    const std::array<MiniMPF, 2> e{MiniMPF(1.0), MiniMPF(2.0)};
    const MiniMPF s = dot_product_fused(e, d);
    check_same(s, MiniMPF(3.0), "dot_product_fused({1,2},{1,1})", true);

    std::cout << "dot_product_fused reproducer tests done\n";
}

void test_dot_product_simd4_reproducer() {
    // All values in [1, 2): equal exponents, so the 128-bit fast path runs.
    // 1 + 1.25 + 1.5 - 1.75 = 2.
    const std::array<MiniMPF, 4> a{MiniMPF(1.0), MiniMPF(1.25), MiniMPF(1.5), MiniMPF(-1.75)};
    const std::array<MiniMPF, 4> b{MiniMPF(1.0), MiniMPF(1.0), MiniMPF(1.0), MiniMPF(1.0)};
    const MiniMPF r = dot_product_simd4(a, b);
    check_same(r, MiniMPF(2.0), "dot_product_simd4({1,1.25,1.5,-1.75},{1,1,1,1})", true);
    check_double(r.Estimate(), 2.0, "dot_product_simd4({1,1.25,1.5,-1.75},{1,1,1,1}).Estimate()");

    // Two negative products (even count): 1.5 - 1.25 - 1.75 + 1 = -0.5.
    const std::array<MiniMPF, 4> c{MiniMPF(1.5), MiniMPF(1.25), MiniMPF(1.75), MiniMPF(1.0)};
    const std::array<MiniMPF, 4> d{MiniMPF(1.0), MiniMPF(-1.0), MiniMPF(-1.0), MiniMPF(1.0)};
    const MiniMPF s = dot_product_simd4(c, d);
    check_same(s, MiniMPF(-0.5), "dot_product_simd4({1.5,1.25,1.75,1},{1,-1,-1,1})", true);

    // Exact cancellation to zero.
    const std::array<MiniMPF, 4> e{MiniMPF(1.5), MiniMPF(1.25), MiniMPF(-1.5), MiniMPF(-1.25)};
    const MiniMPF z = dot_product_simd4(e, b);
    ++g_checks;
    if (!z.IsZero()) {
        ++g_failures;
        std::cout << "FAIL dot_product_simd4 cancellation: got " << z.Visu() << ", expected 0\n";
    }

    std::cout << "dot_product_simd4 reproducer tests done\n";
}

// Wide mantissas (built from MiniMPZ, not from doubles) with equal exponents:
// single-limb, so they reach the 128-bit fast path, but their products can
// be as wide as 128 bits.
void test_dot_product_simd4_wide_mantissas() {
    const MiniMPZ max64("18446744073709551615");     // 2^64 - 1 (odd)
    const MiniMPZ max63("9223372036854775807");      // 2^63 - 1 (odd)
    const MiniMPZ above63("9223372036854775809");    // 2^63 + 1 (odd)
    const MiniMPF m64(max64, 0);
    const MiniMPF m63(max63, 0);
    const MiniMPF p63(above63, 0);
    const MiniMPF one(MiniMPZ(1L), 0);

    int failed = 0;
    // Four products just under 2^128 each: the sum needs 130 bits.
    failed += check_dot_helpers(std::array<MiniMPF, 4>{m64, m64, m64, m64},
                                std::array<MiniMPF, 4>{m64, m64, m64, m64},
                                "4 x (2^64-1)^2", true);
    failed += check_dot_helpers(std::array<MiniMPF, 4>{m64, m64, m64, -m64},
                                std::array<MiniMPF, 4>{m64, m64, m64, m64},
                                "3 x (2^64-1)^2 - (2^64-1)^2", true);
    failed += check_dot_helpers(std::array<MiniMPF, 4>{m64, -m64, m64, -m64},
                                std::array<MiniMPF, 4>{m64, m64, m64, m64},
                                "(2^64-1)^2 alternating signs", true);
    // Products just below 2^126: four of them still fit in 128 bits.
    failed += check_dot_helpers(std::array<MiniMPF, 4>{m63, m63, m63, m63},
                                std::array<MiniMPF, 4>{m63, m63, m63, m63},
                                "4 x (2^63-1)^2", true);
    failed += check_dot_helpers(std::array<MiniMPF, 4>{m63, -m63, m63, m63},
                                std::array<MiniMPF, 4>{m63, m63, -m63, m63},
                                "(2^63-1)^2 mixed signs", true);
    // Products just above 2^126.
    failed += check_dot_helpers(std::array<MiniMPF, 4>{p63, p63, p63, p63},
                                std::array<MiniMPF, 4>{p63, p63, p63, p63},
                                "4 x (2^63+1)^2", true);
    // One wide product next to narrow ones.
    failed += check_dot_helpers(std::array<MiniMPF, 4>{m64, one, one, one},
                                std::array<MiniMPF, 4>{-m64, one, one, one},
                                "-(2^64-1)^2 + 3", true);

    std::cout << "dot_product_simd4 wide-mantissa tests: " << failed << " failure(s)\n";
}

// A zero MiniMPF whose limb array still holds the digits of an earlier value
// (_mp_size == 0, stale _mp_d[0]), placed where the 128-bit fast path runs.
void test_dot_product_simd4_zero_with_stale_limb() {
    MiniMPF zero(3.0);
    zero -= MiniMPF(3.0);  // mantissa size 0, exponent 0, old limb left in place

    // 1.0 has exponent -53, so 1.0*1.0 has exponent -106; 1.5*2^-53 has
    // exponent -106 too, so 0 * (1.5*2^-53) matches and the fast path runs.
    const MiniMPF small(std::ldexp(1.5, -53));
    const std::array<MiniMPF, 4> a{MiniMPF(1.0), MiniMPF(1.0), MiniMPF(1.0), zero};
    const std::array<MiniMPF, 4> b{MiniMPF(1.0), MiniMPF(1.0), MiniMPF(1.0), small};

    ++g_checks;
    if (!zero.IsZero() || a[3].Exponent() + b[3].Exponent() != a[0].Exponent() + b[0].Exponent()) {
        ++g_failures;
        std::cout << "FAIL zero/stale-limb setup no longer reaches the fast path\n";
    }
    const int failed = check_dot_helpers(a, b, "1+1+1+0 with stale zero limb", true);
    std::cout << "dot_product_simd4 zero-operand tests: " << failed << " failure(s)\n";
}

// Random doubles of mixed signs, each in its own binade: product exponents
// differ, so both helpers must realign (simd4 falls back to fused).
void test_dot_products_random_different_exponents() {
    const int kTrials = 2000;
    const int kMaxReported = 5;
    std::uint64_t state = 0x446F7450726F64ULL;  // fixed seed

    int failed = 0;
    for (int t = 0; t < kTrials; ++t) {
        // Alternate a narrow and a wide exponent range.
        const int span = (t % 2 == 0) ? 8 : 300;
        std::array<MiniMPF, 4> a;
        std::array<MiniMPF, 4> b;
        for (std::size_t i = 0; i < 4; ++i) {
            a[i] = MiniMPF(random_double_in_binade(state, random_int(state, -span, span)));
            b[i] = MiniMPF(random_double_in_binade(state, random_int(state, -span, span)));
        }
        failed += check_dot_helpers(a, b, "random, different exponents (N=4)", failed < kMaxReported);

        // Other lengths for the fused template.
        std::array<MiniMPF, 2> a2{a[0], a[1]};
        std::array<MiniMPF, 2> b2{b[0], b[1]};
        failed += check_dot_helpers(a2, b2, "random, different exponents (N=2)", failed < kMaxReported);
        std::array<MiniMPF, 3> a3{a[3], a[2], a[1]};
        std::array<MiniMPF, 3> b3{b[3], b[2], b[1]};
        failed += check_dot_helpers(a3, b3, "random, different exponents (N=3)", failed < kMaxReported);
    }
    std::cout << "Random dot products, different exponents: " << failed << " failure(s) in "
              << kTrials << " trials\n";
}

// Random doubles of mixed signs chosen so that every a[i]*b[i] has the same
// exponent: simd4 takes its 128-bit fast path.
void test_dot_products_random_equal_exponents() {
    const int kTrials = 2000;
    const int kMaxReported = 5;
    std::uint64_t state = 0x457175616C457870ULL;  // fixed seed

    int failed = 0;
    int bad_setup = 0;
    for (int t = 0; t < kTrials; ++t) {
        const int ka = random_int(state, -200, 200);
        const int kb = random_int(state, -200, 200);
        // Even trials: all a in one binade, all b in one binade.
        // Odd trials: a[i] in binade ka+i, b[i] in binade kb-i (same sums).
        const int step = (t % 2 == 0) ? 0 : 1;
        std::array<MiniMPF, 4> a;
        std::array<MiniMPF, 4> b;
        for (std::size_t i = 0; i < 4; ++i) {
            const int di = step * static_cast<int>(i);
            a[i] = MiniMPF(random_double_in_binade(state, ka + di));
            b[i] = MiniMPF(random_double_in_binade(state, kb - di));
        }
        const int ref = a[0].Exponent() + b[0].Exponent();
        for (std::size_t i = 1; i < 4; ++i) {
            if (a[i].Exponent() + b[i].Exponent() != ref) {
                ++bad_setup;
            }
        }
        failed += check_dot_helpers(a, b, "random, equal exponents", failed < kMaxReported);
    }
    ++g_checks;
    if (bad_setup != 0) {
        ++g_failures;
        std::cout << "FAIL equal-exponent generator produced " << bad_setup << " unequal sums\n";
    }
    std::cout << "Random dot products, equal exponents: " << failed << " failure(s) in "
              << kTrials << " trials\n";
}

// LowerBound() <= value <= UpperBound(), compared exactly (MiniMPF(double)
// is exact).  Estimate() truncates the mantissa toward zero, so for a
// negative value whose Estimate() is a power of two the value lies up to a
// whole gap BELOW it, and that gap is twice the one above: LowerBound()
// used to subtract the gap above, and the subtraction even rounded back to
// Estimate() itself (found by fuzz/fuzz_minimpf).
void check_encloses(const MiniMPF& v, const char* what) {
    const double lo = v.LowerBound();
    const double hi = v.UpperBound();
    const bool lo_ok = std::isinf(lo) ? lo < 0 : (!std::isnan(lo) && MiniMPF(lo) <= v);
    const bool hi_ok = std::isinf(hi) ? hi > 0 : (!std::isnan(hi) && MiniMPF(hi) >= v);
    ++g_checks;
    if (!lo_ok || !hi_ok) {
        ++g_failures;
        std::cout << "FAIL bounds of " << what << ": [" << std::hexfloat << lo << ", " << hi
                  << "] do not enclose " << v.Visu() << " (Estimate " << v.Estimate() << ")"
                  << std::defaultfloat << "\n";
    }
}

void test_bounds_enclose_value() {
    const MiniMPZ one(1L), two(2L), three(3L);
    const MiniMPZ p128 = two.pow(128), p54 = two.pow(54);
    const MiniMPZ just_above_p128 = p128 + two.pow(64) - two;  // truncates to 2^128
    const MiniMPZ just_above_p54 = p54 + three;                // truncates to 2^54

    const MiniMPF cases[] = {
        MiniMPF(-just_above_p128, 0), MiniMPF(just_above_p128, 0),
        MiniMPF(-just_above_p54, 0),  MiniMPF(just_above_p54, 0),
        MiniMPF(-just_above_p54, -1100), MiniMPF(just_above_p54, -1100),  // subnormal
        MiniMPF(-p128, 0), MiniMPF(p128, 0),
        MiniMPF(-three, -1076), MiniMPF(three, -1076),  // rounds to +-2^-1074
        MiniMPF(-one, -1080), MiniMPF(one, -1080),      // Estimate() underflows to 0
        MiniMPF(-1.0), MiniMPF(0.1), MiniMPF(-0.1), MiniMPF(),
        // Beyond the double range Estimate() is +-infinity; the bound on the
        // side of zero must still be below (above) the value: +-DBL_MAX.
        MiniMPF(one, 1100), MiniMPF(-one, 1100), MiniMPF(one, 1024), MiniMPF(-one, 1024),
        MiniMPF(two.pow(53) - one, 971), MiniMPF(one - two.pow(53), 971),  // +-DBL_MAX itself
    };
    for (const MiniMPF& v : cases) {
        check_encloses(v, v.Visu().c_str());
    }
    std::cout << "Bounds enclose the value: tests done\n";
}

// A value inside the double range whose mantissa is not: adding numbers
// far apart, 2^1000 + 2^-100 is (2^1100 + 1) * 2^-100.  Estimate() used to
// convert the whole mantissa first and returned infinity, and so did both
// bounds and GetLog2() (found while fuzzing MiniMPF).
void test_estimate_wide_mantissa() {
    const MiniMPZ one(1L);
    const MiniMPF big = MiniMPF(one, 1000) + MiniMPF(one, -100);
    const MiniMPF tiny = MiniMPF(one, -1040) + MiniMPF(one, -2140);  // subnormal
    const MiniMPF cases[] = {big, -big, tiny, -tiny};
    const double want[] = {std::ldexp(1.0, 1000), -std::ldexp(1.0, 1000),
                           std::ldexp(1.0, -1040), -std::ldexp(1.0, -1040)};
    const double want_log2[] = {1000.0, 1000.0, -1040.0, -1040.0};
    for (int i = 0; i < 4; ++i) {
        ++g_checks;
        if (cases[i].Estimate() != want[i] || !almost_equal(cases[i].GetLog2(), want_log2[i])) {
            ++g_failures;
            std::cout << "FAIL wide mantissa " << i << ": Estimate " << std::hexfloat
                      << cases[i].Estimate() << " (want " << want[i] << ")" << std::defaultfloat
                      << ", GetLog2 " << cases[i].GetLog2() << " (want " << want_log2[i] << ")\n";
        }
        check_encloses(cases[i], "wide mantissa");
    }
    std::cout << "Estimate of wide mantissas: tests done\n";
}

} // namespace

int main() {
    test_default_and_sign();
    test_construction_and_normalization();
    test_copy_move_and_swap();
    test_comparison();
    test_arithmetic_same_exponent();
    test_unary_minus_and_fma();
    test_conversion_bounds_size_log();
    test_exactness_beyond_double_precision();
    test_bounds_non_degenerate();
    test_hash_and_visu();
    test_zero_stability();
    test_dot_product_fused_reproducer();
    test_dot_product_simd4_reproducer();
    test_dot_product_simd4_wide_mantissas();
    test_dot_product_simd4_zero_with_stale_limb();
    test_dot_products_random_different_exponents();
    test_dot_products_random_equal_exponents();
    test_bounds_enclose_value();
    test_estimate_wide_mantissa();

    if (g_failures != 0) {
        std::cout << "\nMiniMPF tests FAILED: " << g_failures << " of " << g_checks
                  << " counted checks\n";
        return 1;
    }
    std::cout << "\nAll MiniMPF tests passed!\n";
    return 0;
}
