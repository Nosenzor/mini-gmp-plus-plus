/* Shared plain-C bridge for the differential fuzz targets (fz_common.h).  */

#include "fz_common.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void
fz_out_reset (fz_out *o)
{
  o->len = 0;
}

void
fz_out_bytes (fz_out *o, const void *p, size_t n)
{
  uint64_t len = n;
  if (o->len + sizeof len + n > sizeof o->buf)
    {
      fprintf (stderr, "fuzz harness: fz_out overflow (%zu + %zu bytes)\n",
	       o->len, n);
      abort ();
    }
  memcpy (o->buf + o->len, &len, sizeof len);
  o->len += sizeof len;
  if (n)
    memcpy (o->buf + o->len, p, n);
  o->len += n;
}

void
fz_out_u64 (fz_out *o, uint64_t v)
{
  fz_out_bytes (o, &v, sizeof v);
}

void
fz_out_i64 (fz_out *o, int64_t v)
{
  fz_out_bytes (o, &v, sizeof v);
}

void
fz_out_sign (fz_out *o, int c)
{
  fz_out_i64 (o, (c > 0) - (c < 0));
}

void
fz_out_str (fz_out *o, const char *s)
{
  fz_out_bytes (o, s, strlen (s));
}

int
fz_out_equal (const fz_out *a, const fz_out *b)
{
  return a->len == b->len && memcmp (a->buf, b->buf, a->len) == 0;
}

void
fz_out_print (const char *label, const fz_out *o)
{
  size_t pos = 0;
  fprintf (stderr, "  %s outputs:", label);
  if (o->len == 0)
    fprintf (stderr, " (none)");
  /* Each record is a 64-bit length then its bytes; print 8-byte records as
     integers and longer ones as text when printable.  */
  while (pos + 8 <= o->len)
    {
      uint64_t len;
      memcpy (&len, o->buf + pos, 8);
      pos += 8;
      if (len == 8 && pos + 8 <= o->len)
	{
	  int64_t v;
	  memcpy (&v, o->buf + pos, 8);
	  fprintf (stderr, " [%lld / 0x%llx]", (long long) v,
		   (unsigned long long) v);
	}
      else
	{
	  size_t i, shown = len > 600 ? 600 : (size_t) len;
	  fprintf (stderr, " [%llu bytes: \"", (unsigned long long) len);
	  for (i = 0; i < shown && pos + i < o->len; i++)
	    {
	      unsigned char c = o->buf[pos + i];
	      if (c >= 0x20 && c < 0x7f && c != '"' && c != '\\')
		fputc (c, stderr);
	      else
		fprintf (stderr, "\\x%02x", c);
	    }
	  fprintf (stderr, "%s\"]", shown < len ? "..." : "");
	}
      pos += len;
    }
  fputc ('\n', stderr);
}

uint8_t
fz_u8 (fz_reader *r)
{
  uint8_t v;
  if (r->n == 0)
    return 0;
  v = *r->p++;
  r->n--;
  return v;
}

uint64_t
fz_u64 (fz_reader *r)
{
  uint64_t v = 0;
  int i;
  for (i = 0; i < 8; i++)
    v |= (uint64_t) fz_u8 (r) << (8 * i);
  return v;
}

int
fz_exhausted (const fz_reader *r)
{
  return r->n == 0;
}

void
fz_int_normalize (fz_int *x)
{
  while (x->n > 0 && x->limbs[x->n - 1] == 0)
    x->n--;
  if (x->n == 0)
    x->sign = 0;
  else if (x->sign == 0)
    x->sign = 1;
}

