/* The fuzz_mpz interpreter.  Included by mpz_vm_mini.c (against mini-gmp.h)
   and by mpz_vm_gmp.c (against gmp.h, with FZ_SIDE_GMP defined); FZ_P(x)
   prefixes the public names.  Both sides run the same code, so a
   precondition (e.g. "divisor non-zero") is decided identically, and only
   the library calls differ.

   Rules for adding an operation (see also fuzz/README.md):
   - add its name to FZ_MPZ_OPS in mpz_vm.h and a case below;
   - skip (return 0) inputs whose result GMP leaves undefined or that are
     too slow; keep every result under FZ_MAX_LIMBS limbs;
   - log scalar results with fz_out_*, normalizing cmp-style results with
     fz_out_sign (GMP only defines their sign).  */

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct FZ_P (vm)
{
  mpz_t r[FZ_NREGS];
};

FZ_P (vm) *
FZ_P (vm_new) (void)
{
  int i;
  FZ_P (vm) *vm = (FZ_P (vm) *) malloc (sizeof *vm);
  if (!vm)
    abort ();
  for (i = 0; i < FZ_NREGS; i++)
    mpz_init (vm->r[i]);
  return vm;
}

void
FZ_P (vm_free) (FZ_P (vm) *vm)
{
  int i;
  for (i = 0; i < FZ_NREGS; i++)
    mpz_clear (vm->r[i]);
  free (vm);
}

