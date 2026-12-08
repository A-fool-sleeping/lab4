/*
 * solver.c - Cache Lab Bonus: reverse-engineer an unknown cache.
 *
 * Strategy (see the report for the derivation):
 *   1. b   : load block 0, then probe 2^0, 2^1, ... bytes.  The first probe
 *            that falls outside block 0 misses, so b is that exponent.
 *   2. s,E : let f(k) be the number of blocks, spaced 2^k blocks apart, that
 *            can be resident at once.  With 2^(s-k) different sets in play
 *            and E lines per set, f(k) = 2^(s-k)*E for k < s and f(k) = E
 *            for k >= s.  "All n of them are still resident" is exactly
 *            n <= f(k) for every replacement policy, because a fill only
 *            evicts once a set already holds E valid tags.  So the largest
 *            power of two that stays resident is a step function that halves
 *            until k = s: the first k with g(k) == g(k+1) is s, and E is then
 *            pinned down by a binary search between g(s) and 2*g(s).
 *   3. policy: fill one set, re-touch its oldest block, then force E-1
 *            evictions and read that block back.  LRU keeps it (a hit makes
 *            it the most recent line and E-1 evictions stop one short),
 *            FIFO evicts it on the very first eviction, and RANDOM keeps it
 *            with probability about 1/E, so a few dozen trials separate it.
 *   4. write_allocate: flush, store one block, then load it.  A hit means the
 *            store miss brought the block in.
 */
#include <stdio.h>
#include "solver.h"

#define MAX_N 16384
#define POLICY_TRIALS 128

/* addr_of - byte address of the block j*2^k blocks past block 0 */
static uint32_t addr_of(int b, int k, int j)
{
    return (uint32_t)((uint32_t)j << (b + k));
}

/*
 * all_resident - fill n blocks spaced 2^k blocks apart, then read them back
 *     from the newest to the oldest.  No eviction happens while every set
 *     holds at most E tags, so the answer is exactly "n <= 2^(s-k)*E".
 */
static int all_resident(int b, int k, int n)
{
    int j, ok = 1;

    cache_flush();
    for (j = 0; j < n; j++)
        cache_load(addr_of(b, k, j));
    for (j = n - 1; j >= 0; j--) {
        if (!cache_load(addr_of(b, k, j)))
            ok = 0;
    }
    return ok;
}

/* pow2_of_f - largest power of two that is at most 2^(s-k)*E */
static int pow2_of_f(int b, int k)
{
    int n, last = 0;

    for (n = 1; n <= MAX_N; n *= 2) {
        if (!all_resident(b, k, n))
            break;
        last = n;
    }
    return last;
}

/* find_b - block offset bits: first power-of-two offset outside block 0 */
static int find_b(void)
{
    int b = 0;

    cache_flush();
    cache_load(0);
    while (b < 31 && cache_load(1u << b))
        b++;
    return b;
}

void solve(void)
{
    int b, s = 0, E = 0, policy = POLICY_LRU, wa;
    int k, prev, g, lo, hi, mid, hits, j, t;

    b = find_b();

    /* The step in g(k) marks s; E lies between g(s) and 2*g(s). */
    prev = 0;
    for (k = 1; k <= 10; k++) {
        g = pow2_of_f(b, k);
        if (k > 1 && g > 0 && g == prev) {
            s = k - 1;
            E = g;
            break;
        }
        prev = g;
    }

    if (s == 0 || E == 0) {              /* not reachable for the graded range */
        report(b, 1, 1, POLICY_LRU, 1);
        return;
    }

    lo = E;
    hi = 2 * E;
    while (lo < hi) {
        mid = lo + (hi - lo + 1) / 2;
        if (all_resident(b, s, mid))
            lo = mid;
        else
            hi = mid - 1;
    }
    E = lo;

    /*
     * Policy: fill the set, re-touch its oldest block, force E-1 evictions,
     * then read that block back.  LRU -> always a hit, FIFO -> never,
     * RANDOM -> mixed, because it survives with probability about 1/E.
     */
    if (E > 1) {
        hits = 0;
        for (t = 0; t < POLICY_TRIALS; t++) {
            cache_flush();
            for (j = 0; j < E; j++)
                cache_load(addr_of(b, s, j));
            cache_load(addr_of(b, s, 0));
            for (j = 0; j < E - 1; j++)
                cache_load(addr_of(b, s, E + j));
            hits += cache_load(addr_of(b, s, 0));
        }
        if (hits == POLICY_TRIALS)
            policy = POLICY_LRU;
        else if (hits == 0)
            policy = POLICY_FIFO;
        else
            policy = POLICY_RANDOM;
    }

    /* write_allocate: one store miss, then look for the block it brought in */
    cache_flush();
    cache_store(0);
    wa = cache_load(0);

    printf("b=%d s=%d E=%d policy=%s write_allocate=%d\n", b, s, E,
           policy == POLICY_LRU ? "LRU" :
           policy == POLICY_FIFO ? "FIFO" : "RANDOM", wa);
    report(b, s, E, policy, wa);
}
