/* The fuzz_mpq interpreter.  Included by mpq_vm_mini.c (against
   mini-mpq.h) and by mpq_vm_gmp.c (against gmp.h, FZ_SIDE_GMP defined);
   FZ_P(x) prefixes the public names.  Same rules as mpz_vm.inc: every
   register stays canonical (GMP's mpq functions require it), operations
   GMP leaves undefined are skipped, cmp-style results are normalized.  */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fz_bridge.inc"

struct FZ_P (qvm)
{
  mpq_t r[FZ_NREGS];
};

FZ_P (qvm) *
FZ_P (qvm_new) (void)
{
  int i;
  FZ_P (qvm) *vm = (FZ_P (qvm) *) malloc (sizeof *vm);
  if (!vm)
    abort ();
  for (i = 0; i < FZ_NREGS; i++)
    mpq_init (vm->r[i]);
  return vm;
}

void
FZ_P (qvm_free) (FZ_P (qvm) *vm)
{
  int i;
  for (i = 0; i < FZ_NREGS; i++)
    mpq_clear (vm->r[i]);
  free (vm);
}

void
FZ_P (qvm_load) (FZ_P (qvm) *vm, int reg, const fz_int *num,
		 const fz_int *den)
{
  mpq_ptr q = vm->r[reg];
  FZ_P (z_load) (mpq_numref (q), num);
  FZ_P (z_load) (mpq_denref (q), den);
  mpz_abs (mpq_denref (q), mpq_denref (q));
  if (mpz_sgn (mpq_denref (q)) == 0)
    mpz_set_ui (mpq_denref (q), 1);
  mpq_canonicalize (q);
}

void
FZ_P (qvm_store) (const FZ_P (qvm) *vm, int reg, fz_int *num, fz_int *den)
{
  FZ_P (z_store) (mpq_numref (vm->r[reg]), num);
  FZ_P (z_store) (mpq_denref (vm->r[reg]), den);
}

void
FZ_P (qvm_cap) (FZ_P (qvm) *vm)
{
  int i;
  for (i = 0; i < FZ_NREGS; i++)
    {
      mpq_ptr q = vm->r[i];
      if (mpz_size (mpq_numref (q)) <= FZ_REG_LIMBS
	  && mpz_size (mpq_denref (q)) <= FZ_REG_LIMBS)
	continue;
      mpz_tdiv_r_2exp (mpq_numref (q), mpq_numref (q), 64 * FZ_REG_LIMBS);
      mpz_tdiv_r_2exp (mpq_denref (q), mpq_denref (q), 64 * FZ_REG_LIMBS);
      if (mpz_sgn (mpq_denref (q)) == 0)
	mpz_set_ui (mpq_denref (q), 1);
      mpq_canonicalize (q);
    }
}

static void
FZ_P (out_z) (fz_out *out, mpz_srcptr z)
{
  static fz_int x;
  FZ_P (z_store) (z, &x);
  fz_out_i64 (out, x.sign);
  fz_out_bytes (out, x.limbs, x.n * sizeof x.limbs[0]);
}

