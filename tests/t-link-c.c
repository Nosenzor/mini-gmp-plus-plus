/* A C program that links against mini-gmp-plus-plus and nothing else, to check
 * that the library brings in every library it needs itself (the math library,
 * for the sqrt() call in mpz_rootrem).  The other tests cannot check this:
 * they link GMP, libm or the C++ runtime on their own.
 */
#include "../mini-gmp.h"

int main(void) {
  mpz_t x;
  int ok;

  mpz_init_set_ui (x, 49);
  mpz_sqrt (x, x);
  ok = mpz_cmp_ui (x, 7) == 0;
  mpz_clear (x);
  return ok ? 0 : 1;
}
