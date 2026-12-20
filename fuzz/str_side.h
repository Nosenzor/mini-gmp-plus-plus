/* String conversions for fuzz_str, compiled from str_side.inc against
   mini-gmp (mini_*) and against GMP (gmp_*).  */

#ifndef FZ_STR_SIDE_H
#define FZ_STR_SIDE_H

#include "fz_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FZ_DECLARE_STR(P)						\
  /* mpz_set_str's return value; *out is the value when it is 0.  */	\
  int P##_str_mpz (const char *s, int base, fz_int *out);		\
  /* mpz_get_str (NULL, base, x), as a malloc'ed copy.  */		\
  char *P##_str_mpz_get (const fz_int *x, int base);			\
  /* mpq_set_str's return value; numerator and denominator as parsed	\
     (not canonicalized) when it is 0.  */				\
  int P##_str_mpq (const char *s, int base, fz_int *num, fz_int *den);	\
  /* mpq_get_str (NULL, base, num/den) after mpq_canonicalize, as a	\
     malloc'ed copy; den must not be 0.  */	\
  char *P##_str_mpq_get (const fz_int *num, const fz_int *den, int base);

FZ_DECLARE_STR (mini)
FZ_DECLARE_STR (gmp)

#ifdef __cplusplus
}
#endif

#endif /* FZ_STR_SIDE_H */