int
FZ_P (qvm_exec) (FZ_P (qvm) *vm, const fz_insn *in, fz_out *out)
{
  mpq_ptr d = vm->r[in->r[0] % FZ_NREGS];
  mpq_ptr c = vm->r[in->r[1] % FZ_NREGS];
  mpq_srcptr a = vm->r[in->r[2] % FZ_NREGS];
  mpq_srcptr b = vm->r[in->r[3] % FZ_NREGS];
  const unsigned long ui = fz_uimm (in);
  const long si = fz_simm (in);
  /* A second, non-zero unsigned immediate for denominators.  */
  const unsigned long ud = 1 + (unsigned long) (in->imm >> 40) % 0xffffff;
  const mp_bitcnt_t shift = (mp_bitcnt_t) (in->imm % 2000);
  mpz_t z;

  switch (in->op % FZ_MPQ_NOPS)
    {
    case FZ_MPQ_OP_add: mpq_add (d, a, b); break;
    case FZ_MPQ_OP_sub: mpq_sub (d, a, b); break;
    case FZ_MPQ_OP_mul: mpq_mul (d, a, b); break;
    case FZ_MPQ_OP_div:
      if (mpq_sgn (b) == 0) return 0;
      mpq_div (d, a, b); break;
    case FZ_MPQ_OP_inv:
      if (mpq_sgn (a) == 0) return 0;
      mpq_inv (d, a); break;
    case FZ_MPQ_OP_neg: mpq_neg (d, a); break;
    case FZ_MPQ_OP_abs: mpq_abs (d, a); break;
    case FZ_MPQ_OP_mul_2exp: mpq_mul_2exp (d, a, shift); break;
    case FZ_MPQ_OP_div_2exp: mpq_div_2exp (d, a, shift); break;

    case FZ_MPQ_OP_cmp: fz_out_sign (out, mpq_cmp (a, b)); break;
    case FZ_MPQ_OP_cmp_si: fz_out_sign (out, mpq_cmp_si (a, si, ud)); break;
    case FZ_MPQ_OP_cmp_ui: fz_out_sign (out, mpq_cmp_ui (a, ui, ud)); break;
    case FZ_MPQ_OP_cmp_z:
      fz_out_sign (out, mpq_cmp_z (a, mpq_numref (b))); break;
    case FZ_MPQ_OP_equal: fz_out_i64 (out, mpq_equal (a, b) != 0); break;
    case FZ_MPQ_OP_sgn: fz_out_i64 (out, mpq_sgn (a)); break;

    case FZ_MPQ_OP_get_d:
      {
	/* Compared bit for bit, so the sign of a zero counts too.  */
	double x = mpq_get_d (a);
	uint64_t bits;
	memcpy (&bits, &x, sizeof bits);
	fz_out_u64 (out, bits);
	break;
      }
    case FZ_MPQ_OP_set_d:
      if (!isfinite (fz_dimm (in))) return 0;
      mpq_set_d (d, fz_dimm (in)); break;
    case FZ_MPQ_OP_set_si:
      mpq_set_si (d, si, ud);
      mpq_canonicalize (d);
      break;
    case FZ_MPQ_OP_set_ui:
      mpq_set_ui (d, ui, ud);
      mpq_canonicalize (d);
      break;
    case FZ_MPQ_OP_set_z: mpq_set_z (d, mpq_numref (a)); break;
    case FZ_MPQ_OP_set_num:
      /* d's numerator becomes a's numerator: canonicalize afterwards.  */
      mpq_set_num (d, mpq_numref (a));
      mpq_canonicalize (d);
      break;
    case FZ_MPQ_OP_set_den:
      /* Any non-zero integer, negative included: canonicalize moves the
	 sign to the numerator.  */
      if (mpz_sgn (mpq_numref (a)) == 0) return 0;
      mpq_set_den (d, mpq_numref (a));
      mpq_canonicalize (d);
      break;
    case FZ_MPQ_OP_get_num:
      mpz_init (z);
      mpq_get_num (z, a);
      FZ_P (out_z) (out, z);
      mpz_clear (z);
      break;
    case FZ_MPQ_OP_get_den:
      mpz_init (z);
      mpq_get_den (z, a);
      FZ_P (out_z) (out, z);
      mpz_clear (z);
      break;
    case FZ_MPQ_OP_mpz_set_q:
      mpz_init (z);
      mpz_set_q (z, a);
      FZ_P (out_z) (out, z);
      mpz_clear (z);
      break;

    case FZ_MPQ_OP_set: mpq_set (d, a); break;
    case FZ_MPQ_OP_swap: mpq_swap (d, c); break;
    case FZ_MPQ_OP_get_str:
      {
	char *s = mpq_get_str (NULL, fz_str_base (in->r[1]), a);
	fz_out_str (out, s);
	FZ_P (free_str) (s);
	break;
      }
    case FZ_MPQ_OP_str_round_trip:
      {
	/* Print a, parse it back into d.  */
	int base = fz_str_base (in->r[1]);
	char *s = mpq_get_str (NULL, base, a);
	fz_out_i64 (out, mpq_set_str (d, s, base < 0 ? -base : base));
	FZ_P (free_str) (s);
	break;
      }
    case FZ_MPQ_OP_canonicalize:
      /* d = (a.num * b.num) / (a.den * b.num): not canonical when
	 b.num != 1, then canonicalized.  */
      if (mpz_sgn (mpq_numref (b)) == 0) return 0;
      mpz_init (z);
      mpz_mul (z, mpq_denref (a), mpq_numref (b));
      mpz_mul (mpq_numref (d), mpq_numref (a), mpq_numref (b));
      mpz_swap (mpq_denref (d), z);
      mpz_clear (z);
      mpq_canonicalize (d);
      break;

    default:
      abort ();
    }
  return 1;
}
