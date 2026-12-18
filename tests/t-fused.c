/* Regression tests for the mini-gmp-plus-plus fused small-linear-algebra
   primitives: mpz_mul_add_mul, mpz_mul_sub_mul and mpz_dot_product.

Copyright 2026 Free Software Foundation, Inc.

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
#include <string.h>

#include "testutils.h"

/* Spans the 32-limb (2048-bit) stack-scratch cap of the fused primitives so
   that both the fast path and the generic path are exercised. */
#define MAXBITS 1400
#define COUNT 3000
#define DOT_TERMS 9

static void
check (const char *name, const mpz_t got, const mpz_t ref,
       const mpz_t a, const mpz_t b, const mpz_t c, const mpz_t d)
{
  if (mpz_cmp (got, ref) != 0)
    {
      fprintf (stderr, "%s failed:\n", name);
      dump ("a", a);
      dump ("b", b);
      dump ("c", c);
      dump ("d", d);
      dump ("r", got);
      dump ("ref", ref);
      abort ();
    }
}

/* r = a*b + c*d, or a*b - c*d, computed the long way. */
static void
reference (mpz_t ref, const mpz_t a, const mpz_t b,
	   const mpz_t c, const mpz_t d, int sub)
{
  mpz_t t, u;
  mpz_init (t);
  mpz_init (u);
  mpz_mul (t, a, b);
  mpz_mul (u, c, d);
  if (sub)
    mpz_sub (ref, t, u);
  else
    mpz_add (ref, t, u);
  mpz_clear (t);
  mpz_clear (u);
}

static void
test_mul_aors_mul (void)
{
  mpz_t a, b, c, d, res, ref;
  unsigned i;

  mpz_init (a); mpz_init (b); mpz_init (c); mpz_init (d);
  mpz_init (res); mpz_init (ref);

  for (i = 0; i < COUNT; i++)
    {
      int sub = i & 1;

      mini_urandomb (a, 1 + i % MAXBITS);
      mini_urandomb (b, 1 + (i * 7) % MAXBITS);
      mini_urandomb (c, 1 + (i * 13) % MAXBITS);
      mini_urandomb (d, 1 + (i * 29) % MAXBITS);
      if (i & 2) mpz_neg (a, a);
      if (i & 4) mpz_neg (b, b);
      if (i & 8) mpz_neg (c, c);
      if (i & 16) mpz_neg (d, d);

      /* Occasionally force one or both products to zero. */
      if (i % 61 == 0) mpz_set_ui (a, 0);
      if (i % 79 == 0) mpz_set_ui (d, 0);

      reference (ref, a, b, c, d, sub);
      if (sub)
	mpz_mul_sub_mul (res, a, b, c, d);
      else
	mpz_mul_add_mul (res, a, b, c, d);
      check (sub ? "mpz_mul_sub_mul" : "mpz_mul_add_mul", res, ref, a, b, c, d);

      /* r aliasing each operand in turn must give the same answer. */
      {
	int which;
	for (which = 0; which < 4; which++)
	  {
	    mpz_t A, B, C, D;
	    mpz_ptr target;
	    mpz_init_set (A, a); mpz_init_set (B, b);
	    mpz_init_set (C, c); mpz_init_set (D, d);
	    target = (which == 0) ? A : (which == 1) ? B : (which == 2) ? C : D;
	    if (sub)
	      mpz_mul_sub_mul (target, A, B, C, D);
	    else
	      mpz_mul_add_mul (target, A, B, C, D);
	    check ("fused aliasing", target, ref, a, b, c, d);
	    mpz_clear (A); mpz_clear (B); mpz_clear (C); mpz_clear (D);
	  }
      }
    }

  /* Exact cancellation: a*b - a*b must be exactly zero. */
  for (i = 0; i < 200; i++)
    {
      mini_urandomb (a, 1 + i % MAXBITS);
      mini_urandomb (b, 1 + (i * 11) % MAXBITS);
      if (i & 1) mpz_neg (a, a);
      mpz_mul_sub_mul (res, a, b, a, b);
      if (mpz_sgn (res) != 0)
	{
	  fprintf (stderr, "mpz_mul_sub_mul cancellation failed:\n");
	  dump ("a", a);
	  dump ("b", b);
	  dump ("r", res);
	  abort ();
	}
      /* Reversed factors denote the same product. */
      mpz_mul_sub_mul (res, a, b, b, a);
      if (mpz_sgn (res) != 0)
	{
	  fprintf (stderr, "mpz_mul_sub_mul cancellation (swapped) failed:\n");
	  dump ("a", a);
	  dump ("b", b);
	  dump ("r", res);
	  abort ();
	}
    }

  mpz_clear (a); mpz_clear (b); mpz_clear (c); mpz_clear (d);
  mpz_clear (res); mpz_clear (ref);
}

