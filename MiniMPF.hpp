// MiniMPF.hpp
#ifndef MINIMPF_HPP
#define MINIMPF_HPP

#include "mini-gmp-plus-plus-config.hpp"
#include "MiniMPZ.hpp"
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <string>
#include <ostream>


class MiniMPF {
private:
    MiniMPZ m_Mantisse;
    int m_Exponant{};

    // The mantissa truncated toward zero to at most 64 bits, as a double
    // (mpz_get_d truncates further, to 53 bits), and the exponent that goes
    // with it.  Converting a wider mantissa directly would overflow to
    // infinity even when the value is well inside the double range: adding
    // numbers far apart, 2^1000 + 2^-100 is (2^1100 + 1) * 2^-100.
    double truncated_mantissa(long& exponent) const {
        exponent = m_Exponant;
        const size_t bits = mpz_sizeinbase(m_Mantisse.get_mpz(), 2);
        if (MINI_GMP_PLUS_EXPECT(bits <= 64, 1)) {
            return m_Mantisse.to_double();
        }
        const mp_bitcnt_t shift = static_cast<mp_bitcnt_t>(bits - 64);
        mpz_t top;
        mpz_init(top);
        mpz_tdiv_q_2exp(top, m_Mantisse.get_mpz(), shift);
        const double result = mpz_get_d(top);
        mpz_clear(top);
        exponent += static_cast<long>(shift);
        return result;
    }

     // Normalize the floating point representation
     void normalize() {
         if (MINI_GMP_PLUS_EXPECT(m_Mantisse.sign() == 0, 0)) {
             m_Exponant = 0;
             return;
         }
         // Use mpz_scan1 to find trailing zeros and shift them out in one operation
         mp_bitcnt_t trailing_zeros = mpz_scan1(m_Mantisse.get_mpz(), 0);
         if (MINI_GMP_PLUS_EXPECT(trailing_zeros > 0, 1)) {
             mpz_tdiv_q_2exp(m_Mantisse.get_mpz(), m_Mantisse.get_mpz(), trailing_zeros);
             m_Exponant += static_cast<int>(trailing_zeros);
         }
     }

public:
    // Constructors
    MiniMPF() : m_Mantisse(0L), m_Exponant(0) {}

    explicit
    MiniMPF(double val) {
        if (val == 0.0) {
            m_Mantisse = MiniMPZ(0L);
            m_Exponant = 0;
        } else {
            const bool negative = (val < 0.0);
            double abs_val = negative ? -val : val;
            int exp = 0;

            // Use frexp to extract exponent - faster than loops
            // frexp gives abs_val in [0.5, 1.0) and exp such that abs_val * 2^exp = original
            abs_val = std::frexp(abs_val, &exp);
            // Scale to [1.0, 2.0)
            abs_val *= 2.0;
            exp--;

            // Convert to integer representation: abs_val is in [1.0, 2.0), so
            // abs_val * 2^53 is an integer in [2^53, 2^54) (exact: power-of-two scaling)
            // and value = mantissa * 2^(exp-53).
            // Built from that integral double via MiniMPZ(double) -> mpz_init_set_d, never
            // through `long`: long is 32 bits on LLP64 (Windows), where static_cast<long> of
            // this 54-bit value overflowed for every non-zero input.
            const double mantissa = abs_val * static_cast<double>(1LL << 53);
            m_Mantisse = MiniMPZ(negative ? -mantissa : mantissa);
            m_Exponant = exp - 53;
            // normalize() skipped: double constructor already produces normalized mantissa
        }
    }

    MiniMPF(const MiniMPZ& mantisse, int exponent = 0) : m_Mantisse(mantisse), m_Exponant(exponent) {
        normalize();
    }

    // Copy constructor
    MiniMPF(const MiniMPF& other) : m_Mantisse(other.m_Mantisse), m_Exponant(other.m_Exponant) {}

    // Move constructor
    MiniMPF(MiniMPF&& other) noexcept : m_Mantisse(std::move(other.m_Mantisse)), m_Exponant(other.m_Exponant) {
        other.m_Exponant = 0;
    }

    // Destructor - default is fine since MiniMPZ handles its own cleanup
    ~MiniMPF() = default;

    // Copy assignment
    MiniMPF& operator=(const MiniMPF& other) {
        if (this != &other) {
            m_Mantisse = other.m_Mantisse;
            m_Exponant = other.m_Exponant;
        }
        return *this;
    }

