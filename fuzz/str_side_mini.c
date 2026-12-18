/* fuzz_str conversions, mini-gmp-plus-plus side.  */
#include "str_side.h"
#include "mini-gmp.h"
#include "mini-mpq.h"
#define FZ_P(x) mini_##x
#include "str_side.inc"