/* z = (neg ? -v : v) for a single limb v.  Avoids mpz_set_ui, whose
   unsigned long is only 32 bits on LLP64 platforms.  For v == 0 a stale
   nonzero limb is left behind, as after arithmetic that reaches zero, so a
   fast path that reads the limb of a zero operand is caught. */
static void
set_limb (mpz_t z, mp_limb_t v, int neg)
{
  mp_ptr p = mpz_limbs_write (z, 1);
  p[0] = v == 0 ? ~(mp_limb_t) 0 : v;
  mpz_limbs_finish (z, v == 0 ? 0 : (neg ? -1 : 1));
}

/* Checks a*b +/- c*d for the given limbs and sign pattern against the
   reference, both into a separate result and with r aliasing each input. */
static void
check_single_limb (mp_limb_t a0, mp_limb_t b0, mp_limb_t c0, mp_limb_t d0,
		   unsigned signs, int sub, mpz_t a, mpz_t b, mpz_t c,
		   mpz_t d, mpz_t res, mpz_t ref)
{
  int which;

  set_limb (a, a0, signs & 1);
  set_limb (b, b0, signs & 2);
  set_limb (c, c0, signs & 4);
  set_limb (d, d0, signs & 8);

  reference (ref, a, b, c, d, sub);
  if (sub)
    mpz_mul_sub_mul (res, a, b, c, d);
  else
    mpz_mul_add_mul (res, a, b, c, d);
  check (sub ? "single-limb mpz_mul_sub_mul" : "single-limb mpz_mul_add_mul",
	 res, ref, a, b, c, d);

  for (which = 0; which < 4; which++)
    {
      mpz_t A, B, C, D;
      mpz_ptr target;
      mpz_init_set (A, a); mpz_init_set (B, b);
      mpz_init_set (C, c); mpz_init_set (D, d);
      target = (which == 0) ? A : (which == 1) ? B : (which == 2) ? C : D;
      if (sub)
	mpz_mul_sub_mul (target, A, B, C, D);
      else
	mpz_mul_add_mul (target, A, B, C, D);
      check ("single-limb fused aliasing", target, ref, a, b, c, d);
      mpz_clear (A); mpz_clear (B); mpz_clear (C); mpz_clear (D);
    }
}

/* All four operands of at most one limb: the shape of every 2x2 minor of a
   matrix with word-sized entries.  The random test above almost never draws
   it, so it is covered here on its own, with edge-case limbs (carries into a
   third result limb, products that cancel exactly, top bit set) and every
   sign combination. */
