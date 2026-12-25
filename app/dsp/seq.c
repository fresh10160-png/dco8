/* SPDX-License-Identifier: MPL-2.0 */
#include "seq.h"
#include "engine.h"
#include "fastmath.h"

#define G(x) ((int32_t)eng_g[G_##x])
static const uint8_t DIV[8] = {12, 24, 32, 36, 48, 72, 96, 144};
const uint8_t SEQ_QUANT[5] = {0, 12, 16, 24, 48};

memory_t mem[NMEM];
volatile uint8_t mem_now, mem_next;

static struct { uint8_t type, a, b; } evq[64];
static volatile uint32_t ev_w, ev_r;

typedef struct {                             /* a tone's keyboard */
    uint8_t down[16], ndown;                 /* keys held */
    uint8_t held[16], held_v[16], nheld;     /* the arpeggio's chord */
    uint32_t sus[4];                         /* keys let go that sound on: the pedal, or HOLD */
    uint8_t arp_note, arp_vel, was_arp, was_hold;
    uint32_t arp_t, arp_end, arp_n;
} kb_t;
static kb_t kb[2];

static struct {
    uint32_t tick;                           /* the next tick to run */
    float pos, inc;
    uint8_t playing, rec, pedal, ext, taken, full, run_on;
    int8_t shift;                            /* KEYS: TRANSPOSE, semitones */
    uint32_t start, rec_from;                /* the tick the memory's own time began at */
    int32_t count;                           /* counting in: ticks to go */
    /* external clock */
    uint32_t blocks, last_clk;
    float target, est;                       /* ticks the clocks so far allow; blocks a clock, smoothed */
    struct { uint8_t note, tone; uint32_t end; } on[24];     /* what the sequencer holds down */
    struct { uint8_t note, src, at_mem; uint16_t at; uint32_t t; } open[16];     /* recording: keys down and their place */
    uint8_t route[128];                      /* which tones a key went to: bit 0 upper, 1 lower; bit 2: it moved the sequence */
    uint8_t leaders;                         /* keys down that move or start the sequence */
} q = {.inc = 0.1f};

void seq_send(uint32_t type, uint32_t a, uint32_t b)
{
    uint32_t w = ev_w;
    if (w - ev_r >= 64u)
        return;
    evq[w & 63u].type = (uint8_t)type;
    evq[w & 63u].a = (uint8_t)a;
    evq[w & 63u].b = (uint8_t)b;
    ev_w = w + 1u;
}

int seq_playing(void) { return q.playing; }
int seq_recording(void) { return q.rec; }
int seq_external(void) { return q.ext; }
int seq_taken(void) { int t = q.taken; q.taken = 0; return t; }
int seq_full(void) { int t = q.full; q.full = 0; return t; }
float seq_pos(void) { float p = q.pos - (float)q.start; return p < 0.0f || !q.playing ? 0.0f : p; }
float seq_bpm(void) { return q.ext && q.est > 0.0f ? 60.0f * 44100.0f / ((float)CB * 24.0f * q.est) : (float)mem[mem_now & 7u].bpm; }

void seq_clear(memory_t *m)
{
    m->n = m->len = 0;
    m->beat = 4;
    m->quant = 0;
    m->rsv = 0;
    if (m->bpm < 40u || m->bpm > 240u)
        m->bpm = 112;
}

/* ------------------------------------------------------------ recording --- */
static uint32_t mem_place(uint32_t t)        /* the tick in the memory: round and round when it has a length */
{
    const memory_t *m = &mem[mem_now & 7u];
    uint32_t p = t - q.start;
    return m->len ? p % m->len : p;
}

static void rec_on(uint32_t src, uint32_t note, uint32_t vel)
{
    memory_t *m = &mem[mem_now & 7u];
    uint32_t i, p;
    if (q.rec != 3u && !(q.rec == 2u && q.count < 24))
        return;
    if (m->n >= NNOTE) {
        q.full = 1;
        return;
    }
    p = q.rec == 2u ? 0u : mem_place(q.tick);    /* a hair before the first beat is on it */
    for (i = 0; i < 16u && q.open[i].note; i++) {}
    if (i == 16u || p > 60000u)
        return;
    m->s[m->n].t = (uint16_t)p;
    m->s[m->n].len = 0;                      /* 0: still down, the playback leaves it alone */
    m->s[m->n].note = (uint8_t)note;
    m->s[m->n].vel = (uint8_t)(vel ? vel : 1u);
    q.open[i].note = (uint8_t)note;
    q.open[i].src = (uint8_t)src;
    q.open[i].at = m->n;
    q.open[i].at_mem = mem_now;
    q.open[i].t = q.tick;
    m->n++;
    q.taken = 1;
}

