/* SPDX-License-Identifier: MPL-2.0
 * The laws of the SX-240's circuits (clock dividers, switched-resistor envelopes, SSM 2044 currents, the ensemble's three
 * bucket brigades and their clocks) follow OpenAM-SX240, Copyright (c) 2026 Alan Marcero, MIT licence: see LICENSING.md. */
/* The voice follows the original's machinery (docs/ACCURACY.md):
 *   - two oscillators clocked down from one 3.99 MHz crystal: the pitch is a whole number of its cycles, so two of them
 *     are never quite in tune, and which way they beat depends on the key.
 *   - the first is a ramp, slightly bowed, and everything else in it is cut out of that ramp: the pulse by a comparator,
 *     the sub by a flip-flop. The second is a square. BRASS lets the ramp through only while the square is up.
 *   - software that comes by 122 times a second for pitch, LFO and glide; envelopes that are capacitors.
 *   - an SSM 2044 type filter: four poles, each saturating, and a passband that sinks as the resonance rises.
 *   - an ensemble of three bucket brigades swept by two three-phase oscillators. */
#include "engine.h"
#include "fastmath.h"
#include "plat.h"

#define FS 44100.0f
#define FS2 88200.0f                        /* oscillators, filter and amplifier run at twice the rate */
#define TICK ((float)CB / FS)
#define SOFT 11u                            /* control blocks between two visits of the software: 125 Hz */
#define DTS ((float)SOFT * TICK)
#define CRYSTAL 3992340.0f

volatile int8_t eng_p[2][NPARAM];
volatile int8_t eng_g[NGLOBAL];
#define P(t, x) ((int32_t)eng_p[t][P_##x])
#define G(x) ((int32_t)eng_g[G_##x])
#define N99(v) ((float)(v) * (1.0f / 99.0f))

enum { ST_OFF, ST_A, ST_D, ST_R };
typedef struct {
    uint32_t p1, i1, p2, i2, pw;            /* phases, a turn is 2^32; the comparator's level */
    float r1, r2;                           /* 1 / i */
    uint8_t hi, sub;                        /* the comparator, the flip-flop */
    float prev, hp;                         /* the sample on its way out; the coupling capacitor */
    float s1, s2, s3, s4;                   /* the filter's four capacitors */
    float g, k, d, a;                       /* where the filter's and the amplifier's currents are */
    float ef, ea;                           /* envelopes 0..1 */
    float pitch, target;                    /* semitones, glide */
    float cut0;                             /* the cutoff but for its envelope, octaves over 31 Hz */
    float vel, prs, prs_to, det, bend0;     /* bend0: 1 at the start of the auto bend, falling */
    uint32_t age, wait;
    int16_t key, note;                      /* the key that plays it, the note it sounds */
    uint8_t stf, sta, gate, on, tone, src;
} voice_t;
static voice_t vo[NVOICE];

typedef struct {
    float lfo, lfo_v, wait;                 /* phase; its value now; seconds the delay still runs */
    float fcut, fpw, lev, hpc, hpx, ens;    /* smoothed: LFO to cutoff, duty, level; the high-pass; into the ensemble */
    float af, df, rf, aa, da, ra;           /* a block's step of each envelope */
    float porta;                            /* semitones a visit */
    int16_t held[16];                       /* keys down, oldest first (mono: the last one speaks) */
    uint8_t held_v[16], held_s[16], nheld, trig;
} tone_t;
static tone_t to[2];
static struct {
    float bend, wheel, bpm, noise_a, click, click_p, click_i;
    uint32_t age, rr, noise, block;
    uint8_t newest[2];
} g;

int8_t eng_scope[256];
volatile uint8_t eng_scope_at;

/* one voice is not the next: cutoff (octaves), envelope times, resonance at the full tolerance */
static const float TOL_F[8] = {0.10f, -0.07f, 0.03f, -0.12f, 0.08f, -0.02f, 0.13f, -0.09f};
static const float TOL_E[8] = {0.07f, -0.09f, 0.03f, 0.11f, -0.06f, -0.12f, 0.09f, -0.02f};
static const float TOL_Q[8] = {-0.03f, 0.03f, 0.01f, -0.04f, 0.04f, -0.01f, 0.02f, -0.03f};
static const float DET[8] = {-0.62f, 0.62f, -0.18f, 0.94f, -1.0f, 0.27f, 0.78f, -0.4f};

/* ----------------------------------------------------- what the numbers mean --- */
float eng_cut_hz(int32_t v) { return 31.0f * fm_exp2f((float)v * 0.0988f); }
float eng_eg_tau(int32_t v) { return v <= 0 ? 0.0007f : 0.004f * fm_exp2f((float)v * 0.104f); }
float eng_lfo_hz(int32_t v) { return 0.0323f * fm_exp2f((float)v * 0.0838f); }
float eng_lfo_delay(int32_t v) { return v <= 0 ? 0.0f : 0.32f * fm_exp2f((float)(v - 60) * 0.0977f); }
float eng_hpf_hz(int32_t v) { return 8.0f * fm_exp2f((float)v * 0.0866f); }
float eng_duty(int32_t pulse, int32_t pw, float lfo)
{
    return pulse == 2 ? 0.365f + 0.00217f * (float)pw * lfo : 0.5f - 0.00435f * (float)pw;
}
static const float DIV_BEATS[8] = {0.125f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 0.75f, 1.0f, 1.5f};
float eng_div_beats(uint32_t i) { return DIV_BEATS[i & 7u]; }

