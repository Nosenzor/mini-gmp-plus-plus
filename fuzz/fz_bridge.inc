/* mpz <-> fz_int conversion, compiled once per side: included after
   mini-gmp.h or gmp.h, with FZ_P(x) defined to prefix the names.  It uses
   only the limbs API, which both libraries share.  */

#include <string.h>

static void
FZ_P (z_load) (mpz_ptr z, const fz_int *x)
{
  if (x->n == 0)
    mpz_set_ui (z, 0);
  else
    {
      mp_limb_t *p = mpz_limbs_write (z, (mp_size_t) x->n);
      memcpy (p, x->limbs, x->n * sizeof p[0]);
      mpz_limbs_finish (z, x->sign < 0 ? -(mp_size_t) x->n
			: (mp_size_t) x->n);
    }
}

static void
FZ_P (z_store) (mpz_srcptr z, fz_int *x)
{
  size_t i, n = mpz_size (z);
  fz_int_check_size (n);
  x->n = n;
  x->sign = mpz_sgn (z);
  for (i = 0; i < n; i++)
    x->limbs[i] = mpz_getlimbn (z, (mp_size_t) i);
}

/* Frees a string allocated by the library (mpz_get_str (NULL, ...)).  */
static void
FZ_P (free_str) (char *s)
{
  void (*freefunc) (void *, size_t);
  mp_get_memory_functions (NULL, NULL, &freefunc);
  freefunc (s, strlen (s) + 1);
}