static void rec_off(uint32_t src, uint32_t note)
{
    uint32_t i, d;
    for (i = 0; i < 16u; i++)
        if (q.open[i].note == note && q.open[i].src == src) {
            d = q.tick - q.open[i].t;
            mem[q.open[i].at_mem & 7u].s[q.open[i].at].len = (uint16_t)(d < 3u ? 3u : d > 60000u ? 60000u : d);
            q.open[i].note = 0;
            return;
        }
}
static void rec_close(void)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if (q.open[i].note)
            rec_off(q.open[i].src, q.open[i].note);
}

/* ---------------------------------------------------------------- notes --- */
static uint32_t tones_of(uint32_t note)      /* bit 0 the upper, bit 1 the lower */
{
    return G(KBD) == 0 ? 1u : G(KBD) == 2 ? 3u : (int32_t)note < G(SPLITP) ? 2u : 1u;
}
static int32_t tone_note(uint32_t t, int32_t note) { return t ? note + 12 * G(LOCT) : note; }
static int arp_on(uint32_t t) { return G(ARPM) && (G(ARPK) == 0 || (G(ARPK) == 1) == (t == 0) || !G(KBD)); }

static void off1(uint32_t t, uint32_t src, uint32_t note)
{
    uint32_t set[4] = {0, 0, 0, 0};
    int32_t n = tone_note(t, (int32_t)note);
    if (n < 0 || n > 127)
        return;
    set[n >> 5] = 1u << (n & 31);
    eng_off(t, src, set);
}

static void arp_drop(uint32_t t)
{
    if (kb[t].arp_note) {
        off1(t, 0, kb[t].arp_note);
        rec_off(t, kb[t].arp_note);
    }
    kb[t].arp_note = 0;
}

static void key_start(uint32_t t, uint32_t note, uint32_t vel)
{
    kb_t *k = &kb[t];
    if (arp_on(t)) {
        if (!k->nheld && !q.playing)
            k->arp_t = q.tick;               /* at once, unless the sequencer keeps time */
        if (k->nheld < 16u) {
            k->held[k->nheld] = (uint8_t)note;
            k->held_v[k->nheld++] = (uint8_t)vel;
        }
    } else {
        eng_on(t, 0, tone_note(t, (int32_t)note), vel);
        if (!(t && G(KBD) == 2))             /* (dual: once is enough) */
            rec_on(t, note, vel);
    }
}

static void key_stop(uint32_t t, const uint32_t set[4])
{
    kb_t *k = &kb[t];
    uint32_t i, n, out[4] = {0, 0, 0, 0};
    for (i = n = 0; i < k->nheld; i++)
        if (!(set[k->held[i] >> 5] >> (k->held[i] & 31u) & 1u)) {
            k->held[n] = k->held[i];
            k->held_v[n++] = k->held_v[i];
        }
    k->nheld = (uint8_t)n;
    for (i = 0; i < 128u; i++)
        if (set[i >> 5] >> (i & 31u) & 1u) {
            int32_t m = tone_note(t, (int32_t)i);
            if (m >= 0 && m < 128)
                out[m >> 5] |= 1u << (m & 31);
            rec_off(t, i);
        }
    eng_off(t, 0, out);
}

static void sus_drop(uint32_t t)             /* what only the pedal or HOLD keeps up */
{
    uint32_t s[4], i;
    for (i = 0; i < 4u; i++) {
        s[i] = kb[t].sus[i];
        kb[t].sus[i] = 0;
    }
    if (s[0] | s[1] | s[2] | s[3])
        key_stop(t, s);
}

static int holds(uint32_t t) { return t && G(KBD) ? G(HOLDL) : G(HOLDU); }

