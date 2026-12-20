/* fuzz_str conversions, GMP (reference) side.  */
#include "str_side.h"
#include <gmp.h>
#define FZ_SIDE_GMP 1
#define FZ_P(x) gmp_##x
#include "str_side.inc"