/* ---------------------------------------------------------------- notes --- */
static void zone(uint32_t t, uint32_t *from, uint32_t *n)    /* which voices a tone has */
{
    static const uint8_t UP[3] = {2, 4, 6};
    uint32_t u = G(KBD) ? UP[G(SPLITA) & 3 ? (G(SPLITA) & 3) == 1 ? 1 : 2 : 0] : 8u;
    *from = t ? u : 0u;
    *n = t ? NVOICE - u : u;
}

static void voice_start(uint32_t i, uint32_t t, uint32_t src, int32_t key, int32_t note, float vel, float det, int retrig)
{
    voice_t *v = &vo[i];
    if (v->tone != t) {                     /* it was the other tone's: nothing of that may ring on in this one */
        v->on = 0;
        v->tone = (uint8_t)t;
    }
    v->target = (float)note;
    if (!P(t, PORTA) || !v->age)
        v->pitch = v->target;
    v->key = (int16_t)key;
    v->note = (int16_t)note;
    v->src = (uint8_t)src;
    v->vel = vel;
    v->det = det;
    v->gate = 1;
    v->age = g.age;
    v->prs_to = 0.0f;
    v->wait = 0;                             /* the software sees to a new key at once */
    if (retrig || !v->on) {
        if (!v->on) {                       /* from silence: a clean filter (the oscillators ran on) */
            v->s1 = v->s2 = v->s3 = v->s4 = 0.0f;
            v->ef = v->ea = v->g = v->a = 0.0f;
            v->prs = 0.0f;
        }
        v->stf = v->sta = ST_A;
        v->bend0 = 1.0f;
    }
    v->on = 1;
}

static void note_start(uint32_t t, uint32_t src, int32_t key, uint32_t vel, int retrig)
{
    uint32_t from, nv, i, j, n = 1, stack, first = 1, mono = P(t, ASSIGN) == 2;
    int32_t c[4] = {key, 0, 0, 0};
    zone(t, &from, &nv);
    if (P(t, CHORD))
        for (i = P_CH2; i <= P_CH4; i++)
            if (eng_p[t][i] && key + eng_p[t][i] >= 0 && key + eng_p[t][i] < 128)
                c[n++] = key + eng_p[t][i];
    if (n > nv)
        n = nv;
    stack = mono ? nv / n : P(t, ASSIGN) == 1 ? 2u : 1u;
    if (n * stack > nv)
        stack = nv / n;
    g.age++;
    for (i = 0; i < n; i++)
        for (j = 0; j < stack; j++) {
            uint32_t q, k, best = from, bs = 0;
            if (mono)
                best = from + i * stack + j;
            else                             /* a silent voice in turn, else the longest let go, else the oldest */
                for (q = 0; q < nv; q++) {
                    const voice_t *v = &vo[k = from + (g.rr + 1u + q) % nv];
                    uint32_t s = v->on && v->age == g.age ? 0u : !v->on ? 0xF0000000u - q : (v->gate ? 1u : 0x70000000u) + ((g.age - v->age) & 0x0FFFFFFFu);
                    if (s > bs) {
                        bs = s;
                        best = k;
                    }
                }
            g.rr = best - from;
            voice_start(best, t, src, key, c[i], (float)vel * (1.0f / 127.0f), stack > 1u ? DET[j] : 0.0f, retrig);
            if (first)
                g.newest[t] = (uint8_t)best;
            first = 0;
        }
}

void eng_on(uint32_t t, uint32_t src, int32_t note, uint32_t vel)
{
    tone_t *o = &to[t];
    uint32_t i, k;
    if (note < 0 || note > 127)
        return;
    for (i = k = 0; i < o->nheld; i++)       /* the same key again: once in the list */
        if (o->held[i] != note || o->held_s[i] != src) {
            o->held[k] = o->held[i];
            o->held_s[k] = o->held_s[i];
            o->held_v[k++] = o->held_v[i];
        }
    if (k == 16u) {
        for (i = 1; i < 16u; i++) {
            o->held[i - 1u] = o->held[i];
            o->held_s[i - 1u] = o->held_s[i];
            o->held_v[i - 1u] = o->held_v[i];
        }
        k--;
    }
    if (!k)                                  /* the first key down: the LFO's delay begins */
        o->wait = eng_lfo_delay(P(t, DELAY));
    o->held[k] = (int16_t)note;
    o->held_s[k] = (uint8_t)src;
    o->held_v[k++] = (uint8_t)vel;
    o->nheld = (uint8_t)k;
    note_start(t, src, note, vel, 1);
}