static void in_on(uint32_t t, uint32_t note, uint32_t vel)
{
    kb_t *k = &kb[t];
    uint32_t set[4] = {0, 0, 0, 0};
    set[note >> 5] = 1u << (note & 31u);
    if (holds(t) && !q.pedal && !k->ndown)
        sus_drop(t);                         /* HOLD: until the next chord */
    else if (k->sus[note >> 5] & set[note >> 5]) {     /* struck again under the pedal: the first stroke goes */
        k->sus[note >> 5] &= ~set[note >> 5];
        key_stop(t, set);
    }
    if (k->ndown < 16u)
        k->down[k->ndown++] = (uint8_t)note;
    key_start(t, note, vel);
}

static void in_off(uint32_t t, uint32_t note)
{
    kb_t *k = &kb[t];
    uint32_t i, n, set[4] = {0, 0, 0, 0};
    for (i = n = 0; i < k->ndown; i++)
        if (k->down[i] != note)
            k->down[n++] = k->down[i];
    k->ndown = (uint8_t)n;
    set[note >> 5] = 1u << (note & 31u);
    if (q.pedal || holds(t))
        k->sus[note >> 5] |= set[note >> 5];
    else
        key_stop(t, set);
}

static void pedal(int down)
{
    q.pedal = (uint8_t)down;
    if (!down) {
        if (!holds(0)) sus_drop(0);
        if (!holds(1)) sus_drop(1);
    }
}

/* ------------------------------------------------------------ transport --- */
static void seq_release(void)
{
    uint32_t i;
    for (i = 0; i < 24u; i++)
        if (q.on[i].note) {
            off1(q.on[i].tone, 1, q.on[i].note);
            q.on[i].note = 0;
        }
}

static void start(int from_top)
{
    if (from_top) {
        q.tick = q.start = 0;
        q.pos = q.target = 0.0f;
        kb[0].arp_t = kb[1].arp_t = kb[0].arp_end = kb[1].arp_end = 0;
        q.run_on = mem_now;
    }
    mem_next = mem_now;
    q.playing = 1;
}

static void stop(void)
{
    q.playing = 0;
    q.rec = 0;
    q.shift = 0;
    seq_release();
}

/* A take ends: its length is the bars begun, but a stop a little late does not begin another */
static void take_end(void)
{
    memory_t *m = &mem[mem_now & 7u];
    uint32_t bar = PPQ * (m->beat ? m->beat : 4u), p = q.tick - q.start, bars;
    rec_close();
    if (q.rec == 3u && !m->len) {
        bars = (p + bar - bar / 6u) / bar;
        if (bars < 1u)
            bars = 1;
        if (bars * bar > 60000u)
            bars = 60000u / bar;
        m->len = m->n ? (uint16_t)(bars * bar) : 0u;
        if (m->len)                          /* play on from the right place of it */
            q.start += p / m->len * m->len;
    }
    q.rec = 0;
    q.taken = 1;
}

static void record(void)
{
    memory_t *m = &mem[mem_now & 7u];
    if (q.rec) {
        int was = q.rec;
        take_end();
        if (was != 3 || !m->len || !G(REPEAT))
            stop();
        return;
    }
    if (q.playing) {                         /* over what plays */
        if (m->len)
            q.rec = 3;
        return;
    }
    if (G(CLICK)) {
        start(1);
        q.rec = 2;
        q.count = (int32_t)(PPQ * (m->beat ? m->beat : 4u));
        q.start = (uint32_t)q.count;
    } else
        q.rec = 1;                           /* the first key starts it */
}

static void key_in(uint32_t note, uint32_t vel)
{
    uint32_t w = tones_of(note), t;
    int mode = G(SKEYS);
    if (mode && !q.rec && mem[mem_now & 7u].n && (G(KBD) != 1 || (w & 2u)) && (mode == 2 || q.playing)) {
        q.shift = (int8_t)((int32_t)note - (G(KBD) == 1 ? 48 : 60));     /* the key says how high, and (START) when */
        if (mode == 2 && !q.leaders) {
            seq_release();
            start(1);
        }
        q.leaders++;
        q.route[note] = 4;
        return;
    }
    if (q.rec == 1u) {
        start(1);
        q.rec = 3;
    }
    q.route[note] = (uint8_t)w;
    for (t = 0; t < 2u; t++)
        if (w >> t & 1u)
            in_on(t, note, vel);
}
static void key_out(uint32_t note)
{
    uint32_t w = q.route[note], t;
    q.route[note] = 0;
    if (w == 4u) {
        if (q.leaders)
            q.leaders--;
        if (!q.leaders && G(SKEYS) == 2)
            stop();
        return;
    }
    for (t = 0; t < 2u; t++)
        if (w >> t & 1u)
            in_off(t, note);
}

