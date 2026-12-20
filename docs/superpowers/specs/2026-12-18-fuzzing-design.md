# Fuzz testing in CI — design

Date: 2026-12-18. Status: approved (approach and design, in conversation).

## Intent

Catch wrong results and memory errors automatically, on inputs nobody
hand-picked: the kind of bug found in `dot_product_fused` /
`dot_product_simd4` (wrong exponent alignment, mixed signs, overflow, a
crash only without the stack buffer), and the kind new fast paths (e.g. the
single-limb fused multiply-add / dot product of PR #12) can introduce.

## Goals

- Differential fuzzing against real GMP (already a test dependency) for the
  C core (`mpz`, `mpq`) and for `MiniMPF`, checked exactly.
- A fuzz check on every pull request (short) and a nightly run (long) whose
  discovered inputs carry over to later runs.
- A failure is actionable: the log names the first operation that disagreed
  with both results, the input is attached to the run, and one command
  reproduces it locally.

## Non-goals

- macOS/Windows fuzzing (libFuzzer ships with clang on Linux only).
- Fuzzing GMP itself, or instrumenting it.
- Replacing the existing regression tests.

## Anti-goals

- A flaky or slow PR check: per-PR fuzzing stays at about 2 minutes per
  target, with bounded operand sizes so a single input runs fast.
- Silently tolerating divergences from GMP: any difference found is
  reported, not allow-listed without the owner's decision.

## Constraints

- mini-gmp and GMP coexist in one binary only if no translation unit
  includes both headers (GMP's symbols are `__gmpz_*`); `tests/hex-random.c`
  already relies on this.
- `mpz_mul_add_mul`, `mpz_mul_sub_mul` and `mpz_dot_product` exist only in
  this fork; their reference is computed with GMP multiply/add.
- The repository is public: GitHub-hosted runner minutes are free.

## Approaches considered

1. **Every PR, short run** — catches bugs in the change under review, but a
   few minutes per target only goes so deep.
2. **Nightly, long run** — much deeper, but bugs surface after merge.
3. **Both (chosen by the owner)** — short PR runs block bad changes; nightly
   runs go deep and feed their saved inputs to the PR runs.

Engine: libFuzzer (`clang -fsanitize=fuzzer`) with ASan + UBSan. Alternatives
(AFL++, a home-grown random driver) were not pursued: libFuzzer needs no
extra install on GitHub's Ubuntu runners and integrates with the existing
sanitizer setup.

## Design (as approved)

- New `fuzz/` folder, built only when the CMake option
  `MINI_GMP_PLUS_BUILD_FUZZERS` is on (clang only), under ASan + UBSan.
- Four targets:
  1. `fuzz_mpz` — the input is decoded into a few integer registers of 0 to
     about 12 limbs (both sides of the 5-limb stack buffer) and a chain of
     operations: arithmetic, the fused operations, division, shifts, gcd,
     powm, bit operations, conversions, with operands aliased to the output.
     Every step is compared with GMP.
  2. `fuzz_str` — arbitrary bytes parsed in every base; mini-gmp and GMP must
     accept or reject the same strings and agree on the value; printed
     results must parse back.
  3. `fuzz_mpq` — rational operations against GMP's `mpq`.
  4. `fuzz_minimpf` — every `MiniMPF` operation, including both dot
     products, checked exactly against GMP rationals.
- CI: a `fuzz` job per PR, about 2 minutes per target; a nightly schedule,
  30 minutes per target, also with SIMD off, saving the corpus for later runs
  (PR runs restore it). Crash inputs are uploaded as artifacts.

## Left to the builder

- Exact operation list, size bounds, input encoding.
- How the corpus is cached and minimized; CMake preset names.
- Where to document how to run and reproduce locally.
