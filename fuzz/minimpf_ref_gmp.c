/* fuzz_minimpf reference: exact rational arithmetic with GMP's mpq_t.  */

#include "fz_common.h"
#include "minimpf_ref.h"

#include <stdio.h> /* before gmp.h, which then declares gmp_fprintf */
#include <gmp.h>

static mpq_t R[FZ_NREGS], acc, term;
static int initialized;

#define SGN(x) (((x) > 0) - ((x) < 0))

void
ref_init (void)
{
  int i;
  if (!initialized)
    {
      for (i = 0; i < FZ_NREGS; i++)
	mpq_init (R[i]);
      mpq_init (acc);
      mpq_init (term);
      initialized = 1;
    }
  for (i = 0; i < FZ_NREGS; i++)
    mpq_set_ui (R[i], 0, 1);
}

static void
dyadic (mpq_t q, int sign, const uint64_t *limbs, size_t n, long exp)
{
  mpz_import (mpq_numref (q), n, -1, sizeof limbs[0], 0, 0, limbs);
  if (sign < 0)
    mpz_neg (mpq_numref (q), mpq_numref (q));
  mpz_set_ui (mpq_denref (q), 1);
  if (exp >= 0)
    mpq_mul_2exp (q, q, (mp_bitcnt_t) exp);
  else
    mpq_div_2exp (q, q, (mp_bitcnt_t) -exp);
}

void
ref_set_dyadic (int reg, int sign, const uint64_t *limbs, size_t n, long exp)
{
  dyadic (R[reg], sign, limbs, n, exp);
}

void
ref_set_d (int reg, double d)
{
  mpq_set_d (R[reg], d);
}

void
ref_add (int dst, int a, int b)
{
  mpq_add (R[dst], R[a], R[b]);
}

void
ref_sub (int dst, int a, int b)
{
  mpq_sub (R[dst], R[a], R[b]);
}

void
ref_mul (int dst, int a, int b)
{
  mpq_mul (R[dst], R[a], R[b]);
}

void
ref_neg (int dst, int a)
{
  mpq_neg (R[dst], R[a]);
}

void
ref_fma (int dst, int a, int b, int c)
{
  mpq_mul (acc, R[a], R[b]);
  mpq_add (R[dst], acc, R[c]);
}

void
ref_dot (int dst, int n, const int *a, const int *b)
{
  int k;
  mpq_set_ui (acc, 0, 1);
  for (k = 0; k < n; k++)
    {
      mpq_mul (term, R[a[k]], R[b[k]]);
      mpq_add (acc, acc, term);
    }
  mpq_set (R[dst], acc);
}

void
ref_copy (int dst, int src)
{
  mpq_set (R[dst], R[src]);
}

void
ref_move (int dst, int src)
{
  if (dst == src)
    return;
  mpq_set (R[dst], R[src]);
  mpq_set_ui (R[src], 0, 1);
}

void
ref_swap (int a, int b)
{
  mpq_swap (R[a], R[b]);
}

int
ref_cmp (int a, int b)
{
  return SGN (mpq_cmp (R[a], R[b]));
}

int
ref_sgn (int a)
{
  return mpq_sgn (R[a]);
}

int
ref_equal_dyadic (int reg, int sign, const uint64_t *limbs, size_t n,
		  long exp)
{
  dyadic (acc, sign, limbs, n, exp);
  return mpq_equal (acc, R[reg]);
}

int
ref_cmp_d (int reg, double d)
{
  mpq_set_d (acc, d);
  return SGN (mpq_cmp (R[reg], acc));
}

void
ref_print (const char *label, int reg)
{
  gmp_fprintf (stderr, "  %s: %#Qx\n", label, R[reg]);
}