void
FZ_P (vm_load) (FZ_P (vm) *vm, int reg, const fz_int *x)
{
  mpz_ptr z = vm->r[reg];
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

void
FZ_P (vm_store) (const FZ_P (vm) *vm, int reg, fz_int *x)
{
  mpz_srcptr z = vm->r[reg];
  size_t i, n = mpz_size (z);
  fz_int_check_size (n);
  x->n = n;
  x->sign = mpz_sgn (z);
  for (i = 0; i < n; i++)
    x->limbs[i] = mpz_getlimbn (z, (mp_size_t) i);
}

void
FZ_P (vm_cap) (FZ_P (vm) *vm)
{
  int i;
  for (i = 0; i < FZ_NREGS; i++)
    if (mpz_size (vm->r[i]) > FZ_REG_LIMBS)
      mpz_tdiv_r_2exp (vm->r[i], vm->r[i], 64 * FZ_REG_LIMBS);
}

/* Number of bits of |x| (0 for 0).  */
static size_t
FZ_P (bits) (mpz_srcptr x)
{
  return mpz_sgn (x) ? mpz_sizeinbase (x, 2) : 0;
}

static int
FZ_P (str_base) (unsigned byte)
{
  /* 2..62 and -2..-36 (upper-case digits): 96 bases.  */
  unsigned k = byte % 96;
  return k < 61 ? (int) k + 2 : -(int) (k - 61 + 2);
}

static void
FZ_P (free_str) (char *s)
{
  void (*freefunc) (void *, size_t);
  mp_get_memory_functions (NULL, NULL, &freefunc);
  freefunc (s, strlen (s) + 1);
}

int
FZ_P (vm_exec) (FZ_P (vm) *vm, const fz_insn *in, fz_out *out)
{
  mpz_ptr d = vm->r[in->r[0] % FZ_NREGS];
  mpz_ptr c = vm->r[in->r[1] % FZ_NREGS]; /* second output or operand */
  mpz_srcptr a = vm->r[in->r[2] % FZ_NREGS];
  mpz_srcptr b = vm->r[in->r[3] % FZ_NREGS];
  mpz_srcptr e = vm->r[in->r[4] % FZ_NREGS];
  const unsigned long ui = fz_uimm (in);
  const long si = fz_simm (in);
  const mp_bitcnt_t shift = (mp_bitcnt_t) (in->imm % 4500);
  const int qr_alias = (in->r[0] % FZ_NREGS) == (in->r[1] % FZ_NREGS);
  mpz_t t, u;

  switch (in->op % FZ_MPZ_NOPS)
    {
    case FZ_MPZ_OP_add: mpz_add (d, a, b); break;
    case FZ_MPZ_OP_sub: mpz_sub (d, a, b); break;
    case FZ_MPZ_OP_mul: mpz_mul (d, a, b); break;
    case FZ_MPZ_OP_add_ui: mpz_add_ui (d, a, ui); break;
    case FZ_MPZ_OP_sub_ui: mpz_sub_ui (d, a, ui); break;
    case FZ_MPZ_OP_ui_sub: mpz_ui_sub (d, ui, a); break;
    case FZ_MPZ_OP_mul_si: mpz_mul_si (d, a, si); break;
    case FZ_MPZ_OP_mul_ui: mpz_mul_ui (d, a, ui); break;
    case FZ_MPZ_OP_addmul: mpz_addmul (d, a, b); break;
    case FZ_MPZ_OP_submul: mpz_submul (d, a, b); break;
    case FZ_MPZ_OP_addmul_ui: mpz_addmul_ui (d, a, ui); break;
    case FZ_MPZ_OP_submul_ui: mpz_submul_ui (d, a, ui); break;

      /* Fork-only fused operations: GMP computes the reference with
	 separate products into temporaries.  Operands may alias d.  */
    case FZ_MPZ_OP_mul_add_mul:
    case FZ_MPZ_OP_mul_sub_mul:
      {
	const int add = (in->op % FZ_MPZ_NOPS) == FZ_MPZ_OP_mul_add_mul;
#ifdef FZ_SIDE_GMP
	mpz_init (t);
	mpz_init (u);
	mpz_mul (t, a, b);
	mpz_mul (u, c, e);
	if (add)
	  mpz_add (d, t, u);
	else
	  mpz_sub (d, t, u);
	mpz_clear (t);
	mpz_clear (u);
#else
	if (add)
	  mpz_mul_add_mul (d, a, b, c, e);
	else
	  mpz_mul_sub_mul (d, a, b, c, e);
#endif
	break;
      }
    case FZ_MPZ_OP_dot_product:
      {
	/* n = 0..4 terms; each factor is any register (d included).  */
	size_t k, n = (size_t) (in->imm % 5);
	mpz_srcptr uu[4], vv[4];
	for (k = 0; k < n; k++)
	  {
	    uu[k] = vm->r[(in->imm >> (8 + 4 * k)) % FZ_NREGS];
	    vv[k] = vm->r[(in->imm >> (10 + 4 * k)) % FZ_NREGS];
	  }
#ifdef FZ_SIDE_GMP
	mpz_init (t);
	for (k = 0; k < n; k++)
	  mpz_addmul (t, uu[k], vv[k]);
	mpz_swap (d, t);
	mpz_clear (t);
#else
	mpz_dot_product (d, n, uu, vv);
#endif
	break;
      }

    case FZ_MPZ_OP_neg: mpz_neg (d, a); break;
    case FZ_MPZ_OP_abs: mpz_abs (d, a); break;
    case FZ_MPZ_OP_mul_2exp: mpz_mul_2exp (d, a, shift); break;

#define FZ_DIV3(R)							\
    case FZ_MPZ_OP_tdiv_##R: if (!mpz_sgn (b)) return 0;		\
      mpz_tdiv_##R (d, a, b); break;					\
    case FZ_MPZ_OP_fdiv_##R: if (!mpz_sgn (b)) return 0;		\
      mpz_fdiv_##R (d, a, b); break;					\
    case FZ_MPZ_OP_cdiv_##R: if (!mpz_sgn (b)) return 0;		\
      mpz_cdiv_##R (d, a, b); break;
      FZ_DIV3 (q)
      FZ_DIV3 (r)
#undef FZ_DIV3
    case FZ_MPZ_OP_tdiv_qr:
      if (!mpz_sgn (b) || qr_alias) return 0;
      mpz_tdiv_qr (d, c, a, b); break;
    case FZ_MPZ_OP_fdiv_qr:
      if (!mpz_sgn (b) || qr_alias) return 0;
      mpz_fdiv_qr (d, c, a, b); break;
    case FZ_MPZ_OP_cdiv_qr:
      if (!mpz_sgn (b) || qr_alias) return 0;
      mpz_cdiv_qr (d, c, a, b); break;

#define FZ_DIV_UI(K)							\
    case FZ_MPZ_OP_tdiv_##K##_ui: if (!ui) return 0;			\
      fz_out_u64 (out, mpz_tdiv_##K##_ui (d, a, ui)); break;		\
    case FZ_MPZ_OP_fdiv_##K##_ui: if (!ui) return 0;			\
      fz_out_u64 (out, mpz_fdiv_##K##_ui (d, a, ui)); break;		\
    case FZ_MPZ_OP_cdiv_##K##_ui: if (!ui) return 0;			\
      fz_out_u64 (out, mpz_cdiv_##K##_ui (d, a, ui)); break;
      FZ_DIV_UI (q)
      FZ_DIV_UI (r)
#undef FZ_DIV_UI
    case FZ_MPZ_OP_tdiv_qr_ui:
      if (!ui || qr_alias) return 0;
      fz_out_u64 (out, mpz_tdiv_qr_ui (d, c, a, ui)); break;
    case FZ_MPZ_OP_fdiv_qr_ui:
      if (!ui || qr_alias) return 0;
      fz_out_u64 (out, mpz_fdiv_qr_ui (d, c, a, ui)); break;
    case FZ_MPZ_OP_cdiv_qr_ui:
      if (!ui || qr_alias) return 0;
      fz_out_u64 (out, mpz_cdiv_qr_ui (d, c, a, ui)); break;
    case FZ_MPZ_OP_tdiv_ui:
      if (!ui) return 0;
      fz_out_u64 (out, mpz_tdiv_ui (a, ui)); break;
    case FZ_MPZ_OP_fdiv_ui:
      if (!ui) return 0;
      fz_out_u64 (out, mpz_fdiv_ui (a, ui)); break;
    case FZ_MPZ_OP_cdiv_ui:
      if (!ui) return 0;
      fz_out_u64 (out, mpz_cdiv_ui (a, ui)); break;

    case FZ_MPZ_OP_tdiv_q_2exp: mpz_tdiv_q_2exp (d, a, shift); break;
    case FZ_MPZ_OP_fdiv_q_2exp: mpz_fdiv_q_2exp (d, a, shift); break;
    case FZ_MPZ_OP_cdiv_q_2exp: mpz_cdiv_q_2exp (d, a, shift); break;
    case FZ_MPZ_OP_tdiv_r_2exp: mpz_tdiv_r_2exp (d, a, shift); break;
    case FZ_MPZ_OP_fdiv_r_2exp: mpz_fdiv_r_2exp (d, a, shift); break;
    case FZ_MPZ_OP_cdiv_r_2exp: mpz_cdiv_r_2exp (d, a, shift); break;

    case FZ_MPZ_OP_mod:
      if (!mpz_sgn (b)) return 0;
      mpz_mod (d, a, b); break;
    case FZ_MPZ_OP_mod_ui:
      if (!ui) return 0;
      fz_out_u64 (out, mpz_mod_ui (d, a, ui)); break;
    case FZ_MPZ_OP_divexact:
      /* Make the dividend divisible first: t = a - (a tdiv_r b).  */
      if (!mpz_sgn (b)) return 0;
      mpz_init (t);
      mpz_tdiv_r (t, a, b);
      mpz_sub (t, a, t);
      if (d == b)
	mpz_divexact (d, t, b);
      else
	{
	  mpz_set (d, t);
	  mpz_divexact (d, d, b);
	}
      mpz_clear (t);
      break;
    case FZ_MPZ_OP_divexact_ui:
      if (!ui) return 0;
      mpz_init (t);
      mpz_tdiv_r_ui (t, a, ui);
      mpz_sub (t, a, t);
      mpz_set (d, t);
      mpz_divexact_ui (d, d, ui);
      mpz_clear (t);
      break;
    case FZ_MPZ_OP_divisible_p:
      /* GMP defines d == 0: only 0 is divisible by 0.  */
      fz_out_i64 (out, mpz_divisible_p (a, b) != 0); break;
    case FZ_MPZ_OP_divisible_ui_p:
      fz_out_i64 (out, mpz_divisible_ui_p (a, ui) != 0); break;
    case FZ_MPZ_OP_congruent_p:
      fz_out_i64 (out, mpz_congruent_p (a, b, e) != 0); break;

    case FZ_MPZ_OP_sqrt:
      if (mpz_sgn (a) < 0) return 0;
      mpz_sqrt (d, a); break;
    case FZ_MPZ_OP_sqrtrem:
      if (mpz_sgn (a) < 0 || qr_alias) return 0;
      mpz_sqrtrem (d, c, a); break;
    case FZ_MPZ_OP_root:
    case FZ_MPZ_OP_rootrem:
      {
	unsigned long n = 1 + (unsigned long) (in->imm % 12);
	if (mpz_sgn (a) < 0 && n % 2 == 0) return 0;
	if ((in->op % FZ_MPZ_NOPS) == FZ_MPZ_OP_root)
	  fz_out_i64 (out, mpz_root (d, a, n) != 0);
	else
	  {
	    if (qr_alias) return 0;
	    mpz_rootrem (d, c, a, n);
	  }
	break;
      }
    case FZ_MPZ_OP_perfect_square_p:
      fz_out_i64 (out, mpz_perfect_square_p (a) != 0); break;

    case FZ_MPZ_OP_pow_ui:
      {
	unsigned long n = (unsigned long) (in->imm % 300);
	if (FZ_P (bits) (a) * n > 64 * FZ_REG_LIMBS) return 0;
	mpz_pow_ui (d, a, n);
	break;
      }
    case FZ_MPZ_OP_ui_pow_ui:
      {
	unsigned long n = (unsigned long) (in->r[1] % 200);
	size_t bits = 0;
	while (bits < 64 && (ui >> bits))
	  bits++;
	if (bits * n > 64 * FZ_REG_LIMBS) return 0;
	mpz_ui_pow_ui (d, ui, n);
	break;
      }
    case FZ_MPZ_OP_powm:
      /* exponent >= 0 (a negative one needs an inverse), bounded sizes.  */
      if (!mpz_sgn (e) || mpz_sgn (b) < 0 || mpz_size (b) > 2
	  || mpz_size (e) > 16)
	return 0;
      mpz_powm (d, a, b, e); break;
    case FZ_MPZ_OP_powm_ui:
      if (!mpz_sgn (e) || mpz_size (e) > 16) return 0;
      mpz_powm_ui (d, a, ui, e); break;

    case FZ_MPZ_OP_gcd: mpz_gcd (d, a, b); break;
    case FZ_MPZ_OP_gcd_ui:
      fz_out_u64 (out, mpz_gcd_ui ((in->r[1] & 0x80) ? NULL : d, a, ui));
      break;
    case FZ_MPZ_OP_gcdext:
      {
	/* g = d, s = c, t = the register of r[4] or NULL.  GMP defines the
	   cofactors uniquely, so they are compared exactly.  */
	mpz_ptr tt = (in->r[4] & 0x40) ? NULL : vm->r[in->r[4] % FZ_NREGS];
	unsigned rg = in->r[0] % FZ_NREGS, rs = in->r[1] % FZ_NREGS;
	unsigned rt = in->r[4] % FZ_NREGS;
	if (rg == rs || (tt && (rt == rg || rt == rs))) return 0;
	mpz_gcdext (d, c, tt, a, b);
	break;
      }
    case FZ_MPZ_OP_lcm: mpz_lcm (d, a, b); break;
    case FZ_MPZ_OP_lcm_ui: mpz_lcm_ui (d, a, ui); break;
    case FZ_MPZ_OP_invert:
      {
	int ok;
	if (!mpz_sgn (b)) return 0;
	ok = mpz_invert (d, a, b) != 0;
	fz_out_i64 (out, ok);
	if (!ok) /* GMP leaves the result undefined */
	  mpz_set_ui (d, 0);
	break;
      }

    case FZ_MPZ_OP_and: mpz_and (d, a, b); break;
    case FZ_MPZ_OP_ior: mpz_ior (d, a, b); break;
    case FZ_MPZ_OP_xor: mpz_xor (d, a, b); break;
    case FZ_MPZ_OP_com: mpz_com (d, a); break;
    case FZ_MPZ_OP_setbit: mpz_setbit (d, shift); break;
    case FZ_MPZ_OP_clrbit: mpz_clrbit (d, shift); break;
    case FZ_MPZ_OP_combit: mpz_combit (d, shift); break;
    case FZ_MPZ_OP_tstbit: fz_out_i64 (out, mpz_tstbit (a, shift)); break;
    case FZ_MPZ_OP_scan0: fz_out_u64 (out, mpz_scan0 (a, shift)); break;
    case FZ_MPZ_OP_scan1: fz_out_u64 (out, mpz_scan1 (a, shift)); break;
    case FZ_MPZ_OP_popcount: fz_out_u64 (out, mpz_popcount (a)); break;
    case FZ_MPZ_OP_hamdist: fz_out_u64 (out, mpz_hamdist (a, b)); break;

    case FZ_MPZ_OP_cmp: fz_out_sign (out, mpz_cmp (a, b)); break;
    case FZ_MPZ_OP_cmpabs: fz_out_sign (out, mpz_cmpabs (a, b)); break;
    case FZ_MPZ_OP_cmp_ui: fz_out_sign (out, mpz_cmp_ui (a, ui)); break;
    case FZ_MPZ_OP_cmp_si: fz_out_sign (out, mpz_cmp_si (a, si)); break;
    case FZ_MPZ_OP_cmpabs_ui: fz_out_sign (out, mpz_cmpabs_ui (a, ui)); break;
    case FZ_MPZ_OP_cmp_d:
    case FZ_MPZ_OP_cmpabs_d:
      {
	double x = fz_dimm (in);
	if (isnan (x)) return 0; /* GMP: invalid operation */
	fz_out_sign (out, (in->op % FZ_MPZ_NOPS) == FZ_MPZ_OP_cmp_d
		     ? mpz_cmp_d (a, x) : mpz_cmpabs_d (a, x));
	break;
      }
    case FZ_MPZ_OP_sgn: fz_out_i64 (out, mpz_sgn (a)); break;
    case FZ_MPZ_OP_size: fz_out_u64 (out, mpz_size (a)); break;
    case FZ_MPZ_OP_sizeinbase:
      {
	int base = 2 + (int) (in->imm % 61);
	size_t s = mpz_sizeinbase (a, base);
#ifdef FZ_SIDE_GMP
	/* GMP may return one too big for a base that is not a power of 2;
	   mini-gmp's value is exact.  Make GMP's exact for the comparison.  */
	if (mpz_sgn (a) && s > 1)
	  {
	    mpz_init (t);
	    mpz_ui_pow_ui (t, (unsigned long) base, s - 1);
	    if (mpz_cmpabs (a, t) < 0)
	      s--;
	    mpz_clear (t);
	  }
#endif
	fz_out_u64 (out, s);
	break;
      }
    case FZ_MPZ_OP_getlimbn:
      fz_out_u64 (out, mpz_getlimbn (a, (mp_size_t) (in->imm
						     % (mpz_size (a) + 2))));
      break;
    case FZ_MPZ_OP_get_ui: fz_out_u64 (out, mpz_get_ui (a)); break;
    case FZ_MPZ_OP_get_si: fz_out_i64 (out, mpz_get_si (a)); break;
    case FZ_MPZ_OP_get_d:
      {
	double x = mpz_get_d (a);
	uint64_t bits;
	memcpy (&bits, &x, sizeof bits);
	fz_out_u64 (out, bits);
	break;
      }
    case FZ_MPZ_OP_fits:
      fz_out_i64 (out, (mpz_fits_slong_p (a) != 0)
		  | (mpz_fits_ulong_p (a) != 0) << 1
		  | (mpz_fits_sint_p (a) != 0) << 2
		  | (mpz_fits_uint_p (a) != 0) << 3
		  | (mpz_fits_sshort_p (a) != 0) << 4
		  | (mpz_fits_ushort_p (a) != 0) << 5);
      break;

    case FZ_MPZ_OP_set: mpz_set (d, a); break;
    case FZ_MPZ_OP_set_ui: mpz_set_ui (d, ui); break;
    case FZ_MPZ_OP_set_si: mpz_set_si (d, si); break;
    case FZ_MPZ_OP_set_d:
      if (!isfinite (fz_dimm (in))) return 0;
      mpz_set_d (d, fz_dimm (in)); break;
    case FZ_MPZ_OP_swap: mpz_swap (d, c); break;
    case FZ_MPZ_OP_init_set:
      mpz_init_set (t, a); mpz_swap (d, t); mpz_clear (t); break;
    case FZ_MPZ_OP_init_set_ui:
      mpz_init_set_ui (t, ui); mpz_swap (d, t); mpz_clear (t); break;
    case FZ_MPZ_OP_init_set_si:
      mpz_init_set_si (t, si); mpz_swap (d, t); mpz_clear (t); break;
    case FZ_MPZ_OP_init_set_d:
      if (!isfinite (fz_dimm (in))) return 0;
      mpz_init_set_d (t, fz_dimm (in)); mpz_swap (d, t); mpz_clear (t);
      break;
    case FZ_MPZ_OP_init2:
      mpz_init2 (t, (mp_bitcnt_t) (in->imm % 5000));
      mpz_set (t, a);
      mpz_swap (d, t);
      mpz_clear (t);
      break;
    case FZ_MPZ_OP_realloc2:
      /* GMP: if the value does not fit the new size, it becomes 0.  */
      mpz_realloc2 (d, (mp_bitcnt_t) (in->imm % 5000)); break;

    case FZ_MPZ_OP_fac_ui:
      mpz_fac_ui (d, (unsigned long) (in->imm % 1001)); break;
    case FZ_MPZ_OP_2fac_ui:
      mpz_2fac_ui (d, (unsigned long) (in->imm % 2001)); break;
    case FZ_MPZ_OP_mfac_uiui:
      {
	/* m = 0..19, or ULONG_MAX - k (the product is just n).  */
	unsigned long m = in->r[1] < 240 ? in->r[1] % 20
	  : ~0UL - (in->r[1] - 240);
	mpz_mfac_uiui (d, (unsigned long) (in->imm % 1001), m);
	break;
      }
    case FZ_MPZ_OP_bin_uiui:
      {
	unsigned long n = (unsigned long) (in->imm % 2001);
	mpz_bin_uiui (d, n, (unsigned long) ((in->imm >> 16) % (n + 3)));
	break;
      }

    case FZ_MPZ_OP_get_str:
      {
	int base = FZ_P (str_base) (in->r[1]);
	if (in->r[4] & 0x20)
	  {
	    char *s = mpz_get_str (NULL, base, a);
	    fz_out_str (out, s);
	    FZ_P (free_str) (s);
	  }
	else
	  {
	    char buf[64 * FZ_REG_LIMBS + 2];
	    char *s = mpz_get_str (buf, base, a);
	    fz_out_i64 (out, s == buf);
	    fz_out_str (out, buf);
	  }
	break;
      }
    case FZ_MPZ_OP_export_import:
      {
	/* Export a with one layout, import the bytes with another into d.  */
	unsigned char buf[16 * FZ_REG_LIMBS + 32];
	size_t count = 0, size1 = 1 + in->imm % 9, size2 = 1 + (in->imm >> 4) % 9;
	int order1 = (in->imm >> 8) & 1 ? 1 : -1;
	int order2 = (in->imm >> 9) & 1 ? 1 : -1;
	int endian1 = (int) ((in->imm >> 10) % 3) - 1;
	int endian2 = (int) ((in->imm >> 12) % 3) - 1;
	memset (buf, 0xa5, sizeof buf);
	mpz_export (buf, &count, order1, size1, endian1, 0, a);
	fz_out_u64 (out, count);
	fz_out_bytes (out, buf, count * size1);
	mpz_import (d, count * size1 / size2, order2, size2, endian2, 0, buf);
	if (in->imm & 0x4000)
	  mpz_neg (d, d);
	break;
      }
    case FZ_MPZ_OP_limbs_modify:
      {
	/* Grow d by 1..3 limbs through the limbs API, keeping its limbs.  */
	size_t k = mpz_size (d), n = k + 1 + in->imm % 3, i;
	mp_limb_t *p = mpz_limbs_modify (d, (mp_size_t) n);
	for (i = k; i < n; i++)
	  p[i] = (i + 1 == n && (in->imm & 0x100)) ? 0 : in->imm * (i + 1);
	if (k)
	  p[0] ^= (mp_limb_t) (in->imm >> 3);
	mpz_limbs_finish (d, (in->imm & 0x200) ? -(mp_size_t) n
			  : (mp_size_t) n);
	break;
      }
    case FZ_MPZ_OP_limbs_write:
      {
	/* Overwrite d with 1..12 limbs, the top ones possibly zero
	   (mpz_limbs_finish normalizes).  */
	size_t n = 1 + in->imm % 12, i, zeros = (in->imm >> 4) % 3;
	mp_limb_t *p = mpz_limbs_write (d, (mp_size_t) n);
	for (i = 0; i < n; i++)
	  p[i] = i + zeros >= n ? 0 : (in->imm >> 8) * (2 * i + 1) + i;
	mpz_limbs_finish (d, (in->imm & 0x80) ? -(mp_size_t) n
			  : (mp_size_t) n);
	break;
      }
    case FZ_MPZ_OP_roinit_n:
      {
	/* A read-only view of a's low limbs, with either sign, used as an
	   operand.  d must not share a's limbs while being written.  */
	mpz_t ro;
	size_t n = in->imm % (mpz_size (a) + 1);
	if (d == a) return 0;
	mpz_roinit_n (ro, mpz_limbs_read (a), (in->imm & 0x100)
		      ? -(mp_size_t) n : (mp_size_t) n);
	mpz_add (d, ro, b);
	break;
      }

    default:
      abort ();
    }
  return 1;
}