void eng_off(uint32_t t, uint32_t src, const uint32_t set[4])
{
#define IN_SET(n) (set[(uint32_t)(n) >> 5 & 3u] >> ((uint32_t)(n) & 31u) & 1u)
    tone_t *o = &to[t];
    uint32_t i, k, from, nv;
    for (i = k = 0; i < o->nheld; i++)
        if (o->held_s[i] != src || !IN_SET(o->held[i])) {
            o->held[k] = o->held[i];
            o->held_s[k] = o->held_s[i];
            o->held_v[k++] = o->held_v[i];
        }
    o->nheld = (uint8_t)k;
    zone(t, &from, &nv);
    if (P(t, ASSIGN) == 2 && k && vo[from].tone == t && vo[from].gate && vo[from].src == src && IN_SET(vo[from].key)) {
        note_start(t, o->held_s[k - 1u], o->held[k - 1u], o->held_v[k - 1u], 0);     /* mono: back to the key still down */
        return;
    }
    for (i = 0; i < NVOICE; i++)
        if (vo[i].gate && vo[i].tone == t && vo[i].src == src && IN_SET(vo[i].key))
            vo[i].gate = 0;
#undef IN_SET
}

void eng_all_off(void)
{
    uint32_t i;
    to[0].nheld = to[1].nheld = 0;
    for (i = 0; i < NVOICE; i++)
        vo[i].gate = 0;
}

void eng_pressure(int32_t note, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (note < 0 || (vo[i].gate && vo[i].key == note && !vo[i].src))
            vo[i].prs_to = (float)v * (1.0f / 127.0f);
}
void eng_bend(float x) { g.bend = x; }
void eng_wheel(uint32_t v) { g.wheel = (float)v * (1.0f / 127.0f); }
void eng_tempo(float bpm) { g.bpm = bpm; }
void eng_click(int accent)
{
    g.click = accent ? 0.35f : 0.22f;
    g.click_p = 0.0f;
    g.click_i = (accent ? 1760.0f : 1175.0f) / FS;
}

/* -------------------------------------------------------------- control --- */
static inline float step_of(float tau) { return 1.0f - fm_expf(-TICK / tau); }

static void tone_block(uint32_t t)           /* once a control block, for a tone */
{
    tone_t *o = &to[t];
    float x;
    if (g.block % SOFT == t) {               /* the software's visit */
        float ph = o->lfo + DTS * eng_lfo_hz(P(t, SPEED));
        o->trig = 0;
        if (ph >= 1.0f) {
            ph -= 1.0f;
            o->trig = (uint8_t)P(t, TRIG);
        }
        o->lfo = ph;
        x = P(t, WAVE) == 0 ? (ph < 0.5f ? 1.0f : 0.0f) : P(t, WAVE) == 1 ? 2.0f * ph - 1.0f : ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
        if (P(t, REV))
            x = P(t, WAVE) == 0 ? 1.0f - x : -x;
        o->wait = o->wait > DTS ? o->wait - DTS : 0.0f;
        o->lfo_v = x;
        o->af = step_of(eng_eg_tau(P(t, FA)));
        o->df = step_of(eng_eg_tau(P(t, FD)));
        o->rf = step_of(eng_eg_tau(P(t, FR)));
        o->aa = step_of(eng_eg_tau(P(t, AA)));
        o->da = step_of(eng_eg_tau(P(t, AD)));
        o->ra = step_of(eng_eg_tau(P(t, AR)));
        /* 0 at once .. 99 an octave in five seconds, the same number of steps a second whatever the way */
        o->porta = P(t, PORTA) ? DTS * 12.0f / (0.012f * fm_exp2f((float)P(t, PORTA) * 0.088f)) : 1000.0f;
    }
    x = o->wait > 0.0f ? 0.0f : o->lfo_v;    /* a held voltage arrives through its capacitor */
    o->fcut += (x * (float)P(t, LFOCUT) * 0.0096f - o->fcut) * 0.22f;
    x = eng_duty(P(t, PULSE), P(t, PW), P(t, WAVE) == 0 ? 2.0f * o->lfo_v - 1.0f : o->lfo_v);
    o->fpw += (x - o->fpw) * 0.22f;
    if (g.block == 0u)
        o->fpw = x;
}

static inline float follow(float e, uint8_t *st, uint32_t gate, float a, float d, float s, float r)
{
    if (!gate && *st != ST_R)
        *st = ST_R;                          /* let go in the attack: straight to the release */
    if (*st == ST_A) {                       /* it heads for a voltage well over the top, and turns at the top */
        e += (1.378f - e) * a;
        if (e >= 1.0f) {
            e = 1.0f;
            *st = ST_D;
        }
    } else if (*st == ST_D)
        e += (s - e) * d;
    else
        e -= e * r;
    return e;
}

