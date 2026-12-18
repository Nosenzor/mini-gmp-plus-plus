/* The mpq "VM" of fuzz_mpq: FZ_NREGS rational registers and one
   interpreter, compiled twice from mpq_vm.inc: against mini-mpq.h
   (mini_qvm_*) and against GMP's gmp.h (gmp_qvm_*).  */

#ifndef FZ_MPQ_VM_H
#define FZ_MPQ_VM_H

#include "fz_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FZ_MPQ_OPS(X)							\
  X(add) X(sub) X(mul) X(div) X(inv) X(neg) X(abs)			\
  X(mul_2exp) X(div_2exp)						\
  X(cmp) X(cmp_si) X(cmp_ui) X(cmp_z) X(equal) X(sgn)			\
  X(get_d) X(set_d) X(set_si) X(set_ui) X(set_z)			\
  X(set_num) X(set_den) X(get_num) X(get_den) X(mpz_set_q)		\
  X(set) X(swap) X(get_str) X(str_round_trip) X(canonicalize)

enum
{
#define FZ_X(name) FZ_MPQ_OP_##name,
  FZ_MPQ_OPS (FZ_X)
#undef FZ_X
  FZ_MPQ_NOPS
};

const char *fz_mpq_op_name (unsigned op); /* op already reduced */

typedef struct mini_qvm mini_qvm;
typedef struct gmp_qvm gmp_qvm;

#define FZ_DECLARE_QVM(P)						\
  P##_qvm *P##_qvm_new (void);						\
  void P##_qvm_free (P##_qvm *vm);					\
  /* Loads num/den (den's sign is ignored, 0 means 1), canonicalized.  */ \
  void P##_qvm_load (P##_qvm *vm, int reg, const fz_int *num,		\
		     const fz_int *den);				\
  void P##_qvm_store (const P##_qvm *vm, int reg, fz_int *num,		\
		      fz_int *den);					\
  int P##_qvm_exec (P##_qvm *vm, const fz_insn *in, fz_out *out);	\
  /* Reduces numerator and denominator of any register over		\
     FZ_REG_LIMBS limbs modulo 2^(64 FZ_REG_LIMBS), then canonicalizes.  */ \
  void P##_qvm_cap (P##_qvm *vm);

FZ_DECLARE_QVM (mini)
FZ_DECLARE_QVM (gmp)

#ifdef __cplusplus
}
#endif

#endif /* FZ_MPQ_VM_H */
