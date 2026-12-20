/*

Copyright 2012, Free Software Foundation, Inc.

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

#include <limits.h>
#include <stdlib.h>
#include <stdio.h>

#include "testutils.h"

#define MAXBITS 400
#define COUNT 10000

/* Called when g is supposed to be gcd(a,b), and g = s a + t b. */
static int
gcdext_valid_p (const mpz_t a, const mpz_t b,
		const mpz_t g, const mpz_t s, const mpz_t t)
{
  mpz_t ta, tb, r;

  /* It's not clear that gcd(0,0) is well defined, but we allow it and
     require that gcd(0,0) = 0. */
  if (mpz_sgn (g) < 0)
    return 0;

  if (mpz_sgn (a) == 0)
    {
      /* Must have g == abs (b). Any value for s is in some sense "correct",
	 but it makes sense to require that s == 0, t = sgn (b)*/
      return mpz_cmpabs (g, b) == 0
	&& mpz_sgn (s) == 0 && mpz_cmp_si (t, mpz_sgn (b)) == 0;
    }
  else if (mpz_sgn (b) == 0)
    {
      /* Must have g == abs (a), s == sign (a), t = 0 */
      return mpz_cmpabs (g, a) == 0
	&& mpz_cmp_si (s, mpz_sgn (a)) == 0 && mpz_sgn (t) == 0;
    }

  if (mpz_sgn (g) <= 0)
    return 0;

  mpz_init (ta);
  mpz_init (tb);
  mpz_init (r);

  mpz_mul (ta, s, a);
  mpz_mul (tb, t, b);
  mpz_add (ta, ta, tb);

  if (mpz_cmp (ta, g) != 0)
    {
    fail:
      mpz_clear (ta);
      mpz_clear (tb);
      mpz_clear (r);
      return 0;
    }
  mpz_tdiv_qr (ta, r, a, g);
  if (mpz_sgn (r) != 0)
    goto fail;

  mpz_tdiv_qr (tb, r, b, g);
  if (mpz_sgn (r) != 0)
    goto fail;

  /* The cofactors GMP's manual specifies, which are unique: normally
     |s| < |b|/(2g) and |t| < |a|/(2g); exceptions: if |a| = |b|, then
     s = 0 and t = sgn(b); otherwise s = sgn(a) if |b| = 2g, and t = sgn(b)
     if |a| = 2g.  (mini-gmp used to return s = -sgn(a) when |b| = 2g; found
     by fuzz/fuzz_mpz.)  */
  if (mpz_cmpabs (a, b) == 0)
    {
      if (mpz_sgn (s) != 0 || mpz_cmp_si (t, mpz_sgn (b)) != 0)
	goto fail;
    }
  else
    {
      if (mpz_cmpabs_ui (tb, 2) == 0)
	{
	  if (mpz_cmp_si (s, mpz_sgn (a)) != 0)
	    goto fail;
	}
      else
	{
	  mpz_mul_2exp (r, s, 1);
	  if (mpz_cmpabs (r, tb) >= 0)
	    goto fail;
	}
      if (mpz_cmpabs_ui (ta, 2) == 0)
	{
	  if (mpz_cmp_si (t, mpz_sgn (b)) != 0)
	    goto fail;
	}
      else
	{
	  mpz_mul_2exp (r, t, 1);
	  if (mpz_cmpabs (r, ta) >= 0)
	    goto fail;
	}
    }

  mpz_clear (ta);
  mpz_clear (tb);
  mpz_clear (r);

  return 1;
}

static void
check_gcdext (const mpz_t a, const mpz_t b)
{
  mpz_t g, s, t, s2;

  mpz_init (g);
  mpz_init (s);
  mpz_init (t);
  mpz_init (s2);
  mpz_gcdext (g, s, t, a, b);
  if (!gcdext_valid_p (a, b, g, s, t))
    {
      fprintf (stderr, "mpz_gcdext failed:\n");
      dump ("a", a);
      dump ("b", b);
      dump ("g", g);
      dump ("s", s);
      dump ("t", t);
      abort ();
    }
  /* t = NULL gives the same s.  */
  mpz_gcdext (g, s2, NULL, a, b);
  if (mpz_cmp (s, s2))
    {
      fprintf (stderr, "mpz_gcdext with t = NULL failed:\n");
      dump ("a", a);
      dump ("b", b);
      dump ("s", s);
      dump ("s2", s2);
      abort ();
    }
  mpz_clear (g);
  mpz_clear (s);
  mpz_clear (t);
  mpz_clear (s2);
}

/* Every small pair, so the exceptional cases of the cofactor rules
   (|a| = |b|, |a| = 2g, |b| = 2g, zeros) are all covered.  */
static void
test_gcdext_small (void)
{
  long i, j;
  mpz_t a, b;

  mpz_init (a);
  mpz_init (b);
  for (i = -70; i <= 70; i++)
    for (j = -70; j <= 70; j++)
      {
	mpz_set_si (a, i);
	mpz_set_si (b, j);
	check_gcdext (a, b);
	/* The same shapes with multi-limb values.  */
	mpz_mul_2exp (a, a, 3 * mp_bits_per_limb + 5);
	mpz_mul_2exp (b, b, 3 * mp_bits_per_limb + 5);
	check_gcdext (a, b);
      }
  mpz_clear (a);
  mpz_clear (b);
}

