/* fuzz_mpz: differential fuzzing of mini-gmp-plus-plus's mpz functions
   against GMP.

   Input: FZ_NREGS integers (fz_read_int), then up to FZ_MAX_STEPS
   instructions (fz_read_insn).  The same program runs on a mini-gmp VM and
   a GMP VM; after loading and after every instruction, all registers and
   the instruction's scalar results must be identical, or the first
   difference is printed and the target aborts (libFuzzer saves the input).
   Reproduce with:  fuzz_mpz <crash-file>  */

#include "fz_common.h"
#include "mpz_vm.h"

#include <stdio.h>
#include <stdlib.h>

static const char *const op_names[] = {
#define FZ_X(name) #name,
  FZ_MPZ_OPS (FZ_X)
#undef FZ_X
};

const char *
fz_mpz_op_name (unsigned op)
{
  return op < FZ_MPZ_NOPS ? op_names[op] : "?";
}

static fz_int before[FZ_NREGS], xm[FZ_NREGS], xg[FZ_NREGS];
static fz_out om, og;

static void
report (int step, const fz_insn *in, int em, int eg)
{
  int i;
  char label[32];
  fprintf (stderr, "\nfuzz_mpz: mini-gmp-plus-plus and GMP disagree ");
  if (step < 0)
    fprintf (stderr, "after loading the registers\n");
  else
    {
      fprintf (stderr, "at step %d\n", step);
      fz_insn_print (fz_mpz_op_name (in->op % FZ_MPZ_NOPS), in);
      for (i = 0; i < FZ_NREGS; i++)
	{
	  snprintf (label, sizeof label, "before r%d", i);
	  fz_int_print (label, &before[i]);
	}
      fprintf (stderr, "  executed: mini %d, gmp %d\n", em, eg);
      fz_out_print ("mini", &om);
      fz_out_print ("gmp ", &og);
    }
  for (i = 0; i < FZ_NREGS; i++)
    {
      if (fz_int_equal (&xm[i], &xg[i]))
	continue;
      snprintf (label, sizeof label, "mini r%d", i);
      fz_int_print (label, &xm[i]);
      snprintf (label, sizeof label, "gmp  r%d", i);
      fz_int_print (label, &xg[i]);
    }
  abort ();
}

static int
same_registers (const mini_vm *m, const gmp_vm *g)
{
  int i, same = 1;
  for (i = 0; i < FZ_NREGS; i++)
    {
      mini_vm_store (m, i, &xm[i]);
      gmp_vm_store (g, i, &xg[i]);
      same &= fz_int_equal (&xm[i], &xg[i]);
    }
  return same;
}

int
LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
  fz_reader rd = { data, size };
  fz_insn in;
  int i, step;
  mini_vm *m = mini_vm_new ();
  gmp_vm *g = gmp_vm_new ();

  for (i = 0; i < FZ_NREGS; i++)
    {
      fz_read_int (&rd, &before[i]);
      mini_vm_load (m, i, &before[i]);
      gmp_vm_load (g, i, &before[i]);
    }
  if (!same_registers (m, g))
    report (-1, NULL, 0, 0);

  for (step = 0; step < FZ_MAX_STEPS && fz_read_insn (&rd, &in); step++)
    {
      int em, eg;
      for (i = 0; i < FZ_NREGS; i++)
	before[i] = xm[i];
      fz_out_reset (&om);
      fz_out_reset (&og);
      em = mini_vm_exec (m, &in, &om);
      eg = gmp_vm_exec (g, &in, &og);
      if (em != eg || !fz_out_equal (&om, &og) || !same_registers (m, g))
	report (step, &in, em, eg);
      mini_vm_cap (m);
      gmp_vm_cap (g);
      if (!same_registers (m, g))
	report (step, &in, em, eg);
    }

  mini_vm_free (m);
  gmp_vm_free (g);
  return 0;
}
