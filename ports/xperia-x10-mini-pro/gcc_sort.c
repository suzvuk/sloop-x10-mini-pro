/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 1992, 1993 The Regents of the University of California. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors may be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT
 * NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT
 * SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 *
 * (the qsort of 4.4BSD, by J. L. Bentley and M. D. McIlroy, "Engineering a sort function", as FreeBSD and macOS have it) */
/* The same app from a Linux PC as from a Mac. The NDK's GCC 4.9 sorts with the system's qsort, and items that compare equal
 * come out in another order from another qsort: on Linux it made ten instructions of 170,000 differently. build.sh loads
 * this one, a Mac's, into the compiler there (LD_PRELOAD); on a Mac it is not used. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
typedef int cmp_t(const void *, const void *);
#define MIN(a, b) ((a) < (b) ? (a) : (b))

static void swap(char *a, char *b, size_t n)
{
    while (n--) {
        char t = *a;
        *a++ = *b;
        *b++ = t;
    }
}
static char *med3(char *a, char *b, char *c, cmp_t *cmp)
{
    return cmp(a, b) < 0 ? (cmp(b, c) < 0 ? b : (cmp(a, c) < 0 ? c : a)) : (cmp(b, c) > 0 ? b : (cmp(a, c) < 0 ? a : c));
}
static void sort(char *a, size_t n, size_t es, cmp_t *cmp)
{
    char *pa, *pb, *pc, *pd, *pl, *pm, *pn;
    size_t d, r;
    int c, swaps;
loop:
    swaps = 0;
    if (n < 7) {
        for (pm = a + es; pm < a + n * es; pm += es)
            for (pl = pm; pl > a && cmp(pl - es, pl) > 0; pl -= es)
                swap(pl, pl - es, es);
        return;
    }
    pm = a + (n / 2) * es;
    if (n > 7) {
        pl = a;
        pn = a + (n - 1) * es;
        if (n > 40) {
            d = (n / 8) * es;
            pl = med3(pl, pl + d, pl + 2 * d, cmp);
            pm = med3(pm - d, pm, pm + d, cmp);
            pn = med3(pn - 2 * d, pn - d, pn, cmp);
        }
        pm = med3(pl, pm, pn, cmp);
    }
    swap(a, pm, es);
    pa = pb = a + es;
    pc = pd = a + (n - 1) * es;
    for (;;) {
        while (pb <= pc && (c = cmp(pb, a)) <= 0) {
            if (c == 0) {
                swaps = 1;
                swap(pa, pb, es);
                pa += es;
            }
            pb += es;
        }
        while (pb <= pc && (c = cmp(pc, a)) >= 0) {
            if (c == 0) {
                swaps = 1;
                swap(pc, pd, es);
                pd -= es;
            }
            pc -= es;
        }
        if (pb > pc)
            break;
        swap(pb, pc, es);
        swaps = 1;
        pb += es;
        pc -= es;
    }
    pn = a + n * es;
    r = MIN((size_t)(pa - a), (size_t)(pb - pa));
    swap(a, pb - r, r);
    r = MIN((size_t)(pd - pc), (size_t)(pn - pd) - es);
    swap(pb, pn - r, r);
    if (swaps == 0) {                            /* (in order already, or nearly) */
        r = 1 + n / 4;
        for (pm = a + es; pm < a + n * es; pm += es)
            for (pl = pm; pl > a && cmp(pl - es, pl) > 0; pl -= es) {
                swap(pl, pl - es, es);
                if (++swaps > (int)r)
                    goto nevermind;
            }
        return;
    }
nevermind:
    if ((r = (size_t)(pb - pa)) > es)
        sort(a, r / es, es, cmp);
    if ((r = (size_t)(pd - pc)) > es) {
        a = pn - r;
        n = r / es;
        goto loop;
    }
}
#ifdef __APPLE__                                 /* (to try it on a Mac: DYLD_INSERT_LIBRARIES) */
static void bsd_qsort(void *a, size_t n, size_t es, cmp_t *cmp) { sort(a, n, es, cmp); }
__attribute__((used, section("__DATA,__interpose"))) static struct { const void *a, *b; } ip = {(const void *)bsd_qsort, (const void *)qsort};
#else
void qsort(void *a, size_t n, size_t es, cmp_t *cmp) { sort(a, n, es, cmp); }
#endif
