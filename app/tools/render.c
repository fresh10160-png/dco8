/* SPDX-License-Identifier: MPL-2.0 */
/* A tone played to stdout as 16-bit stereo: render SECONDS [NAME=v ..] [@ms:note:length ..] (l:NAME=v the lower tone, g:NAME=v the instrument) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"
#define X(id, name, lo, hi, def, fmt) {#id, def},
static const struct { const char *n; int d; } T[] = {PARAM_LIST(X)}, GL[] = {GLOBAL_LIST(X)};
#undef X
int main(int c, char **v)
{
    struct { int on, off, n; } nt[64];
    int i, k, nn = 0, b, blocks = (int)(atof(v[1]) * 44100 / CB);
    for (i = 0; i < NPARAM; i++) eng_p[0][i] = eng_p[1][i] = (signed char)T[i].d;
    for (i = 0; i < NGLOBAL; i++) eng_g[i] = (signed char)GL[i].d;
    eng_g[G_VINT] = 0;
    eng_init();
    for (i = 2; i < c; i++) {
        char *s = v[i], *e = strchr(s, '=');
        if (*s == '@') {
            int a, n, l;
            sscanf(s, "@%d:%d:%d", &a, &n, &l);
            nt[nn].on = a * 441 / 10 / (int)CB; nt[nn].off = (a + l) * 441 / 10 / (int)CB; nt[nn++].n = n;
        } else if (e) {
            int t = 0, ok = 0;
            *e = 0;
            if (s[1] == ':' && s[0] == 'g') { for (k = 0; k < NGLOBAL; k++) if (!strcmp(GL[k].n, s + 2)) eng_g[k] = (signed char)atoi(e + 1), ok = 1; }
            else { if (s[1] == ':') { t = 1; s += 2; } for (k = 0; k < NPARAM; k++) if (!strcmp(T[k].n, s)) eng_p[t][k] = (signed char)atoi(e + 1), ok = 1; }
            if (!ok) { fprintf(stderr, "? %s\n", s); return 1; }
        }
    }
    for (b = 0; b < blocks; b++) {
        static float l[CB], r[CB];
        for (i = 0; i < nn; i++) {
            int t, zone = eng_g[G_KBD] == 2 ? 3 : eng_g[G_KBD] == 1 ? (nt[i].n < eng_g[G_SPLITP] ? 2 : 1) : 1;
            for (t = 0; t < 2; t++) if (zone >> t & 1) {
                if (b == nt[i].on) eng_on((unsigned)t, 0, nt[i].n, 100);
                if (b == nt[i].off) { unsigned set[4] = {0}; set[nt[i].n >> 5] = 1u << (nt[i].n & 31); eng_off((unsigned)t, 0, set); }
            }
        }
        eng_render(l, r);
        for (i = 0; i < (int)CB; i++) { short o[2] = {(short)(l[i] * 32767), (short)(r[i] * 32767)}; fwrite(o, 2, 2, stdout); }
    }
    return 0;
}