static void forget(int hard)                 /* every key and every note */
{
    uint32_t t, i;
    rec_close();
    for (t = 0; t < 2u; t++) {
        kb[t].ndown = kb[t].nheld = kb[t].arp_note = 0;
        for (i = 0; i < 4u; i++)
            kb[t].sus[i] = 0;
    }
    for (i = 0; i < 128u; i++)
        q.route[i] = 0;
    q.leaders = 0;
    if (hard)
        q.pedal = 0;
    seq_release();
    if (hard) eng_panic(); else eng_all_off();
}

void seq_midi(uint32_t pkt)
{
    uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
    if (st >= 0xF8u) {
        if (!G(CLOCK))
            return;
        if (st == 0xF8u) {
            uint32_t gap = q.blocks - q.last_clk;
            q.last_clk = q.blocks;
            if (!q.ext || gap > 180u)        /* (slower than 40 bpm: not a tempo) */
                q.est = 0.0f;
            else {                           /* over eight clocks: their arrival is coarse, their rate is not */
                q.est = q.est == 0.0f ? (float)gap : q.est + ((float)gap - q.est) * 0.08f;
                if (q.playing)
                    q.target += 4.0f;
            }
            if (!q.ext) {
                q.ext = 1;
                q.target = q.pos;
            }
        } else if (st == 0xFAu) {
            seq_release();
            q.ext = 1;
            q.shift = 0;
            start(1);
            if (q.rec == 1u)                 /* recording was armed: it begins with the other machine */
                q.rec = 3;
        } else if (st == 0xFBu)
            start(0);
        else if (st == 0xFCu) {
            if (q.rec)
                take_end();
            stop();
        }
        return;
    }
    if (G(CHAN) && (st & 15u) != (uint32_t)G(CHAN) - 1u)
        return;
    switch (st & 0xF0u) {
    case 0x90u:
        if (d2) {
            if (q.route[d1])                 /* the same note twice: let the first one go */
                key_out(d1);
            key_in(d1, d2);
            break;
        }
        /* fall through */
    case 0x80u:
        key_out(d1);
        break;
    case 0xA0u: eng_pressure((int32_t)d1, d2); break;
    case 0xD0u: eng_pressure(-1, d1); break;
    case 0xE0u: eng_bend(((float)(d2 << 7 | d1) - 8192.0f) * (1.0f / 8192.0f)); break;
    case 0xB0u: {
        uint32_t v = d2 * 99u / 127u;
        switch (d1) {
        case 1: eng_wheel(d2); break;
        case 64: pedal(d2 >= 64u); break;
        case 70: eng_p[0][P_PW] = (int8_t)v; break;
        case 71: eng_p[0][P_RES] = (int8_t)v; break;
        case 72: eng_p[0][P_AR] = (int8_t)v; break;
        case 73: eng_p[0][P_AA] = (int8_t)v; break;
        case 74: eng_p[0][P_CUT] = (int8_t)v; break;
        case 75: eng_p[0][P_EGA] = (int8_t)v; break;
        case 91: eng_p[0][P_SPACE] = (int8_t)v; break;
        case 93: eng_p[0][P_ENS] = (int8_t)(d2 >= 64u); break;
        case 94: eng_p[0][P_DMIX] = (int8_t)v; break;
        case 120: forget(1); break;
        case 121: pedal(0); break;           /* all controllers back: a host that stops with the pedal down */
        case 123: forget(0); break;
        default: break;
        }
        break;
    }
    default: break;
    }
}

