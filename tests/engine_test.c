/* SPDX-License-Identifier: MPL-2.0 */
/* The engine against what it should do: pitches, the numbers' laws, envelopes, who gets which voice, clean octaves */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "engine.h"
#define X(id, name, lo, hi, def, fmt) def,
static const int PD[] = {PARAM_LIST(X)}, GD[] = {GLOBAL_LIST(X)};
#undef X
#define N (44100 * 8)
static float L[N], R[N];
static int fail;
static void check(const char *what, double got, double want, double tol)
{
    int ok = fabs(got - want) <= tol;
    printf("  %s %-46s %10.3f  (%.3f +- %.3f)\n", ok ? "ok  " : "FAIL", what, got, want, tol);
    fail |= !ok;
}
static void fresh(void)
{
    int i;
    for (i = 0; i < NPARAM; i++) eng_p[0][i] = eng_p[1][i] = (signed char)PD[i];
    for (i = 0; i < NGLOBAL; i++) eng_g[i] = (signed char)GD[i];
    eng_g[G_VINT] = 0;
    eng_p[0][P_VELLEV] = 0;
    eng_init(); eng_panic(); eng_bend(0); eng_wheel(0);
}
static void off(int t, int n) { unsigned s[4] = {0}; s[n >> 5] = 1u << (n & 31); eng_off((unsigned)t, 0, s); }
static int go(double at, double sec) { int b = (int)(at * 44100 / CB), e = (int)((at + sec) * 44100 / CB); for (; b < e; b++) eng_render(L + b * CB, R + b * CB); return e * (int)CB; }
static double rms(double a, double b) { double s = 0; int i; for (i = (int)(a * 44100); i < (int)(b * 44100); i++) s += L[i] * L[i]; return sqrt(s / ((b - a) * 44100)); }
static double freq(double a, double b)       /* rising zero crossings, the first and the last */
{
    int i, n = 0; double first = 0, last = 0;
    for (i = (int)(a * 44100) + 1; i < (int)(b * 44100); i++)
        if (L[i - 1] < 0 && L[i] >= 0) { double t = i - 1 + L[i - 1] / (L[i - 1] - L[i]); if (!n++) first = t; last = t; }
    return (n - 1) * 44100.0 / (last - first);
}
int main(void)
{
    int k;
    double a, b;
    char t[60];
    printf("pitch: whole counts of a 3.99 MHz crystal\n");
    for (k = 36; k <= 96; k += 12) {
        fresh(); eng_p[0][P_CUT] = 20; eng_p[0][P_KCV] = 71; eng_on(0, 0, k, 100); go(0, 2);
        a = freq(0.5, 1.95); b = 3992340.0 / floor(3992340.0 / (440 * pow(2, (k - 69) / 12.0)) + 0.5);
        sprintf(t, "note %d, Hz", k); check(t, a, b, b * 0.0002);
    }
    printf("the filter sings where its number says\n");
    for (k = 20; k <= 80; k += 20) {
        fresh(); eng_p[0][P_SAW] = 0; eng_p[0][P_NOISE] = 1; eng_p[0][P_RES] = 99; eng_p[0][P_CUT] = (signed char)k; eng_on(0, 0, 60, 100); go(0, 2);
        sprintf(t, "cutoff %d, octaves off", k); check(t, log2(freq(1, 2) / eng_cut_hz(k)), 0, 0.09);
    }
    printf("envelopes\n");
    fresh(); eng_p[0][P_AD] = 60; eng_p[0][P_AS] = 0; eng_on(0, 0, 72, 100); go(0, 3);
    check("decay 60: seconds to 1/e", 0.5 / log(rms(0.3, 0.5) / rms(0.8, 1.0)), eng_eg_tau(60), 0.02);
    fresh(); eng_p[0][P_AR] = 50; eng_on(0, 0, 72, 100); go(0, 1); off(0, 72); go(1, 2);
    check("release 50: seconds to 1/e", 0.3 / log(rms(1.05, 1.15) / rms(1.35, 1.45)), eng_eg_tau(50), 0.01);
    check("and then silence", rms(2.5, 3), 0, 0.0002);
    printf("the LFO\n");
    fresh(); eng_p[0][P_SPEED] = 70; eng_p[0][P_LFOLEV] = 99; eng_p[0][P_WAVE] = 0; eng_on(0, 0, 84, 100); go(0, 6);
    { int i, n = 0, up = 0; double e = 0; for (i = 0; i < 6 * 44100; i++) { e += (fabs(L[i]) - e) * 0.003; if (!up && e > 0.05) { up = 1; n++; } if (up && e < 0.01) up = 0; } check("speed 70: strokes in six seconds", n, 6 * eng_lfo_hz(70), 1.1); }
    fresh(); eng_p[0][P_WAVE] = 0; eng_p[0][P_LFOPIT] = 99; eng_p[0][P_SPEED] = 30; eng_p[0][P_CUT] = 30; eng_on(0, 0, 60, 100); go(0, 1);
    check("square to pitch at 99: an octave, less a bit", 12 * log2(freq(0.1, 0.9) / 261.63), 12.4, 0.1);
    printf("voices\n");
    fresh(); for (k = 0; k < 8; k++) eng_on(0, 0, 40 + 3 * k, 100); go(0, 0.2); check("eight keys, eight voices", eng_voices(), 8, 0);
    eng_on(0, 0, 90, 100); go(0.2, 0.1); check("a ninth takes one", eng_voices(), 8, 0);
    fresh(); eng_p[0][P_ASSIGN] = 1; eng_on(0, 0, 60, 100); eng_on(0, 0, 64, 100); go(0, 0.1); check("POLY-4: two keys, four voices", eng_voices(), 4, 0);
    fresh(); eng_p[0][P_ASSIGN] = 2; eng_on(0, 0, 60, 100); go(0, 0.1); check("MONO: one key, eight voices", eng_voices(), 8, 0);
    eng_p[0][P_DETUNE] = 0; eng_p[0][P_CUT] = 20; eng_on(0, 0, 67, 100); go(0.1, 0.5); off(0, 67); go(0.6, 0.6); check("MONO: back to the key still down", freq(0.8, 1.15), 261.63, 0.4);
    fresh(); eng_p[0][P_CHORD] = 1; eng_on(0, 0, 60, 100); go(0, 0.1); check("chord memory: one key, three voices", eng_voices(), 3, 0);
    off(0, 60); go(0.1, 1); check("and all of them end with it", eng_voices(), 0, 0);
    fresh(); eng_g[G_KBD] = 1; for (k = 0; k < 6; k++) eng_on(1, 0, 40 + k, 100); eng_on(0, 0, 80, 100); go(0, 0.1); check("split 4-4: six low, one high: five", eng_voices(), 5, 0);
    printf("nothing leaves full scale\n");
    fresh(); eng_p[0][P_ASSIGN] = 2; eng_p[0][P_LEVEL] = 99; eng_p[0][P_PULSE] = 1; eng_p[0][P_SUB] = 1; eng_p[0][P_DCO2] = 1; eng_p[0][P_BRASS] = 1; eng_p[0][P_RES] = 99; eng_p[0][P_DMIX] = 99; eng_p[0][P_DFB] = 99; eng_p[0][P_SPACE] = 99; eng_p[0][P_ENS] = 1;
    eng_on(0, 0, 40, 127); go(0, 6); a = 0; for (k = 0; k < 6 * 44100; k++) { if (!(fabs(L[k]) <= a)) a = fabs(L[k]); if (!(fabs(R[k]) <= a)) a = fabs(R[k]); } check("everything at 99: the peak", a, 0.95, 0.0501);
    printf(fail ? "FAILED\n" : "all ok\n");
    return fail;
}