/* what the software does for a voice, 125 times a second and at every new key: the pitches and the filter's keyboard voltage */
static void voice_tick(voice_t *v)
{
    uint32_t t = v->tone;
    const tone_t *o = &to[t];
    float lfo = o->wait > 0.0f ? 0.0f : o->lfo_v, w, n, clk, f, bend, d;
    v->prs += (v->prs_to - v->prs) * 0.5f;
    d = v->target - v->pitch;
    v->pitch = d > o->porta ? v->pitch + o->porta : d < -o->porta ? v->pitch - o->porta : v->target;
    n = P(t, GLISS) && v->pitch != v->target ? fm_floorf(v->pitch + 0.5f) : v->pitch;
    w = (float)P(t, LFOPIT) * 0.076f + g.wheel * 1.0f + v->prs * (float)P(t, PRLFO) * 0.02f;
    if (P(t, WAVE) == 0)
        w *= 1.65f;                          /* the square rises from the note, an octave at the most */
    if (v->bend0 > 0.0f) {
        f = eng_lfo_delay(P(t, DELAY));      /* the auto bend takes as long as the LFO's delay */
        v->bend0 = f > 0.02f && P(t, AUTOB) ? v->bend0 : 0.0f;
    }
    bend = g.bend * (float)P(t, BENDPIT) * 0.0707f - v->bend0 * (float)P(t, AUTOB) * 0.0707f;
    if (v->bend0 > 0.0f)
        v->bend0 = fm_maxf(0.0f, v->bend0 - DTS / f);
    n += (float)G(TUNE) * 0.01f + bend + lfo * w;
    /* the counters: whole cycles of the crystal; 16' has its clock halved, 4' its counts */
    clk = P(t, RANGE) == 0 ? 0.5f * CRYSTAL : CRYSTAL;
    f = 440.0f * fm_exp2f((n - 69.0f + v->det * (float)P(t, DETUNE) * 0.0035f) * (1.0f / 12.0f));
    w = fm_floorf(fm_clampf(CRYSTAL * (P(t, RANGE) == 2 ? 0.5f : 1.0f) / f, 100.0f, 900000.0f) + 0.5f);
    v->i1 = (uint32_t)(clk / w * (4294967296.0f / FS2));
    f = 440.0f * fm_exp2f((n - 69.0f + (float)P(t, COARSE) * 0.5f + (float)P(t, FINE) * 0.03f - v->det * (float)P(t, DETUNE) * 0.0035f) * (1.0f / 12.0f));
    w = fm_floorf(fm_clampf(CRYSTAL * (P(t, RANGE) == 2 ? 0.5f : 1.0f) / f, 100.0f, 900000.0f) + 0.5f);
    v->i2 = (uint32_t)(clk / w * (4294967296.0f / FS2));
    v->r1 = 1.0f / (float)v->i1;
    v->r2 = 1.0f / (float)v->i2;
    v->cut0 = (float)P(t, CUT) * 0.0988f + (n - 24.0f) * (1.0f / 12.0f) * (float)P(t, KCV) * 0.01414f + g.bend * (float)P(t, BENDCUT) * 0.0443f
              + (v->vel - 0.75f) * (float)P(t, VELCUT) * 0.04f + v->prs * (float)P(t, PRCUT) * 0.04f + TOL_F[v - vo] * N99(G(VINT));
}

/* one pole: the pair's current is tanh(in) - tanh(out), here by its first terms */
#define POLE(s) \
    h = u + s; \
    h = 1.0f - 0.33333333f * (h * h - u * s); \
    if (h < 0.25f) \
        h = 0.25f; \
    h *= (u - s) * vg; \
    u = h + s; \
    s = u + h

/* a step of height x that happened d (0..1) of a sample ago: both samples around it bend a little, and nothing aliases */
#define STEP(x, d) do { float e_ = 1.0f - (d), x_ = 0.5f * (x); cur -= x_ * e_ * e_; out += x_ * (d) * (d); } while (0)

#define DRIVE 0.62f                         /* the ramp from top to bottom, in units of the filter's 2 Vt */
#define BOW 0.10f
static float noise_buf[2u * CB];

