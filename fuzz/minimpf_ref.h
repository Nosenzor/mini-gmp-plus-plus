/* Exact reference for fuzz_minimpf: FZ_NREGS rationals held as GMP mpq_t.

   MiniMPF values are dyadic (mantissa * 2^exponent), so exact rational
   arithmetic is a reference that shares nothing with MiniMPF's own
   algorithms.  Values cross the bridge as a sign, 64-bit limbs (least
   significant first) and an exponent.  minimpf_ref_gmp.c is the only
   translation unit that includes gmp.h.  */

#ifndef MINIMPF_REF_H
#define MINIMPF_REF_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sets every register to zero (initializes them on the first call).  */
void ref_init (void);

/* reg = sign * limbs * 2^exp; n == 0 gives zero.  */
void ref_set_dyadic (int reg, int sign, const uint64_t *limbs, size_t n,
		     long exp);
/* reg = d, exactly; d must be finite.  */
void ref_set_d (int reg, double d);

void ref_add (int dst, int a, int b);
void ref_sub (int dst, int a, int b);
void ref_mul (int dst, int a, int b);
void ref_neg (int dst, int a);
/* dst = a * b + c.  */
void ref_fma (int dst, int a, int b, int c);
/* dst = sum of a[k] * b[k] for k < n (register indices).  */
void ref_dot (int dst, int n, const int *a, const int *b);
void ref_copy (int dst, int src);
/* dst = src, then src = 0, unless dst == src.  */
void ref_move (int dst, int src);
void ref_swap (int a, int b);

/* Signs in {-1, 0, 1}.  */
int ref_cmp (int a, int b);
int ref_sgn (int a);
/* Non-zero iff reg == sign * limbs * 2^exp exactly.  */
int ref_equal_dyadic (int reg, int sign, const uint64_t *limbs, size_t n,
		      long exp);
/* Sign of reg - d, exactly; d must be finite.  */
int ref_cmp_d (int reg, double d);

/* Prints the register as a hexadecimal fraction on stderr.  */
void ref_print (const char *label, int reg);

#ifdef __cplusplus
}
#endif

#endif