/* ---------------------------------------------------------------- ticks --- */
static uint32_t arp_pick(kb_t *b, uint32_t *vel)     /* the arpeggio's next note */
{
    uint8_t s[16], v[16];
    uint32_t n = b->nheld, i, j, total, k;
    int32_t mode = G(ARPM);
    for (i = 0; i < n; i++) {                /* sorted, but for "as played" */
        uint8_t x = b->held[i], y = b->held_v[i];
        for (j = i; j > 0 && mode != 4 && s[j - 1u] > x; j--) {
            s[j] = s[j - 1u];
            v[j] = v[j - 1u];
        }
        s[j] = x;
        v[j] = y;
    }
    total = n * (uint32_t)G(ARPO);
    k = b->arp_n++;
    if (mode == 2)
        k = total - 1u - k % total;
    else if (mode == 3) {                    /* up and down, the ends once */
        uint32_t span = total > 1u ? 2u * total - 2u : 1u;
        k %= span;
        if (k >= total)
            k = span - k;
    } else
        k %= total;
    *vel = v[k % n];
    k = s[k % n] + 12u * (k / n);
    return k > 127u ? k - 12u : k;
}

static void arpeggio(uint32_t t, uint32_t now)
{
    kb_t *b = &kb[t];
    uint32_t d = DIV[G(ARPD) & 7];
    if (b->arp_note && (int32_t)(now - b->arp_end) >= 0)
        arp_drop(t);
    if (!arp_on(t) || !b->nheld) {
        if (b->arp_note)
            arp_drop(t);
        b->arp_n = 0;
        b->arp_t = q.playing ? q.start + ((now - q.start) / d + 1u) * d : now + 1u;
    } else if ((int32_t)(now - b->arp_t) >= 0) {
        uint32_t vel, n = arp_pick(b, &vel);
        arp_drop(t);
        eng_on(t, 0, tone_note(t, (int32_t)n), vel);
        if (!(t && G(KBD) == 2))
            rec_on(t, n, vel);
        b->arp_note = (uint8_t)n;
        b->arp_end = now + 1u + d * (uint32_t)G(ARPG) / 100u;
        b->arp_t = now + d;
    }
}

static void seq_note(uint32_t n, uint32_t vel, uint32_t end)
{
    uint32_t w = tones_of(n), t, i;
    int32_t m = (int32_t)n + q.shift;
    if (m < 0 || m > 127)
        return;
    for (t = 0; t < 2u; t++) {
        if (!(w >> t & 1u))
            continue;
        for (i = 0; i < 23u && q.on[i].note && !(q.on[i].note == m && q.on[i].tone == t); i++) {}
        if (q.on[i].note)
            off1(q.on[i].tone, 1, q.on[i].note);
        q.on[i].note = (uint8_t)m;
        q.on[i].tone = (uint8_t)t;
        q.on[i].end = end;
        eng_on(t, 1, tone_note(t, m), vel);
    }
}

static void memory_end(uint32_t t)           /* the end of a memory: round again, or on, or stop */
{
    uint32_t i, m = mem_now & 7u;
    if (mem_next != mem_now)                 /* another one was asked for meanwhile */
        m = mem_next & 7u;
    else if (G(LINK)) {
        for (i = 1; i <= NMEM; i++)          /* the next one that is not empty, up to the last, then back to the first */
            if (mem[(m + i) & 7u].len)
                break;
        i = (m + i) & 7u;
        if (i <= m && !G(REPEAT)) {
            stop();
            return;
        }
        m = i;
    } else if (!G(REPEAT)) {
        stop();
        return;
    }
    q.start = t;
    mem_now = mem_next = (uint8_t)m;
    if (!mem[m].len)
        stop();
}

static void tick(uint32_t t)
{
    uint32_t i;
    for (i = 0; i < 24u; i++)
        if (q.on[i].note && (int32_t)(t - q.on[i].end) >= 0) {
            off1(q.on[i].tone, 1, q.on[i].note);
            q.on[i].note = 0;
        }
    if (q.rec == 2u) {                       /* counting in */
        if (q.count % (int32_t)PPQ == 0)
            eng_click((uint32_t)q.count == PPQ * mem[mem_now & 7u].beat);
        if (--q.count < 0)
            q.rec = 3;
    }
    if (q.playing && q.rec != 2u) {
        const memory_t *m = &mem[mem_now & 7u];
        uint32_t p = t - q.start, b;
        if (m->len && p >= m->len) {
            if (q.rec)
                q.start += m->len;           /* recording over it: always round */
            else
                memory_end(t);
            m = &mem[mem_now & 7u];
            p = t - q.start;
        }
        if (q.rec == 3u && !m->len && p >= 57600u) {     /* 150 bars: enough */
            take_end();
            q.full = 1;
        }
        if (q.playing) {
            uint32_t qt = SEQ_QUANT[m->quant < 5u ? m->quant : 0u];
            b = PPQ * (m->beat ? m->beat : 4u);
            if (q.rec == 3u && G(CLICK) && p % PPQ == 0u)
                eng_click(p % b == 0u);
            for (i = 0; i < m->n; i++) {
                const snote_t *s = &m->s[i];
                uint32_t at = s->t;
                if (!s->len || !m->len)      /* being played right now, or the first round of a take */
                    continue;
                if (qt) {
                    at = (at + qt / 2u) / qt * qt;
                    if (at >= m->len)
                        at -= m->len;
                }
                if (at == p)
                    seq_note(s->note, s->vel, t + s->len);
            }
        }
    }
    arpeggio(0, t);
    arpeggio(1, t);
}