static void voice_run(voice_t *v, float *bus, float *osc_buf)
{
    const float inv = 1.0f / (2.0f * (float)CB);
    uint32_t t = v->tone, i, p1, p2, i1, i2, pw, n = (uint32_t)(v - vo);
    const tone_t *o = &to[t];
    float tol = N99(G(VINT)), et = 1.0f + TOL_E[n] * tol;
    float As = P(t, SAW) ? DRIVE : 0.0f, Ap = P(t, PULSE) ? 0.885f * DRIVE : 0.0f, Ab = P(t, SUB) ? 0.612f * DRIVE : 0.0f;
    float A2 = P(t, DCO2) ? 0.612f * DRIVE : 0.0f, Ax = P(t, BRASS) ? 0.735f * DRIVE : 0.0f, An = N99(P(t, NOISE)) * 0.30f * DRIVE;
    float s1, s2, s3, s4, vg, vk, va, dg, da, gg, K, D, A, f, c, prev, hp, hi, sq, sb, r1, r2, As1;
    if (v->wait == 0u) {
        voice_tick(v);
        v->wait = SOFT;
    }
    v->wait--;
    if (o->trig && g.block % SOFT == t && v->gate)      /* mandolin: the LFO strikes it again */
        v->stf = v->sta = ST_A;
    v->ef = follow(v->ef, &v->stf, v->gate, o->af * et, o->df * et, N99(P(t, FS)), o->rf * et);
    v->ea = follow(v->ea, &v->sta, v->gate, o->aa * et, o->da * et, N99(P(t, AS)), o->ra * et);
    c = fm_clampf(v->cut0 + v->ef * (float)P(t, EGA) * 0.0601f + o->fcut, -1.5f, 9.25f);
    f = 31.0f * fm_exp2f(c) * (3.14159265f / FS2);
    f = f * (1.0f + f * f * (0.33333333f + f * f * (0.13333333f + f * f * 0.05396825f)));    /* tan */
    gg = f / (1.0f + f);
    K = (float)P(t, RES) * (1.0f / 22.0f) * (1.0f + TOL_Q[n] * tol);
    A = v->ea * (1.0f - N99(P(t, VELLEV)) * (1.0f - v->vel) * 0.85f);
    pw = (uint32_t)(fm_clampf(o->fpw, 0.02f, 0.98f) * 4294967040.0f);
    if (v->g == 0.0f) {                      /* from silence: everything is where it belongs when the amplifier opens */
        v->g = gg;
        v->k = K;
        v->d = 1.0f / (1.0f + K * (gg * gg) * (gg * gg));
        v->hp = As * (0.5f + BOW / 6.0f) + Ap * o->fpw + Ab * 0.5f + A2 * 0.5f + Ax * 0.25f;
        v->prev = v->hp;
    }
    D = 1.0f / (1.0f + K * (gg * gg) * (gg * gg));
    dg = (gg - v->g) * inv;
    da = (A - v->a) * inv;
    vg = v->g; va = v->a;
    vk = 0.5f * (K + v->k);
    vk *= 0.5f * (D + v->d);
    p1 = v->p1; p2 = v->p2; i1 = v->i1; i2 = v->i2; r1 = v->r1; r2 = v->r2;
    prev = v->prev; hp = v->hp;
    hi = v->hi ? Ap : 0.0f;
    sb = v->sub ? Ab : 0.0f;
    sq = (int32_t)p2 >= 0 ? A2 : 0.0f;       /* what the square adds, and what the ramp counts for now */
    As1 = (int32_t)p2 >= 0 ? As + Ax : As;
    /* the oscillators first, the filter after them: each fits the processor's registers */
    for (i = 0; i < 2u * CB; i++) {
        float x, h, out = prev, cur = 0.0f, saw;
        uint32_t was = p2;
        p1 += i1;
        p2 += i2;
        x = (float)(int32_t)(p1 >> 8) * (1.0f / 16777216.0f);
        saw = x * (1.0f + BOW - BOW * x);
        if (p1 < i1) {                       /* the ramp falls: the comparator goes up, the flip-flop over */
            float d = (float)p1 * r1, st = -As1;
            if (!v->hi) {
                st += Ap;
                v->hi = 1;
                hi = Ap;
            }
            v->sub ^= 1u;
            h = v->sub ? Ab : 0.0f;
            st += h - sb;
            sb = h;
            STEP(st, d);
        }
        if (p1 >= pw && v->hi) {
            h = (float)(p1 - pw) * r1;
            v->hi = 0;
            hi = 0.0f;
            if (h > 1.0f)
                h = 1.0f;
            STEP(-Ap, h);
        }
        if ((int32_t)(p2 ^ was) < 0) {       /* the square turns */
            float d = (float)(p2 & 0x7FFFFFFFu) * r2;
            if (d > 1.0f)
                d = 1.0f;
            h = A2 + Ax * saw;
            if ((int32_t)p2 < 0) {
                h = -h;
                sq = 0.0f;
                As1 = As;
            } else {
                sq = A2;
                As1 = As + Ax;
            }
            STEP(h, d);
        }
        prev = cur + As1 * saw + hi + sb + sq;
        hp += (out - hp) * 0.00045f;         /* the coupling capacitor: 6 Hz */
        osc_buf[i] = out - hp;
    }
    if (An > 0.0f)
        for (i = 0; i < 2u * CB; i++)
            osc_buf[i] += An * noise_buf[i];
    s1 = v->s1; s2 = v->s2; s3 = v->s3; s4 = v->s4;
    for (i = 0; i < 2u * CB; i++) {
        float h, fb, tt, u = osc_buf[i];
        vg += dg;
        va += da;
        tt = vg * vg;
        fb = (1.0f - vg) * (s4 + vg * (s3 + vg * (s2 + vg * s1)));
        u -= vk * (tt * tt * u + fb);        /* the feedback, solved without a delay in the loop */
        POLE(s1);
        POLE(s2);
        POLE(s3);
        POLE(s4);
        bus[i] += u * va;
    }
    v->p1 = p1; v->p2 = p2;
    v->s1 = s1; v->s2 = s2; v->s3 = s3; v->s4 = s4;
    v->prev = prev; v->hp = hp;
    v->g = gg; v->k = K; v->d = D; v->a = A;
    if (v->sta == ST_R && v->ea < 0.00006f) {
        v->on = 0;
        v->ea = v->ef = v->a = v->g = 0.0f;
    }
}

/* -------------------------------------------------------------- effects --- */
static const float HB[11] = {0.31610564f, -0.09968328f, 0.05346028f, -0.03215931f, 0.01975663f, -0.01188912f, 0.00681404f, -0.00361858f, 0.00171578f, -0.00067957f, 0.00018886f};
#define HB_C 0.49997729f
#define HB_N 11
#define HB_H (2u * HB_N - 1u)
static float hb_o[2][HB_H + CB], hb_e[2][HB_N - 1u + CB];    /* the odd samples and the even ones, each after its history */

