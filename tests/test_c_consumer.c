/* A consumer written in C that links the library and nothing else.
 *
 * The check is mostly that this program links: mini-gmp.c calls sqrt(), so
 * the library has to bring the math library with it.  Do not add "m" or any
 * other library to this target in CMakeLists.txt.
 *
 * No assert(): Release builds compile it out.
 */
#include <stdio.h>

#include "mini-gmp.h"

int
main (void)
{
  mpz_t square, root, expected;
  int ok;

  mpz_init (square);
  mpz_init (root);
  mpz_init (expected);

  mpz_ui_pow_ui (square, 10, 60);
  mpz_ui_pow_ui (expected, 10, 30);
  mpz_sqrt (root, square);
  ok = mpz_cmp (root, expected) == 0;

  mpz_clear (square);
  mpz_clear (root);
  mpz_clear (expected);

  if (!ok)
    fprintf (stderr, "mpz_sqrt (10^60) != 10^30\n");
  return ok ? 0 : 1;
}
