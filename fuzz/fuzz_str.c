/* fuzz_str: differential fuzzing of string conversions (mpz_set_str,
   mpz_get_str, mpq_set_str, mpq_get_str) against GMP.

   Input: byte 0 picks the parse base (0 or 2..62), bytes 1..4 four output
   bases (2..62 or -2..-36), byte 5 flags; the rest, cut at the first NUL
   and at FZ_STR_MAX characters, is the string.  Checks: both libraries
   accept or reject the same strings; accepted strings have the same value;
   the value prints identically in every output base (rationals are
   canonicalized before printing), and an integer's output parses back to
   it (fuzz_mpq checks the rational round trip).
   Reproduce with:  fuzz_str <crash-file>  */

#include "fz_common.h"
#include "str_side.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Keeps values under FZ_MAX_LIMBS limbs in every base.  */
#define FZ_STR_MAX 1000

static fz_int vm_, vg_, nm_, ng_, dm_, dg_, back_;

/* Known parser difference, PENDING THE OWNER'S DECISION (see
   fuzz/README.md, "Known differences").  It is an accept/reject difference
   only; whenever both libraries accept a string, the values must agree.
   To make the fuzzer strict, return NULL from known_difference.

   B. Base 0, a bare "0x" / "0b" prefix with no digits ("0x", "-0b "):
      GMP accepts it as 0; mini-gmp rejects it (upstream mini-gmp's own
      tests/t-str.c requires the rejection).

   A string part is the whole mpz string, or the numerator or denominator
   side of an mpq string.  */
static int
part_is_bare_prefix (const char *p, const char *end)
{
  while (p < end && isspace ((unsigned char) *p))
    p++;
  if (p < end && *p == '-')
    p++;
  if (!(p + 1 < end && p[0] == '0' && strchr ("xXbB", p[1])))
    return 0;
  for (p += 2; p < end; p++)
    if (!isspace ((unsigned char) *p))
      return 0;
  return 1;
}

static const char *
known_difference (const char *s, int base, int is_mpq, int rm, int rg)
{
  const char *end = s + strlen (s);
  const char *slash = is_mpq ? strchr (s, '/') : NULL;
  const char *mid = slash ? slash : end;
  if (rm != 0 && rg == 0 && base == 0
      && (part_is_bare_prefix (s, mid)
	  || (slash && part_is_bare_prefix (slash + 1, end))))
    return "B: bare 0x/0b prefix in base 0";
  return NULL;
}

static void
print_str (const char *label, const char *s)
{
  const unsigned char *p = (const unsigned char *) s;
  fprintf (stderr, "  %s: \"", label);
  for (; *p; p++)
    {
      if (*p >= 0x20 && *p < 0x7f && *p != '"' && *p != '\\')
	fputc (*p, stderr);
      else
	fprintf (stderr, "\\x%02x", *p);
    }
  fprintf (stderr, "\"\n");
}

static void
fail (const char *what, const char *s, int base)
{
  fprintf (stderr, "\nfuzz_str: %s\n  base %d\n", what, base);
  print_str ("input", s);
}

