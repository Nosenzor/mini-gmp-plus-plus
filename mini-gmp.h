/* mini-gmp, a minimalistic implementation of a GNU GMP subset.

Copyright 2011-2015, 2017, 2019-2021 Free Software Foundation, Inc.

This file is part of the GNU MP Library.

The GNU MP Library is free software; you can redistribute it and/or modify
it under the terms of either:

  * the GNU Lesser General Public License as published by the Free
    Software Foundation; either version 3 of the License, or (at your
    option) any later version.

or

  * the GNU General Public License as published by the Free Software
    Foundation; either version 2 of the License, or (at your option) any
    later version.

or both in parallel, as here.

The GNU MP Library is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received copies of the GNU General Public License and the
GNU Lesser General Public License along with the GNU MP Library.  If not,
see https://www.gnu.org/licenses/.  */

/* About mini-gmp: This is a minimal implementation of a subset of the
   GMP interface. It is intended for inclusion into applications which
   have modest bignums needs, as a fallback when the real GMP library
   is not installed.

   This file defines the public interface. */

#ifndef __MINI_GMP_H__
#define __MINI_GMP_H__

/* For size_t */
#include <stddef.h>

/* [Bruno Levy] 10/19/2025 for uint64_t */
#include <stdint.h>

/* [Bruno Levy] 10/19/2025 import / export linkage specs */

#if defined(_MSC_VER)
#  define MINI_GMP_PLUS_IMPORT __declspec(dllimport)
#  define MINI_GMP_PLUS_EXPORT __declspec(dllexport)
#elif defined(__GNUC__)
#  define MINI_GMP_PLUS_IMPORT
#  define MINI_GMP_PLUS_EXPORT __attribute__ ((visibility("default")))
#else
#  define MINI_GMP_PLUS_IMPORT
#  define MINI_GMP_PLUS_EXPORT
#endif

#ifdef MINI_GMP_PLUS_STATIC
#  define MINI_GMP_PLUS_API
#else
#  ifdef mini_gmp_plus_plus_EXPORTS
#    define MINI_GMP_PLUS_API MINI_GMP_PLUS_EXPORT
#  else
#    define MINI_GMP_PLUS_API MINI_GMP_PLUS_IMPORT
#  endif
#endif