static void
test_mul_aors_mul_single_limb (void)
{
  static const mp_limb_t edge[] = {
    0, 1, 2, 3,
    0xffffffffUL,				/* 2^32 - 1 */
    (mp_limb_t) 1 << 32,
    ((mp_limb_t) 1 << 63) - 1,
    (mp_limb_t) 1 << 63,
    ((mp_limb_t) 1 << 63) + 1,
    ~(mp_limb_t) 1,				/* 2^64 - 2 */
    ~(mp_limb_t) 0,				/* 2^64 - 1 */
  };
  const unsigned nedge = sizeof (edge) / sizeof (edge[0]);
  mpz_t a, b, c, d, res, ref, t;
  unsigned i, j, k, l, signs;

  mpz_init (a); mpz_init (b); mpz_init (c); mpz_init (d);
  mpz_init (res); mpz_init (ref); mpz_init (t);

  for (i = 0; i < nedge; i++)
    for (j = 0; j < nedge; j++)
      for (k = 0; k < nedge; k++)
	for (l = 0; l < nedge; l++)
	  for (signs = 0; signs < 16; signs++)
	    check_single_limb (edge[i], edge[j], edge[k], edge[l], signs,
			       (i + j + k + l + signs) & 1,
			       a, b, c, d, res, ref);

  /* Random limbs, uniform and with long runs of ones and zeros. */
  for (i = 0; i < COUNT; i++)
    {
      mp_limb_t x[4];
      for (k = 0; k < 4; k++)
	{
	  if (i & 1)
	    mini_rrandomb (t, 1 + (i * (k + 3)) % (sizeof (mp_limb_t) * CHAR_BIT));
	  else
	    mini_urandomb (t, 1 + (i * (k + 3)) % (sizeof (mp_limb_t) * CHAR_BIT));
	  x[k] = mpz_size (t) ? mpz_getlimbn (t, 0) : 0;
	}
      check_single_limb (x[0], x[1], x[2], x[3], i & 15, (i >> 4) & 1,
			 a, b, c, d, res, ref);
      /* Equal products from different factorizations must cancel. */
      check_single_limb (x[0], x[1], x[1], x[0], i & 15, 1,
			 a, b, c, d, res, ref);
    }

  mpz_clear (a); mpz_clear (b); mpz_clear (c); mpz_clear (d);
  mpz_clear (res); mpz_clear (ref); mpz_clear (t);
}

static void
test_dot_product (void)
{
  mpz_t u[DOT_TERMS], v[DOT_TERMS];
  mpz_srcptr up[DOT_TERMS], vp[DOT_TERMS];
  mpz_t res, ref;
  unsigned i, k;

  for (k = 0; k < DOT_TERMS; k++)
    {
      mpz_init (u[k]);
      mpz_init (v[k]);
      up[k] = u[k];
      vp[k] = v[k];
    }
  mpz_init (res);
  mpz_init (ref);

  for (i = 0; i < COUNT; i++)
    {
      size_t n = 1 + i % DOT_TERMS;

      for (k = 0; k < n; k++)
	{
	  mini_urandomb (u[k], 1 + (i + 3 * k) % MAXBITS);
	  mini_urandomb (v[k], 1 + (i + 5 * k) % MAXBITS);
	  if ((i + k) & 1) mpz_neg (u[k], u[k]);
	  if ((i + k) & 2) mpz_neg (v[k], v[k]);
	  /* Sprinkle in zero terms. */
	  if ((i + k) % 37 == 0) mpz_set_ui (u[k], 0);
	}

      mpz_set_ui (ref, 0);
      for (k = 0; k < n; k++)
	mpz_addmul (ref, u[k], v[k]);

      mpz_dot_product (res, n, up, vp);
      if (mpz_cmp (res, ref) != 0)
	{
	  fprintf (stderr, "mpz_dot_product failed (n = %lu):\n",
		   (unsigned long) n);
	  for (k = 0; k < n; k++)
	    {
	      dump ("u", u[k]);
	      dump ("v", v[k]);
	    }
	  dump ("r", res);
	  dump ("ref", ref);
	  abort ();
	}

      /* Aliasing: r is one of the inputs. */
      mpz_set (res, u[0]);
      mpz_dot_product (u[0], n, up, vp);
      if (mpz_cmp (u[0], ref) != 0)
	{
	  fprintf (stderr, "mpz_dot_product aliasing failed (n = %lu):\n",
		   (unsigned long) n);
	  dump ("r", u[0]);
	  dump ("ref", ref);
	  abort ();
	}
      mpz_set (u[0], res);
    }

  /* n == 0 is an empty sum. */
  mpz_set_ui (res, 12345);
  mpz_dot_product (res, 0, up, vp);
  if (mpz_sgn (res) != 0)
    {
      fprintf (stderr, "mpz_dot_product of zero terms is not zero:\n");
      dump ("r", res);
      abort ();
    }

  /* Fully cancelling sum: u.v with v = -u must vanish. */
  for (k = 0; k < DOT_TERMS; k++)
    {
      mini_urandomb (u[k], 1 + 17 * (k + 1));
      mpz_neg (v[k], u[k]);
    }
  mpz_dot_product (res, DOT_TERMS, up, vp);
  mpz_set_ui (ref, 0);
  for (k = 0; k < DOT_TERMS; k++)
    mpz_addmul (ref, u[k], v[k]);
  if (mpz_cmp (res, ref) != 0)
    {
      fprintf (stderr, "mpz_dot_product negated-vector case failed:\n");
      dump ("r", res);
      dump ("ref", ref);
      abort ();
    }

  for (k = 0; k < DOT_TERMS; k++)
    {
      mpz_clear (u[k]);
      mpz_clear (v[k]);
    }
  mpz_clear (res);
  mpz_clear (ref);
}