    // Move assignment
    MiniMPF& operator=(MiniMPF&& other) noexcept {
        if (this != &other) {
            m_Mantisse = std::move(other.m_Mantisse);
            m_Exponant = other.m_Exponant;
            other.m_Exponant = 0;
        }
        return *this;
    }

    // Swap method
    void swap(MiniMPF& other) noexcept {
        using std::swap;
        swap(m_Mantisse, other.m_Mantisse);
        swap(m_Exponant, other.m_Exponant);
    }

    // Sign methods
    bool IsPositive() const { return m_Mantisse.sign() > 0; }
    bool IsNegative() const { return m_Mantisse.sign() < 0; }
    bool IsZero() const { return m_Mantisse.sign() == 0; }
    int Sign() const { return m_Mantisse.sign(); }

    void FlipSign() { m_Mantisse = -m_Mantisse; }

    // Accessors
    const MiniMPZ& Mantisse() const { return m_Mantisse; }
    int Exponent() const { return m_Exponant; }

    // Comparison methods
    int compare(const MiniMPF& other) const {
        if (IsZero() && other.IsZero()) return 0;
        
        int s1 = Sign();
        int s2 = other.Sign();
        
        if (s1 != s2) {
            return (s1 > s2) ? 1 : -1;
        }
        
        if (s1 == 0) return 0;

        MiniMPZ lhs = m_Mantisse;
        MiniMPZ rhs = other.m_Mantisse;

        if (m_Exponant < other.m_Exponant) {
            const int shift = other.m_Exponant - m_Exponant;
            mpz_mul_2exp(rhs.get_mpz(), rhs.get_mpz(), static_cast<mp_bitcnt_t>(shift));
        } else if (m_Exponant > other.m_Exponant) {
            const int shift = m_Exponant - other.m_Exponant;
            mpz_mul_2exp(lhs.get_mpz(), lhs.get_mpz(), static_cast<mp_bitcnt_t>(shift));
        }

        if (lhs > rhs) return 1;
        if (lhs < rhs) return -1;
        return 0;
    }

    // Comparison operators
    bool operator==(const MiniMPF& other) const { return compare(other) == 0; }
    bool operator!=(const MiniMPF& other) const { return compare(other) != 0; }
    bool operator<(const MiniMPF& other) const { return compare(other) < 0; }
    bool operator<=(const MiniMPF& other) const { return compare(other) <= 0; }
    bool operator>(const MiniMPF& other) const { return compare(other) > 0; }
    bool operator>=(const MiniMPF& other) const { return compare(other) >= 0; }

    // Arithmetic operators - member functions
    MiniMPF& operator+=(const MiniMPF& other) {
        if (MINI_GMP_PLUS_EXPECT(IsZero(), 0)) {
            *this = other;
            return *this;
        }
        if (MINI_GMP_PLUS_EXPECT(other.IsZero(), 0)) {
            return *this;
        }

        if (MINI_GMP_PLUS_EXPECT(m_Exponant == other.m_Exponant, 1)) {
            mpz_add(m_Mantisse.get_mpz(), m_Mantisse.get_mpz(), other.m_Mantisse.get_mpz());
        } else if (MINI_GMP_PLUS_EXPECT(m_Exponant < other.m_Exponant, 0)) {
            // Scale other's mantissa up and add to this
            mpz_t temp;
            mpz_init(temp);
            const mp_bitcnt_t exp_diff = static_cast<mp_bitcnt_t>(other.m_Exponant - m_Exponant);
            mpz_mul_2exp(temp, other.m_Mantisse.get_mpz(), exp_diff);
            mpz_add(m_Mantisse.get_mpz(), m_Mantisse.get_mpz(), temp);
            mpz_clear(temp);
        } else {
            // Scale this's mantissa up
            mpz_t temp;
            mpz_init(temp);
            const mp_bitcnt_t exp_diff = static_cast<mp_bitcnt_t>(m_Exponant - other.m_Exponant);
            mpz_mul_2exp(temp, m_Mantisse.get_mpz(), exp_diff);
            mpz_add(m_Mantisse.get_mpz(), temp, other.m_Mantisse.get_mpz());
            mpz_clear(temp);
            m_Exponant = other.m_Exponant;
        }

        // Only normalize if result is even (has trailing zeros)
        if (MINI_GMP_PLUS_EXPECT(mpz_even_p(m_Mantisse.get_mpz()), 0)) {
            normalize();
        }
        return *this;
    }