#if defined (__cplusplus)
extern "C" {
#endif

MINI_GMP_PLUS_API void mp_set_memory_functions (void *(*) (size_t),
			      void *(*) (void *, size_t, size_t),
			      void (*) (void *, size_t));

MINI_GMP_PLUS_API void mp_get_memory_functions (void *(**) (size_t),
	 		      void *(**) (void *, size_t, size_t),
			      void (**) (void *, size_t));

/* [Bruno Levy] 10/19/2025 mp_limb_t fixed as a uint64 (from <stdint.h>) */
typedef uint64_t mp_limb_t;

typedef long mp_size_t;
typedef unsigned long mp_bitcnt_t;

typedef mp_limb_t *mp_ptr;
typedef const mp_limb_t *mp_srcptr;

/* [Bruno Levy] 10/19/2025 local buff for storing small mpzs without alloc */
#if !defined(MINI_GMP_PLUS_NO_BUFF) && !defined(MINI_GMP_PLUS_BUFF_SIZE)
#define MINI_GMP_PLUS_BUFF_SIZE 5
#endif

typedef struct
{
  int _mp_alloc;		/* Number of *limbs* allocated and pointed
				   to by the _mp_d field.  */
  int _mp_size;			/* abs(_mp_size) is the number of limbs the
				   last field points to.  If _mp_size is
				   negative this is a negative number.  */
  mp_limb_t *_mp_d;		/* Pointer to the limbs.  */
#ifdef MINI_GMP_PLUS_BUFF_SIZE
  mp_limb_t _mp_buff[MINI_GMP_PLUS_BUFF_SIZE]; /* [Bruno Levy] 10/19/2025
						  Local array for
						  small numbers */
#endif
} __mpz_struct;

typedef __mpz_struct mpz_t[1];

typedef __mpz_struct *mpz_ptr;
typedef const __mpz_struct *mpz_srcptr;

/* Data needs the export marker too: without it a Windows DLL does not
   export the variable, and a program that reads it fails to link.  */
MINI_GMP_PLUS_API extern const int mp_bits_per_limb;

MINI_GMP_PLUS_API void mpn_copyi (mp_ptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API void mpn_copyd (mp_ptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API void mpn_zero (mp_ptr, mp_size_t);

MINI_GMP_PLUS_API int mpn_cmp (mp_srcptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API int mpn_zero_p (mp_srcptr, mp_size_t);

MINI_GMP_PLUS_API mp_limb_t mpn_add_1 (mp_ptr, mp_srcptr, mp_size_t, mp_limb_t);
MINI_GMP_PLUS_API mp_limb_t mpn_add_n (mp_ptr, mp_srcptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API mp_limb_t mpn_add (mp_ptr, mp_srcptr, mp_size_t, mp_srcptr, mp_size_t);

MINI_GMP_PLUS_API mp_limb_t mpn_sub_1 (mp_ptr, mp_srcptr, mp_size_t, mp_limb_t);
MINI_GMP_PLUS_API mp_limb_t mpn_sub_n (mp_ptr, mp_srcptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API mp_limb_t mpn_sub (mp_ptr, mp_srcptr, mp_size_t, mp_srcptr, mp_size_t);

MINI_GMP_PLUS_API mp_limb_t mpn_mul_1 (mp_ptr, mp_srcptr, mp_size_t, mp_limb_t);
MINI_GMP_PLUS_API mp_limb_t mpn_addmul_1 (mp_ptr, mp_srcptr, mp_size_t, mp_limb_t);
MINI_GMP_PLUS_API mp_limb_t mpn_submul_1 (mp_ptr, mp_srcptr, mp_size_t, mp_limb_t);

MINI_GMP_PLUS_API mp_limb_t mpn_mul (mp_ptr, mp_srcptr, mp_size_t, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API void mpn_mul_n (mp_ptr, mp_srcptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API void mpn_sqr (mp_ptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API int mpn_perfect_square_p (mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API mp_size_t mpn_sqrtrem (mp_ptr, mp_ptr, mp_srcptr, mp_size_t);

MINI_GMP_PLUS_API mp_limb_t mpn_lshift (mp_ptr, mp_srcptr, mp_size_t, unsigned int);
MINI_GMP_PLUS_API mp_limb_t mpn_rshift (mp_ptr, mp_srcptr, mp_size_t, unsigned int);

MINI_GMP_PLUS_API mp_bitcnt_t mpn_scan0 (mp_srcptr, mp_bitcnt_t);
MINI_GMP_PLUS_API mp_bitcnt_t mpn_scan1 (mp_srcptr, mp_bitcnt_t);

MINI_GMP_PLUS_API void mpn_com (mp_ptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API mp_limb_t mpn_neg (mp_ptr, mp_srcptr, mp_size_t);

MINI_GMP_PLUS_API void mpn_and_n (mp_ptr, mp_srcptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API void mpn_ior_n (mp_ptr, mp_srcptr, mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API void mpn_xor_n (mp_ptr, mp_srcptr, mp_srcptr, mp_size_t);

MINI_GMP_PLUS_API mp_bitcnt_t mpn_popcount (mp_srcptr, mp_size_t);
MINI_GMP_PLUS_API mp_bitcnt_t mpn_hamdist (mp_srcptr, mp_srcptr, mp_size_t);

MINI_GMP_PLUS_API mp_limb_t mpn_invert_3by2 (mp_limb_t, mp_limb_t);
#define mpn_invert_limb(x) mpn_invert_3by2 ((x), 0)

MINI_GMP_PLUS_API size_t mpn_get_str (unsigned char *, int, mp_ptr, mp_size_t);
MINI_GMP_PLUS_API mp_size_t mpn_set_str (mp_ptr, const unsigned char *, size_t, int);

MINI_GMP_PLUS_API void mpz_init (mpz_t);
MINI_GMP_PLUS_API void mpz_init2 (mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_clear (mpz_t);

#define mpz_odd_p(z)   (((z)->_mp_size != 0) & (int) (z)->_mp_d[0])
#define mpz_even_p(z)  (! mpz_odd_p (z))

MINI_GMP_PLUS_API int mpz_sgn (const mpz_t);
MINI_GMP_PLUS_API int mpz_cmp_si (const mpz_t, long);
MINI_GMP_PLUS_API int mpz_cmp_ui (const mpz_t, unsigned long);
MINI_GMP_PLUS_API int mpz_cmp (const mpz_t, const mpz_t);
MINI_GMP_PLUS_API int mpz_cmpabs_ui (const mpz_t, unsigned long);
MINI_GMP_PLUS_API int mpz_cmpabs (const mpz_t, const mpz_t);
MINI_GMP_PLUS_API int mpz_cmp_d (const mpz_t, double);
MINI_GMP_PLUS_API int mpz_cmpabs_d (const mpz_t, double);

MINI_GMP_PLUS_API void mpz_abs (mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_neg (mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_swap (mpz_t, mpz_t);

MINI_GMP_PLUS_API void mpz_add_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API void mpz_add (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_sub_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API void mpz_ui_sub (mpz_t, unsigned long, const mpz_t);
MINI_GMP_PLUS_API void mpz_sub (mpz_t, const mpz_t, const mpz_t);

MINI_GMP_PLUS_API void mpz_mul_si (mpz_t, const mpz_t, long int);
MINI_GMP_PLUS_API void mpz_mul_ui (mpz_t, const mpz_t, unsigned long int);
MINI_GMP_PLUS_API void mpz_mul (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_mul_2exp (mpz_t, const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_addmul_ui (mpz_t, const mpz_t, unsigned long int);
MINI_GMP_PLUS_API void mpz_addmul (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_submul_ui (mpz_t, const mpz_t, unsigned long int);
MINI_GMP_PLUS_API void mpz_submul (mpz_t, const mpz_t, const mpz_t);

/* [mini-gmp-plus-plus] Fused primitives for small linear algebra:
     mpz_mul_add_mul (r, a, b, c, d):  r = a*b + c*d
     mpz_mul_sub_mul (r, a, b, c, d):  r = a*b - c*d   (2x2 determinant)
   Both products are formed in stack scratch and combined with a single sign
   resolution and normalization, which is appreciably cheaper than the
   equivalent mpz_mul + mpz_addmul/mpz_submul pair.  r may alias any operand. */
MINI_GMP_PLUS_API void mpz_mul_add_mul (mpz_t, const mpz_t, const mpz_t,
					const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_mul_sub_mul (mpz_t, const mpz_t, const mpz_t,
					const mpz_t, const mpz_t);

/* [mini-gmp-plus-plus] r = sum_{i<n} u[i]*v[i].  The terms are accumulated in
   stack scratch with a single sign reconciliation and normalization at the
   end, which is cheaper than a chain of mpz_addmul.  r may alias any input. */
MINI_GMP_PLUS_API void mpz_dot_product (mpz_t, size_t,
					const mpz_srcptr *, const mpz_srcptr *);

MINI_GMP_PLUS_API void mpz_cdiv_qr (mpz_t, mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_fdiv_qr (mpz_t, mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_tdiv_qr (mpz_t, mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_cdiv_q (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_fdiv_q (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_tdiv_q (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_cdiv_r (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_fdiv_r (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_tdiv_r (mpz_t, const mpz_t, const mpz_t);

MINI_GMP_PLUS_API void mpz_cdiv_q_2exp (mpz_t, const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_fdiv_q_2exp (mpz_t, const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_tdiv_q_2exp (mpz_t, const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_cdiv_r_2exp (mpz_t, const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_fdiv_r_2exp (mpz_t, const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_tdiv_r_2exp (mpz_t, const mpz_t, mp_bitcnt_t);

MINI_GMP_PLUS_API void mpz_mod (mpz_t, const mpz_t, const mpz_t);

MINI_GMP_PLUS_API void mpz_divexact (mpz_t, const mpz_t, const mpz_t);

MINI_GMP_PLUS_API int mpz_divisible_p (const mpz_t, const mpz_t);
MINI_GMP_PLUS_API int mpz_congruent_p (const mpz_t, const mpz_t, const mpz_t);

MINI_GMP_PLUS_API unsigned long mpz_cdiv_qr_ui (mpz_t, mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_fdiv_qr_ui (mpz_t, mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_tdiv_qr_ui (mpz_t, mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_cdiv_q_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_fdiv_q_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_tdiv_q_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_cdiv_r_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_fdiv_r_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_tdiv_r_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_cdiv_ui (const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_fdiv_ui (const mpz_t, unsigned long);
MINI_GMP_PLUS_API unsigned long mpz_tdiv_ui (const mpz_t, unsigned long);

MINI_GMP_PLUS_API unsigned long mpz_mod_ui (mpz_t, const mpz_t, unsigned long);

MINI_GMP_PLUS_API void mpz_divexact_ui (mpz_t, const mpz_t, unsigned long);

MINI_GMP_PLUS_API int mpz_divisible_ui_p (const mpz_t, unsigned long);

MINI_GMP_PLUS_API unsigned long mpz_gcd_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API void mpz_gcd (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_gcdext (mpz_t, mpz_t, mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_lcm_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API void mpz_lcm (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API int mpz_invert (mpz_t, const mpz_t, const mpz_t);

MINI_GMP_PLUS_API void mpz_sqrtrem (mpz_t, mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_sqrt (mpz_t, const mpz_t);
MINI_GMP_PLUS_API int mpz_perfect_square_p (const mpz_t);

MINI_GMP_PLUS_API void mpz_pow_ui (mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API void mpz_ui_pow_ui (mpz_t, unsigned long, unsigned long);
MINI_GMP_PLUS_API void mpz_powm (mpz_t, const mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_powm_ui (mpz_t, const mpz_t, unsigned long, const mpz_t);

MINI_GMP_PLUS_API void mpz_rootrem (mpz_t, mpz_t, const mpz_t, unsigned long);
MINI_GMP_PLUS_API int mpz_root (mpz_t, const mpz_t, unsigned long);

MINI_GMP_PLUS_API void mpz_fac_ui (mpz_t, unsigned long);
MINI_GMP_PLUS_API void mpz_2fac_ui (mpz_t, unsigned long);
MINI_GMP_PLUS_API void mpz_mfac_uiui (mpz_t, unsigned long, unsigned long);
MINI_GMP_PLUS_API void mpz_bin_uiui (mpz_t, unsigned long, unsigned long);

MINI_GMP_PLUS_API int mpz_probab_prime_p (const mpz_t, int);

MINI_GMP_PLUS_API int mpz_tstbit (const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_setbit (mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_clrbit (mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API void mpz_combit (mpz_t, mp_bitcnt_t);

MINI_GMP_PLUS_API void mpz_com (mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_and (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_ior (mpz_t, const mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_xor (mpz_t, const mpz_t, const mpz_t);

MINI_GMP_PLUS_API mp_bitcnt_t mpz_popcount (const mpz_t);
MINI_GMP_PLUS_API mp_bitcnt_t mpz_hamdist (const mpz_t, const mpz_t);
MINI_GMP_PLUS_API mp_bitcnt_t mpz_scan0 (const mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API mp_bitcnt_t mpz_scan1 (const mpz_t, mp_bitcnt_t);

MINI_GMP_PLUS_API int mpz_fits_slong_p (const mpz_t);
MINI_GMP_PLUS_API int mpz_fits_ulong_p (const mpz_t);
MINI_GMP_PLUS_API int mpz_fits_sint_p (const mpz_t);
MINI_GMP_PLUS_API int mpz_fits_uint_p (const mpz_t);
MINI_GMP_PLUS_API int mpz_fits_sshort_p (const mpz_t);
MINI_GMP_PLUS_API int mpz_fits_ushort_p (const mpz_t);
MINI_GMP_PLUS_API long int mpz_get_si (const mpz_t);
MINI_GMP_PLUS_API unsigned long int mpz_get_ui (const mpz_t);
MINI_GMP_PLUS_API double mpz_get_d (const mpz_t);
MINI_GMP_PLUS_API size_t mpz_size (const mpz_t);
MINI_GMP_PLUS_API mp_limb_t mpz_getlimbn (const mpz_t, mp_size_t);

MINI_GMP_PLUS_API void mpz_realloc2 (mpz_t, mp_bitcnt_t);
MINI_GMP_PLUS_API mp_srcptr mpz_limbs_read (mpz_srcptr);
MINI_GMP_PLUS_API mp_ptr mpz_limbs_modify (mpz_t, mp_size_t);
MINI_GMP_PLUS_API mp_ptr mpz_limbs_write (mpz_t, mp_size_t);
MINI_GMP_PLUS_API void mpz_limbs_finish (mpz_t, mp_size_t);
MINI_GMP_PLUS_API mpz_srcptr mpz_roinit_n (mpz_t, mp_srcptr, mp_size_t);

#define MPZ_ROINIT_N(xp, xs) {{0, (xs),(xp) }}

MINI_GMP_PLUS_API void mpz_set_si (mpz_t, signed long int);
MINI_GMP_PLUS_API void mpz_set_ui (mpz_t, unsigned long int);
MINI_GMP_PLUS_API void mpz_set (mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_set_d (mpz_t, double);

MINI_GMP_PLUS_API void mpz_init_set_si (mpz_t, signed long int);
MINI_GMP_PLUS_API void mpz_init_set_ui (mpz_t, unsigned long int);
MINI_GMP_PLUS_API void mpz_init_set (mpz_t, const mpz_t);
MINI_GMP_PLUS_API void mpz_init_set_d (mpz_t, double);

MINI_GMP_PLUS_API size_t mpz_sizeinbase (const mpz_t, int);
MINI_GMP_PLUS_API char *mpz_get_str (char *, int, const mpz_t);
MINI_GMP_PLUS_API int mpz_set_str (mpz_t, const char *, int);
MINI_GMP_PLUS_API int mpz_init_set_str (mpz_t, const char *, int);

/* This long list taken from gmp.h. */
/* For reference, "defined(EOF)" cannot be used here.  In g++ 2.95.4,
   <iostream> defines EOF but not FILE.  */
#if defined (FILE)                                              \
  || defined (H_STDIO)                                          \
  || defined (_H_STDIO)               /* AIX */                 \
  || defined (_STDIO_H)               /* glibc, Sun, SCO */     \
  || defined (_STDIO_H_)              /* BSD, OSF */            \
  || defined (__STDIO_H)              /* Borland */             \
  || defined (__STDIO_H__)            /* IRIX */                \
  || defined (_STDIO_INCLUDED)        /* HPUX */                \
  || defined (__dj_include_stdio_h_)  /* DJGPP */               \
  || defined (_FILE_DEFINED)          /* Microsoft */           \
  || defined (__STDIO__)              /* Apple MPW MrC */       \
  || defined (_MSL_STDIO_H)           /* Metrowerks */          \
  || defined (_STDIO_H_INCLUDED)      /* QNX4 */		\
  || defined (_ISO_STDIO_ISO_H)       /* Sun C++ */		\
  || defined (__STDIO_LOADED)         /* VMS */			\
  || defined (_STDIO)                 /* HPE NonStop */         \
  || defined (__DEFINED_FILE)         /* musl */
MINI_GMP_PLUS_API size_t mpz_out_str (FILE *, int, const mpz_t);
#endif

MINI_GMP_PLUS_API void mpz_import (mpz_t, size_t, int, size_t, int, size_t, const void *);
MINI_GMP_PLUS_API void *mpz_export (void *, size_t *, int, size_t, int, size_t, const mpz_t);

/* [Bruno Levy] 11/04/2025 Made this function public (used by tests) */
MINI_GMP_PLUS_API int gmp_lucas_mod (mpz_t V, mpz_t Qk, long Q, mp_bitcnt_t b0, const mpz_t n);


#if defined (__cplusplus)
}
#endif
#endif /* __MINI_GMP_H__ */
