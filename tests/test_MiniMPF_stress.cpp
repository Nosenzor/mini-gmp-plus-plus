// The checks in this file are assert()-based.  CI builds Release and
// RelWithDebInfo, which define NDEBUG and would compile them all away, so
// keep assert() active whatever the build type.  Must precede every include.
#undef NDEBUG

#include "../MiniMPF.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>

namespace {

constexpr std::uint32_t kSeed = 0x5A17C3D1u;
constexpr int kIterations = 10000;
constexpr double kEps = 1e-9;

// std::mt19937's output is fixed by the C++ standard, but the
// std::uniform_*_distribution adaptors are not: libstdc++, libc++ and the
// MSVC STL turn the same engine output into different values.  These
// replacements map it the same way everywhere, so every platform tests the
// same inputs (modulo bias is negligible for these small ranges).
struct UniformLong {
    long lo;
    long hi;
    long operator()(std::mt19937& rng) const {
        const std::uint32_t span = static_cast<std::uint32_t>(hi - lo) + 1u;
        return lo + static_cast<long>(static_cast<std::uint32_t>(rng()) % span);
    }
};

struct UniformInt {
    int lo;
    int hi;
    int operator()(std::mt19937& rng) const {
        return static_cast<int>(UniformLong{lo, hi}(rng));
    }
};

struct UniformReal {
    double lo;
    double hi;
    double operator()(std::mt19937& rng) const {
        return lo + (hi - lo) * (static_cast<double>(static_cast<std::uint32_t>(rng())) / 4294967296.0);
    }
};

bool approx_equal(double a, double b, double eps = kEps) {
    return std::fabs(a - b) <= eps;
}

MiniMPF make_value(long mantissa, int exponent) {
    return MiniMPF(MiniMPZ(mantissa), exponent);
}

// Draws the mantissa, then the exponent.  Separate statements on purpose: the
// evaluation order of function arguments is unspecified (GCC and MSVC
// differ), so make_value(mant_dist(rng), exp_dist(rng)) would draw them in a
// compiler-dependent order.
MiniMPF random_value(std::mt19937& rng, const UniformLong& mant_dist, const UniformInt& exp_dist) {
    const long mantissa = mant_dist(rng);
    const int exponent = exp_dist(rng);
    return make_value(mantissa, exponent);
}

void stress_arithmetic_against_double() {
    std::mt19937 rng(kSeed);
    const UniformLong mant_dist{-100000L, 100000L};
    const UniformInt exp_dist{-16, 16};

    for (int i = 0; i < kIterations; ++i) {
        const long m1 = mant_dist(rng);
        const long m2 = mant_dist(rng);
        const int e1 = exp_dist(rng);
        const int e2 = exp_dist(rng);

        const MiniMPF a = make_value(m1, e1);
        const MiniMPF b = make_value(m2, e2);

        const double da = std::ldexp(static_cast<double>(m1), e1);
        const double db = std::ldexp(static_cast<double>(m2), e2);

        const MiniMPF sum = a + b;
        const MiniMPF diff = a - b;
        const MiniMPF prod = a * b;

        const double dsum = da + db;
        const double ddiff = da - db;
        const double dprod = da * db;

        assert(approx_equal(sum.Estimate(), dsum));
        assert(approx_equal(diff.Estimate(), ddiff));
        assert(approx_equal(prod.Estimate(), dprod));
    }

    std::cout << "Arithmetic stress tests passed\n";
}

void stress_compound_ops_against_double() {
    std::mt19937 rng(kSeed ^ 0xA5A5A5A5u);
    const UniformLong mant_dist{-50000L, 50000L};
    const UniformInt exp_dist{-12, 12};

    for (int i = 0; i < kIterations; ++i) {
        const MiniMPF x = random_value(rng, mant_dist, exp_dist);
        const MiniMPF y = random_value(rng, mant_dist, exp_dist);

        MiniMPF t_add = x;
        MiniMPF t_sub = x;
        MiniMPF t_mul = x;

        t_add += y;
        t_sub -= y;
        t_mul *= y;

        const double dx = x.Estimate();
        const double dy = y.Estimate();

        assert(approx_equal(t_add.Estimate(), dx + dy));
        assert(approx_equal(t_sub.Estimate(), dx - dy));
        assert(approx_equal(t_mul.Estimate(), dx * dy));
    }

    std::cout << "Compound-op stress tests passed\n";
}

void stress_ordering_consistency() {
    std::mt19937 rng(kSeed ^ 0x13579BDFu);
    const UniformLong mant_dist{-200000L, 200000L};
    const UniformInt exp_dist{-200, 200};

    for (int i = 0; i < kIterations; ++i) {
        const MiniMPF a = random_value(rng, mant_dist, exp_dist);
        const MiniMPF b = random_value(rng, mant_dist, exp_dist);

        assert((a == b) == (a.compare(b) == 0));
        assert((a < b) == (a.compare(b) < 0));
        assert((a > b) == (a.compare(b) > 0));
        assert((a <= b) == (a.compare(b) <= 0));
        assert((a >= b) == (a.compare(b) >= 0));

        if (a < b) {
            assert(!(b < a));
            assert(b > a);
        }
        if (a > b) {
            assert(!(b > a));
            assert(b < a);
        }
    }

    std::cout << "Ordering stress tests passed\n";
}

void stress_fma_and_bounds() {
    std::mt19937 rng(kSeed ^ 0x2468ACE0u);
    const UniformLong mant_dist{-30000L, 30000L};
    const UniformInt exp_dist{-8, 8};

    for (int i = 0; i < kIterations; ++i) {
        const MiniMPF a = random_value(rng, mant_dist, exp_dist);
        const MiniMPF b = random_value(rng, mant_dist, exp_dist);
        const MiniMPF c = random_value(rng, mant_dist, exp_dist);

        const MiniMPF r = fma(a, b, c);
        const double dr = a.Estimate() * b.Estimate() + c.Estimate();
        assert(approx_equal(r.Estimate(), dr));

        const double lb = r.LowerBound();
        const double est = r.Estimate();
        const double ub = r.UpperBound();
        assert(lb <= est);
        assert(est <= ub);
    }

    std::cout << "FMA/bounds stress tests passed\n";
}

void stress_negative_double_constructor() {
    std::mt19937 rng(kSeed ^ 0xC0FFEEu);
    const UniformReal mag_dist{1e-12, 1e6};

    for (int i = 0; i < 2000; ++i) {
        const double magnitude = mag_dist(rng);
        const double value = -magnitude;
        MiniMPF x(value);
        assert(x.IsNegative() || x.IsZero());
        assert(approx_equal(x.Estimate(), value, 1e-7));
    }

    std::cout << "Negative-double constructor stress tests passed\n";
}

void stress_large_exponent_gap_addition() {
    std::mt19937 rng(kSeed ^ 0xFACEB00Cu);
    const UniformLong mant_dist{-1000L, 1000L};
    const UniformInt exp_lo{-50, 50};
    const UniformInt gap_dist{150, 300};

    for (int i = 0; i < 3000; ++i) {
        const long m1 = mant_dist(rng);
        const long m2 = mant_dist(rng);
        const int e1 = exp_lo(rng);
        const int e2 = e1 + gap_dist(rng);

        MiniMPF a = make_value(m1, e1);
        MiniMPF b = make_value(m2, e2);

        MiniMPF sum_ab = a + b;
        MiniMPF sum_ba = b + a;
        assert(sum_ab == sum_ba);

        if (!a.IsZero()) {
            MiniMPF back = sum_ab - a;
            assert(back == b);
        }
        if (!b.IsZero()) {
            MiniMPF back = sum_ab - b;
            assert(back == a);
        }
    }

    std::cout << "Large-exponent-gap addition stress tests passed\n";
}

void stress_hash_consistency() {
    std::mt19937 rng(kSeed ^ 0xDEADBEEFu);
    const UniformLong mant_dist{-10000L, 10000L};
    const UniformInt exp_dist{-20, 20};

    std::hash<MiniMPF> hasher;
    for (int i = 0; i < kIterations; ++i) {
        const long m = mant_dist(rng);
        const int e = exp_dist(rng);
        const MiniMPF a = make_value(m, e);
        const MiniMPF b = make_value(m, e);
        assert(a == b);
        assert(a.hash() == b.hash());
        assert(hasher(a) == hasher(b));
    }

    std::cout << "Hash consistency stress tests passed\n";
}

} // namespace

int main() {
    stress_arithmetic_against_double();
    stress_compound_ops_against_double();
    stress_ordering_consistency();
    stress_fma_and_bounds();
    stress_negative_double_constructor();
    stress_large_exponent_gap_addition();
    stress_hash_consistency();

    std::cout << "\nAll MiniMPF stress tests passed!\n";
    return 0;
}
