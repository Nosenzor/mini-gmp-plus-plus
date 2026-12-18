# Differential fuzzing

These [libFuzzer](https://llvm.org/docs/LibFuzzer.html) targets run the same
random programs on mini-gmp-plus-plus and on GMP and stop at the first
difference.  They run under AddressSanitizer and UndefinedBehaviorSanitizer,
so memory errors (for example a stack-buffer pointer left dangling by a move)
stop them too.

| Target | Checks |
|---|---|
| `fuzz_mpz` | About 110 `mpz_*` functions: arithmetic, the fork's `mpz_mul_add_mul`, `mpz_mul_sub_mul` and `mpz_dot_product`, divisions in every rounding mode, roots, gcd/lcm/invert, powm, bit operations, conversions, `mpz_import`/`mpz_export`, swaps. Every result is compared, and registers are often aliased (`r0 = r0 * r0`). |
| `fuzz_str` | `mpz_set_str`/`mpq_set_str` on arbitrary strings in base 0 and 2..62 (accept or reject, and the value), `mpz_get_str`/`mpq_get_str` in four bases, and parsing the output back. |
| `fuzz_mpq` | The `mpq_*` functions: arithmetic, comparisons, conversions to and from double, mpz and strings, numerator/denominator access, canonicalization. |
| `fuzz_minimpf` | `MiniMPF`, checked against exact rational arithmetic (GMP `mpq_t`) rather than against a second copy of its own algorithms: every operator, `fma`, `dot_product_fused<1..4>`, `dot_product_simd4`, constructors, copy/move/swap. After every step it also checks `compare()` and the relational operators, `Sign()`, the hash of equal values, `Estimate()` and that `LowerBound()`/`UpperBound()` enclose the value. |

## Building and running

Linux and clang only (libFuzzer).  On Ubuntu 24.04:

```bash
sudo apt-get install clang libclang-rt-18-dev libgmp-dev pkg-config ninja-build libxsimd-dev
```

```bash
cmake --preset fuzz && cmake --build --preset fuzz
```

```bash
ctest --preset fuzz
```

The `ctest` run includes a short deterministic smoke test per target
(`<target>_smoke`, 20 000 inputs).  The `fuzz-nosimd` preset builds the same
targets without SIMD (no xsimd needed).  `fuzz-nobuff` and `fuzz-buff1` build
them with the other two mpz storage layouts: no stack buffer
(`MINI_GMP_PLUS_NO_BUFF`) and a one-limb buffer (`MINI_GMP_PLUS_BUFF_SIZE=1`).
To fuzz one target for five minutes, keeping what it finds in `corpus/`:

```bash
mkdir -p corpus && ./builds/fuzz/fuzz/fuzz_mpz corpus -max_total_time=300 -timeout=10
```

## Reading and reproducing a failure

A failure prints the step, the operation and its operand registers, the
registers before the step, both outputs and every register that differs, then
aborts.  libFuzzer saves the input as `crash-<sha1>` (or `timeout-<sha1>`,
`oom-<sha1>`).  Run the target on that file to replay it, with the same preset
that found it (a failure found with one preset may not reproduce with
another) and the same limits, so that a timeout or out-of-memory input fails
again:

```bash
./builds/fuzz/fuzz/fuzz_mpz -timeout=10 -rss_limit_mb=2048 crash-<sha1>
```

## In CI

`.github/workflows/fuzz.yml` runs on every pull request: each target for two
minutes with the `fuzz` preset.  A nightly run (03:17 UTC) and manual runs
(Actions, "Fuzz", "Run workflow", with the time in seconds) fuzz each target
for 30 minutes with each of `fuzz`, `fuzz-nosimd`, `fuzz-nobuff` and
`fuzz-buff1`.  Then they minimize the corpus and save it in the Actions cache,
one per target and preset.  Every run starts from the newest saved corpus for
its target and preset, or from an empty one.

On a failure the job uploads the input as the artifact
`fuzz-<target>-<preset>-crash`.  The job summary gives the commands to
reproduce it.

Fuzzing is random, so a pull request can fail on a bug it did not introduce.
If the failure reproduces on the base branch too, report it as its own issue
(with the input) rather than holding up the pull request.

## How it works

Each target reads its input as a few starting values (registers) and then up
to 64 instructions of 14 bytes (opcode, five operand bytes, a 64-bit
immediate).  For `fuzz_mpz` and `fuzz_mpq` the interpreter (`*_vm.inc`) is
compiled twice: once against `mini-gmp.h` (`*_vm_mini.c`) and once against
GMP's `gmp.h` (`*_vm_gmp.c`).  No translation unit sees both headers.  Values
cross between the two sides only as plain limbs (`fz_common.h`).  After every
instruction the driver compares both register files and the step's scalar
outputs byte for byte.

Operands stay small so that an input runs in well under a second: at most 12
limbs to start, registers reduced to 64 limbs after every step, and bounded
exponents and shift counts.  Outputs are compared byte for byte, including a
few that GMP calls system dependent (doubles that overflow or underflow),
which mini-gmp-plus-plus matches on Linux x86-64.  Where GMP leaves a result
unspecified (the output of a failed `mpz_invert`, for example), or where an
input breaks a documented precondition (mpq functions need canonical
operands), the op skips the input or makes both sides agree first; most of
these cases say why in a comment.

### Known differences (tolerated, pending a decision)

`fuzz_str` tolerates exactly one difference, in `known_difference()`.  In
base 0 GMP accepts a bare `0x`/`0b` prefix with no digits (`"0x"`, `"-0b "`)
as 0; mini-gmp rejects it, as upstream mini-gmp's own `tests/t-str.c`
requires.  To make the target strict, make `known_difference()` return NULL.

## Adding an operation

1. Append its name to the X-macro list (`FZ_MPZ_OPS` in `mpz_vm.h`,
   `FZ_MPQ_OPS` in `mpq_vm.h`, `MPF_OPS` in `fuzz_minimpf.cpp`).  Appending
   keeps existing corpus entries meaningful.
2. Implement its `case` in the interpreter.  In `fuzz_mpz` and `fuzz_mpq`,
   write results to registers and scalar results to the step's output with
   `fz_out_*`, and return 0 to skip an input that breaks the function's
   preconditions.  A function that exists only in mini-gmp-plus-plus needs a
   reference built from GMP functions under `#ifdef FZ_SIDE_GMP`.  In
   `fuzz_minimpf`, update the reference register too (`minimpf_ref.h`).
3. Keep it bounded: cap exponents, shift counts and sizes from the immediate.
4. Build, run the smoke test, then plant a bug in the function and check that
   the target finds it within a couple of minutes.