/* mpz_gcd_ui (g, u, 0): the gcd is |u|; GMP returns it when it fits in an
   unsigned long, and 0 otherwise.  mini-gmp used to return 0 whenever
   v = 0 (found by fuzz/fuzz_mpz).  */
static void
test_gcd_ui_zero (void)
{
  static const char *const values[] = {
    "0", "1", "-1", "c", "-c", "ffffffffffffffff", "-ffffffffffffffff",
    "10000000000000000", "-123456789abcdef0123456789"
  };
  unsigned i;
  mpz_t u, g, au;

  mpz_init (u);
  mpz_init (g);
  mpz_init (au);
  for (i = 0; i < sizeof values / sizeof values[0]; i++)
    {
      unsigned long want, got, got_null;
      mpz_set_str (u, values[i], 16);
      mpz_abs (au, u);
      want = mpz_fits_ulong_p (au) ? mpz_get_ui (au) : 0;
      mpz_set_si (g, -3);
      got = mpz_gcd_ui (g, u, 0);
      got_null = mpz_gcd_ui (NULL, u, 0);
      if (got != want || got_null != want || mpz_cmp (g, au))
	{
	  fprintf (stderr, "mpz_gcd_ui (g, u, 0) failed: got %lu (NULL: %lu), "
		   "want %lu\n", got, got_null, want);
	  dump ("u", u);
	  dump ("g", g);
	  abort ();
	}
    }
  mpz_clear (u);
  mpz_clear (g);
  mpz_clear (au);
}

/* Modulo +-1 (the zero ring) every u is invertible and the inverse is 0,
   as GMP's manual specifies.  mini-gmp used to return 0 (found by
   fuzz/fuzz_mpz).  */
static void
test_invert_unit_modulus (void)
{
  static const char *const values[] = {
    "0", "1", "-1", "2", "-7", "123456789abcdef0123456789"
  };
  unsigned i;
  int sign;
  mpz_t u, m, r;

  mpz_init (u);
  mpz_init (m);
  mpz_init (r);
  for (sign = -1; sign <= 1; sign += 2)
    for (i = 0; i < sizeof values / sizeof values[0]; i++)
      {
	mpz_set_str (u, values[i], 16);
	mpz_set_si (m, sign);
	mpz_set_si (r, 99);
	if (!mpz_invert (r, u, m) || mpz_sgn (r) != 0)
	  {
	    fprintf (stderr, "mpz_invert modulo %d failed:\n", sign);
	    dump ("u", u);
	    dump ("r", r);
	    abort ();
	  }
	/* In place: r aliases u.  */
	mpz_set (r, u);
	if (!mpz_invert (r, r, m) || mpz_sgn (r) != 0)
	  {
	    fprintf (stderr, "mpz_invert (r, r, %d) failed:\n", sign);
	    dump ("u", u);
	    abort ();
	  }
      }
  mpz_clear (u);
  mpz_clear (m);
  mpz_clear (r);
}

void
testmain (int argc, char **argv)
{
  unsigned i;
  mpz_t a, b, g, s, t;

  test_gcdext_small ();
  test_gcd_ui_zero ();
  test_invert_unit_modulus ();

  mpz_init (a);
  mpz_init (b);
  mpz_init (g);
  mpz_init (s);
  mpz_init (t);

  for (i = 0; i < COUNT; i++)
    {
      mini_random_op3 (OP_GCD, MAXBITS, a, b, s);
      mpz_gcd (g, a, b);
      if (mpz_cmp (g, s))
	{
	  fprintf (stderr, "mpz_gcd failed:\n");
	  dump ("a", a);
	  dump ("b", b);
	  dump ("r", g);
	  dump ("ref", s);
	  abort ();
	}
    }

  for (i = 0; i < COUNT; i++)
    {
      unsigned flags;
      mini_urandomb (a, 32);
      flags = mpz_get_ui (a);
      mini_rrandomb (a, MAXBITS);
      mini_rrandomb (b, MAXBITS);

      if (flags % 37 == 0)
	mpz_mul (a, a, b);
      if (flags % 37 == 1)
	mpz_mul (b, a, b);

      if (flags & 1)
	mpz_neg (a, a);
      if (flags & 2)
	mpz_neg (b, b);

      mpz_gcdext (g, s, t, a, b);
      if (!gcdext_valid_p (a, b, g, s, t))
	{
	  fprintf (stderr, "mpz_gcdext failed:\n");
	  dump ("a", a);
	  dump ("b", b);
	  dump ("g", g);
	  dump ("s", s);
	  dump ("t", t);
	  abort ();
	}

      mpz_gcd (s, a, b);
      if (mpz_cmp (g, s))
	{
	  fprintf (stderr, "mpz_gcd failed:\n");
	  dump ("a", a);
	  dump ("b", b);
	  dump ("r", g);
	  dump ("ref", s);
	  abort ();
	}
    }
  mpz_clear (a);
  mpz_clear (b);
  mpz_clear (g);
  mpz_clear (s);
  mpz_clear (t);
}