    MiniMPF& operator-=(const MiniMPF& other) {
        if (MINI_GMP_PLUS_EXPECT(other.IsZero(), 0)) {
            return *this;
        }
        if (MINI_GMP_PLUS_EXPECT(IsZero(), 0)) {
            *this = -other;
            return *this;
        }

        if (MINI_GMP_PLUS_EXPECT(m_Exponant == other.m_Exponant, 1)) {
            mpz_sub(m_Mantisse.get_mpz(), m_Mantisse.get_mpz(), other.m_Mantisse.get_mpz());
        } else if (MINI_GMP_PLUS_EXPECT(m_Exponant < other.m_Exponant, 0)) {
            // Scale other's mantissa up and subtract from this
            mpz_t temp;
            mpz_init(temp);
            const mp_bitcnt_t exp_diff = static_cast<mp_bitcnt_t>(other.m_Exponant - m_Exponant);
            mpz_mul_2exp(temp, other.m_Mantisse.get_mpz(), exp_diff);
            mpz_sub(m_Mantisse.get_mpz(), m_Mantisse.get_mpz(), temp);
            mpz_clear(temp);
        } else {
            // Scale this's mantissa up
            mpz_t temp;
            mpz_init(temp);
            const mp_bitcnt_t exp_diff = static_cast<mp_bitcnt_t>(m_Exponant - other.m_Exponant);
            mpz_mul_2exp(temp, m_Mantisse.get_mpz(), exp_diff);
            mpz_sub(m_Mantisse.get_mpz(), temp, other.m_Mantisse.get_mpz());
            mpz_clear(temp);
            m_Exponant = other.m_Exponant;
        }

        // Only normalize if result is even (has trailing zeros)
        if (MINI_GMP_PLUS_EXPECT(mpz_even_p(m_Mantisse.get_mpz()), 0)) {
            normalize();
        }
        return *this;
    }

    MiniMPF& operator*=(const MiniMPF& other) {
        mpz_mul(m_Mantisse.get_mpz(), m_Mantisse.get_mpz(), other.m_Mantisse.get_mpz());
        m_Exponant += other.m_Exponant;
        // If mantissa is zero, clear exponent
        if (MINI_GMP_PLUS_EXPECT(m_Mantisse.sign() == 0, 0)) {
            m_Exponant = 0;
        }
        // Note: normalize not called because odd * odd = odd (no trailing zeros)
        // But this assumes both operands are normalized, which they should be
        return *this;
    }

    // Arithmetic operators - friend functions
    friend MiniMPF operator+(MiniMPF lhs, const MiniMPF& rhs) {
        lhs += rhs;
        return lhs;
    }

    friend MiniMPF operator-(MiniMPF lhs, const MiniMPF& rhs) {
        lhs -= rhs;
        return lhs;
    }

    friend MiniMPF operator*(MiniMPF lhs, const MiniMPF& rhs) {
        lhs *= rhs;
        return lhs;
    }

    friend MiniMPF operator-(const MiniMPF& val) {
        MiniMPF result(val);
        result.FlipSign();
        return result;
    }

    // FMA function (fused multiply-add): a * b + c
    friend MiniMPF fma(const MiniMPF& a, const MiniMPF& b, const MiniMPF& c) {
        MiniMPF result = a * b;
        result += c;
        return result;
    }

