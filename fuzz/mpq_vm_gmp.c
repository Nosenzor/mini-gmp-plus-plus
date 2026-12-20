/* fuzz_mpq interpreter, GMP (reference) side.  */
#include "mpq_vm.h"
#include <gmp.h>
#define FZ_SIDE_GMP 1
#define FZ_P(x) gmp_##x
#include "mpq_vm.inc"
