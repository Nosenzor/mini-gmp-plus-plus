# mini-gmp-plus-plus

[![CI](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/build.yml)
[![Fuzz](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/fuzz.yml/badge.svg?branch=main)](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/fuzz.yml)
[![Security - Trivy](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/trivy.yml/badge.svg?branch=main)](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/trivy.yml)
[![CodeQL](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/Nosenzor/mini-gmp-plus-plus/actions/workflows/codeql.yml)

**[Try it in your browser](https://nosenzor.github.io/mini-gmp-plus-plus/)**: a calculator for
big integers and exact binary floats, running on the library compiled to WebAssembly.

This is a fork of [Bruno Lévy](https://github.com/BrunoLevy)'s
`mini-gmp-plus`, itself a fork of `mini-gmp`, the small version of the
[GNU Multi-Precision library](https://gmplib.org/). All three are aimed at
different needs:

| | What it is |
|---|---|
| GNU `mini-gmp` | A small, portable subset of GMP in one C file |
| Bruno Lévy's `mini-gmp-plus` | `mini-gmp` tuned for numerical geometry: 64-bit limbs, small numbers kept off the heap |
| **This fork, `mini-gmp-plus-plus`** | Bruno's library made faster, with C++ classes, more testing, bug fixes and packaging |

What this fork adds to Bruno Lévy's version
-------------------------------------------
"Bruno's version" below means commit
[`e861772`](https://github.com/Nosenzor/mini-gmp-plus-plus/commit/e861772)
(22 November 2025), where this fork starts. Later changes in Bruno's
repository are not taken into account.

| | Bruno's version | This fork |
|---|---|---|
| APIs | C (`mpz_*`, `mpq_*`, `mpn_*`) | The same, plus fused C functions and the C++ classes `MiniMPZ` and `MiniMPF` |
| Speed on small operands | Baseline | About 1.7x to 2.6x faster with the same calls, up to about 4x with the fused functions ([measurements](#speed)) |
| Testing | `mini-gmp` test suite on Linux, macOS, Windows | Also wrapper tests, sanitizers, differential fuzzing against GMP, CodeQL and Trivy |
| Linkage | Shared library | Shared or static |
| Integration | Build from source | CMake package (`find_package`), vcpkg port, versioned releases |
| Platforms | Linux, macOS, Windows | Also WebAssembly (browser and Node) |

### Speed

Time per operation in nanoseconds, lower is better. The same C program was run
against both libraries, each built by its own `CMakeLists.txt` in Release mode
(GCC 13.3, x86-64 cloud VM, best of 10 runs). Both gave identical results.

| Operation (size of the inputs) | Bruno's version | This fork, same calls | This fork, fused functions |
|---|---:|---:|---:|
| 2x2 determinant (53 bits) | 33 | 14 (2.4x) | 8.4 (3.9x) |
| 3x3 determinant (53 bits) | 162 | 62 (2.6x) | 52 (3.1x) |
| 4x4 determinant (53 bits) | 583 | 256 (2.3x) | 191 (3.1x) |
| 4D dot product (53 bits) | 79 | 30 (2.6x) | 21 (3.7x) |
| 4D dot product (120 bits) | 96 | 41 (2.3x) | 44 (2.2x) |
| 4x4 determinant (120 bits) | 786 | 451 (1.7x) | 563 (1.4x) |
| Square root (384 bits) | 758 | 301 (2.5x) | |
| GCD (120 bits) | 1327 | 570 (2.3x) | |

The fused functions pay off when each input fits in one 64-bit limb. With
two-limb inputs, plain `mpz_mul` / `mpz_addmul` calls can be as fast or faster,
so measure your own workload. Timings vary with the compiler and processor. On a
shared virtual machine, a single run can also be slower by half or more.

To run the comparison on your own machine (Linux or macOS, full clone):

```bash
benchmarks/compare_with_original.sh
```

The gains come from:
- dedicated code for multiplying up to four limbs by one limb;
- `mpz_sqrt` starting its Newton iteration from a hardware square root;
- a binary GCD that works directly on the limbs;
- no more heap allocation for temporaries in small divisions;
- cheaper `mpz_addmul` / `mpz_submul`.

### New functions

- `mpz_mul_add_mul` and `mpz_mul_sub_mul`: `r = a*b + c*d` and `r = a*b - c*d`
  (a 2x2 determinant) in one call.
- `mpz_dot_product`: `r = sum of u[i]*v[i]` in one call.
- `mpn_and_n`, `mpn_ior_n`, `mpn_xor_n` and `mpn_hamdist`, which GMP has and
  `mini-gmp` lacks.
- Optional SIMD versions (through `xsimd`) of the bit-level `mpn_*` functions
  such as population count and logical operations. They do not change the speed
  of arithmetic.

### C++ classes

- [`MiniMPZ`](MiniMPZ.hpp): an integer class with the usual operators, move
  semantics and string conversion ([documentation](MiniMPZ_README.md)).
- [`MiniMPF`](MiniMPF.hpp): exact binary floating point (integer mantissa times
  a power of two) with `+`, `-`, `*`, comparisons, `fma`, fused dot products and
  bounds as `double`. It has no division.

### Bugs fixed

These are present in Bruno's version and fixed here:

| Function | In Bruno's version |
|---|---|
| `mpq_sub` | `mpq_sub (r, a, r)` can silently return a wrong result |
| `mpz_realloc2` | Shrinking a heap value to the stack-buffer size leaks memory |
| `mpz_gcdext` | Some inputs give cofactors that differ from GMP's |
| `mpz_invert` | Reports failure modulo 1 or -1, where GMP succeeds |
| `mpz_gcd_ui` | With a second argument of 0, returns 0 instead of `\|u\|` |
| `mpz_divisible_p`, `mpz_divisible_ui_p` | Abort on a zero divisor |
| `mpq_get_d` | Rounds subnormal results differently from GMP |
| `mpz_set_str`, `mpq_set_str` | Accept `"- 1"` and, in base 0, reject a bare `"0x"`, unlike GMP |
| `mp_bits_per_limb` | Not exported from the Windows DLL |

### Testing, packaging and WebAssembly

- [Differential fuzzing](fuzz/README.md): random programs run on this library
  and on GMP and stop at the first difference; `MiniMPF` is checked against
  exact rational arithmetic. The [fuzz action](.github/workflows/fuzz.yml) runs
  on every pull request and, for longer, every night.
- Address and undefined-behaviour sanitizer builds in CI, covering the three
  storage layouts of `mpz_t` (default buffer, one-limb buffer, no buffer).
- Installable CMake package and [vcpkg port](VCPKG_INTEGRATION.md).
- [Releases](https://github.com/Nosenzor/mini-gmp-plus-plus/releases) with
  notes, and a [WebAssembly build](#webassembly-browser--node).

### Switching from Bruno's version

- The library and CMake target are now called `mini-gmp-plus-plus`, not
  `mini-gmp-plus`, and the shared library version restarts at 1.
- The build now needs a C++ compiler and, by default, `xsimd`. Pass
  `-DMINI_GMP_ENABLE_SIMD=OFF` to build without `xsimd`.
- `mpz_set_str` and `mpq_set_str` now accept and reject the same strings as GMP
  in the two cases above.

The full history, with the reason for each change, is in
[mini-gmp-plus-plus-Changelog](mini-gmp-plus-plus-Changelog).

What comes from Bruno Lévy's version
------------------------------------
This fork keeps Bruno's foundations:
- _limitation_: limb size is _fixed_ as 64 bits
- numbers smaller than a certain size (5 limbs) are stored in the `mpz_t`
  structure for better multithreading (avoids most dynamic allocations)
- the file [bitops64.h](bitops64.h), not part of mini-gmp, contains some
  wrappers for efficient bit operations on 64-bit numbers, for GCC, Clang and
  VisualC++ using these compiler's intrinsics
- [CMakeLists.txt](CMakeLists.txt) optionally builds and runs non-regression
  tests using CTest, use `cmake -DMINI_GMP_PLUS_WITH_TESTS=1` to compile and
  run the testsuite.
- The [github action](.github/workflows/build.yml) builds and runs the testsuite
  systematically. Under Windows, the github action installs `gmp` (through `vcpkg`)
  and declares it (through `pkgconf`) so that
  [tests/CMakeLists.txt](tests/CMakeLists.txt) sees it. Note that `gmp`
  is only needed if you want to run the non-regression testsuite.

Bruno's changes are marked with `[Bruno Levy]` tags in the sources, with the
date and reason for each.

### Design rationale, in Bruno Lévy's words
In numerical geometry, one manipulates numbers that are relatively
small (a few 64-bit limbs), so Karatsuba multiplication is not
needed, hence `mini-gmp` suffices. On the other hand, it is interesting
to avoid dynamic allocation, hence numbers smaller than a certain threshold (that
corresponds to 5 64-bits numbers by default) are allocated on the
stack. Modern processors have some instructions that can significantly optimize
some multi-precision operations, such as finding the number of leading and
trailing zeroes in an integer, shifting 128 bit numbers, multiplying two 64-bit
numbers and obtaining the 128-bits result, or adding 64-bit numbers and
propagating the carry in multi-limb operations. While 64-bit add/subtract with
carry propagation is recognized and optimized by modern compilers, it is not the
case for the other operations, that are implemented by some compiler-dependent
intrinsics. For this reason, I needed to create a new [bitops64.h](bitops64.h)
file to abstract them. These two modifications (_local storage_ and
_64 bits intrinsics_) introduced a couple of very simple yet not completely
trivial changes (I must confess I did not have them right the first time), so it
is important - I would say _vital_ - to be able to run the testsuite. For this
reason I also created new `CMakeLists.txt` files as well as a github action that
runs the (already existing, thank you !) mini-gmp testsuite under Linux,Mac
and Windows.

_Bruno Lévy, November 2025_

Benchmarking geometry workloads
-------------------------------
A standalone `benchmark_geometry` target is available for native builds.
It measures deterministic batches of:
- 4D vector dot products
- 2x2, 3x3 and 4x4 determinants
- supplementary `sqrt` and `gcd` workloads

Build and run it in both variants to compare arithmetic throughput on the
same machine:

```bash
cmake -Bbuild-simd -DMINI_GMP_ENABLE_SIMD=ON
cmake --build build-simd --target benchmark_geometry
./build-simd/benchmark_geometry

cmake -Bbuild-nosimd -DMINI_GMP_ENABLE_SIMD=OFF
cmake --build build-nosimd --target benchmark_geometry
./build-nosimd/benchmark_geometry
```

Useful options:
- `--dataset-size=N` to control how many inputs are timed per benchmark case
- `--min-time-ms=N` to force a longer run for more stable measurements

Compare the reported `ns/op` numbers between SIMD and non-SIMD builds; they
reflect arithmetic workload timing much better than CI wall-clock duration.

To run the same benchmark matrix on GitHub-hosted runners, trigger the
`Benchmarks` workflow from the Actions tab. It runs Linux, macOS, and Windows
in both SIMD and non-SIMD modes, uploads raw per-job benchmark outputs, and
publishes an aggregate Markdown/CSV summary artifact.

The workflow accepts two manual inputs:
- `dataset_size`
- `min_time_ms`

Those hosted-runner numbers are excellent for spotting large regressions and
cross-platform trends, but they are still noisier than measurements collected
on a dedicated local machine.

[BOOST_INT128_STUDY.md](BOOST_INT128_STUDY.md) evaluates Boost.Int128 (Boost 1.93)
against the library's native 128-bit arithmetic; its `benchmark_int128` target is
defined when `MINI_GMP_PLUS_BOOST_INT128_INCLUDE_DIR` points at the Boost.Int128 headers.


WebAssembly (browser / Node)
----------------------------
The library can be cross-compiled to WebAssembly with Emscripten and used from
JavaScript/TypeScript through embind bindings of `MiniMPZ` and `MiniMPF`:

```bash
source <your-emsdk>/emsdk_env.sh
cmake --preset wasm-release
cmake --build --preset wasm-release
node Wasm/test/smoke-test.mjs
```

This produces `builds/wasm-release/bin/mini-gmp-plus-plus.{js,wasm}`, an ES6
module also packaged as the `mini-gmp-plus-plus-wasm` npm package on releases,
with an interactive demo page in [web/](web/), live at
<https://nosenzor.github.io/mini-gmp-plus-plus/>.  The page calculates with big
integers (`MiniMPZ`) and exact binary floats (`MiniMPF`).
See [Wasm/README.md](Wasm/README.md) for details.