void seq_run(void)
{
    uint32_t t;
    while (ev_r != ev_w) {
        uint32_t r = ev_r & 63u, a = evq[r].a, b = evq[r].b;
        switch (evq[r].type) {
        case SQ_ON: key_in(a, b); break;
        case SQ_OFF: key_out(a); break;
        case SQ_PRESS: eng_pressure((int32_t)a, b); break;
        case SQ_ALLOFF: forget(0); break;
        case SQ_PANIC: forget(1); break;
        case SQ_PLAY:
            q.shift = 0;
            if (mem[mem_now & 7u].len)
                start(1);
            break;
        case SQ_REC: record(); break;
        case SQ_SHARE:                       /* the keyboard mode, a hold or the arpeggio changed: nothing may hang */
            forget(0);
            break;
        default:
            if (q.rec)
                take_end();
            stop();
            break;
        }
        ev_r++;
    }
    for (t = 0; t < 2u; t++) {               /* HOLD or the arpeggio switched off: what they kept up goes */
        uint8_t h = (uint8_t)holds(t), a = (uint8_t)arp_on(t);
        if (kb[t].was_hold && !h && !q.pedal)
            sus_drop(t);
        if (kb[t].was_arp != a) {
            uint32_t i;
            if (kb[t].was_arp) {
                arp_drop(t);
                kb[t].nheld = 0;
                for (i = 0; i < 4u; i++)
                    kb[t].sus[i] = 0;
            } else {                         /* keys down now sound themselves: they become the chord */
                uint32_t all[4] = {~0u, ~0u, ~0u, ~0u};
                eng_off(t, 0, all);
                for (i = 0; i < kb[t].ndown; i++) {
                    kb[t].held[i] = kb[t].down[i];
                    kb[t].held_v[i] = 100;
                }
                kb[t].nheld = kb[t].ndown;
            }
        }
        kb[t].was_hold = h;
        kb[t].was_arp = a;
    }
    q.blocks++;
    if (q.ext && q.blocks - q.last_clk > 700u)      /* half a second without a clock: our own tempo again */
        q.ext = 0;
    q.inc = q.ext && q.est > 0.0f ? 4.0f / q.est : (float)mem[mem_now & 7u].bpm * (96.0f * (float)CB / (60.0f * 44100.0f));
    if (q.ext && q.playing) {                /* keep to the clocks: a little faster or slower, never past the next one */
        float e = q.target - q.pos;
        q.inc *= fm_clampf(1.0f + (e + 2.0f) * 0.08f, 0.5f, 1.6f);
        if (q.pos + q.inc > q.target + 4.0f)
            q.inc = 0.0f;
        if (e > 8.0f)
            q.inc = e;
    }
    q.pos += q.inc;
    while ((float)q.tick <= q.pos)
        tick(q.tick++);
    if (q.pos > 1000000.0f && !q.rec) {      /* (keep the float exact: back by what has gone) */
        uint32_t back = q.playing ? q.start : q.tick - 1000u, i;
        if (back > 1000u) {
            q.pos -= (float)back;
            q.target -= (float)back;
            q.tick -= back;
            q.start = q.playing ? 0u : q.start - back;
            for (t = 0; t < 2u; t++) {
                kb[t].arp_t -= back;
                kb[t].arp_end -= back;
            }
            for (i = 0; i < 24u; i++)
                q.on[i].end -= back;
        }
    }
    eng_tempo(seq_bpm());
}
