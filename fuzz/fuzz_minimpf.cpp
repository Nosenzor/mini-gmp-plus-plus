/* fuzz_minimpf: checks MiniMPF (MiniMPF.hpp) against exact rational
   arithmetic in GMP (minimpf_ref_gmp.c), not against a second copy of its
   own algorithms.

   Input: FZ_NREGS initial values, then up to FZ_MAX_STEPS instructions.
   A value starts with a byte t: if t is odd, eight bytes give a double;
   otherwise fz_read_int gives a mantissa and one more byte an exponent,
   shaped by t (small, clustered, around the double range limits, or up
   to 2^15).  After loading and after every instruction:
   - every register equals its reference exactly;
   - Sign, IsZero, IsPositive and IsNegative agree with the reference;
   - compare () and the six relational operators agree with the reference
     for every pair of registers, and compare (a, b) == 0 implies
     hash (a) == hash (b);
   - Estimate () is never NaN, and +-infinity only for a value beyond
     +-DBL_MAX; when it is finite, LowerBound () <= value <= UpperBound ().
   A register whose mantissa has more than FZ_REG_LIMBS limbs or whose
   exponent exceeds 2^16 in magnitude is then reset to zero on both sides,
   which keeps the int exponent arithmetic far from overflow.

   On the first failure the target prints the step, the instruction, the
   registers before and after it and both values involved, then aborts.
   Reproduce with:  fuzz_minimpf <crash-file>  */

#include "MiniMPF.hpp"

#include "fz_common.h"
#include "minimpf_ref.h"

#include <array>
#include <cmath>
#include <cfloat>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

static_assert (sizeof (mp_limb_t) == sizeof (uint64_t),
	       "the bridge carries 64-bit limbs");

#define MPF_OPS(X)							\
  X (add) X (sub) X (mul) X (neg) X (add_assign) X (sub_assign)		\
  X (mul_assign) X (fma) X (dot1) X (dot2) X (dot3) X (dot4)		\
  X (dot_simd4) X (set_d) X (set_mpz) X (copy_assign) X (copy_ctor)	\
  X (move_ctor) X (move_assign) X (swap_member) X (swap_std)		\
  X (flip_sign) X (set_binade4)

enum
{
#define X(name) OP_##name,
  MPF_OPS (X)
#undef X
  MPF_NOPS
};

static const char *const op_names[] = {
#define X(name) #name,
  MPF_OPS (X)
#undef X
};

/* Mantissas of the initial values, reused by set_mpz.  */
static fz_int pool[FZ_NREGS];

/* State printed on failure.  */
static int cur_step = -1;
static const fz_insn *cur_insn;
static MiniMPF before[FZ_NREGS];
static const MiniMPF *regs;

static long
shape_exp (unsigned sel, unsigned v)
{
  switch (sel % 4)
    {
    case 0: /* -128..127 */
      return (long) (int8_t) v;
    case 1: /* -8..7: equal exponents are common */
      return (long) ((int8_t) v >> 4);
    case 2: /* around the limits of the double range */
      return (v & 1 ? -1L : 1L) * (1000 + (long) (v >> 1));
    default: /* up to 2^15 in magnitude */
      return (long) (int8_t) v * 256;
    }
}

/* A finite double: raw bits (a non-finite one loses its exponent field
   and becomes subnormal), a small integer, a value in a narrow band of
   binades (so that products share exponents, as dot_product_simd4's fast
   path needs), or a subnormal or huge value.  */
static double
shape_double (uint64_t bits, unsigned sel, unsigned v)
{
  double d;
  const uint64_t sign_frac = bits & 0x800fffffffffffffULL;
  switch (sel % 4)
    {
    case 0:
      break;
    case 1:
      return (double) (int16_t) bits;
    case 2:
      bits = sign_frac | (uint64_t) (1023 + (int) (int8_t) v % 8) << 52;
      break;
    default:
      bits = sign_frac | ((v & 1) ? 0 : (uint64_t) 0x7fe << 52);
      break;
    }
  if ((bits >> 52 & 0x7ff) == 0x7ff)
    bits &= ~((uint64_t) 0x7ff << 52);
  memcpy (&d, &bits, sizeof d);
  return d;
}

