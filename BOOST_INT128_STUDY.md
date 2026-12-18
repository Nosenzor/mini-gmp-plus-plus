# Would Boost.Int128 (Boost 1.93) make mini-gmp-plus-plus faster?

_Study, December 2026. Benchmark source: [benchmarks/benchmark_int128.cpp](benchmarks/benchmark_int128.cpp)._

## Verdict

**No, not as a replacement for what the library does today.**

1. **Limb kernels (`mpn_mul_1`, `mpn_addmul_1`, `mpn_submul_1`, 2x2 `mpn_mul`): no gain.**
   On GCC and Clang (x86-64, AArch64), `boost::int128::uint128` multiplication copies its
   operands into native `unsigned __int128` and multiplies, so it cannot beat the current
   code. With GCC 13 it is up to **4x slower** in carry-propagating loops: the mixed-type
   `uint128 + uint64` operator compiles to a conditional branch on the carry. With Clang 18
   it is branch-free and roughly on par with native.
2. **Division: Boost's `/` is not the right vehicle.** Each 128/64 step costs two hardware
   divides, one for the high word and one `divq`. That beats mini-gmp's invert-then-multiply
   division for short dividends, but it is always slower than a raw `divq`, and by 16 limbs
   it ties or loses. The lever the study found needs no Boost: on this CPU a plain hardware
   `DIV` per limb is **2–7x faster** than mini-gmp's division by a single limb. That result
   depends on the CPU (see B).
3. **The real 128-bit opportunity is a "fits in 128 bits" fast path for small operands.**
   Examples: det2 or orient2d with entries below 2^63, det3 with entries of about 40 bits.
   Measured gains are **2.5–6x** for det2 and sign(det2), and **8–9x** for det3. Native
   `__int128` delivers this in C on GCC/Clang today. Boost.Int128 only adds MSVC
   portability, and only in C++ code.
4. **What MSVC builds miss is small.** Disabling the `__GNUC__`-only 128-bit kernels in a
   GCC build costs at most about 15% on the geometry workloads (medians within about 7%).
   That caps what any portable 128-bit type could recover for MSVC builds of the C core.
5. **Integration costs are real.** `mini-gmp.c` and `bitops64.h` are C, while Boost.Int128
   is C++14 and can only appear in C++ code. In a public header it would raise consumers'
   minimum standard from C++11 to C++14 and add 0.5–0.9 s of parse time per translation
   unit.

## What Boost.Int128 actually does (tag `boost-1.93.0`)

- Header-only types `boost::int128::uint128` and `boost::int128::int128`: two
  `std::uint64_t` words, 16 bytes, C++14, BSL-1.0.
- **Multiply** (`detail/uint128_imp.hpp:2399`, `default_mul`): on GCC/Clang x86-64,
  AArch64 and PPC it `memcpy`s into `unsigned __int128` and multiplies. On MSVC x64/ARM64
  (`msvc_mul`, `:2380`) it computes the low word with `a*b` and the high word with
  `__umulh(a, b)`.
- **Divide by a 64-bit value** (`detail/common_div.hpp:516`, `one_word_div`): first a 64-bit
  `/` and `%` of the high word, then a 128/64 `divq` (inline asm on GCC/Clang x86-64,
  `_udiv128` on MSVC x64). Other targets use software division; AArch64 has no 128/64
  divide instruction.
- **Add**: `uint128 + uint128` uses native `__int128` on x86-64 and compiles to `adc`.
  `uint128 + uint64` (`uint128_imp.hpp:2057`) is `if (temp.low < lhs.low) ++temp.high;`,
  which is where GCC emits a branch.

Boost's published tables compare **128x128** operations against `unsigned __int128` over
operands of random width. That is where skipping zero words and avoiding the out-of-line
`__udivti3` call pay off (for example, x86-64 GCC 14: division 761,299 µs vs 908,484 µs).
mini-gmp-plus-plus never performs a 128x128 multiply or a 128/128 divide. It needs a
64x64→128 multiply and a 128/64 divide, which are already a single instruction or
intrinsic here, so those wins do not carry over.

