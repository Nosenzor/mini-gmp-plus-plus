/* fuzz_mpz interpreter, mini-gmp-plus-plus side.  */
#include "mpz_vm.h"
#include "mini-gmp.h"
#define FZ_P(x) mini_##x
#include "mpz_vm.inc"
