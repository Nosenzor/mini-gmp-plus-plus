/*

Copyright 2012, 2014, 2016, Free Software Foundation, Inc.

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

#include <assert.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "testutils.h"

#define MAXBITS 400
#define COUNT 100

void
my_mpz_mul (mpz_t r, mpz_srcptr a,  mpz_srcptr b)
{
  mp_limb_t *tp;
  mp_size_t tn, an, bn;

  an = mpz_size (a);
  bn = mpz_size (b);

  assert (an > 0);
  assert (bn > 0);

  tn = an + bn;
  tp = mpz_limbs_write (r, tn);
  if (an > bn)
    mpn_mul (tp, mpz_limbs_read (a), an, mpz_limbs_read (b), bn);
  else
    mpn_mul (tp, mpz_limbs_read (b), bn, mpz_limbs_read (a), an);

  if (mpz_sgn (a) != mpz_sgn(b))
    tn = - tn;

  mpz_limbs_finish (r, tn);
}

/* mpz_realloc2 shrinking a heap-allocated value to the size of the mpz stack
   buffer used to keep the heap block while recording the buffer's size, so
   mpz_clear never freed it (testutils' leak check catches it; found by
   fuzz/fuzz_mpz).  */
static void
test_realloc2_shrink (void)
{
  mpz_t x, ref;

  mpz_init (x);
  mpz_init (ref);

  /* Too small for the value: it becomes 0.  */
  mpz_setbit (x, 20 * mp_bits_per_limb);
  mpz_realloc2 (x, mp_bits_per_limb);
  if (mpz_sgn (x) != 0)
    {
      fprintf (stderr, "mpz_realloc2 did not clear x.\n");
      abort ();
    }
  mpz_set_ui (x, 5);
  if (mpz_cmp_ui (x, 5))
    {
      fprintf (stderr, "mpz_set_ui after mpz_realloc2 failed.\n");
      abort ();
    }
  mpz_clear (x);

  /* Large enough for the value: it is kept.  */
  mpz_init (x);
  mpz_setbit (x, 20 * mp_bits_per_limb);
  mpz_set_str (ref, "123456789abcdef0123456789abcdef0123456789abcdef", 16);
  mpz_set (x, ref);
  mpz_realloc2 (x, 4 * mp_bits_per_limb);
  if (mpz_cmp (x, ref))
    {
      fprintf (stderr, "mpz_realloc2 lost the value.\n");
      dump ("x", x);
      dump ("ref", ref);
      abort ();
    }
  /* Growing again afterwards works.  */
  mpz_mul_2exp (x, x, 12 * mp_bits_per_limb);
  mpz_mul_2exp (ref, ref, 12 * mp_bits_per_limb);
  if (mpz_cmp (x, ref))
    {
      fprintf (stderr, "growing after mpz_realloc2 failed.\n");
      abort ();
    }
  mpz_realloc2 (x, 1);
  mpz_clear (x);
  mpz_clear (ref);
}

void
testmain (int argc, char **argv)
{
  unsigned i;
  mpz_t a, b, res, ref;

  mpz_init (a);
  mpz_init (b);
  mpz_init (res);
  mpz_init (ref);

  test_realloc2_shrink ();

  for (i = 0; i < COUNT; i++)
    {
      mini_random_op3 (OP_MUL, MAXBITS, a, b, ref);
      if (mpz_sgn(ref) == 0)
	/* my_mpz_mul requires a != 0, b != 0 */
	continue;
      my_mpz_mul (res, a, b);
      if (mpz_cmp (res, ref))
	{
	  fprintf (stderr, "my_mpz_mul failed:\n");
	  dump ("a", a);
	  dump ("b", b);
	  dump ("r", res);
	  dump ("ref", ref);
	  abort ();
	}
      /* The following test exploits a side-effect of my_mpz_mul: res
	 points to a buffer with at least an+bn limbs, and the limbs
	 above the result are zeroed. */
      if (mpz_size (b) > 0 && mpz_getlimbn (res, mpz_size(a)) != mpz_limbs_read (res) [mpz_size(a)])
	{
	  fprintf (stderr, "getlimbn - limbs_read differ.\n");
	  abort ();
	}
      if ((i % 4 == 0) && mpz_size (res) > 1)
	{
	  mpz_realloc2 (res, 1);
	  if (mpz_cmp_ui (res, 0))
	    {
	      fprintf (stderr, "mpz_realloc2 did not clear res.\n");
	      abort ();
	    }
	  mpz_limbs_finish (ref, 0);
	  if (mpz_cmp_d (ref, 0))
	    {
	      fprintf (stderr, "mpz_limbs_finish did not clear res.\n");
	      abort ();
	    }
	}
    }
  mpz_clear (a);
  mpz_clear (b);
  mpz_clear (res);
  mpz_clear (ref);
}
