/* fuzz_str conversions; included by str_side_mini.c and str_side_gmp.c
   with FZ_P(x) defined (see mpz_vm.inc).  */

#include <stdlib.h>
#include <string.h>

#include "fz_bridge.inc"

static char *
FZ_P (dup_and_free) (char *s)
{
  size_t n = strlen (s) + 1;
  char *copy = (char *) malloc (n);
  if (!copy)
    abort ();
  memcpy (copy, s, n);
  FZ_P (free_str) (s);
  return copy;
}

int
FZ_P (str_mpz) (const char *s, int base, fz_int *out)
{
  int rc;
  mpz_t z;
  mpz_init (z);
  rc = mpz_set_str (z, s, base);
  if (rc == 0)
    FZ_P (z_store) (z, out);
  mpz_clear (z);
  return rc;
}

char *
FZ_P (str_mpz_get) (const fz_int *x, int base)
{
  char *s;
  mpz_t z;
  mpz_init (z);
  FZ_P (z_load) (z, x);
  s = mpz_get_str (NULL, base, z);
  mpz_clear (z);
  return FZ_P (dup_and_free) (s);
}

int
FZ_P (str_mpq) (const char *s, int base, fz_int *num, fz_int *den)
{
  int rc;
  mpq_t q;
  mpq_init (q);
  rc = mpq_set_str (q, s, base);
  if (rc == 0)
    {
      FZ_P (z_store) (mpq_numref (q), num);
      FZ_P (z_store) (mpq_denref (q), den);
    }
  mpq_clear (q);
  return rc;
}

char *
FZ_P (str_mpq_get) (const fz_int *num, const fz_int *den, int base)
{
  char *s;
  mpq_t q;
  mpq_init (q);
  FZ_P (z_load) (mpq_numref (q), num);
  FZ_P (z_load) (mpq_denref (q), den);
  /* GMP defines mpq output for canonical values only (its mpq_get_str
     overruns its buffer on a negative denominator), so canonicalize the
     parsed value first; the caller guarantees den != 0.  */
  mpq_canonicalize (q);
  s = mpq_get_str (NULL, base, q);
  mpq_clear (q);
  return FZ_P (dup_and_free) (s);
}
