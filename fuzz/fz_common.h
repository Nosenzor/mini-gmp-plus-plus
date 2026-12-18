/* Shared plain-C bridge for the differential fuzz targets.

   Nothing here includes mini-gmp.h or gmp.h: values cross between the
   mini-gmp side and the GMP side only as fz_int (sign + 64-bit limbs) and
   fz_out (a byte log of a step's scalar results), so no translation unit
   ever needs both headers.  See fuzz/README.md.  */

#ifndef FZ_COMMON_H
#define FZ_COMMON_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Largest value a step may produce (limbs).  Registers are reduced to
   FZ_REG_LIMBS after each step, so no op result can exceed this; a larger
   one is a harness bug and aborts with a message.  */
#define FZ_MAX_LIMBS 320
/* Registers are reduced modulo 2^(64*FZ_REG_LIMBS) after every step.  */
#define FZ_REG_LIMBS 64
/* Number of registers of each VM.  */
#define FZ_NREGS 4
/* Instructions run per input, at most.  */
#define FZ_MAX_STEPS 64

/* Integer value: sign in {-1, 0, 1}; n == 0 iff sign == 0; limbs[n-1] != 0.  */
typedef struct
{
  int sign;
  size_t n;
  uint64_t limbs[FZ_MAX_LIMBS];
} fz_int;

/* Byte log of a step's scalar outputs (return values, strings...).  */
typedef struct
{
  size_t len;
  unsigned char buf[16384];
} fz_out;

void fz_out_reset (fz_out *o);
void fz_out_u64 (fz_out *o, uint64_t v);
void fz_out_i64 (fz_out *o, int64_t v);
void fz_out_sign (fz_out *o, int cmp_result); /* stores (c > 0) - (c < 0) */
void fz_out_bytes (fz_out *o, const void *p, size_t n);
void fz_out_str (fz_out *o, const char *s);
int fz_out_equal (const fz_out *a, const fz_out *b);
void fz_out_print (const char *label, const fz_out *o);

/* Input reader: reads past the end return zeros.  */
typedef struct
{
  const uint8_t *p;
  size_t n;
} fz_reader;

uint8_t fz_u8 (fz_reader *r);
uint64_t fz_u64 (fz_reader *r);
int fz_exhausted (const fz_reader *r);

/* Decodes one integer: a header byte h gives the limb count (h % 13, so
   both sides of the 5-limb stack buffer), the sign (bit 4) and a pattern
   (h >> 5): raw limbs from the input, all-ones limbs, a single bit in the
   top limb, all-ones but the low limb, or one raw top limb over zeros.  */
void fz_read_int (fz_reader *r, fz_int *x);
void fz_int_normalize (fz_int *x);
int fz_int_equal (const fz_int *a, const fz_int *b);
void fz_int_print (const char *label, const fz_int *x);
/* Aborts with a message: for a value that cannot be represented.  */
void fz_int_check_size (size_t n);

/* One instruction: an opcode, five operand bytes (register index is
   byte % FZ_NREGS; the high bits pick small parameters) and an immediate.  */
typedef struct
{
  uint8_t op;
  uint8_t r[5];
  uint64_t imm;
} fz_insn;

/* Returns 0 when the input is exhausted.  */
int fz_read_insn (fz_reader *r, fz_insn *in);
void fz_insn_print (const char *name, const fz_insn *in);

/* Shaped immediates, so that small and boundary values are common:
   selected by the two high bits of r[4].  */
unsigned long fz_uimm (const fz_insn *in);
long fz_simm (const fz_insn *in);
/* The immediate's bits as a double (any value, NaN included).  */
double fz_dimm (const fz_insn *in);

/* An output base for mpz_get_str / mpq_get_str: 2..62, or -2..-36
   (upper-case digits).  */
int fz_str_base (unsigned byte);

#ifdef __cplusplus
}
#endif

#endif /* FZ_COMMON_H */
