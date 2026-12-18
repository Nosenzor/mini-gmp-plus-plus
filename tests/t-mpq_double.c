/* Test mpq_set_d.

Copyright 2001-2003, 2005, 2013, 2018 Free Software Foundation, Inc.

This file is part of the GNU MP Library test suite.

The GNU MP Library test suite is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 3 of the License,
or (at your option) any later version.

The GNU MP Library test suite is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General
Public License for more details.

You should have received a copy of the GNU General Public License along with
the GNU MP Library test suite.  If not, see https://www.gnu.org/licenses/.  */

#include <math.h>
#include <float.h>
#include <limits.h>
#include <string.h>

#include "testutils.h"
#include "../mini-mpq.h"

#define COUNT 2000

mp_bitcnt_t
mpz_mantissasizeinbits (const mpz_t z)
{
  return ! mpz_cmp_ui (z, 0) ? 0 :
    mpz_sizeinbase (z, 2) - mpz_scan1 (z, 0);
}

int
mpz_abspow2_p (const mpz_t z)
{
  return mpz_mantissasizeinbits (z) == 1;
}

mp_bitcnt_t
mpq_mantissasizeinbits (const mpq_t q)
{
  if (! mpz_abspow2_p (mpq_denref (q)))
    return ~ (mp_bitcnt_t) 0;

  return mpz_mantissasizeinbits (mpq_numref (q));
}

#if defined(DBL_MANT_DIG) && FLT_RADIX == 2
int
mpz_get_d_exact_p (const mpz_t z)
{
  return mpz_mantissasizeinbits (z) <= DBL_MANT_DIG;
}

int
mpq_get_d_exact_p (const mpq_t q)
{
  return mpq_mantissasizeinbits (q) <= DBL_MANT_DIG;
}
#define HAVE_EXACT_P 1
#endif

void
check_random (void)
{
  unsigned i;
  mpz_t x;
  mpq_t y, z;

  mpz_init (x);
  mpq_init (y);
  mpq_init (z);

  for (i = 0; i < COUNT; i++)
    {
      /* Use volatile, to avoid extended precision in floating point
	 registers, e.g., on m68k and 80387. */
      volatile double d, f;
      unsigned long m;
      int e, c;

      mini_rrandomb (x, CHAR_BIT * sizeof (unsigned long));
      m = mpz_get_ui (x);
      mini_urandomb (x, 8);
      e = mpz_get_ui (x) - 128;

      d = ldexp ((double) m, e);
      mpq_set_d (y, d);
      f = mpq_get_d (y);
      if (f != d)
	{
	  fprintf (stderr, "mpq_set_d/mpq_get_d failed:\n");
	  goto dumperror;
	}

      d = - d;
      mpq_neg (y, y);

      mpq_set_d (z, d);
      f = mpq_get_d (z);
      if (f != d || !mpq_equal (y, z))
	{
	  fprintf (stderr, "mpq_set_d/mpq_get_d failed:\n");
	dumperror:
	  dump ("ny", mpq_numref (y));
	  dump ("dy", mpq_denref (y));
	  fprintf (stderr, "m = %lx, e = %i\n", m, e);
	  fprintf (stderr, "d = %.35g\n", d);
	  fprintf (stderr, "f = %.35g\n", f);
	  fprintf (stderr, "f - d = %.35g\n", f - d);
	  abort ();
	}

      mini_rrandomb (x, CHAR_BIT * sizeof (unsigned long));
      m = mpz_get_ui (x);
      mini_urandomb (x, 8);
      e = mpz_get_ui (x) - 128;

      d = ldexp ((double) m, e);
      mpq_set_d (y, d);

      if (i == 0)
	mpq_neg (z, y);

      mpq_add (y, y, z);
      mpq_set_d (z, mpq_get_d (y));
      f = mpq_get_d (z);
      c = mpq_cmp (y, z);

#if defined(HAVE_EXACT_P)
      if (mpq_get_d_exact_p (y) ? c != 0 : (f > 0 ? c <= 0 : c >= 0))
#else
      if (f > 0 ? c < 0 : c > 0)
#endif
	{
	  fprintf (stderr, "mpq_get_d/mpq_set_d failed: %i %i\n", i, c);
	  goto dumperror;
	}
    }

  mpz_clear (x);
  mpq_clear (y);
  mpq_clear (z);
}