static void
check_mpz (const char *s, int base, const int *out_bases)
{
  int i;
  int rm = mini_str_mpz (s, base, &vm_);
  int rg = gmp_str_mpz (s, base, &vg_);
  if (known_difference (s, base, 0, rm, rg))
    return;
  if (rm != rg)
    {
      fail ("mpz_set_str accept/reject differs", s, base);
      fprintf (stderr, "  mini returns %d, gmp returns %d\n", rm, rg);
      if (rg == 0)
	fz_int_print ("gmp value", &vg_);
      if (rm == 0)
	fz_int_print ("mini value", &vm_);
      abort ();
    }
  if (rm != 0)
    return;
  if (!fz_int_equal (&vm_, &vg_))
    {
      fail ("mpz_set_str values differ", s, base);
      fz_int_print ("mini", &vm_);
      fz_int_print ("gmp ", &vg_);
      abort ();
    }
  for (i = 0; i < 4; i++)
    {
      int ob = out_bases[i];
      char *sm = mini_str_mpz_get (&vm_, ob);
      char *sg = gmp_str_mpz_get (&vg_, ob);
      int ok = strcmp (sm, sg) == 0;
      if (!ok)
	{
	  fail ("mpz_get_str differs", s, base);
	  fprintf (stderr, "  output base %d\n", ob);
	  fz_int_print ("value", &vm_);
	  print_str ("mini", sm);
	  print_str ("gmp ", sg);
	  abort ();
	}
      /* Parses back (negative bases print upper-case digits; parsing
	 with |base| <= 36 is case-insensitive).  */
      if (mini_str_mpz (sm, ob < 0 ? -ob : ob, &back_) != 0
	  || !fz_int_equal (&back_, &vm_))
	{
	  fail ("mpz_get_str output does not parse back", s, base);
	  fprintf (stderr, "  output base %d\n", ob);
	  print_str ("printed", sm);
	  fz_int_print ("value", &vm_);
	  fz_int_print ("parsed", &back_);
	  abort ();
	}
      free (sm);
      free (sg);
    }
}

static void
check_mpq (const char *s, int base, const int *out_bases)
{
  int i;
  int rm = mini_str_mpq (s, base, &nm_, &dm_);
  int rg = gmp_str_mpq (s, base, &ng_, &dg_);
  if (known_difference (s, base, 1, rm, rg))
    return;
  if (rm != rg)
    {
      fail ("mpq_set_str accept/reject differs", s, base);
      fprintf (stderr, "  mini returns %d, gmp returns %d\n", rm, rg);
      abort ();
    }
  if (rm != 0)
    return;
  if (!fz_int_equal (&nm_, &ng_) || !fz_int_equal (&dm_, &dg_))
    {
      fail ("mpq_set_str values differ", s, base);
      fz_int_print ("mini num", &nm_);
      fz_int_print ("mini den", &dm_);
      fz_int_print ("gmp  num", &ng_);
      fz_int_print ("gmp  den", &dg_);
      abort ();
    }
  if (dm_.sign == 0) /* "n/0" parses, but has no canonical form */
    return;
  for (i = 0; i < 4; i++)
    {
      int ob = out_bases[i];
      char *sm = mini_str_mpq_get (&nm_, &dm_, ob);
      char *sg = gmp_str_mpq_get (&ng_, &dg_, ob);
      if (strcmp (sm, sg) != 0)
	{
	  fail ("mpq_get_str differs", s, base);
	  fprintf (stderr, "  output base %d\n", ob);
	  fz_int_print ("num", &nm_);
	  fz_int_print ("den", &dm_);
	  print_str ("mini", sm);
	  print_str ("gmp ", sg);
	  abort ();
	}
      free (sm);
      free (sg);
    }
}

int
LLVMFuzzerTestOneInput (const uint8_t *data, size_t size)
{
  fz_reader rd = { data, size };
  int i, base, out_bases[4];
  unsigned flags;
  size_t n;
  char *s;
  uint8_t b0 = fz_u8 (&rd);

  base = b0 % 62 == 0 ? 0 : (int) (b0 % 62) + 1; /* 0, 2..62 */
  for (i = 0; i < 4; i++)
    out_bases[i] = fz_str_base (fz_u8 (&rd));
  flags = fz_u8 (&rd);

  n = rd.n < FZ_STR_MAX ? rd.n : FZ_STR_MAX;
  s = (char *) malloc (n + 1);
  if (!s)
    abort ();
  memcpy (s, rd.p, n);
  s[n] = '\0'; /* the string ends at the first NUL, if any */

  check_mpz (s, base, out_bases);
  if (flags & 1)
    check_mpq (s, base, out_bases);

  free (s);
  return 0;
}
