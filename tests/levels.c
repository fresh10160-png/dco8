/* SPDX-License-Identifier: MPL-2.0 */
/* Each factory tone played (three notes, or one when it is a bass, a lead or a chord on a key): its loudness (BS.1770,
 * momentary), peak, offset, and whether it falls silent after the keys */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "engine.h"
typedef struct { char name[12]; int8_t p[NPARAM]; } tonemem_t;
#include "tones.h"
typedef struct { double b0, b1, b2, a1, a2, x1, x2, y1, y2; } bq;
static double run(bq *f, double x) { double y = f->b0 * x + f->b1 * f->x1 + f->b2 * f->x2 - f->a1 * f->y1 - f->a2 * f->y2; f->x2 = f->x1; f->x1 = x; f->y2 = f->y1; f->y1 = y; return y; }
#define X(id, name, lo, hi, def, fmt) def,
static const int GD[] = {GLOBAL_LIST(X)};
#undef X
static void off(int n) { unsigned s[4] = {0}; s[n >> 5] = 1u << (n & 31); eng_off(0, 0, s); }
int main(void)
{
    int p, i;
    for (i = 0; i < NGLOBAL; i++) eng_g[i] = (signed char)GD[i];
    for (p = 0; p < (int)NFACTORY; p++) {
        static float l[CB], r[CB];
        static double win[4096];
        double e = 0, best = 0, pk = 0, dc = 0, tail = 0;
        int b, n = 0, low, one, bad = 0;
        bq s1[2], s2[2];
        memset(s1, 0, sizeof s1); memset(s2, 0, sizeof s2);
        for (i = 0; i < 2; i++) { s1[i] = (bq){1.5308412300503478, -2.6509799951547297, 1.1690790799215869, -1.6636551132560202, 0.7125954280732254}; s2[i] = (bq){1, -2, 1, -1.9891696736297957, 0.9891990357870394}; }
        for (i = 0; i < NPARAM; i++) eng_p[0][i] = eng_p[1][i] = FACTORY[p].p[i];
        eng_init(); eng_panic(); eng_tempo(120);
        low = eng_p[0][P_RANGE] == 0 && eng_p[0][P_AA] < 16;
        one = low || eng_p[0][P_ASSIGN] == 2 || eng_p[0][P_CHORD];
        for (b = 0; b < (int)(30.0 * 44100 / CB); b++) {
            double sum = 0;
            if (b == 10) { eng_on(0, 0, low ? 48 : 60, 100); if (!one) { eng_on(0, 0, 64, 100); eng_on(0, 0, 67, 100); } }
            if (b == (int)(3.0 * 44100 / CB)) { off(low ? 48 : 60); off(64); off(67); }
            eng_render(l, r);
            for (i = 0; i < (int)CB; i++) {
                double a = run(&s2[0], run(&s1[0], l[i])), c = run(&s2[1], run(&s1[1], r[i]));
                if (!(fabs(l[i]) <= 1.0) || !(fabs(r[i]) <= 1.0)) bad = 1;
                sum += a * a + c * c; dc += l[i];
                if (fabs(l[i]) > pk) pk = fabs(l[i]);
                if (fabs(r[i]) > pk) pk = fabs(r[i]);
                if (b > (int)(29.0 * 44100 / CB) && fabs(l[i]) > tail) tail = fabs(l[i]);
            }
            if (b >= (int)(4.0 * 44100 / CB)) continue;
            win[n % 4096] = sum; e += sum; if (n >= 551) e -= win[(n - 551) % 4096]; n++; if (e > best) best = e;
        }
        printf("%2d %-12.12s %s lev %3d  LUFSm %6.1f  peak %5.1f dB  tail %6.1f dB  voices %u%s\n", p, FACTORY[p].name, one ? "one " : "    ", FACTORY[p].p[P_LEVEL], -0.691 + 10 * log10(best / (551 * CB)), 20 * log10(pk), 20 * log10(tail + 1e-9), eng_voices(), bad ? "  BAD" : "");
    }
    return 0;
}
