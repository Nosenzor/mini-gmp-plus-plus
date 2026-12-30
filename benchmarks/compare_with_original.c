/* Times a few geometry kernels using only the mini-gmp API, so that the same
 * source builds against this fork and against Bruno Levy's version it starts
 * from.  With -DFUSED it uses the fork's fused functions instead.
 *
 * Do not run it by hand: benchmarks/compare_with_original.sh builds it three
 * times and prints the comparison table of the README.
 *
 * Output, one line per kernel: name, best ns/op, checksum of the results.
 */
#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include "mini-gmp.h"

#define SETS 256   /* input sets per kernel */
#define ENTRIES 16 /* numbers per set, enough for a 4x4 matrix */
#define ROUNDS 7   /* the best round is reported */

static mpz_t E[SETS][ENTRIES];
static mpz_t r, t, u, m[12];
static uint64_t seed;

/* splitmix64 */
static uint64_t rnd(void) {
    uint64_t z = (seed += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

/* Random signed numbers of at most `bits` bits, the same for every build. */
static void fill(int bits) {
    seed = 99;
    for (int i = 0; i < SETS; i++) {
        for (int j = 0; j < ENTRIES; j++) {
            mpz_set_ui(E[i][j], 0);
            for (int done = 0; done < bits;) {
                int k = bits - done < 32 ? bits - done : 32;
                mpz_mul_2exp(E[i][j], E[i][j], k);
                mpz_add_ui(E[i][j], E[i][j], (unsigned long)(rnd() >> (64 - k)));
                done += k;
            }
            if (rnd() & 1)
                mpz_neg(E[i][j], E[i][j]);
        }
    }
}

static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e9 + ts.tv_nsec;
}

/* o = a*b - c*d and o = a*b + c*d */
#ifdef FUSED
#define SUB2(o, a, b, c, d) mpz_mul_sub_mul(o, a, b, c, d)
#define ADD2(o, a, b, c, d) mpz_mul_add_mul(o, a, b, c, d)
#else
#define SUB2(o, a, b, c, d) (mpz_mul(o, a, b), mpz_submul(o, c, d))
#define ADD2(o, a, b, c, d) (mpz_mul(o, a, b), mpz_addmul(o, c, d))
#endif

static void dot4(mpz_t *a) {
#ifdef FUSED
    mpz_srcptr x[4] = {a[0], a[1], a[2], a[3]};
    mpz_srcptr y[4] = {a[4], a[5], a[6], a[7]};
    mpz_dot_product(r, 4, x, y);
#else
    mpz_mul(r, a[0], a[4]);
    for (int i = 1; i < 4; i++)
        mpz_addmul(r, a[i], a[i + 4]);
#endif
}

static void det2(mpz_t *a) {
    SUB2(r, a[0], a[3], a[1], a[2]);
}

/* Cofactor expansion along the first row. */
static void det3(mpz_t *a) {
    SUB2(m[0], a[4], a[8], a[5], a[7]);
    SUB2(m[1], a[3], a[8], a[5], a[6]);
    SUB2(m[2], a[3], a[7], a[4], a[6]);
    SUB2(r, a[0], m[0], a[1], m[1]);
    mpz_addmul(r, a[2], m[2]);
}

/* Laplace expansion by the 2x2 minors of the top and bottom rows. */
static void det4(mpz_t *a) {
    static const int P[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
    for (int k = 0; k < 6; k++) {
        int i = P[k][0], j = P[k][1];
        SUB2(m[k], a[i], a[4 + j], a[j], a[4 + i]);
        SUB2(m[6 + k], a[8 + i], a[12 + j], a[8 + j], a[12 + i]);
    }
    SUB2(r, m[0], m[11], m[1], m[10]);
    ADD2(t, m[2], m[9], m[3], m[8]);
    SUB2(u, m[5], m[6], m[4], m[7]);
    mpz_add(r, r, t);
    mpz_add(r, r, u);
}

#ifndef FUSED
/* The radicand a*a + |b| is built inside the timed kernel. */
static void sqrt2n(mpz_t *a) {
    mpz_mul(u, a[0], a[0]);
    mpz_abs(t, a[1]);
    mpz_add(u, u, t);
    mpz_sqrt(r, u);
}

static void gcd(mpz_t *a) {
    mpz_gcd(r, a[0], a[1]);
}
#endif

static void run(const char *name, int bits, int passes, void (*kernel)(mpz_t *)) {
    double best = 0;
    unsigned long sum = 0;
    fill(bits);
    for (int round = 0; round < ROUNDS; round++) {
        sum = 0;
        double start = now_ns();
        for (int pass = 0; pass < passes; pass++) {
            for (int i = 0; i < SETS; i++) {
                kernel(E[i]);
                sum = sum * 31 + mpz_get_ui(r) + mpz_sgn(r);
            }
        }
        double ns = (now_ns() - start) / ((double)passes * SETS);
        if (round == 0 || ns < best)
            best = ns;
    }
    printf("%s %.3f %lu\n", name, best, sum);
}

int main(void) {
    mpz_init(r);
    mpz_init(t);
    mpz_init(u);
    for (int i = 0; i < 12; i++)
        mpz_init(m[i]);
    for (int i = 0; i < SETS; i++)
        for (int j = 0; j < ENTRIES; j++)
            mpz_init(E[i][j]);

    run("det2_53", 53, 400, det2);
    run("det3_53", 53, 400, det3);
    run("det4_53", 53, 400, det4);
    run("dot4_53", 53, 400, dot4);
    run("dot4_120", 120, 400, dot4);
    run("det4_120", 120, 400, det4);
#ifndef FUSED
    run("sqrt_384", 192, 20, sqrt2n);
    run("gcd_120", 120, 20, gcd);
#endif
    return 0;
}