#define CH_N 512u                            /* the bucket brigades: 1.0 .. 2.9 ms */
static float ch_buf[CH_N] PLAT_POOL;
#define DL_N 32768u                          /* 0.74 s */
static int16_t dl_l[DL_N] PLAT_POOL, dl_r[DL_N] PLAT_POOL;
static const uint16_t RV_LEN[8] = {1123, 1327, 1559, 1801, 2027, 2309, 2557, 2843};
static const uint16_t RV_AT[8] = {0, 1123, 2450, 4009, 5810, 7837, 10146, 12703};
#define RV_TOTAL 15546u
static float rv_buf[RV_TOTAL] PLAT_POOL;
static struct {
    uint32_t cw, dw, rp[8], quiet;
    float slow, fast, dl[3], lpa, lpb, lo[3], lo2[3];
    float d_time, d_mix, lp_l, lp_r, r_mix, rlp[8];
} fx;

static inline float ch_tap(float d)
{
    int32_t i = (int32_t)d;
    float f = d - (float)i, a, b, c, e;
    uint32_t w = fx.cw - (uint32_t)i;
    a = ch_buf[(w + 1u) & (CH_N - 1u)];
    b = ch_buf[w & (CH_N - 1u)];
    c = ch_buf[(w - 1u) & (CH_N - 1u)];
    e = ch_buf[(w - 2u) & (CH_N - 1u)];
    return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - e + f * (3.0f * (b - c) + e - a)));
}

/* three delay lines after one another's clock, a slow and a fast wave in three phases on them; what comes out of two of the
 * three is the left side, of the other two the right, and nothing of the dry sound is left */
static void ensemble(const float *in, float *l, float *r)
{
    static const float TRIM[3] = {1.015f, 1.0f, 0.985f};
    float dn[3], st[3], u;
    uint32_t i, k;
    fx.slow = fm_wrap_pi(fx.slow + 6.2831853f * 0.6583f * TICK);
    fx.fast = fm_wrap_pi(fx.fast + 6.2831853f * 6.582f * TICK);
    for (k = 0; k < 3u; k++) {
        float s = fm_sinf(fm_wrap_pi(fx.slow + 2.0943951f * (float)k)), m = (s + 0.12f * fm_sinf(fm_wrap_pi(fx.fast + 2.0943951f * (float)k))) * 0.8929f;
        dn[k] = 4.0515f * fm_logf((7.10f + 1.45f * m) * (1.0f / 4.3215f)) * 44.1f * TRIM[k];
        if (fx.dl[k] == 0.0f)
            fx.dl[k] = dn[k];
        st[k] = (dn[k] - fx.dl[k]) * (1.0f / (float)CB);
    }
    for (i = 0; i < CB; i++) {
        float o[3];
        u = in[i];
        fx.lpa += (u - fx.lpa) * 0.86f;      /* the filters before and after the chips: closed by 10 kHz */
        ch_buf[fx.cw & (CH_N - 1u)] = fm_clampf(fx.lpa, -1.5f, 1.5f) - 0.06f * fx.lpa * fx.lpa * fx.lpa;
        for (k = 0; k < 3u; k++) {
            fx.dl[k] += st[k];
            u = ch_tap(fx.dl[k]);
            fx.lo[k] += (u - fx.lo[k]) * 0.80f;
            fx.lo2[k] += (fx.lo[k] - fx.lo2[k]) * 0.88f;
            o[k] = fx.lo2[k];
        }
        fx.cw++;
        l[i] += 0.71f * o[1] + 0.704f * o[2];
        r[i] += 0.704f * o[0] + 0.71f * o[1];
    }
}