    // FUSED DOT PRODUCT: avoids intermediate MiniMPF allocations
    template<size_t N>
    friend MiniMPF dot_product_fused(const std::array<MiniMPF, N>& a, const std::array<MiniMPF, N>& b) {
        MiniMPF result;
        mpz_mul(result.m_Mantisse.get_mpz(), a[0].m_Mantisse.get_mpz(), b[0].m_Mantisse.get_mpz());
        result.m_Exponant = a[0].m_Exponant + b[0].m_Exponant;
        for (size_t i = 1; i < N; ++i) {
            mpz_t prod; mpz_init(prod);
            mpz_mul(prod, a[i].m_Mantisse.get_mpz(), b[i].m_Mantisse.get_mpz());
            const int prod_exp = a[i].m_Exponant + b[i].m_Exponant;
            // value = M * 2^E: to add, shift the mantissa with the LARGER
            // exponent left by the difference and keep the SMALLER exponent.
            const int exp_diff = result.m_Exponant - prod_exp;
            if (exp_diff > 0) {
                // result has the larger exponent: scale it up, take prod's exponent
                mpz_mul_2exp(result.m_Mantisse.get_mpz(), result.m_Mantisse.get_mpz(),
                             static_cast<mp_bitcnt_t>(exp_diff));
                result.m_Exponant = prod_exp;
            } else if (exp_diff < 0) {
                // prod has the larger exponent: scale it up, keep result's exponent
                mpz_mul_2exp(prod, prod, static_cast<mp_bitcnt_t>(-exp_diff));
            }
            mpz_add(result.m_Mantisse.get_mpz(), result.m_Mantisse.get_mpz(), prod);
            mpz_clear(prod);
        }
        result.normalize();
        return result;
    }

    // SIMD-INSPIRED DOT4 using 128-bit integers
    // For the common case where all values have single-limb mantissas (from doubles),
    // equal product exponents and products below 2^126, we can use 128-bit integer
    // arithmetic for speed.
    // Falls back to fused version if conditions are not met or __uint128_t is unavailable.
    friend MiniMPF dot_product_simd4(const std::array<MiniMPF, 4>& a, const std::array<MiniMPF, 4>& b) {
        // Check if all exponents are equal
        int ref_exp = a[0].m_Exponant + b[0].m_Exponant;
        for (size_t i = 1; i < 4; ++i) {
            if (a[i].m_Exponant + b[i].m_Exponant != ref_exp) {
                return dot_product_fused(a, b);
            }
        }
        
        // Check if all mantissas are single-limb
        for (size_t i = 0; i < 4; ++i) {
            const mpz_t& ma = a[i].m_Mantisse.get_mpz();
            const mpz_t& mb = b[i].m_Mantisse.get_mpz();
            if (ma->_mp_size < -1 || ma->_mp_size > 1 || mb->_mp_size < -1 || mb->_mp_size > 1) {
                return dot_product_fused(a, b);
            }
        }

#if MINI_GMP_PLUS_HAS_UINT128
        // Fast path: all single-limb, same exponent.
        // Products may have either sign, so positive and negative products are
        // accumulated separately as unsigned 128-bit magnitudes and subtracted
        // at the end.  Each product must be < 2^126 so that four of them cannot
        // overflow 128 bits: mantissas built from doubles (at most 54 bits, so
        // products of at most 108 bits) always qualify; wider single-limb
        // mantissas (up to 64 bits) may not, and then fall back to the fused
        // version, which is exact for any size.
        typedef MINI_GMP_PLUS_UINT128_T uint128;
        uint128 pos_sum = 0;
        uint128 neg_sum = 0;

        for (size_t i = 0; i < 4; ++i) {
            const mpz_t& ma = a[i].m_Mantisse.get_mpz();
            const mpz_t& mb = b[i].m_Mantisse.get_mpz();

            // A zero mantissa has _mp_size == 0 and its limb is meaningless
            // (it can still hold an earlier value): the product is zero.
            if (ma->_mp_size == 0 || mb->_mp_size == 0) {
                continue;
            }

            const uint128 product = static_cast<uint128>(ma->_mp_d[0]) * static_cast<uint128>(mb->_mp_d[0]);
            if (product >> 126) {
                return dot_product_fused(a, b);
            }
            if ((ma->_mp_size < 0) != (mb->_mp_size < 0)) {
                neg_sum += product;
            } else {
                pos_sum += product;
            }
        }

        const bool result_negative = (neg_sum > pos_sum);
        const uint128 abs_sum = result_negative ? neg_sum - pos_sum : pos_sum - neg_sum;

        // Convert 128-bit result to MiniMPF (default-constructed: zero)
        MiniMPF result;
        if (abs_sum != 0) {
            // mpz_limbs_write makes room for two limbs whatever the mpz's
            // storage (stack buffer or heap); mpz_limbs_finish drops a zero
            // high limb and applies the sign.
            mpz_t& m = result.m_Mantisse.get_mpz();
            mp_ptr limbs = mpz_limbs_write(m, 2);
            limbs[0] = static_cast<mp_limb_t>(abs_sum);
            limbs[1] = static_cast<mp_limb_t>(abs_sum >> 64);
            mpz_limbs_finish(m, result_negative ? -2 : 2);
            result.m_Exponant = ref_exp;

            // Normalize to remove trailing zeros
            result.normalize();
        }

        return result;
#else
        // __uint128_t not available, fall back to fused implementation
        return dot_product_fused(a, b);
#endif
    }

