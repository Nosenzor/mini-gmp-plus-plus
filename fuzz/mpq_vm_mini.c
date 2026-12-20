/* fuzz_mpq interpreter, mini-gmp-plus-plus side.  */
#include "mpq_vm.h"
#include "mini-gmp.h"
#include "mini-mpq.h"
#define FZ_P(x) mini_##x
#include "mpq_vm.inc"