## Where the library uses 128-bit arithmetic

| Site | What | Language |
|---|---|---|
| `mini-gmp.c:137–144` `gmp_umul_ppmm` | 64x64→128 (`__int128` on GCC/Clang, `_umul128` on MSVC) | C |
| `mini-gmp.c:707/738/772` `mpn_mul_1`, `mpn_addmul_1`, `mpn_submul_1` | `__int128` product plus carry (GCC/Clang only) | C |
| `mini-gmp.c:810` `mini_gmp_mpn_mul_2x2`, `:841` 1xN kernels in `mpn_mul` | straight-line `__int128` kernels (GCC/Clang only) | C |
| `mini-gmp.c:206` `gmp_udiv_qrnnd_preinv`, `:1023` `mpn_invert_3by2` | preinverted division: multiplies only, no divide instruction | C |
| `bitops64.h` `bitops64_lshift128` | 128-bit shift | C (included from `mini-gmp.c`) |
| `MiniMPF.hpp:328` `dot_product_simd4` | `MINI_GMP_PLUS_UINT128_T` fast path, disabled on MSVC | C++ |

Every hot site is C. Using Boost.Int128 there would mean compiling `mini-gmp.c` as C++ or
adding a C++ shim, which is more disruptive than any gain measured below.

## Method

- **Machine:** cloud VM, Intel Xeon family 6 model 207 (Emerald Rapids, a Golden Cove-class
  core), 2.1 GHz nominal, 4 vCPUs, Ubuntu 24.04.
- **Compilers:** GCC 13.3 and Clang 18.1.3, `-O3 -DNDEBUG`, static library, SIMD off, each
  library built by the same compiler as the benchmark.
- **Runs:** pinned with `taskset`; each figure is the best of 7 runs of at least 200 ms, in
  ns per call (lower is better).
- **Boost.Int128:** tag `boost-1.93.0` (commit `9f685a0`) of `github.com/boostorg/int128`,
  the same headers Boost 1.93 ships. boost.org was not reachable from the sandbox.
- **Correctness:** before timing, every variant is cross-checked limb-for-limb against the
  others (or `mpz_cmp`-equal for section C).

To reproduce:

```bash
git clone --depth 1 --branch boost-1.93.0 https://github.com/boostorg/int128.git /path/to/int128
cmake -Bbuild -DCMAKE_BUILD_TYPE=Release -DMINI_GMP_ENABLE_SIMD=OFF -DMINI_GMP_PLUS_BOOST_INT128_INCLUDE_DIR=/path/to/int128/include
cmake --build build --target benchmark_int128
./build/benchmark_int128 --min-time-ms=200 --reps=7
```

The benchmark also builds with MSVC, where the native `__int128` columns print `n/a` and
the "portable" and hardware-DIV columns use `_umul128` and `_udiv128`. **The MSVC case was
not measured here.** It is the one platform where Boost could change codegen, so running
the benchmark there is the open item.

## Results

### A. Limb kernels: same algorithm, different 128-bit type

- `native` is the current GCC/Clang code, verbatim.
- `boost` is the same loop written with `boost::int128::uint128`.
- `portable` is the non-`__GNUC__` branch that MSVC compiles today, with `umul_ppmm`
  standing in for `_umul128`.

| ns/call | GCC native | GCC boost | GCC portable | Clang native | Clang boost | Clang portable |
|---|---:|---:|---:|---:|---:|---:|
| mul_1, n=1 | 1.82 | 1.89 | 1.57 | 2.06 | 1.79 | 1.71 |
| mul_1, n=4 | 3.48 | 5.06 | 3.90 | 4.03 | 3.76 | 3.53 |
| mul_1, n=16 | 10.97 | **25.49** | 11.59 | 8.46 | 9.27 | 9.92 |
| addmul_1, n=1 | 1.60 | 1.48 | 1.73 | 1.50 | 1.36 | 1.41 |
| addmul_1, n=4 | 3.06 | **11.58** | 3.92 | 3.55 | 3.93 | 3.33 |
| addmul_1, n=16 | 11.31 | **44.53** | 12.86 | 10.33 | 12.57 | 18.09 |
| submul_1, n=16 | 13.09 | 12.96 | 12.75 | 9.88 | 12.74 | 12.96 |
| mul 2x2 | 3.78 | 3.77 | 3.12 | 3.70 | 3.46 | 3.17 |