    // Utility methods
    std::string Visu() const {
        if (IsZero()) return "0";
        std::string mant_str = m_Mantisse.to_string();
        if (mant_str.empty()) mant_str = "0";
        return mant_str + " * 2^" + std::to_string(m_Exponant);
    }

    void ConvertToDouble(double& value, int& exponent) const {
        value = m_Mantisse.to_double();
        exponent = m_Exponant;
    }

    // The value truncated toward zero to a double (subnormal results are
    // rounded to nearest by ldexp); +-infinity when it overflows.
    double Estimate() const {
        long exponent = 0;
        const double mantissa = truncated_mantissa(exponent);
        // Beyond +-2^20 ldexp overflows or underflows anyway: clamp so the
        // exponent fits in an int.
        const long limit = 1L << 20;
        if (exponent > limit) exponent = limit;
        if (exponent < -limit) exponent = -limit;
        return std::ldexp(mantissa, static_cast<int>(exponent));
    }

    // Bounds on the exact value.  Estimate() truncates the mantissa toward
    // zero, and ldexp is exact except for subnormal results, where it rounds
    // to nearest; either way the value is strictly less than one double away
    // from Estimate(), so the neighbouring doubles enclose it.  (Moving by
    // the gap ABOVE Estimate() was not enough for a negative value: below a
    // power of two the gap is half as wide, and the subtraction could even
    // round back to Estimate() itself.)
    double LowerBound() const {
        const double val = Estimate();
        if (!std::isfinite(val)) {
            return val;
        }
        return std::nextafter(val, -std::numeric_limits<double>::infinity());
    }

    double UpperBound() const {
        const double val = Estimate();
        if (!std::isfinite(val)) {
            return val;
        }
        return std::nextafter(val, std::numeric_limits<double>::infinity());
    }

    size_t size() const {
        // Approximate memory size: base size + mantissa string length as proxy
        return sizeof(*this) + m_Mantisse.to_string().size();
    }

    double GetLog2() const {
        if (IsZero()) return -std::numeric_limits<double>::infinity();
        // log2(|mantisse|) + exponent
        long exponent = 0;
        const double log_mant = std::log2(std::abs(truncated_mantissa(exponent)));
        return log_mant + static_cast<double>(exponent);
    }

     // Hash support
     size_t hash() const {
         if (IsZero()) {
             std::hash<std::string> str_hash;
             return str_hash("0") ^ (std::hash<int>()(0) << 1);
         }
         // Use canonical (normalized) representation so that mathematically
         // equal values hash the same, even if they have different internal
         // mantissa/exponent pairs (e.g. 1.0 from double ctor vs. 0.5+0.5).
         mp_bitcnt_t trailing_zeros = mpz_scan1(m_Mantisse.get_mpz(), 0);
         std::hash<std::string> str_hash;
         if (trailing_zeros == 0) {
             size_t h1 = str_hash(m_Mantisse.to_string());
             size_t h2 = std::hash<int>()(m_Exponant);
             return h1 ^ (h2 << 1);
         }
         mpz_t normalized;
         mpz_init(normalized);
         mpz_tdiv_q_2exp(normalized, m_Mantisse.get_mpz(), trailing_zeros);
         char* cstr = mpz_get_str(nullptr, 10, normalized);
         std::string normalized_str(cstr);
         free(cstr);
         mpz_clear(normalized);
         size_t h1 = str_hash(normalized_str);
         size_t h2 = std::hash<int>()(m_Exponant + static_cast<int>(trailing_zeros));
         return h1 ^ (h2 << 1);
     }

    // Stream output
    friend std::ostream& operator<<(std::ostream& os, const MiniMPF& num) {
        return os << num.Visu();
    }
};

// std::hash specialization
namespace std {
    template<> struct hash<MiniMPF> {
        size_t operator()(const MiniMPF& val) const {
            return val.hash();
        }
    };
}

#endif // MINIMPF_HPP
