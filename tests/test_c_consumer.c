/* A consumer written in C that links the library and nothing else.
 *
 * The check is mostly that this program links: mini-gmp.c calls sqrt(), so
 * the library has to bring the math library with it, and nothing in the
 * library may need the C++ runtime.  Do not add "m" or any other library to
 * this target in CMakeLists.txt, nor enable CXX in tests/c_consumer.
 *
 * Built twice: in the library's build tree, and against the installed package
 * (tests/c_consumer, static builds only).
 *
 * No assert(): Release builds compile it out.
 */
#include <stdio.h>

#ifdef MINI_GMP_PLUS_INSTALLED_HEADERS
#include <mini-gmp-plus-plus/mini-gmp.h>
#else
#include "mini-gmp.h"
#endif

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
  /* In SIMD builds, mpn_popcount comes from mini-gmp-simd.cpp. */
  ok = ok && mpz_popcount (square) > 0;

  mpz_clear (square);
  mpz_clear (root);
  mpz_clear (expected);

  if (!ok)
    fprintf (stderr, "wrong mpz_sqrt or mpz_popcount of 10^60\n");
  return ok ? 0 : 1;
}