- **GCC 13:** in `bu128(u) * v + cl`, the mixed-type `uint128 + uint64` add compiles to
  `add` followed by `jb`, a branch on the carry. With random limbs that branch is unpredictable.
  Writing `+ bu128(cl)` takes the native-add overload instead and compiles to `adc`.
  `submul_1` is unaffected because its carry logic is plain 64-bit code.
- **Clang 18:** both forms are branch-free. The remaining 0–30% differences at n=16 come
  from scheduling: Clang unrolls the native `addmul_1` by two but not the Boost one, and
  Boost carries through `setb`+`adc`.
- **portable** (MSVC's shape) is within about 15% of native under GCC. Under Clang it
  falls behind at n=16, up to 1.75x for `addmul_1`, because its compare-based carries do
  not become `adc`. That gap comes from carry handling, not from the 128-bit type; a
  rewrite with `_addcarry_u64` could target it without Boost (not tried here).

### B. 128/64 division

**B1. Reciprocal `floor((B²-1)/d) - B` of a normalized limb.** mini-gmp computes it with
`mpn_invert_limb`; every variant costs one call.

| ns/call | mini-gmp | hardware DIV | native `/` | Boost `/` |
|---|---:|---:|---:|---:|
| GCC, throughput | 4.00 | 2.89 | 2.56 | 4.93 |
| GCC, latency | 10.09 | 5.27 | 4.39 | 10.14 |
| Clang, throughput | 5.26 | 2.43 | 2.73 | 6.24 |
| Clang, latency | 10.59 | 4.10 | 4.13 | 9.68 |

**B2. n-limb by 1-limb division with quotient and remainder, normalized divisor.** The
mini-gmp column reproduces `mpn_div_qr_1_invert` + `mpn_div_qr_1_preinv`, including the
reciprocal. The other columns use one 128/64 divide per limb.

| n | GCC mini-gmp | GCC hw DIV | GCC native | GCC Boost | Clang mini-gmp | Clang hw DIV | Clang native | Clang Boost |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 13.09 | 2.44 | 4.04 | 2.70 | 21.53 | 2.99 | 3.71 | 3.47 |
| 2 | 20.48 | 5.84 | 6.43 | 7.43 | 24.91 | 6.02 | 6.26 | 9.40 |
| 4 | 30.53 | 12.44 | 13.86 | 19.37 | 39.20 | 12.39 | 12.89 | 22.19 |
| 16 | 94.08 | 49.51 | 63.00 | 93.10 | 107.91 | 49.63 | 60.85 | 116.54 |

With random 2–64-bit divisors the pattern is the same (the benchmark prints both
tables).

- **Boost `/`** pays an extra 64-bit divide for the high word on every step. It keeps up
  with raw `divq` at n=1 only because the high word is 0 there, then falls behind: 6–8 ns
  per extra limb, against about 3 ns for raw `divq`.
- **Native `/` and `%`** are merged by GCC into one `__udivmodti4` call, which ends in a
  single `divq`.
- **Hardware DIV beats the preinverted path at every size on this core**: about 1.7x per
  limb, plus the reciprocal it never computes. Caveat: 128/64 `DIV` latency varies a lot between CPUs.
  - It is fast here (Golden Cove class) and on Ice Lake or newer.
  - Agner Fog's tables give 35–88 cycles for `DIV r64` on Skylake, against about 15 on Ice
    Lake.
  - AArch64 (Apple M-series, Graviton) has no 128/64 divide at all, so preinverted division
    stays the right choice there.
  - GMP proper selects between the two per CPU.

### C. A "fits in 128 bits" fast path above the limb layer

All variants write a normal `mpz` result, or return only the sign for the predicate rows.

- `library` is the current `mpz_mul_sub_mul` (det2), or the cofactor expansion from
  `tests/geometry_workloads.hpp` (det3).
- `native` and `boost` read the single limbs, compute in signed 128 bits, and store through
  `mpz_limbs_write`. They fall back to `library` when an operand is too large.

| ns/call | GCC library | GCC native i128 | GCC Boost int128 | Clang library | Clang native i128 | Clang Boost int128 |
|---|---:|---:|---:|---:|---:|---:|
| det2 → mpz, 31-bit entries | 37.80 | 8.89 | 8.21 | 20.48 | 8.19 | 8.78 |
| sign(det2), 31-bit entries | 31.15 | 5.18 | 6.85 | 22.53 | 5.16 | 5.79 |
| det2 → mpz, 62-bit entries | 28.18 | 8.56 | 9.84 | 18.89 | 6.93 | 9.16 |
| sign(det2), 62-bit entries | 27.89 | 6.31 | 7.41 | 21.55 | 6.00 | 5.90 |
| det3 → mpz, 40-bit entries | 133.22 | 14.67 | 16.37 | 115.29 | 14.81 | 17.08 |

- **The gain is large: 2.5–6x for det2 and sign(det2), 7.8–9.1x for det3.** Part of it
  comes from branch-free signed arithmetic, which replaces `mpz_mul_aors_mul`'s sign
  dispatch; with random signs those branches mispredict.
- **Boost ranges from 8% faster to 32% slower than native**, since on these compilers it
  is native underneath.
- **The fast path only applies to small inputs.**
  - det2 needs `|entries| < 2^63`, and det3 needs entries of about 40 bits.
  - The workloads in `benchmark_geometry` mostly fall outside this (det2 with 96-bit, det3
    with 64-bit and det4 with 48-bit entries).
  - orient3d on coordinates derived from doubles needs about 162 bits, so it does not fit.
  - The realistic beneficiaries are 2D predicates on integer coordinates and 3D work on
    small coordinates.
- **It does not need Boost on GCC/Clang.** A C fast path in `mpz_mul_aors_mul` or
  `mpz_dot_product` for 1-limb operands can use `__int128` there and `_umul128` with
  explicit sign logic on MSVC.

### D. How much do MSVC builds lose today?

To approximate MSVC, I built `mini-gmp.c` with its five `#if defined(__GNUC__)` 128-bit
kernel blocks (lines 716, 747, 781, 812, 851) switched to the portable branch. That is the
code MSVC compiles, with `gmp_umul_ppmm` still a native 64x64→128 multiply like
`_umul128`. I then ran `benchmark_geometry` in 10 alternating rounds against the normal
build, in ns/op. This VM is noisy (±20–30% between runs), so the table shows both min and
median.

| workload | normal min | MSVC-shaped min | ratio | normal median | MSVC-shaped median |
|---|---:|---:|---:|---:|---:|
| dot4 (80-bit) | 44.9 | 36.9 | 0.82 | 48.8 | 45.3 |
| det2 (96-bit) | 28.6 | 32.0 | 1.12 | 32.8 | 33.5 |
| det3 (64-bit) | 107.6 | 105.4 | 0.98 | 130.0 | 134.4 |
| det4 (48-bit) | 417.8 | 474.3 | 1.14 | 496.2 | 511.6 |
| sqrt (384-bit) | 254.0 | 280.7 | 1.11 | 319.8 | 324.1 |
| gcd (224-bit) | 1037.3 | 1220.9 | 1.18 | 1233.3 | 1290.4 |

The GCC-only kernels are worth at most about 15% end to end, and medians differ by 7% or
less, in both directions. That bounds what a portable 128-bit type could give MSVC builds of the C core.
MSVC already gets the one thing that matters, a single-instruction `_umul128`.

### E. Integration cost

| | Today | With Boost.Int128 in a header |
|---|---|---|
| Usable in `mini-gmp.c`, `bitops64.h` | — | no (C++ only) |
| C++ standard for `MiniMPZ.hpp` users | C++11 works | C++14 minimum (`-std=c++11` fails to compile) |
| Parse time of a TU including `MiniMPZ.hpp` (GCC 13, `-fsyntax-only`, best of 3) | 0.13–0.18 s | 0.68–0.73 s with `<boost/int128/int128.hpp>`, 0.89–1.03 s with `<boost/int128.hpp>` |
| Consumer dependency | none (xsimd is build-only) | `find_dependency` on Boost.Int128 for every consumer |
| License | LGPL-3.0+/GPL-2.0+ | BSL-1.0 (compatible) |

## Recommendations

1. **Do not adopt Boost.Int128 in the C core or in `bitops64.h`.** It brings no speed on
   GCC/Clang, carries a measurable regression risk with GCC, and adds a language barrier.
2. **If small-operand speed matters, add a 128-bit fast path in C** for 1-limb operands in
   `mpz_mul_aors_mul` and `mpz_dot_product`. Use `bitops64_uint128_t` on GCC/Clang and
   `_umul128` with explicit sign handling on MSVC. Section C shows 2.5–9x on inputs that
   qualify, with no new dependency.
   **Done for `mpz_mul_aors_mul` (2026-12-18):** when all four operands are single limbs,
   the products are formed with `gmp_umul_ppmm` and combined in registers. This is plain
   C, so it also covers MSVC, and it handles full 64-bit limbs, unlike the signed
   prototype in section C. Results:
   - `mpz_mul_add_mul` / `mpz_mul_sub_mul` on single-limb operands: 29–38 → 6.5–6.8 ns
     (GCC), 18–19 → 5.9–6.1 ns (Clang).
   - `benchmark_geometry`: det3 1.97x (GCC) / 1.73x (Clang), det4 2.14x / 1.92x; the
     other workloads are unchanged.
   - Section C's `library` column above predates this change.

   **Done for `mpz_dot_product` (2026-12-18):** when every term has a zero operand or two
   single-limb operands, the products are summed in a three-limb two's complement
   accumulator held in registers. Results:
   - Single-limb operands: n=3 31–38 → 12–14.5 ns, n=8 82–100 → 28–32 ns (GCC, 2.4–3.2x);
     n=3 34–36 → 12–12.6 ns, n=8 93–103 → 30 ns (Clang, 2.7–3.4x).
   - Two-limb operands, including `benchmark_geometry`'s dot4 (80-bit coordinates): unchanged
     within the 2–3% noise of this machine.
3. **Consider hardware `divq` / `_udiv128` for single-limb divisors on x86-64**, as a small
   helper in `bitops64.h`. Before enabling it unconditionally, measure on a Skylake-class
   and a Zen 2 machine, and keep the preinverted path on AArch64.
4. **Revisit Boost.Int128 only for a C++-level, MSVC-portable small-value path**, for
   example to give MSVC the `MINI_GMP_PLUS_HAS_UINT128` branch of
   `MiniMPF::dot_product_simd4`. In that case, write the arithmetic with `uint128 + uint128`
   operands to avoid the GCC branch, and run `benchmark_int128` on MSVC first.
5. **The GCC codegen of `uint128 + uint64`** in `default_add` is worth reporting upstream
   (boostorg/int128).

## Found along the way

`MiniMPF.hpp`, the only C++ consumer of a 128-bit type in this repository, has two
correctness bugs, and neither function is covered by a test:

- **`dot_product_simd4`:** the `__uint128` path adds the absolute values of the products
  and then applies the XOR of their signs. It is wrong whenever the products have mixed
  signs: `{1, 1.25, 1.5, -1.75}·{1, 1, 1, 1}` returns -5.5 instead of 2.
- **`dot_product_fused`:** it aligns exponents by shifting the wrong operand, so
  `{2, 1}·{1, 1}` returns 6 instead of 3.

Both need fixing before any 128-bit fast path in `MiniMPF` is extended to more platforms.