void
fz_read_int (fz_reader *r, fz_int *x)
{
  uint8_t h = fz_u8 (r);
  size_t i, n = h % 13;
  x->n = n;
  x->sign = (h & 0x10) ? -1 : 1;
  switch (h >> 5)
    {
    default: /* 0..3: raw limbs */
      for (i = 0; i < n; i++)
	x->limbs[i] = fz_u64 (r);
      break;
    case 4: /* all ones: B^n - 1 */
      for (i = 0; i < n; i++)
	x->limbs[i] = ~(uint64_t) 0;
      break;
    case 5: /* a single bit in the top limb: 2^k */
      for (i = 0; i < n; i++)
	x->limbs[i] = 0;
      if (n)
	x->limbs[n - 1] = (uint64_t) 1 << (fz_u8 (r) % 64);
      break;
    case 6: /* all ones but a raw low limb: just below B^n */
      for (i = 0; i < n; i++)
	x->limbs[i] = ~(uint64_t) 0;
      if (n)
	x->limbs[0] = fz_u64 (r);
      break;
    case 7: /* one raw top limb over zero limbs (many trailing zeros) */
      for (i = 0; i < n; i++)
	x->limbs[i] = 0;
      if (n)
	x->limbs[n - 1] = fz_u64 (r);
      break;
    }
  fz_int_normalize (x);
}

int
fz_int_equal (const fz_int *a, const fz_int *b)
{
  return a->sign == b->sign && a->n == b->n
    && memcmp (a->limbs, b->limbs, a->n * sizeof a->limbs[0]) == 0;
}

void
fz_int_print (const char *label, const fz_int *x)
{
  size_t i;
  fprintf (stderr, "  %s = ", label);
  if (x->n == 0)
    {
      fprintf (stderr, "0\n");
      return;
    }
  fprintf (stderr, "%s0x", x->sign < 0 ? "-" : "");
  for (i = x->n; i-- > 0;)
    fprintf (stderr, i + 1 == x->n ? "%llx" : "%016llx",
	     (unsigned long long) x->limbs[i]);
  fprintf (stderr, " (%zu limb%s)\n", x->n, x->n == 1 ? "" : "s");
}

void
fz_int_check_size (size_t n)
{
  if (n > FZ_MAX_LIMBS)
    {
      fprintf (stderr,
	       "fuzz harness: a value of %zu limbs exceeds FZ_MAX_LIMBS (%d); "
	       "tighten the operation's bounds\n", n, FZ_MAX_LIMBS);
      abort ();
    }
}

int
fz_read_insn (fz_reader *r, fz_insn *in)
{
  int i;
  if (fz_exhausted (r))
    return 0;
  in->op = fz_u8 (r);
  for (i = 0; i < 5; i++)
    in->r[i] = fz_u8 (r);
  in->imm = fz_u64 (r);
  return 1;
}

void
fz_insn_print (const char *name, const fz_insn *in)
{
  fprintf (stderr,
	   "  op %s (byte %u), operand registers r%u r%u r%u r%u r%u "
	   "(bytes %u %u %u %u %u), imm 0x%llx\n",
	   name, in->op, in->r[0] % FZ_NREGS, in->r[1] % FZ_NREGS,
	   in->r[2] % FZ_NREGS, in->r[3] % FZ_NREGS, in->r[4] % FZ_NREGS,
	   in->r[0], in->r[1], in->r[2], in->r[3], in->r[4],
	   (unsigned long long) in->imm);
}

unsigned long
fz_uimm (const fz_insn *in)
{
  switch (in->r[4] >> 6)
    {
    case 0:
      return (unsigned long) in->imm;
    case 1:
      return (unsigned long) (in->imm & 0xff);
    case 2:
      return (unsigned long) (in->imm & 0xffffffffu);
    default: /* near ULONG_MAX */
      return ULONG_MAX - (unsigned long) (in->imm & 0xf);
    }
}

long
fz_simm (const fz_insn *in)
{
  switch (in->r[4] >> 6)
    {
    case 0:
      return (long) in->imm;
    case 1: /* small, either sign */
      return (long) (in->imm & 0xff) - 128;
    case 2:
      return (long) (int32_t) (uint32_t) in->imm;
    default: /* near LONG_MIN or LONG_MAX */
      return (in->imm & 0x10) ? LONG_MIN + (long) (in->imm & 0xf)
	: LONG_MAX - (long) (in->imm & 0xf);
    }
}

double
fz_dimm (const fz_insn *in)
{
  double d;
  uint64_t bits = in->imm;
  memcpy (&d, &bits, sizeof d);
  return d;
}

int
fz_str_base (unsigned byte)
{
  unsigned k = byte % 96; /* 61 positive bases, then 35 negative ones */
  return k < 61 ? (int) k + 2 : -(int) (k - 61 + 2);
}