static MiniMPF
make_mpf (const fz_int *m, long exp)
{
  MiniMPZ z;
  if (m->n)
    {
      mpz_import (z.get_mpz (), m->n, -1, sizeof m->limbs[0], 0, 0,
		  m->limbs);
      if (m->sign < 0)
	mpz_neg (z.get_mpz (), z.get_mpz ());
    }
  return MiniMPF (z, (int) exp);
}

static void
print_mpf (const char *label, const MiniMPF &x)
{
  void (*free_func) (void *, size_t);
  char *s = mpz_get_str (NULL, 16, x.Mantisse ().get_mpz ());
  mp_get_memory_functions (NULL, NULL, &free_func);
  fprintf (stderr, "  %s: %s0x%s * 2^%d\n", label, s[0] == '-' ? "-" : "",
	   s + (s[0] == '-'), x.Exponent ());
  free_func (s, strlen (s) + 1);
}

[[noreturn]] static void
fail (const char *fmt, ...)
{
  int i;
  char label[32];
  va_list ap;

  fprintf (stderr, "\nfuzz_minimpf: MiniMPF disagrees with exact arithmetic ");
  if (cur_step < 0)
    fprintf (stderr, "after loading the registers\n");
  else
    {
      fprintf (stderr, "at step %d\n", cur_step);
      fz_insn_print (op_names[cur_insn->op % MPF_NOPS], cur_insn);
      for (i = 0; i < FZ_NREGS; i++)
	{
	  snprintf (label, sizeof label, "before r%d", i);
	  print_mpf (label, before[i]);
	}
    }
  for (i = 0; i < FZ_NREGS; i++)
    {
      snprintf (label, sizeof label, "MiniMPF r%d", i);
      print_mpf (label, regs[i]);
      snprintf (label, sizeof label, "exact   r%d", i);
      ref_print (label, i);
    }
  fprintf (stderr, "  failed check: ");
  va_start (ap, fmt);
  vfprintf (stderr, fmt, ap);
  va_end (ap);
  fprintf (stderr, "\n");
  abort ();
}

template <size_t N>
static void
dot (MiniMPF *R, int d, const fz_insn *in, bool simd4)
{
  std::array<MiniMPF, N> A, B;
  int ia[N], ib[N];
  for (size_t k = 0; k < N; k++)
    {
      ia[k] = (int) ((in->imm >> (2 * k)) % FZ_NREGS);
      ib[k] = (int) ((in->imm >> (8 + 2 * k)) % FZ_NREGS);
      A[k] = R[ia[k]];
      B[k] = R[ib[k]];
    }
  if constexpr (N == 4)
    R[d] = simd4 ? dot_product_simd4 (A, B) : dot_product_fused (A, B);
  else
    R[d] = dot_product_fused (A, B);
  ref_dot (d, (int) N, ia, ib);
}

