/* The mpz "VM" of fuzz_mpz: FZ_NREGS mpz registers and one interpreter,
   compiled twice from mpz_vm.inc: once against mini-gmp.h (mini_vm_*) and
   once against GMP's gmp.h (gmp_vm_*).  */

#ifndef FZ_MPZ_VM_H
#define FZ_MPZ_VM_H

#include "fz_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Every operation, in opcode order (opcode = input byte % FZ_MPZ_NOPS).
   Appending keeps existing corpus entries meaningful; reordering does not
   break anything but reshuffles them.  */
#define FZ_MPZ_OPS(X)							\
  X(add) X(sub) X(mul) X(add_ui) X(sub_ui) X(ui_sub) X(mul_si) X(mul_ui) \
  X(addmul) X(submul) X(addmul_ui) X(submul_ui)				\
  X(mul_add_mul) X(mul_sub_mul) X(dot_product)				\
  X(neg) X(abs) X(mul_2exp)						\
  X(tdiv_q) X(fdiv_q) X(cdiv_q) X(tdiv_r) X(fdiv_r) X(cdiv_r)		\
  X(tdiv_qr) X(fdiv_qr) X(cdiv_qr)					\
  X(tdiv_q_ui) X(fdiv_q_ui) X(cdiv_q_ui) X(tdiv_r_ui) X(fdiv_r_ui)	\
  X(cdiv_r_ui) X(tdiv_qr_ui) X(fdiv_qr_ui) X(cdiv_qr_ui)		\
  X(tdiv_ui) X(fdiv_ui) X(cdiv_ui)					\
  X(tdiv_q_2exp) X(fdiv_q_2exp) X(cdiv_q_2exp)				\
  X(tdiv_r_2exp) X(fdiv_r_2exp) X(cdiv_r_2exp)				\
  X(mod) X(mod_ui) X(divexact) X(divexact_ui)				\
  X(divisible_p) X(divisible_ui_p) X(congruent_p)			\
  X(sqrt) X(sqrtrem) X(root) X(rootrem) X(perfect_square_p)		\
  X(pow_ui) X(ui_pow_ui) X(powm) X(powm_ui)				\
  X(gcd) X(gcd_ui) X(gcdext) X(lcm) X(lcm_ui) X(invert)			\
  X(and) X(ior) X(xor) X(com)						\
  X(setbit) X(clrbit) X(combit) X(tstbit) X(scan0) X(scan1)		\
  X(popcount) X(hamdist)						\
  X(cmp) X(cmpabs) X(cmp_ui) X(cmp_si) X(cmpabs_ui) X(cmp_d) X(cmpabs_d) \
  X(sgn) X(size) X(sizeinbase) X(getlimbn)				\
  X(get_ui) X(get_si) X(get_d) X(fits)					\
  X(set) X(set_ui) X(set_si) X(set_d) X(swap)				\
  X(init_set) X(init_set_ui) X(init_set_si) X(init_set_d) X(init2)	\
  X(realloc2) X(fac_ui) X(2fac_ui) X(mfac_uiui) X(bin_uiui)		\
  X(get_str) X(export_import) X(limbs_modify) X(limbs_write) X(roinit_n)

enum
{
#define FZ_X(name) FZ_MPZ_OP_##name,
  FZ_MPZ_OPS (FZ_X)
#undef FZ_X
  FZ_MPZ_NOPS
};

const char *fz_mpz_op_name (unsigned op); /* op already reduced */

typedef struct mini_vm mini_vm;
typedef struct gmp_vm gmp_vm;

#define FZ_DECLARE_VM(P)						\
  P##_vm *P##_vm_new (void);						\
  void P##_vm_free (P##_vm *vm);					\
  void P##_vm_load (P##_vm *vm, int reg, const fz_int *x);		\
  void P##_vm_store (const P##_vm *vm, int reg, fz_int *x);		\
  /* Runs one instruction; returns 1 if it ran, 0 if a precondition	\
     (division by zero, ...) skipped it.  Scalar results go to *out.  */ \
  int P##_vm_exec (P##_vm *vm, const fz_insn *in, fz_out *out);		\
  /* Reduces every register over FZ_REG_LIMBS limbs.  */		\
  void P##_vm_cap (P##_vm *vm);

FZ_DECLARE_VM (mini)
FZ_DECLARE_VM (gmp)

#ifdef __cplusplus
}
#endif

#endif /* FZ_MPZ_VM_H */