/* Terms used by the single-limb dot-product test: beyond the 64 terms the
   library sums in stack scratch, so both of its paths are compared. */
#define SL_DOT_TERMS 70

/* Checks mpz_dot_product of the first n terms against an mpz_addmul chain,
   into a separate result and with r aliasing the first u and the last v. */
static void
check_dot (size_t n, mpz_t *u, mpz_t *v, mpz_srcptr *up, mpz_srcptr *vp,
	   mpz_t res, mpz_t ref, mpz_t save)
{
  size_t k;
  int which;

  mpz_set_ui (ref, 0);
  for (k = 0; k < n; k++)
    mpz_addmul (ref, u[k], v[k]);

  mpz_dot_product (res, n, up, vp);
  if (mpz_cmp (res, ref) != 0)
    goto fail;

  for (which = 0; n > 0 && which < 2; which++)
    {
      mpz_ptr target = which == 0 ? u[0] : v[n - 1];
      mpz_set (save, target);
      mpz_dot_product (target, n, up, vp);
      mpz_swap (res, target);
      mpz_set (target, save);
      if (mpz_cmp (res, ref) != 0)
	goto fail;
    }
  return;

 fail:
  fprintf (stderr, "single-limb mpz_dot_product failed (n = %lu):\n",
	   (unsigned long) n);
  for (k = 0; k < n; k++)
    {
      dump ("u", u[k]);
      dump ("v", v[k]);
    }
  dump ("r", res);
  dump ("ref", ref);
  abort ();
}

/* Every operand of at most one limb, the shape of a dot product of vectors
   with word-sized coordinates, which the random test above rarely draws:
   edge-case limbs, every sign pattern, zero terms with stale limbs, sums
   that grow into a third limb or cancel exactly, and one wide operand that
   must leave the single-limb path. */