static void effects(float *l, float *r)
{
    uint32_t i, k, t = 0;
    float dm = N99(P(t, DMIX)), rm = N99(P(t, SPACE)), fbk = N99(P(t, DFB)) * 0.92f, dt, dstep, rstep, tstep;
    const float decay = 0.86f, dark = 0.42f;
    if (dm == 0.0f && rm == 0.0f) {          /* neither is on: let them run out, then leave them alone */
        if (fx.quiet > 4000u)
            return;
        fx.quiet++;
    } else
        fx.quiet = 0;
    dt = fm_clampf(60.0f / g.bpm * DIV_BEATS[P(t, DTIME) & 7] * FS, 64.0f, (float)DL_N - 200.0f);
    if (fx.d_time == 0.0f)
        fx.d_time = dt;
    tstep = (dt - fx.d_time) * 0.02f / (float)CB;       /* a new time glides, as tape would */
    dstep = (dm * dm - fx.d_mix) * (0.1f / (float)CB);
    rstep = (rm * rm * 0.9f - fx.r_mix) * (0.1f / (float)CB);
    for (i = 0; i < CB; i++) {
        float in, dl, dr, s, o[8], sum;
        int32_t di;
        /* delay: side to side, darker each time round */
        fx.d_time += tstep;
        fx.d_mix += dstep;
        di = (int32_t)fx.d_time;
        s = fx.d_time - (float)di;
        k = fx.dw - (uint32_t)di;
        dl = (float)dl_l[k & (DL_N - 1u)] + s * (float)(dl_l[(k - 1u) & (DL_N - 1u)] - dl_l[k & (DL_N - 1u)]);
        dr = (float)dl_r[k & (DL_N - 1u)] + s * (float)(dl_r[(k - 1u) & (DL_N - 1u)] - dl_r[k & (DL_N - 1u)]);
        dl *= 1.0f / 16384.0f;
        dr *= 1.0f / 16384.0f;
        fx.lp_l += (dl - fx.lp_l) * 0.38f;
        fx.lp_r += (dr - fx.lp_r) * 0.38f;
        in = 0.5f * (l[i] + r[i]);
        dl_l[fx.dw & (DL_N - 1u)] = (int16_t)fm_clampf((in + fbk * fx.lp_r) * 16384.0f, -32767.0f, 32767.0f);
        dl_r[fx.dw & (DL_N - 1u)] = (int16_t)fm_clampf(fbk * fx.lp_l * 16384.0f, -32767.0f, 32767.0f);
        fx.dw++;
        l[i] += fx.d_mix * fx.lp_l;
        r[i] += fx.d_mix * fx.lp_r;
        /* space: eight lines into each other (Householder) */
        fx.r_mix += rstep;
        in = 0.35f * (l[i] + r[i]);
        for (k = 0, sum = 0.0f; k < 8u; k++) {
            fx.rlp[k] += (rv_buf[RV_AT[k] + fx.rp[k]] - fx.rlp[k]) * dark;
            o[k] = fx.rlp[k];
            sum += o[k];
        }
        sum *= 0.25f;
        for (k = 0; k < 8u; k++) {
            rv_buf[RV_AT[k] + fx.rp[k]] = (k & 1u ? -in : in) + (o[k] - sum) * decay;
            if (++fx.rp[k] >= RV_LEN[k])
                fx.rp[k] = 0;
        }
        l[i] += fx.r_mix * (o[0] - o[2] + o[4] - o[6]);
        r[i] += fx.r_mix * (o[1] - o[3] + o[5] - o[7]);
    }
}

/* clean to -3 dB, then bends, and never passes full scale */
static inline float bend(float x)
{
    float a = fm_fabsf(x);
    if (a <= 0.7f)
        return x;
    a = 0.7f + 0.3f * fm_tanhf((a - 0.7f) * (1.0f / 0.3f));
    return x < 0.0f ? -a : a;
}

static float bus[2][2][2u * CB];            /* a half of the voices each, a tone each */
static float lowc[2][2];

/* nothing below hearing: 12 dB an octave under 24 Hz */
static void low_cut(float *x, float *z)
{
    const float gc = 0.00170970f, k = 1.41421356f, a = 1.0f / (1.0f + gc * (gc + k));
    float s1 = z[0], s2 = z[1];
    uint32_t i;
    for (i = 0; i < CB; i++) {
        float v1 = a * (s1 + gc * (x[i] - s2)), v2 = s2 + gc * v1;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        x[i] -= k * v1 + v2;
    }
    if (fm_fabsf(s1) + fm_fabsf(s2) < 1e-12f)
        s1 = s2 = 0.0f;                      /* (never a denormal tail) */
    z[0] = s1;
    z[1] = s2;
}

#define OUT (0.85f / DRIVE)
/* a tone's bus: 88.2 -> 44.1 kHz by a half-band filter, the high-pass, the level and the LFO on it, and where it goes */
static void tone_out(uint32_t t, float *l, float *r, float *en)
{
    tone_t *o = &to[t];
    float *od = hb_o[t], *ev = hb_e[t], hc, lev, dl, de, e2, pl, pr, x;
    uint32_t i;
    int32_t j;
    for (i = 0; i < CB; i++) {
        ev[HB_N - 1u + i] = bus[0][t][2u * i] + bus[1][t][2u * i];
        od[HB_H + i] = bus[0][t][2u * i + 1u] + bus[1][t][2u * i + 1u];
    }
    x = 6.2831853f / FS * eng_hpf_hz(P(t, HPF));
    hc = x / (1.0f + 0.5f * x);
    lev = N99(P(t, LEVEL)) * N99(P(t, LEVEL)) * 1.9f * OUT;     /* (squared: the original's is straight, and all its use is in the lowest quarter) */
    x = o->wait > 0.0f ? 1.0f : P(t, WAVE) == 0 ? o->lfo_v : 0.5f + 0.5f * o->lfo_v;
    lev *= 1.0f - N99(P(t, LFOLEV)) * (1.0f - x);
    if (t)
        lev *= N99(G(LOWVOL)) * 1.43f;
    dl = (lev - o->lev) * (0.22f / (float)CB);
    e2 = o->ens + ((float)P(t, ENS) - o->ens) * 0.09f;
    de = (e2 - o->ens) * (1.0f / (float)CB);
    /* split or dual: the original's two outputs, the lower's left, the upper's right, as far apart as SPREAD says */
    x = G(KBD) ? N99(G(SPREAD)) : 0.0f;
    pl = t ? 1.0f : 1.0f - x;
    pr = t ? 1.0f - x : 1.0f;
    for (i = 0; i < CB; i++) {
        const float *q = od + i + HB_N - 1u;                    /* the middle pair: q[0], q[1] */
        float a = HB_C * ev[i];
        for (j = 0; j < HB_N; j++)
            a += HB[j] * (q[1 + j] + q[-j]);
        o->hpx += (a - o->hpx) * hc;
        o->lev += dl;
        o->ens += de;
        a = (a - o->hpx) * o->lev;
        en[i] += a * o->ens;
        a *= 1.0f - o->ens;
        l[i] += a * pl;
        r[i] += a * pr;
    }
    if (fm_fabsf(o->hpx) < 1e-15f)
        o->hpx = 0.0f;
    for (i = 0; i < HB_H; i++)
        od[i] = od[i + CB];
    for (i = 0; i < HB_N - 1u; i++)
        ev[i] = ev[i + CB];
}