static void
exec (MiniMPF *R, const fz_insn *in)
{
  const int d = in->r[0] % FZ_NREGS, a = in->r[1] % FZ_NREGS;
  const int b = in->r[2] % FZ_NREGS, c = in->r[3] % FZ_NREGS;

  switch (in->op % MPF_NOPS)
    {
    case OP_add:
      R[d] = R[a] + R[b];
      ref_add (d, a, b);
      break;
    case OP_sub:
      R[d] = R[a] - R[b];
      ref_sub (d, a, b);
      break;
    case OP_mul:
      R[d] = R[a] * R[b];
      ref_mul (d, a, b);
      break;
    case OP_neg:
      R[d] = -R[a];
      ref_neg (d, a);
      break;
    case OP_add_assign: /* d == a gives x += x */
      R[d] += R[a];
      ref_add (d, d, a);
      break;
    case OP_sub_assign:
      R[d] -= R[a];
      ref_sub (d, d, a);
      break;
    case OP_mul_assign:
      R[d] *= R[a];
      ref_mul (d, d, a);
      break;
    case OP_fma:
      R[d] = fma (R[a], R[b], R[c]);
      ref_fma (d, a, b, c);
      break;
    case OP_dot1:
      dot<1> (R, d, in, false);
      break;
    case OP_dot2:
      dot<2> (R, d, in, false);
      break;
    case OP_dot3:
      dot<3> (R, d, in, false);
      break;
    case OP_dot4:
      dot<4> (R, d, in, false);
      break;
    case OP_dot_simd4:
      dot<4> (R, d, in, true);
      break;
    case OP_set_d:
      {
	const double x = shape_double (in->imm, in->r[4] >> 6, in->r[3]);
	R[d] = MiniMPF (x);
	ref_set_d (d, x);
	break;
      }
    case OP_set_mpz:
      {
	/* A mantissa from the initial values, or a shaped 64-bit one.  */
	fz_int m;
	const long e = shape_exp (in->r[2], in->r[3]);
	if (in->r[1] & 0x80)
	  m = pool[a];
	else
	  {
	    const long v = fz_simm (in);
	    m.sign = (v > 0) - (v < 0);
	    m.n = v != 0;
	    m.limbs[0] = v < 0 ? -(unsigned long) v : (unsigned long) v;
	  }
	R[d] = make_mpf (&m, e);
	ref_set_dyadic (d, m.sign, m.limbs, m.n, e);
	break;
      }
    case OP_copy_assign: /* d == a is self-assignment */
      R[d] = R[a];
      ref_copy (d, a);
      break;
    case OP_copy_ctor:
      {
	MiniMPF t (R[a]);
	R[d] = std::move (t);
	ref_copy (d, a);
	break;
      }
    /* A moved-from MiniMPF is zero: its MiniMPZ is mpz_init'ed and the
       move operations reset its exponent.  It stays in use afterwards, so
       a bad move (e.g. a stack-buffer pointer left dangling) shows up.  */
    case OP_move_ctor:
      {
	MiniMPF t (std::move (R[a]));
	R[d] = t;
	ref_move (d, a);
	break;
      }
    case OP_move_assign: /* d == a is self-move: no change */
      R[d] = std::move (R[a]);
      ref_move (d, a);
      break;
    case OP_swap_member:
      R[a].swap (R[b]);
      ref_swap (a, b);
      break;
    case OP_swap_std: /* the generic std::swap: one move ctor, two moves */
      std::swap (R[a], R[b]);
      ref_swap (a, b);
      break;
    case OP_flip_sign:
      R[d].FlipSign ();
      ref_neg (d, d);
      break;
    case OP_set_binade4:
      /* All four registers: doubles of one binade, or zeros.  The double
	 constructor gives every non-zero one the same exponent, so every
	 product of a dot product has the same exponent and single-limb
	 mantissas: dot_product_simd4's 128-bit path, which random
	 registers almost never reach with non-zero products.  */
      for (int k = 0; k < FZ_NREGS; k++)
	{
	  const uint64_t frac = (in->imm >> (16 * k)) & 0xffff;
	  double x = 1.0 + (double) frac / 65536.0;
	  x = std::ldexp (x, (int) (int8_t) in->r[4] % 64);
	  if (in->r[k] & 0x80)
	    x = -x;
	  if ((in->r[k] & 0x60) == 0x60)
	    x = 0.0;
	  R[k] = MiniMPF (x);
	  ref_set_d (k, x);
	}
      break;
    }
}

/* x <= value (lower) or x >= value (upper), exactly.  */
static bool
bounds_value (double x, int reg, bool lower)
{
  if (std::isnan (x))
    return false;
  if (std::isinf (x))
    return lower ? x < 0 : x > 0;
  return lower ? ref_cmp_d (reg, x) >= 0 : ref_cmp_d (reg, x) <= 0;
}

