/* fuzz_mpz interpreter, GMP (reference) side.  */
#include "mpz_vm.h"
#include <gmp.h>
#define FZ_SIDE_GMP 1
#define FZ_P(x) gmp_##x
#include "mpz_vm.inc"