static void
test_dot_product_single_limb (void)
{
  static const mp_limb_t edge[] = {
    0, 1, 2, 3,
    0xffffffffUL,				/* 2^32 - 1 */
    (mp_limb_t) 1 << 32,
    ((mp_limb_t) 1 << 63) - 1,
    (mp_limb_t) 1 << 63,
    ((mp_limb_t) 1 << 63) + 1,
    ~(mp_limb_t) 1,				/* 2^64 - 2 */
    ~(mp_limb_t) 0,				/* 2^64 - 1 */
  };
  const unsigned nedge = sizeof (edge) / sizeof (edge[0]);
  mpz_t u[SL_DOT_TERMS], v[SL_DOT_TERMS];
  mpz_srcptr up[SL_DOT_TERMS], vp[SL_DOT_TERMS];
  mpz_t res, ref, save, t;
  unsigned i, j, k, l, signs;
  size_t n, m;

  for (m = 0; m < SL_DOT_TERMS; m++)
    {
      mpz_init (u[m]);
      mpz_init (v[m]);
      up[m] = u[m];
      vp[m] = v[m];
    }
  mpz_init (res); mpz_init (ref); mpz_init (save); mpz_init (t);

  /* Two terms over every pair of edge limbs and sign pattern. */
  for (i = 0; i < nedge; i++)
    for (j = 0; j < nedge; j++)
      for (k = 0; k < nedge; k++)
	for (l = 0; l < nedge; l++)
	  for (signs = 0; signs < 16; signs++)
	    {
	      set_limb (u[0], edge[i], signs & 1);
	      set_limb (v[0], edge[j], signs & 2);
	      set_limb (u[1], edge[k], signs & 4);
	      set_limb (v[1], edge[l], signs & 8);
	      check_dot (2, u, v, up, vp, res, ref, save);
	    }

  /* Largest products, all of one sign: the sum grows into a third limb. */
  for (signs = 0; signs < 2; signs++)
    for (n = 1; n <= SL_DOT_TERMS; n++)
      {
	for (m = 0; m < n; m++)
	  {
	    set_limb (u[m], ~(mp_limb_t) 0, signs);
	    set_limb (v[m], ~(mp_limb_t) 0, 0);
	  }
	check_dot (n, u, v, up, vp, res, ref, save);
      }

  /* Random terms: edge or random limbs, random signs, some zero terms. */
  for (i = 0; i < COUNT; i++)
    {
      n = 1 + i % SL_DOT_TERMS;
      for (m = 0; m < n; m++)
	{
	  mp_limb_t x[2];
	  for (k = 0; k < 2; k++)
	    {
	      unsigned bits = 1 + (i * 7 + m * 3 + k) % (sizeof (mp_limb_t) * CHAR_BIT);
	      if ((i + m + k) % 3 == 0)
		x[k] = edge[(i + m * 5 + k) % nedge];
	      else
		{
		  if ((i + k) & 1)
		    mini_rrandomb (t, bits);
		  else
		    mini_urandomb (t, bits);
		  x[k] = mpz_size (t) ? mpz_getlimbn (t, 0) : 0;
		}
	    }
	  set_limb (u[m], x[0], (i + m) & 1);
	  set_limb (v[m], x[1], ((i + m) >> 1) & 1);
	}
      check_dot (n, u, v, up, vp, res, ref, save);

      /* Pair each term with its negation: the sum cancels exactly. */
      if (2 * n <= SL_DOT_TERMS)
	{
	  for (m = 0; m < n; m++)
	    {
	      mpz_set (u[n + m], (m & 1) ? v[m] : u[m]);
	      mpz_set (v[n + m], (m & 1) ? u[m] : v[m]);
	      mpz_neg (v[n + m], v[n + m]);
	    }
	  check_dot (2 * n, u, v, up, vp, res, ref, save);
	}

      /* One operand wider than a limb among single-limb ones. */
      mini_urandomb (t, 65 + i % 64);
      mpz_setbit (t, 64);
      mpz_set (((i & 1) ? u : v)[i % n], t);
      check_dot (n, u, v, up, vp, res, ref, save);
    }

  for (m = 0; m < SL_DOT_TERMS; m++)
    {
      mpz_clear (u[m]);
      mpz_clear (v[m]);
    }
  mpz_clear (res); mpz_clear (ref); mpz_clear (save); mpz_clear (t);
}

void
testmain (int argc, char **argv)
{
  test_mul_aors_mul ();
  test_mul_aors_mul_single_limb ();
  test_dot_product ();
  test_dot_product_single_limb ();
}