static void
check (const MiniMPF *R)
{
  int i, j;
  for (i = 0; i < FZ_NREGS; i++)
    {
      const mpz_t &m = R[i].Mantisse ().get_mpz ();
      const uint64_t *limbs = (const uint64_t *) mpz_limbs_read (m);
      if (!ref_equal_dyadic (i, mpz_sgn (m), limbs, mpz_size (m),
			     R[i].Exponent ()))
	fail ("value of r%d", i);
    }
  for (i = 0; i < FZ_NREGS; i++)
    {
      const int s = ref_sgn (i);
      if (R[i].Sign () != s || R[i].IsZero () != (s == 0)
	  || R[i].IsPositive () != (s > 0) || R[i].IsNegative () != (s < 0))
	fail ("Sign/IsZero/IsPositive/IsNegative of r%d (exact sign %d, "
	      "Sign () %d)", i, s, R[i].Sign ());
    }
  for (i = 0; i < FZ_NREGS; i++)
    for (j = 0; j < FZ_NREGS; j++)
      {
	const int c = ref_cmp (i, j);
	const int mc = R[i].compare (R[j]);
	if ((mc > 0) - (mc < 0) != c)
	  fail ("r%d.compare (r%d) = %d, exact sign %d", i, j, mc, c);
	if ((R[i] == R[j]) != (c == 0) || (R[i] != R[j]) != (c != 0)
	    || (R[i] < R[j]) != (c < 0) || (R[i] <= R[j]) != (c <= 0)
	    || (R[i] > R[j]) != (c > 0) || (R[i] >= R[j]) != (c >= 0))
	  fail ("a relational operator on r%d, r%d (exact sign %d)", i, j, c);
	if (c == 0 && i != j && R[i].hash () != R[j].hash ())
	  fail ("r%d == r%d but their hashes differ", i, j);
      }
  for (i = 0; i < FZ_NREGS; i++)
    {
      const double e = R[i].Estimate ();
      if (std::isnan (e))
	fail ("r%d.Estimate () is NaN", i);
      if (std::isinf (e))
	{
	  /* Only a value beyond the double range may overflow.  */
	  const double edge = e > 0 ? DBL_MAX : -DBL_MAX;
	  if (e > 0 ? ref_cmp_d (i, edge) <= 0 : ref_cmp_d (i, edge) >= 0)
	    fail ("r%d.Estimate () = %a but the value is within the double "
		  "range", i, e);
	  continue;
	}
      const double lo = R[i].LowerBound (), hi = R[i].UpperBound ();
      if (!bounds_value (lo, i, true))
	fail ("r%d.LowerBound () = %a is above the value (Estimate () = %a)",
	      i, lo, e);
      if (!bounds_value (hi, i, false))
	fail ("r%d.UpperBound () = %a is below the value (Estimate () = %a)",
	      i, hi, e);
    }
}

static void
cap (MiniMPF *R)
{
  for (int i = 0; i < FZ_NREGS; i++)
    if (mpz_size (R[i].Mantisse ().get_mpz ()) > FZ_REG_LIMBS
	|| std::labs ((long) R[i].Exponent ()) > (1L << 16))
      {
	R[i] = MiniMPF ();
	ref_set_d (i, 0.0);
      }
}

static void
load (fz_reader *rd, MiniMPF *R, int i)
{
  const uint8_t t = fz_u8 (rd);
  if (t & 1)
    {
      const uint64_t bits = fz_u64 (rd);
      const double x = shape_double (bits, 0, 0);
      pool[i].sign = 0;
      pool[i].n = 0;
      R[i] = MiniMPF (x);
      ref_set_d (i, x);
    }
  else
    {
      fz_read_int (rd, &pool[i]);
      const long e = shape_exp (t >> 1, fz_u8 (rd));
      R[i] = make_mpf (&pool[i], e);
      ref_set_dyadic (i, pool[i].sign, pool[i].limbs, pool[i].n, e);
    }
}

extern "C" int
LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
  fz_reader rd = { data, size };
  fz_insn in;
  MiniMPF R[FZ_NREGS];

  regs = R;
  cur_step = -1;
  ref_init ();
  for (int i = 0; i < FZ_NREGS; i++)
    load (&rd, R, i);
  check (R);
  cap (R);

  for (int step = 0; step < FZ_MAX_STEPS && fz_read_insn (&rd, &in); step++)
    {
      for (int i = 0; i < FZ_NREGS; i++)
	before[i] = R[i];
      cur_step = step;
      cur_insn = &in;
      exec (R, &in);
      check (R);
      cap (R);
    }
  return 0;
}
