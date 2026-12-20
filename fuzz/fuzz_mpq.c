/* fuzz_mpq: differential fuzzing of mini-gmp-plus-plus's mpq functions
   against GMP.

   Input: FZ_NREGS rationals (numerator then denominator, each read with
   fz_read_int; loaded canonical), then up to FZ_MAX_STEPS instructions.
   The same program runs on a mini-mpq VM and a GMP VM; after loading and
   after every instruction all numerators, denominators and the step's
   scalar results must be identical, or the first difference is printed
   and the target aborts.  Reproduce with:  fuzz_mpq <crash-file>  */

#include "fz_common.h"
#include "mpq_vm.h"

#include <stdio.h>
#include <stdlib.h>

static const char *const op_names[] = {
#define FZ_X(name) #name,
  FZ_MPQ_OPS (FZ_X)
#undef FZ_X
};

const char *
fz_mpq_op_name (unsigned op)
{
  return op < FZ_MPQ_NOPS ? op_names[op] : "?";
}

/* [reg][0] numerator, [reg][1] denominator.  */
static fz_int before[FZ_NREGS][2], xm[FZ_NREGS][2], xg[FZ_NREGS][2];
static fz_out om, og;

static void
report (int step, const fz_insn *in, int em, int eg)
{
  int i, k;
  char label[32];
  fprintf (stderr, "\nfuzz_mpq: mini-gmp-plus-plus and GMP disagree ");
  if (step < 0)
    fprintf (stderr, "after loading the registers\n");
  else
    {
      fprintf (stderr, "at step %d\n", step);
      fz_insn_print (fz_mpq_op_name (in->op % FZ_MPQ_NOPS), in);
      for (i = 0; i < FZ_NREGS; i++)
	for (k = 0; k < 2; k++)
	  {
	    snprintf (label, sizeof label, "before r%d %s", i,
		      k ? "den" : "num");
	    fz_int_print (label, &before[i][k]);
	  }
      fprintf (stderr, "  executed: mini %d, gmp %d\n", em, eg);
      fz_out_print ("mini", &om);
      fz_out_print ("gmp ", &og);
    }
  for (i = 0; i < FZ_NREGS; i++)
    for (k = 0; k < 2; k++)
      {
	if (fz_int_equal (&xm[i][k], &xg[i][k]))
	  continue;
	snprintf (label, sizeof label, "mini r%d %s", i, k ? "den" : "num");
	fz_int_print (label, &xm[i][k]);
	snprintf (label, sizeof label, "gmp  r%d %s", i, k ? "den" : "num");
	fz_int_print (label, &xg[i][k]);
      }
  abort ();
}

static int
same_registers (const mini_qvm *m, const gmp_qvm *g)
{
  int i, same = 1;
  for (i = 0; i < FZ_NREGS; i++)
    {
      mini_qvm_store (m, i, &xm[i][0], &xm[i][1]);
      gmp_qvm_store (g, i, &xg[i][0], &xg[i][1]);
      same &= fz_int_equal (&xm[i][0], &xg[i][0])
	&& fz_int_equal (&xm[i][1], &xg[i][1]);
    }
  return same;
}

int
LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
  fz_reader rd = { data, size };
  fz_insn in;
  int i, step;
  mini_qvm *m = mini_qvm_new ();
  gmp_qvm *g = gmp_qvm_new ();

  for (i = 0; i < FZ_NREGS; i++)
    {
      fz_read_int (&rd, &before[i][0]);
      fz_read_int (&rd, &before[i][1]);
      mini_qvm_load (m, i, &before[i][0], &before[i][1]);
      gmp_qvm_load (g, i, &before[i][0], &before[i][1]);
    }
  if (!same_registers (m, g))
    report (-1, NULL, 0, 0);

  for (step = 0; step < FZ_MAX_STEPS && fz_read_insn (&rd, &in); step++)
    {
      int em, eg;
      for (i = 0; i < FZ_NREGS; i++)
	{
	  before[i][0] = xm[i][0];
	  before[i][1] = xm[i][1];
	}
      fz_out_reset (&om);
      fz_out_reset (&og);
      em = mini_qvm_exec (m, &in, &om);
      eg = gmp_qvm_exec (g, &in, &og);
      if (em != eg || !fz_out_equal (&om, &og) || !same_registers (m, g))
	report (step, &in, em, eg);
      mini_qvm_cap (m);
      gmp_qvm_cap (g);
      if (!same_registers (m, g))
	report (step, &in, em, eg);
    }

  mini_qvm_free (m);
  gmp_qvm_free (g);
  return 0;
}