static int (*other_run)(void (*)(uint32_t), uint32_t);
static int (*other_wait)(void);
void eng_two_cores(int (*run)(void (*)(uint32_t), uint32_t), int (*wait)(void)) { other_run = run; other_wait = wait; }

static void half(uint32_t h)                 /* voices 1..4 or 5..8: one of them on the second core, if there is one */
{
    static float osc[2][2u * CB];
    uint32_t i;
    for (i = 0; i < 2u * CB; i++)
        bus[h][0][i] = bus[h][1][i] = 0.0f;
    for (i = 4u * h; i < 4u * h + 4u; i++)
        if (vo[i].on)
            voice_run(&vo[i], bus[h][vo[i].tone], osc[h]);
}

void eng_render(float *l, float *r)
{
    static float en[CB];
    static uint32_t ens_on, sc;
    uint32_t i, t;
    for (i = 0; i < 2u * CB; i++) {
        g.noise ^= g.noise << 13;
        g.noise ^= g.noise >> 17;
        g.noise ^= g.noise << 5;
        noise_buf[i] = (float)(int32_t)g.noise * (1.0f / 2147483648.0f);
    }
    for (i = 0; i < CB; i++)
        l[i] = r[i] = en[i] = 0.0f;
    tone_block(0);
    tone_block(1);
    i = other_run && (vo[4].on | vo[5].on | vo[6].on | vo[7].on) ? (uint32_t)other_run(half, 1) : 0u;
    half(0);
    if (!i || other_wait() != 0)
        half(1);
    for (t = 0; t < 2u; t++)
        tone_out(t, l, r, en);
    if (P(0, ENS) | P(1, ENS) || to[0].ens + to[1].ens > 0.001f)
        ens_on = 200;
    if (ens_on) {
        ens_on--;
        ensemble(en, l, r);
    }
    low_cut(l, lowc[0]);
    low_cut(r, lowc[1]);
    effects(l, r);
    for (i = 0; i < CB; i++) {
        l[i] = bend(l[i]);
        r[i] = bend(r[i]);
        if (g.click > 0.001f) {
            float c;
            g.click_p += g.click_i;
            if (g.click_p >= 1.0f)
                g.click_p -= 1.0f;
            c = (g.click_p < 0.5f ? 4.0f * g.click_p - 1.0f : 3.0f - 4.0f * g.click_p) * g.click;
            g.click *= 0.9975f;
            l[i] = fm_clampf(l[i] + c, -1.0f, 1.0f);
            r[i] = fm_clampf(r[i] + c, -1.0f, 1.0f);
        }
        if (!(++sc & 3u)) {
            eng_scope[eng_scope_at] = (int8_t)(fm_clampf(0.5f * (l[i] + r[i]), -1.0f, 1.0f) * 127.0f);
            eng_scope_at++;
        }
    }
    g.block++;
}

void eng_panic(void)
{
    uint32_t i;
    eng_all_off();
    for (i = 0; i < NVOICE; i++) {
        vo[i].on = 0;
        vo[i].ea = vo[i].ef = vo[i].a = vo[i].g = 0.0f;
    }
    g.click = 0.0f;
    for (i = 0; i < DL_N; i++)
        dl_l[i] = dl_r[i] = 0;
    for (i = 0; i < RV_TOTAL; i++)
        rv_buf[i] = 0.0f;
}

void eng_init(void)
{
    uint32_t i;
    g.bpm = 100.0f;
    g.noise = 0x2A6D365Bu;
    for (i = 0; i < NVOICE; i++) {
        vo[i].p1 = i * 1234567891u;          /* sixteen counters that never start together */
        vo[i].p2 = i * 2718281829u + 1111111111u;
        vo[i].pitch = 60.0f;
        vo[i].sub = (uint8_t)(i & 1u);
    }
}

float eng_env(uint32_t v) { return vo[v & 7u].on ? vo[v & 7u].ea : 0.0f; }
uint32_t eng_voice_tone(uint32_t v) { return vo[v & 7u].tone; }
float eng_newest(uint32_t t, int amp) { const voice_t *v = &vo[g.newest[t & 1u]]; return !v->on || v->tone != t ? 0.0f : amp ? v->ea : v->ef; }
uint32_t eng_voices(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += vo[i].on;
    return n;
}