void
check_data (void)
{
  static const struct {
    double        y;
    long int      n;
    unsigned long d;
  } data[] = {
    {  0.0,  0, 1 },
    {  1.0,  1, 1 },
    { -1.0, -1, 1 },
    { -1.5, -3, 2 },
    {-1.25, -5, 4 },
    {0.125,  1, 8 },

    {24685,24685,1},
    {-9876,-9876,1},
    {463.5,  927,2},

    {1234.5/8192,  2469, 16384 },
    {-543.0/1024,  -543,  1024 },
    {9876.5/ 512, 19753,  1024 },
    {9753.0/ 128,  9753,   128 },
    {-789.0/  32,  -789,    32 },
    {4.580078125,  2345,   512 },
  };

  mpq_t    x, r;
  unsigned i;
  double d;

  mpq_init (x);
  mpq_init (r);

  for (i = 0; i < numberof (data); i++)
    {
      mpq_set_d (x, data[i].y);
      mpq_set_si (r, data[i].n, data[i].d);
      mpq_canonicalize (r);
      if (!mpq_equal (x, r))
	{
	  fprintf (stderr, "mpq_set_d failed: %li / %lu != %g\n", data[i].n, data[i].d, data[i].y);
	  abort ();
	}
      d = mpq_get_d (r);
      if (d != data[i].y)
	{
	  fprintf (stderr, "mpq_get_d failed: %li / %lu != %g\n", data[i].n, data[i].d, data[i].y);
	  abort ();
	}
    }

  mpq_clear (x);
  mpq_clear (r);
}

/* mpq_get_d truncates, as GMP does, also when the result is subnormal or
   underflows (then +0.0, as GMP).  mini-mpq used to scale with repeated
   multiplications, which round to nearest in the subnormal range, so
   results could round up and negative ones became -0.0 (found by
   fuzz/fuzz_mpq).  */
static void
check_subnormal (void)
{
  static const struct {
    /* num = sign * (2^num_pow - num_sub), den = den_mul * 2^den_pow */
    int sign; unsigned num_pow; unsigned long num_sub;
    unsigned long den_mul; unsigned den_pow;
    /* expected = sign * want_mant * 2^want_exp, or 0 if want_mant == 0 */
    double want_mant; int want_exp;
  } data[] = {
    /* 2^-1024 - 2^-1152: just below a power of two, subnormal.  */
    { 1, 128, 1, 1, 1152, 1125899906842623.0 /* 2^50 - 1 */, -1074 },
    { -1, 128, 1, 1, 1152, 1125899906842623.0, -1074 },
    /* 2^-1060 / 3: 5461.33... units of 2^-1074.  */
    { 1, 0, 0, 3, 1060, 5461.0, -1074 },
    /* Just below DBL_MIN: the largest subnormal.  */
    { 1, 53, 1, 1, 1075, 4503599627370495.0 /* 2^52 - 1 */, -1074 },
    /* Underflow: +0.0 for either sign.  */
    { 1, 0, 0, 1, 1200, 0.0, 0 },
    { -1, 0, 0, 1, 1200, 0.0, 0 },
    { -1, 0, 0, 3, 1074, 0.0, 0 },
    /* Small but normal: 2^-1000 / 3, truncated to 53 bits.  */
    { 1, 0, 0, 3, 1000, 0.33333333333333331 /* 1/3 truncated */, -1000 },
    { -1, 0, 0, 3, 1000, 0.33333333333333331, -1000 },
  };
  unsigned i;
  mpq_t q;

  mpq_init (q);
  for (i = 0; i < sizeof data / sizeof data[0]; i++)
    {
      double got, want;
      mpz_set_ui (mpq_numref (q), 0);
      mpz_setbit (mpq_numref (q), data[i].num_pow);
      mpz_sub_ui (mpq_numref (q), mpq_numref (q), data[i].num_sub);
      if (data[i].sign < 0)
	mpz_neg (mpq_numref (q), mpq_numref (q));
      mpz_set_ui (mpq_denref (q), data[i].den_mul);
      mpz_mul_2exp (mpq_denref (q), mpq_denref (q), data[i].den_pow);
      mpq_canonicalize (q);

      want = data[i].sign * ldexp (data[i].want_mant, data[i].want_exp);
      if (data[i].want_mant == 0.0)
	want = 0.0;
      got = mpq_get_d (q);
      /* Bit for bit: the value and the sign of a zero.  */
      if (memcmp (&got, &want, sizeof got) != 0)
	{
	  fprintf (stderr, "mpq_get_d failed for a tiny value (case %u):\n"
		   "  got %a, want %a\n", i, got, want);
	  dump ("num", mpq_numref (q));
	  dump ("den", mpq_denref (q));
	  abort ();
	}
    }
  mpq_clear (q);
}

void
testmain (int argc, char *argv[])
{
  check_data ();
  check_random ();
  check_subnormal ();
}
