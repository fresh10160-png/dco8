/* SPDX-License-Identifier: MPL-2.0 */
/* DCO-8's screen and panel. Part of the unity build after the platform (gfx.c, announce.c are in scope); the sound is
 * dsp/engine.c, the notes, clock and sequencer dsp/seq.c. */
#include "fastmath.h"
#include "dsp/engine.h"
#include "dsp/seq.h"

#define NAMELEN 12u
typedef struct { char name[NAMELEN]; int8_t p[NPARAM]; } tonemem_t;
#include "tones.h"

#define NBANK 40u                        /* sounds to a store object (its payload: 3,584 bytes at most) */
#define NUSER (2u * NBANK)
#define NPROG (NFACTORY + NUSER)

/* ------------------------------------------------------------- the data --- */
#define SET_MAGIC 0x33324344u            /* "DC23" */
typedef struct {
    uint32_t magic;
    uint8_t prog[2], mem;
    int8_t octave;
    int8_t g[NGLOBAL];
} settings_t;
static settings_t set;

#define USER_MAGIC 0x32554344u
static struct { uint32_t magic; tonemem_t p[NBANK]; } user[2];    /* a name of 0: an empty slot */
_Static_assert(sizeof user[0] <= 3584u, "a bank of sounds fits its store object");
static tonemem_t *user_at(uint32_t i) { return &user[i / NBANK].p[i % NBANK]; }
#define MEM_MAGIC 0x324D4344u
static struct { uint32_t magic; memory_t m[2]; } memio;           /* a store object's worth of memories, on its way */
_Static_assert(sizeof memio <= 3584u, "two memories fit their store object");

static char tone_name[2][NAMELEN + 1u];
static uint8_t dirty_tone[2], dirty_mem, dirty_set;                 /* dirty_mem: a bit an object */

/* ----------------------------------------------------------------- text --- */
static void str_cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) {} }
static void str_num(char *d, int32_t v)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    while (*d)
        d++;
    if (v < 0)
        *d++ = '-';
    do
        t[n++] = (char)('0' + u % 10u);
    while (u /= 10u);
    while (n)
        *d++ = t[--n];
    *d = 0;
}
static void str_sgn(char *d, int32_t v) { if (v > 0) str_cat(d, "+"); str_num(d, v); }
static void str_dec(char *d, int32_t tenths)     /* 12.3 */
{
    str_num(d, tenths / 10);
    str_cat(d, ".");
    str_num(d, tenths % 10);
}
static void note_text(char *d, int32_t n)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    str_cat(d, N[n % 12]);
    str_num(d, n / 12 - 1);
}
static void time_text(char *d, float s)
{
    int32_t ms = (int32_t)(s * 1000.0f + 0.5f);
    if (ms < 1000) {
        str_num(d, ms);
        str_cat(d, " MS");
    } else {
        str_dec(d, ms / 100);
        str_cat(d, " S");
    }
}
static void hz_text(char *d, float hz)
{
    int32_t h = (int32_t)(hz + 0.5f);
    if (hz < 0.95f) { str_cat(d, "0."); if (hz < 0.095f) str_cat(d, "0"); str_num(d, (int32_t)(hz * 100.0f + 0.5f)); }
    else if (hz < 25.0f) str_dec(d, (int32_t)(hz * 10.0f + 0.5f));
    else if (h < 1000) str_num(d, h);
    else str_dec(d, h / 100);
    str_cat(d, h < 1000 ? " HZ" : " KHZ");
}

typedef struct { const char *name; int8_t lo, hi, def; uint8_t fmt; } pinfo_t;
#define X(id, name, lo, hi, def, fmt) {name, lo, hi, def, fmt},
static const pinfo_t PI[NPARAM] = {PARAM_LIST(X)}, GI[NGLOBAL] = {GLOBAL_LIST(X)};
#undef X

static void value_text(uint32_t fmt, int32_t v, char *d)
{
    static const char *const PULSE[] = {"OFF", "ON", "PWM"}, *const RANGE[] = {"16'", "8'", "4'"}, *const SHAPE[] = {"SQUARE", "SAW", "TRIANGLE"};
    static const char *const ASG[] = {"POLY-8", "POLY-4", "MONO"}, *const KBD[] = {"NORMAL", "SPLIT", "DUAL"}, *const SPL[] = {"6 LOW  2 UP", "4 LOW  4 UP", "2 LOW  6 UP"};
    static const char *const ARP[] = {"OFF", "UP", "DOWN", "UP DOWN", "AS PLAYED"}, *const ZONE[] = {"BOTH", "UPPER", "LOWER"};
    static const char *const SK[] = {"PLAY ALONG", "TRANSPOSE", "START IT"}, *const DIVN[] = {"1/32", "1/16", "1/8 TRIPLET", "1/16 DOT", "1/8", "1/8 DOT", "1/4", "1/4 DOT"};
    d[0] = 0;
    switch (fmt) {
    case F_ONOFF: str_cat(d, v ? "ON" : "OFF"); break;
    case F_PULSE: str_cat(d, PULSE[v % 3]); break;
    case F_HALF: str_sgn(d, v / 2); if (v == -1) { d[0] = 0; str_cat(d, "-0"); } if (v == 1) { d[0] = 0; str_cat(d, "+0"); } if (v & 1) str_cat(d, ".5"); str_cat(d, " ST"); break;
    case F_FINE: str_sgn(d, v * 3); str_cat(d, " CENT"); break;
    case F_CENT: str_sgn(d, v); str_cat(d, " CENT"); break;
    case F_RANGE: str_cat(d, RANGE[v % 3]); break;
    case F_SHAPE: str_cat(d, SHAPE[v % 3]); break;
    case F_SEMI: if (v) { str_sgn(d, v); str_cat(d, " ST"); } else str_cat(d, "NONE"); break;
    case F_ASSIGN: str_cat(d, ASG[v % 3]); break;
    case F_GLISS: str_cat(d, v ? "GLISSANDO" : "PORTAMENTO"); break;
    case F_REV: str_cat(d, v ? "UPSIDE DOWN" : "OFF"); break;
    case F_DIV: str_cat(d, DIVN[v & 7]); break;
    case F_KBD: str_cat(d, KBD[v % 3]); break;
    case F_SPLITA: str_cat(d, SPL[v % 3]); break;
    case F_NOTE: note_text(d, v); break;
    case F_ARP: str_cat(d, ARP[v % 5]); break;
    case F_ZONE: str_cat(d, ZONE[v % 3]); break;
    case F_SKEYS: str_cat(d, SK[v % 3]); break;
    case F_LOCT: str_sgn(d, v); str_cat(d, " OCT"); break;
    case F_SPK: str_cat(d, v ? "RESTS FOR USB" : "ALWAYS ON"); break;
    case F_USB: str_cat(d, v ? "FULL" : "WITH MASTER"); break;
    case F_CLOCK: str_cat(d, v ? "FOLLOWS MIDI" : "OWN"); break;
    case F_CHAN: if (v) str_num(d, v); else str_cat(d, "ALL"); break;
    case F_CURVE: str_sgn(d, v); break;
    case F_PCT: case F_OCT: str_num(d, v); break;
    default: if (v < 10) str_cat(d, "0"); str_num(d, v); break;
    }
}

/* ---------------------------------------------------------------- pages --- */
enum { S_HOME, S_EDIT, S_ENV, S_LFO, S_FX, S_VOICE, S_ARP, S_SEQ, S_GLO, NSECT };
enum { V_PLAY, V_OSC, V_FILTER, V_EGF, V_EGA, V_LFO, V_SCOPE, V_KEYS, V_CHORD, V_SEQ, V_TEXT, V_ABOUT };
#define NONE 255u
#define GP(x) (100u + G_##x)             /* the instrument's */
#define X_MEM 200u                       /* a memory's own, and what is done rather than set */
#define X_TEMPO 201u
#define X_BEAT 202u
#define X_QUANT 203u
#define X_ERASE 204u
#define X_INIT 205u
typedef struct { uint8_t sect, view; const char *title; uint8_t k[4]; } page_t;
static const page_t PAGE[] = {
    {S_HOME, V_PLAY, "PLAY", {P_CUT, P_RES, P_EGA, P_ENS}},
    {S_HOME, V_KEYS, "PERFORMANCE", {GP(KBD), GP(SPLITA), GP(SPLITP), GP(LOWVOL)}},
    {S_HOME, V_KEYS, "PLAYING", {GP(HOLDU), GP(HOLDL), GP(LOCT), GP(SPREAD)}},
    {S_EDIT, V_OSC, "DCO 1", {P_SAW, P_PULSE, P_PW, P_SUB}},
    {S_EDIT, V_OSC, "DCO 2", {P_DCO2, P_COARSE, P_FINE, P_BRASS}},
    {S_EDIT, V_OSC, "SOURCE", {P_NOISE, P_RANGE, P_LFOPIT, P_AUTOB}},
    {S_EDIT, V_FILTER, "VCF", {P_CUT, P_RES, P_EGA, P_KCV}},
    {S_EDIT, V_FILTER, "VCF MOD", {P_LFOCUT, P_BENDCUT, P_BENDPIT, P_TRIG}},
    {S_EDIT, V_SCOPE, "VCA", {P_LEVEL, P_LFOLEV, P_HPF, P_ENS}},
    {S_ENV, V_EGF, "VCF EG", {P_FA, P_FD, P_FS, P_FR}},
    {S_ENV, V_EGA, "VCA EG", {P_AA, P_AD, P_AS, P_AR}},
    {S_LFO, V_LFO, "LFO", {P_SPEED, P_DELAY, P_WAVE, P_REV}},
    {S_LFO, V_LFO, "LFO TO", {P_LFOPIT, P_LFOCUT, P_LFOLEV, P_TRIG}},
    {S_FX, V_SCOPE, "EFFECTS", {P_ENS, P_HPF, P_DMIX, P_SPACE}},
    {S_FX, V_SCOPE, "DELAY (NOT 1984)", {P_DMIX, P_DTIME, P_DFB, P_SPACE}},
    {S_VOICE, V_KEYS, "KEYS", {P_ASSIGN, P_DETUNE, P_PORTA, P_GLISS}},
    {S_VOICE, V_CHORD, "CHORD MEMORY", {P_CHORD, P_CH2, P_CH3, P_CH4}},
    {S_VOICE, V_SCOPE, "TOUCH (NOT 1984)", {P_VELLEV, P_VELCUT, P_PRCUT, P_PRLFO}},
    {S_ARP, V_KEYS, "ARPEGGIO (NOT 1984)", {GP(ARPM), GP(ARPD), GP(ARPO), GP(ARPG)}},
    {S_ARP, V_KEYS, "ARPEGGIO (NOT 1984)", {GP(ARPK), GP(HOLDU), GP(HOLDL), X_TEMPO}},
    {S_SEQ, V_SEQ, "SEQUENCER", {X_MEM, X_TEMPO, X_QUANT, GP(REPEAT)}},
    {S_SEQ, V_SEQ, "SEQUENCER", {X_BEAT, GP(CLICK), GP(SKEYS), GP(LINK)}},
    {S_SEQ, V_SEQ, "SEQUENCER", {X_ERASE, NONE, NONE, NONE}},
    {S_GLO, V_ABOUT, "SETUP", {GP(TUNE), GP(VINT), GP(CURVE), X_INIT}},
    {S_GLO, V_TEXT, "SOUND OUT", {GP(SPK), GP(USB), GP(CLOCK), GP(CHAN)}},
};
#define NPAGE (sizeof PAGE / sizeof PAGE[0])
static const uint8_t SECT_BTN[NSECT] = {B_HOME, B_EDIT, B_ENV, B_LFO, B_FX, NONE, B_ARP, B_SEQ, B_GLO};

static struct {
    uint8_t page, tone;                  /* the page shown; whose tone the knobs turn: 0 upper, 1 lower */
    uint32_t keys, btn;                  /* held at the last input */
    uint8_t sent[NKEYS], prs[NKEYS];     /* the note each held key started, so its end finds it */
    char msg[2][28];
    uint32_t msg_until;
    uint8_t redraw;                      /* bit 0 header, 1 picture, 2 rows, 3 voices */
    uint8_t row;                         /* the row turned last, while it is fresh */
    uint32_t row_until;
    int8_t was_oct;                      /* before the last OCT press */
    uint8_t save, slot, cursor;          /* the save page */
    char name[NAMELEN];
    uint8_t sure;                        /* ERASE or INIT asked once */
    uint32_t sure_at;
} ui = {.row = NONE};

static const page_t *page(void) { return &PAGE[ui.page]; }
static void touch_ui(uint32_t bits) { ui.redraw |= (uint8_t)bits; }
#define ALL_UI 15u

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[60];
    for (i = 0; i < 27u && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 27u && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1400u;
    touch_ui(1);
    if (ann_on()) {
        t[0] = 0;
        str_cat(t, ui.msg[0]);
        str_cat(t, " ");
        str_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

/* ---------------------------------------------------------------- tones --- */
static const tonemem_t *prog_at(uint32_t i) { return i < NFACTORY ? &FACTORY[i] : user_at(i - NFACTORY); }
static void prog_tag(uint32_t i, char *d)        /* A1 .. F8 the factory's, G1 .. P8 yours */
{
    d[0] = (char)('A' + i / 8u);
    d[1] = (char)('1' + i % 8u);
    d[2] = 0;
}
static void tone_load(uint32_t t, uint32_t i)
{
    const tonemem_t *p;
    uint32_t k, f;
    if (i >= NPROG)
        i = 0;
    p = prog_at(i);
    f = plat_lock();
    for (k = 0; k < NPARAM; k++)          /* an empty slot: a plain sawtooth to start from */
        eng_p[t][k] = p->name[0] ? (int8_t)clamp(p->p[k], PI[k].lo, PI[k].hi) : PI[k].def;
    plat_unlock(f);
    for (k = 0; k < NAMELEN; k++)
        tone_name[t][k] = p->name[0] ? p->name[k] : "EMPTY"[k < 5u ? k : 5u];
    tone_name[t][NAMELEN] = 0;
    set.prog[t] = (uint8_t)i;
    dirty_tone[t] = 0;
    touch_ui(ALL_UI);
}

static void mem_load(void)
{
    uint32_t o, i, k;
    for (o = 0; o < 4u; o++) {
        int n = plat_store_load(OBJ_MEM_A + (int)o, &memio, sizeof memio);
        for (i = 0; i < 2u; i++) {
            memory_t *m = &mem[o * 2u + i];
            const memory_t *s = &memio.m[i];
            int ok = n == (int)sizeof memio && memio.magic == MEM_MAGIC && s->n <= NNOTE && s->len <= 60000u && s->bpm >= 40u && s->bpm <= 240u && s->beat >= 1u && s->beat <= 8u && s->quant < 5u;
            for (k = 0; ok && k < s->n; k++)
                ok = s->s[k].t < s->len && s->s[k].note < 128u && s->s[k].note > 0u;
            if (ok)
                *m = *s;
            else {
                m->bpm = 112;
                seq_clear(m);
            }
        }
    }
}
static int mem_save(uint32_t o)
{
    memio.magic = MEM_MAGIC;
    memio.m[0] = mem[o * 2u];
    memio.m[1] = mem[o * 2u + 1u];
    return plat_store_save(OBJ_MEM_A + (int)o, &memio, sizeof memio);
}

static void settings_apply(void)
{
    uint32_t k;
    for (k = 0; k < NGLOBAL; k++)
        eng_g[k] = set.g[k];
    plat_usb_audio_full(set.g[G_USB]);
    touch_curve(set.g[G_CURVE]);
    if (!set.g[G_KBD])
        ui.tone = 0;
}

static void user_load(void)
{
    uint32_t b, i;
    for (b = 0; b < 2u; b++)
        if (plat_store_load(b ? OBJ_USER2 : OBJ_USER, &user[b], sizeof user[b]) != (int)sizeof user[b] || user[b].magic != USER_MAGIC) {
            user[b].magic = USER_MAGIC;
            for (i = 0; i < NBANK; i++)
                user[b].p[i].name[0] = 0;
        }
}
static void settings_load(void)
{
    uint32_t k;
    int bad = plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.prog[0] >= NPROG || set.prog[1] >= NPROG || set.mem >= NMEM || set.octave < -3 || set.octave > 3;
    for (k = 0; k < NGLOBAL && !bad; k++)
        bad = set.g[k] < GI[k].lo || set.g[k] > GI[k].hi;
    if (bad) {
        settings_t d = {.magic = SET_MAGIC, .prog = {0, 1}};
        for (k = 0; k < NGLOBAL; k++)
            d.g[k] = GI[k].def;
        set = d;
    }
    user_load();
}

static void save_all(void)               /* the memories and the settings (a tone goes through the save page) */
{
    uint32_t o;
    int bad = 0;
    for (o = 0; o < 4u; o++)
        if (dirty_mem >> o & 1u)
            bad |= mem_save(o) != 0;
    set.mem = mem_now;
    bad |= plat_store_save(OBJ_SETTINGS, &set, sizeof set) != 0;
    if (!bad)
        dirty_mem = dirty_set = 0;
    app_say(bad ? "SAVE FAILED" : "SAVED", "");
}

static void save_tone(void)
{
    uint32_t t = ui.tone, k;
    tonemem_t *p = user_at(ui.slot), old = *p;
    for (k = 0; k < NAMELEN; k++)
        p->name[k] = ui.name[k];
    for (k = NAMELEN; k > 0 && p->name[k - 1u] == ' '; k--)
        p->name[k - 1u] = 0;
    if (!p->name[0])
        p->name[0] = '-';
    for (k = 0; k < NPARAM; k++)
        p->p[k] = eng_p[t][k];
    ui.save = 0;
    touch_ui(ALL_UI);
    if (plat_store_save(ui.slot >= NBANK ? OBJ_USER2 : OBJ_USER, &user[ui.slot / NBANK], sizeof user[0]) != 0) {
        *p = old;
        app_say("SAVE FAILED", "");
        return;
    }
    for (k = 0; k < NAMELEN; k++)
        tone_name[t][k] = p->name[k];
    set.prog[t] = (uint8_t)(NFACTORY + ui.slot);
    dirty_tone[t] = 0;
    save_all();
}

void app_init(void)
{
    settings_load();
    eng_init();
    if (plat_cpu2_set(1) == 0)           /* else one core does it all */
        eng_two_cores(plat_cpu2_run, plat_cpu2_wait);
    mem_load();
    mem_now = mem_next = set.mem;
    if (!set.g[G_KBD])
        set.prog[0] = 0;                 /* one tone: it always starts on A1 */
    tone_load(1, set.prog[1]);
    tone_load(0, set.prog[0]);
    settings_apply();
}

/* ---------------------------------------------------------------- sound --- */
static int32_t usb_lr[2u * APP_BLOCK];
static volatile uint8_t spk_off;         /* the speaker rests: the phone or computer has the sound */
static float out_gain, spk_gain = 1.0f;

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float l[CB], r[CB];
    uint32_t pkt, i, k;
    int port;
    float gain = (float)master_q12 * (8300000.0f / 4096.0f), spk = eng_g[G_SPK] && plat_usb_audio_rec() ? 0.0f : 1.0f;
    while (plat_midi_in(&pkt, &port))
        seq_midi(pkt);
    spk_off = spk == 0.0f;
    for (k = 0; k < n; k += CB) {
        seq_run();
        eng_render(l, r);
        for (i = 0; i < CB; i++) {
            float a, b;
            out_gain += (gain - out_gain) * 0.004f;
            spk_gain += (spk - spk_gain) * 0.002f;
            a = l[i] * out_gain;
            b = r[i] * out_gain;
            if (k + i < APP_BLOCK) {
                usb_lr[2u * (k + i)] = (int32_t)a;
                usb_lr[2u * (k + i) + 1u] = (int32_t)b;
            }
            lr[2u * (k + i)] = (int32_t)(a * spk_gain);
            lr[2u * (k + i) + 1u] = (int32_t)(b * spk_gain);
        }
    }
}
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n) { (void)lr; (void)n; return usb_lr; }
void app_panic(void) { eng_panic(); }

/* ---------------------------------------------------------------- knobs --- */
static memory_t *cur(void) { return &mem[mem_now & 7u]; }
static uint32_t tone_of(uint32_t id) { return id >= P_DMIX ? 0u : ui.tone; }     /* delay and space: the upper's, for both */

static int32_t accel(int32_t d, int32_t span)    /* a fast turn covers a long range */
{
    int32_t a = d < 0 ? -d : d;
    return span > 40 && a >= 3 ? d * 3 : span > 40 && a == 2 ? d * 2 : d;
}
static int32_t one(int32_t d) { return d > 0 ? 1 : -1; }

static int asked_twice(uint32_t id)      /* the second turn, a moment after the first */
{
    uint32_t now = plat_ms();
    if (ui.sure == id && now - ui.sure_at > 350u && now - ui.sure_at < 3000u) {
        ui.sure = 0;
        return 1;
    }
    if (ui.sure != id || now - ui.sure_at >= 3000u) {
        ui.sure = (uint8_t)id;
        ui.sure_at = now;
        app_say(id == X_ERASE ? "ERASE?" : "INIT?", "TURN AGAIN");
    }
    return 0;
}

static void knob_turn(uint32_t k, int32_t d)
{
    uint32_t id = page()->k[k], f;
    if (id == NONE)
        return;
    ui.row = (uint8_t)k;
    ui.row_until = plat_ms() + 1500u;
    if (id < NPARAM) {
        const pinfo_t *q = &PI[id];
        int32_t span = q->hi - q->lo;
        eng_p[tone_of(id)][id] = (int8_t)clamp(eng_p[tone_of(id)][id] + (span < 8 ? one(d) : accel(d, span)), q->lo, q->hi);
        dirty_tone[tone_of(id)] = 1;
        touch_ui(7);
        return;
    }
    if (id < X_MEM) {
        uint32_t g = id - 100u;
        int32_t span = GI[g].hi - GI[g].lo, v = clamp(set.g[g] + (span < 8 ? one(d) : accel(d, span)), GI[g].lo, GI[g].hi);
        if (v != set.g[g]) {
            set.g[g] = (int8_t)v;
            dirty_set = 1;
            settings_apply();
            if (g == G_KBD || g == G_SPLITA || g == G_SPLITP || g == G_LOCT)
                seq_send(SQ_SHARE, 0, 0);
        }
        touch_ui(ALL_UI);
        return;
    }
    switch (id) {
    case X_MEM:
        mem_next = (uint8_t)clamp((int32_t)mem_next + one(d), 0, NMEM - 1);
        if (!seq_playing())
            mem_now = mem_next;
        dirty_set = 1;
        break;
    case X_TEMPO: cur()->bpm = (uint8_t)clamp(cur()->bpm + d, 40, 240); dirty_mem |= (uint8_t)(1u << (mem_now >> 1)); break;
    case X_QUANT: cur()->quant = (uint8_t)clamp(cur()->quant + one(d), 0, 4); dirty_mem |= (uint8_t)(1u << (mem_now >> 1)); break;
    case X_BEAT:
        if (cur()->len) app_say("BEAT", "ERASE THE MEMORY FIRST");
        else cur()->beat = (uint8_t)clamp(cur()->beat + one(d), 1, 8);
        break;
    case X_ERASE:
        if (asked_twice(X_ERASE)) {
            uint32_t i = mem_now;
            seq_send(SQ_STOP, 0, 0);
            f = plat_lock();
            seq_clear(&mem[i]);
            plat_unlock(f);
            dirty_mem |= (uint8_t)(1u << (i >> 1));
            app_say("MEMORY", "ERASED");
        }
        break;
    case X_INIT:
        if (asked_twice(X_INIT)) {
            f = plat_lock();
            for (k = 0; k < NPARAM; k++)
                eng_p[ui.tone][k] = PI[k].def;
            plat_unlock(f);
            for (k = 0; k <= NAMELEN; k++)
                tone_name[ui.tone][k] = "PLAIN SAW"[k < 9u ? k : 9u];
            dirty_tone[ui.tone] = 1;
            app_say("INIT", "A PLAIN SAWTOOTH");
        }
        break;
    default: break;
    }
    touch_ui(ALL_UI);
}

static void bars_text(char *d, uint32_t ticks)
{
    uint32_t bar = PPQ * (cur()->beat ? cur()->beat : 4u), n = (ticks + bar - 1u) / bar;
    str_num(d, (int32_t)n);
    str_cat(d, n == 1u ? " BAR" : " BARS");
}

/* name, value, and for the bar: pos 0..1000 along its range (-1 none), zero where its middle is (-1: it starts on the left) */
static void knob_text(uint32_t k, const char **name, char *val, int32_t *pos, int32_t *zero)
{
    static const char *const QN[5] = {"AS PLAYED", "1/32", "1/16 TRIPLET", "1/16", "1/8"};
    uint32_t id = page()->k[k];
    const memory_t *m = cur();
    const pinfo_t *q = 0;
    int32_t v = 0;
    val[0] = 0;
    *pos = *zero = -1;
    *name = "";
    if (id == NONE)
        return;
    if (id < NPARAM) {
        q = &PI[id];
        v = eng_p[tone_of(id)][id];
    } else if (id < X_MEM) {
        q = &GI[id - 100u];
        v = set.g[id - 100u];
    }
    if (q) {
        *name = q->name;
        value_text(q->fmt, v, val);
        *pos = (v - q->lo) * 1000 / (q->hi - q->lo);
        if (q->lo < 0)
            *zero = -q->lo * 1000 / (q->hi - q->lo);
        return;
    }
    switch (id) {
    case X_MEM:
        *name = "MEMORY";
        str_num(val, mem_next + 1);
        str_cat(val, mem_next != mem_now ? "  AT THE END" : m->len ? "  -  " : "  EMPTY");
        if (mem_next == mem_now && m->len)
            bars_text(val, m->len);
        *pos = mem_next * 1000 / 7;
        break;
    case X_TEMPO: *name = "TEMPO"; str_num(val, seq_external() ? (int32_t)(seq_bpm() + 0.5f) : m->bpm); if (seq_external()) str_cat(val, " MIDI CLOCK"); *pos = (m->bpm - 40) * 5; break;
    case X_QUANT: *name = "STRAIGHTEN"; str_cat(val, QN[m->quant % 5u]); *pos = m->quant * 250; break;
    case X_BEAT: *name = "BEATS A BAR"; str_num(val, m->beat); *pos = (m->beat - 1) * 1000 / 7; break;
    case X_ERASE: *name = "ERASE MEMORY"; str_cat(val, m->n ? "TURN >" : "EMPTY"); break;
    case X_INIT: *name = "INIT THE TONE"; str_cat(val, "TURN >"); break;
    default: break;
    }
}

/* ---------------------------------------------------------------- input --- */
static void go_page(uint32_t p)
{
    ui.page = (uint8_t)p;
    ui.row = NONE;
    ui.sure = 0;
    touch_ui(ALL_UI);
}
static void go_section(uint32_t s)
{
    uint32_t i, at = ui.page;
    if (PAGE[at].sect == s && at + 1u < NPAGE && PAGE[at + 1u].sect == s) {      /* again: its next page */
        go_page(at + 1u);
        return;
    }
    for (i = 0; i < NPAGE; i++)
        if (PAGE[i].sect == s) {
            go_page(i);
            return;
        }
}

static void save_page(int on)
{
    uint32_t i, at = set.prog[ui.tone];
    ui.save = (uint8_t)on;
    if (on) {
        ui.slot = 0;
        if (at >= NFACTORY)
            ui.slot = (uint8_t)(at - NFACTORY);
        else
            for (i = 0; i < NUSER; i++)
                if (!user_at(i)->name[0]) {
                    ui.slot = (uint8_t)i;
                    break;
                }
        for (i = 0; i < NAMELEN && tone_name[ui.tone][i]; i++)
            ui.name[i] = tone_name[ui.tone][i];
        for (; i < NAMELEN; i++)
            ui.name[i] = ' ';
        ui.cursor = 0;
    }
    touch_ui(ALL_UI);
}

static void keys_release(void)           /* every note the keys hold */
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++)
        if (ui.sent[k]) {
            seq_send(SQ_OFF, ui.sent[k], 0);
            plat_midi_out(0x08u | 0x80u << 8 | (uint32_t)ui.sent[k] << 16);
            ui.sent[k] = 0;
        }
}

static void press(uint32_t b, uint32_t held)
{
    uint32_t s;
    char t[8];
    if (ui.save) {
        if (b == B_SAVE)
            save_tone();
        else
            save_page(0);
        return;
    }
    switch (b) {
    case B_OCTDN: case B_OCTUP:
        if (held >> B_OCTDN & held >> B_OCTUP & 1u) {     /* both: silence, and the first one's step taken back */
            set.octave = ui.was_oct;
            seq_send(SQ_PANIC, 0, 0);
            touch_ui(ALL_UI);
            app_say("ALL NOTES OFF", "");
            return;
        }
        ui.was_oct = set.octave;
        keys_release();
        set.octave = (int8_t)clamp(set.octave + (b == B_OCTUP ? 1 : -1), -3, 3);
        dirty_set = 1;
        t[0] = 0;
        str_sgn(t, set.octave);
        app_say("OCTAVE", t);
        touch_ui(3);
        return;
    case B_PLAY:
        if (!seq_playing() && !seq_recording() && !cur()->len) {
            app_say("MEMORY IS EMPTY", "REC FIRST");
            return;
        }
        seq_send(seq_playing() || seq_recording() ? SQ_STOP : SQ_PLAY, 0, 0);
        touch_ui(ALL_UI);
        return;
    case B_REC:
        if (!seq_recording())
            app_say(cur()->len ? "REC OVER MEMORY" : set.g[G_CLICK] ? "COUNTING IN" : "RECORDING", cur()->len ? "" : set.g[G_CLICK] ? "" : "FROM YOUR FIRST KEY");
        if (!seq_recording() && cur()->len && !seq_playing())
            seq_send(SQ_PLAY, 0, 0);     /* over what is there: it plays while you add */
        seq_send(SQ_REC, 0, 0);
        touch_ui(ALL_UI);
        return;
    case B_SAVE:
        if (page()->sect == S_SEQ || page()->sect == S_GLO)
            save_all();
        else
            save_page(1);
        return;
    case B_SEL:
        if (set.g[G_KBD]) {              /* split or dual: whose tone the knobs turn */
            ui.tone ^= 1u;
            app_say(ui.tone ? "KNOBS: LOWER" : "KNOBS: UPPER", tone_name[ui.tone]);
            touch_ui(ALL_UI);
        } else
            go_section(S_VOICE);
        return;
    default: break;
    }
    for (s = 0; s < NSECT; s++)
        if (SECT_BTN[s] == b)
            go_section(s);
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, lit = 0, b;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t vel = touch_vel(k);
            int32_t note = 53 + (int32_t)k + 12 * set.octave;
            if (note < 12 || note > 120)
                continue;
            ui.sent[k] = (uint8_t)note;
            ui.prs[k] = 0;
            seq_send(SQ_ON, (uint32_t)note, vel);
            plat_midi_out(0x09u | 0x90u << 8 | (uint32_t)note << 16 | vel << 24);
            ui.keys |= bit;
        } else if (!(keys & bit) && (ui.keys & bit)) {
            ui.keys &= ~bit;
            if (ui.sent[k]) {
                seq_send(SQ_OFF, ui.sent[k], 0);
                plat_midi_out(0x08u | 0x80u << 8 | (uint32_t)ui.sent[k] << 16);
                ui.sent[k] = 0;
            }
        } else if ((keys & bit) && ui.sent[k] && touch_pressure(k) != ui.prs[k]) {
            ui.prs[k] = touch_pressure(k);
            seq_send(SQ_PRESS, ui.sent[k], ui.prs[k]);
        }
    }
    for (b = 0; b < NB; b++)
        if ((btn >> b & 1u) && !(ui.btn >> b & 1u))
            press(b, btn);
    ui.btn = btn;
    for (k = 0; k < 4u; k++)
        if ((e = plat_enc(EN_K1 + (int)k)) != 0) {
            if (!ui.save)
                knob_turn(k, e);
            else {
                if (k == 0)
                    ui.slot = (uint8_t)clamp(ui.slot + e, 0, NUSER - 1);
                else if (k == 1)
                    ui.cursor = (uint8_t)clamp(ui.cursor + e, 0, NAMELEN - 1);
                else if (k == 2) {
                    static const char SET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.";
                    int32_t at = 0, n = (int32_t)sizeof SET - 1;
                    while (SET[at] && SET[at] != ui.name[ui.cursor])
                        at++;
                    ui.name[ui.cursor] = SET[((at % n) + e % n + n) % n];
                }
                touch_ui(ALL_UI);
            }
        }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ui.save) {
            ui.slot = (uint8_t)clamp(ui.slot + e, 0, NUSER - 1);
            touch_ui(ALL_UI);
        } else {
            uint32_t n = (uint32_t)clamp((int32_t)set.prog[ui.tone] + e, 0, NPROG - 1);
            if (n != set.prog[ui.tone])
                tone_load(ui.tone, n);
        }
    }
    if ((e = plat_enc(EN_ALGO)) != 0 && !ui.save) {      /* the banks */
        int32_t n = clamp((int32_t)set.prog[ui.tone] / 8 + one(e), 0, NPROG / 8 - 1) * 8 + set.prog[ui.tone] % 8;
        if (n != set.prog[ui.tone])
            tone_load(ui.tone, (uint32_t)n);
    }
    if ((e = plat_enc(EN_SELECT)) != 0 && !ui.save)
        go_page((uint32_t)clamp(ui.page + e, 0, NPAGE - 1));
    if (seq_taken()) {
        dirty_mem |= (uint8_t)(1u << (mem_now >> 1));
        touch_ui(2);
    }
    if (seq_full())
        app_say("MEMORY IS FULL", "");
    /* the lights */
    for (k = 0; k < NSECT; k++)
        if (page()->sect == k && SECT_BTN[k] != NONE)
            lit |= 1u << SECT_BTN[k];
    if (page()->sect == S_VOICE || ui.tone)
        lit |= 1u << B_SEL;
    if (set.g[G_ARPM])
        lit |= 1u << B_ARP;
    if (seq_recording())
        lit |= 1u << B_REC;
    if (dirty_tone[ui.tone] | dirty_mem | ui.save)
        lit |= 1u << B_SAVE;
    if (seq_playing())
        lit |= seq_recording() ? 1u << B_PLAY : LED_PLAY_GREEN;
    plat_lights(lit, keys, ~lit & ((1u << NB) - 1u), 0, 1);
}
void app_input_only(void) { input(); }

/* --------------------------------------------------------------- screen --- */
#define BG RGB(0, 0, 0)
#define DIM RGB(36, 34, 38)
#define LINE RGB(62, 58, 64)
#define MID RGB(134, 128, 134)
#define WHITE RGB(255, 255, 255)
#define RED RGB(232, 48, 38)
#define ROSE RGB(255, 132, 112)
#define AMBER RGB(255, 178, 58)
#define DEEP RGB(84, 18, 16)
static uint16_t ink(void) { return ui.tone ? AMBER : ROSE; }        /* the upper tone is red, the lower amber */
static uint16_t hot(void) { return ui.tone ? AMBER : RED; }

static void text_mid(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x + (w - text_w(f, s)) / 2, y, f, s, c); }
static void text_right(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s), y, f, s, c); }

/* a seven-segment digit, as the original's window shows it, w wide and h high; letters A..P are drawn with a dot */
static void seg7(int32_t x, int32_t y, int32_t w, int32_t h, int32_t th, char ch, uint16_t on, uint16_t off)
{
    static const uint8_t L[16] = {0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71, 0x3D, 0x76, 0x06, 0x1E, 0x75, 0x38, 0x37, 0x54, 0x3F, 0x73};
    static const uint8_t D[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    uint32_t s = ch >= 'A' && ch <= 'P' ? L[ch - 'A'] : ch >= '0' && ch <= '9' ? D[ch - '0'] : 0u, i;
    int32_t m = y + (h - th) / 2;
    for (i = 0; i < 7u; i++) {
        uint16_t c = s >> i & 1u ? on : off;
        int32_t j;
        for (j = 0; j < th; j++) {           /* each piece a bar with its ends cut */
            int32_t cut = j < th / 2 ? th / 2 - j : j - (th - 1) / 2;
            switch (i) {
            case 0: cv_rect(x + 2 + cut + 1, y + j, w - 6 - 2 * cut, 1, c); break;
            case 3: cv_rect(x + 2 + cut + 1, y + h - th + j, w - 6 - 2 * cut, 1, c); break;
            case 6: cv_rect(x + 2 + cut + 1, m + j, w - 6 - 2 * cut, 1, c); break;
            case 1: cv_rect(x + w - th + j, y + 2 + cut + 1, 1, m - y - 3 - 2 * cut + th / 2, c); break;
            case 2: cv_rect(x + w - th + j, m + th / 2 + 2 + cut, 1, y + h - m - th / 2 - 4 - 2 * cut, c); break;
            case 4: cv_rect(x + j, m + th / 2 + 2 + cut, 1, y + h - m - th / 2 - 4 - 2 * cut, c); break;
            default: cv_rect(x + j, y + 2 + cut + 1, 1, m - y - 3 - 2 * cut + th / 2, c); break;
            }
        }
    }
}

static void draw_header(void)
{
    char t[24];
    int32_t x;
    cv_begin(240, 28, BG);
    cv_rect(0, 27, 240, 1, DIM);
    if (plat_ms() < ui.msg_until) {
        x = cv_text(8, 6, &FONT_B, ui.msg[0], WHITE);
        cv_text(x + 8, x + 10 + text_w(&FONT_B, ui.msg[1]) > 236 ? 7 : 6, x + 10 + text_w(&FONT_B, ui.msg[1]) > 236 ? &FONT_XS : &FONT_B, ui.msg[1], ink());
    } else {
        prog_tag(set.prog[ui.tone], t);
        x = cv_text(8, 6, &FONT_B, t, hot());
        x = cv_text(x + 7, 6, &FONT_B, tone_name[ui.tone], WHITE);
        if (dirty_tone[ui.tone])
            cv_text(x + 3, 6, &FONT_B, "*", ink());
        x = 232;
        if (seq_recording()) {
            const char *w = seq_recording() == 1 ? "PLAY A KEY" : seq_recording() == 2 ? "COUNT" : "REC";
            cv_text(x - text_w(&FONT_XS, w), 7, &FONT_XS, w, RED);
            x -= text_w(&FONT_XS, w) + 14;
            cv_rect(x, 10, 8, 8, RED);
            x -= 8;
        } else if (seq_playing()) {
            int32_t i;
            for (i = 0; i < 5; i++)
                cv_line(x - 8 + i * 2, 9 + i, x - 8 + i * 2, 19 - i, ink());
            x -= 16;
        }
        if (seq_external()) {
            text_right(x, 7, &FONT_XS, "EXT", AMBER);
            x -= text_w(&FONT_XS, "EXT") + 7;
        }
        if (spk_off) {
            text_right(x, 7, &FONT_XS, "USB", MID);
            x -= text_w(&FONT_XS, "USB") + 7;
        }
        if (set.g[G_KBD] && !seq_recording())
            text_right(x, 7, &FONT_XS, ui.tone ? "LOWER" : "UPPER", ink());
    }
    cv_blit(0, 0);
}

/* ------------------------------------------------------------- pictures --- */
#define PIC_Y 28                         /* on the screen */
#define PIC_H 88
#define P0 22                            /* within the picture: under its title */
#define P1 84

static void thick(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    cv_line(x0, y0, x1, y1, c);
    cv_line(x0, y0 + 1, x1, y1 + 1, c);
}

/* what comes out, standing still on its way up through zero */
static int8_t scope[256];                 /* one moment of it for both halves of the picture */
static void draw_scope(int32_t x0, int32_t w)
{
    uint32_t at = 0, i, from = 0;
    int32_t py = 0, x, mid = (P0 + P1) / 2, pk = 8, n = w / 2;
    for (i = 0; i < 256u; i++) {
        int32_t v = scope[i];
        v = v < 0 ? -v : v;
        pk = v > pk ? v : pk;
    }
    for (i = 1; i < 256u - (uint32_t)n; i++)
        if (scope[(at + i - 1u) & 255u] < 0 && scope[(at + i) & 255u] >= 0) {
            from = i;
            break;
        }
    cv_rect(x0, mid, w, 1, DIM);
    for (x = 0; x < n; x++) {
        int32_t v = scope[(at + from + (uint32_t)x) & 255u], y = mid - v * 29 / (pk < 24 ? 24 : pk);
        if (x)
            thick(x0 + 2 * x - 2, py, x0 + 2 * x, y, ink());
        py = y;
    }
}

static void draw_play(void)
{
    char t[4];
    uint16_t on = ui.tone ? AMBER : RED, off = RGB(28, 9, 8);
    prog_tag(set.prog[ui.tone], t);
    seg7(10, P0 + 2, 34, 58, 7, t[0], on, off);
    seg7(52, P0 + 2, 34, 58, 7, t[1], on, off);
    draw_scope(102, 130);
}

/* three turns of the first oscillator with everything the tone mixes, before the filter */
static void draw_osc(void)
{
    const volatile int8_t *p = eng_p[ui.tone];
    float ratio = fm_exp2f(((float)p[P_COARSE] * 0.5f + (float)p[P_FINE] * 0.03f) * (1.0f / 12.0f)), duty = eng_duty(p[P_PULSE], p[P_PW], 0.6f);
    float As = p[P_SAW], Ap = p[P_PULSE] ? 0.885f : 0.0f, Ab = p[P_SUB] ? 0.612f : 0.0f, A2 = p[P_DCO2] ? 0.612f : 0.0f, Ax = p[P_BRASS] ? 0.735f : 0.0f, An = (float)p[P_NOISE] * 0.004f, sum = As + Ap + Ab + A2 + Ax;
    int32_t x, py = 0;
    static uint32_t rnd = 1;
    cv_rect(8, P1, 224, 1, DIM);
    if (sum == 0.0f && An == 0.0f) {
        text_mid(0, 44, 240, &FONT_XS, "NOTHING SOUNDS", MID);
        return;
    }
    sum = sum < 0.4f ? 0.4f : sum;
    for (x = 0; x < 224; x += 1) {
        float ph = (float)x * (4.0f / 224.0f), f = ph - fm_floorf(ph), g = ph * ratio, v;
        int32_t y;
        g -= fm_floorf(g);
        v = As * f + (f < duty ? Ap : 0.0f) + ((int32_t)ph & 1 ? Ab : 0.0f) + (g < 0.5f ? A2 + Ax * f : 0.0f);
        rnd = rnd * 1103515245u + 12345u;
        v += An * (float)(rnd >> 16 & 255u) * (1.0f / 255.0f);
        y = P1 - 3 - (int32_t)(v / (sum + An) * 56.0f);
        if (x)
            thick(8 + x - 1, py, 8 + x, y, ink());
        py = y;
    }
}

static void draw_filter(void)
{
    const volatile int8_t *p = eng_p[ui.tone];
    float env = eng_newest(ui.tone, 0), fc = (float)p[P_CUT] * 0.0988f, k = (float)p[P_RES] * (1.0f / 22.0f), hp = eng_hpf_hz(p[P_HPF]);
    char t[24];
    int32_t x, pass, py = 0;
    for (x = 1; x < 9; x++)
        cv_rect(8 + x * 224 / 9, P0, 1, P1 - P0, RGB(20, 19, 22));
    cv_rect(8, P1, 224, 1, DIM);
    for (pass = env > 0.01f && p[P_EGA] ? 0 : 1; pass < 2; pass++)       /* where the envelope has it now, behind */
        for (x = 0; x < 224; x += 2) {
            float o = (float)x * (9.2f / 224.0f), w = fm_exp2f(o - fc - (pass ? 0.0f : env * (float)p[P_EGA] * 0.0601f)), w2 = w * w, re, im, m, h;
            int32_t y;
            re = 1.0f - 6.0f * w2 + w2 * w2 + k;     /* (1 + jw)^4 + k */
            im = 4.0f * w - 4.0f * w2 * w;
            h = 31.0f * fm_exp2f(o) / hp;
            m = (h * h / (1.0f + h * h)) / (re * re + im * im + 1e-9f);
            y = 48 - (int32_t)(fm_log2f(m + 1e-12f) * 0.5f * 6.02f * 1.0f);
            y = clamp(y, P0, P1 - 1);
            if (x) {
                if (pass)
                    thick(8 + x - 2, py, 8 + x, y, ink());
                else
                    cv_line(8 + x - 2, py, 8 + x, y, LINE);
            }
            py = y;
        }
    t[0] = 0;
    hz_text(t, eng_cut_hz(p[P_CUT]));
    text_right(232, 5, &FONT_XS, t, ink());
}

/* the envelope's capacitor: its curves, the times they take, and where the newest voice is */
static void draw_env(uint32_t a, int amp)
{
    const volatile int8_t *p = eng_p[ui.tone];
    static const char *const NM[4] = {"A ", "D ", "", "R "};
    int32_t i, x = 12, h = 50, y0 = 74, py = y0, seg, w[4], e;
    float v = 0.0f, s = (float)p[a + 2u] * (1.0f / 99.0f);
    char t[16];
    w[0] = 4 + p[a] * 44 / 99;
    w[1] = 10 + p[a + 1u] * 56 / 99;
    w[2] = 36;
    w[3] = 8 + p[a + 3u] * 48 / 99;
    cv_rect(8, y0 + 1, 224, 1, DIM);
    for (seg = 0; seg < 4; seg++) {
        float v0 = v;
        for (i = 1; i <= w[seg]; i += 1) {
            float f = (float)i / (float)w[seg];
            int32_t y;
            v = seg == 0 ? 1.378f * (1.0f - fm_expf(-1.29f * f)) : seg == 1 ? s + (v0 - s) * fm_expf(-4.0f * f) : seg == 2 ? s : v0 * fm_expf(-4.0f * f);
            v = v > 1.0f ? 1.0f : v;
            y = y0 - (int32_t)(v * (float)h);
            thick(x, py, x + 1, y, ink());
            x++;
            py = y;
        }
    }
    e = (int32_t)(eng_newest(ui.tone, amp) * (float)h);
    if (e > 0)
        cv_rect(224, y0 - e, 8, e, hot());
    cv_rect(224, y0 - h - 1, 8, 1, LINE);
    x = 232;
    for (i = 3; i >= 0; i--) {
        if (i == 2)
            continue;
        t[0] = 0;
        str_cat(t, NM[i]);
        time_text(t, eng_eg_tau(p[a + (uint32_t)i]) * (i ? 2.3f : 1.29f));       /* the attack to its top, the falls to a tenth */
        text_right(x, 5, &FONT_XS, t, MID);
        x -= text_w(&FONT_XS, t) + 9;
    }
}

static void draw_lfo(void)
{
    const volatile int8_t *p = eng_p[ui.tone];
    int32_t x, py = 53, y, from = p[P_DELAY] * 60 / 99;
    char t[24];
    t[0] = 0;
    hz_text(t, eng_lfo_hz(p[P_SPEED]));
    text_right(232, 5, &FONT_XS, t, ink());
    if (p[P_DELAY]) {
        x = 226 - text_w(&FONT_XS, t);
        t[0] = 0;
        str_cat(t, "AFTER ");
        time_text(t, eng_lfo_delay(p[P_DELAY]));
        text_right(x, 5, &FONT_XS, t, MID);
    }
    cv_rect(8, 53, 224, 1, DIM);
    for (x = 0; x < 224; x += 1) {
        float ph = (float)((x - from + 224) % 75) * (1.0f / 75.0f), v = 0.0f;
        if (x >= from)
            v = p[P_WAVE] == 0 ? (ph < 0.5f ? 1.0f : 0.0f) : p[P_WAVE] == 1 ? 2.0f * ph - 1.0f : ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
        if (p[P_REV] && x >= from)
            v = p[P_WAVE] == 0 ? 1.0f - v : -v;
        y = 53 - (int32_t)(v * 26.0f);
        if (x)
            thick(8 + x - 1, py, 8 + x, y, ink());
        py = y;
    }
}

/* five octaves of keys, C2 .. C7: whose they are, and which are down */
static void draw_keys(void)
{
    static const uint8_t WH[7] = {0, 2, 4, 5, 7, 9, 11}, BL[7] = {1, 3, 255, 6, 8, 10, 255};
    int32_t i, base = 36, chord = page()->view == V_CHORD;
    uint32_t down[4] = {0, 0, 0, 0}, k;
    char t[24];
    for (k = 0; k < NKEYS; k++)
        if (ui.sent[k])
            down[ui.sent[k] >> 5] |= 1u << (ui.sent[k] & 31u);
    if (chord) {                         /* the chord a C plays */
        down[0] = down[2] = down[3] = 0;
        down[1] = 1u << 28;
        for (k = P_CH2; k <= P_CH4; k++)
            if (eng_p[ui.tone][k])
                down[(60 + eng_p[ui.tone][k]) >> 5] |= 1u << ((60 + eng_p[ui.tone][k]) & 31);
    }
#define DOWN(n) (down[(n) >> 5] >> ((n) & 31) & 1u)
#define MINE(n) (chord ? hot() : set.g[G_KBD] == 1 && (n) < set.g[G_SPLITP] ? AMBER : RED)
    for (i = 0; i < 36; i++) {
        int32_t n = base + i / 7 * 12 + WH[i % 7], x = 12 + i * 6;
        cv_rect(x, 32, 5, 40, DOWN(n) ? MINE(n) : RGB(206, 200, 196));
        cv_rect(x, 73, 5, 3, chord ? DIM : MINE(n));
        if (set.g[G_KBD] == 2 && !chord)
            cv_rect(x, 77, 5, 3, AMBER);
    }
    for (i = 0; i < 35; i++)
        if (BL[i % 7] != 255) {
            int32_t n = base + i / 7 * 12 + BL[i % 7], x = 12 + i * 6 + 4;
            cv_rect(x, 32, 4, 25, DOWN(n) ? MINE(n) : RGB(24, 22, 26));
        }
    t[0] = 0;
    if (chord) {
        str_cat(t, "WHAT A C PLAYS");
    } else {
        str_cat(t, "OCTAVE ");
        str_sgn(t, set.octave);
    }
    text_right(232, 5, &FONT_XS, t, MID);
}

static void draw_seq(void)               /* the memory as a roll */
{
    const memory_t *m = cur();
    uint32_t i, bar = PPQ * (m->beat ? m->beat : 4u), pos = (uint32_t)seq_pos(), len = m->len ? m->len : pos > 2u * bar ? pos : 2u * bar, step;
    int32_t lo = 127, hi = 0, x;
    char t[28];
    for (i = 0; i < m->n; i++) {
        lo = m->s[i].note < lo ? m->s[i].note : lo;
        hi = m->s[i].note > hi ? m->s[i].note : hi;
    }
    if (hi < lo)
        lo = 48, hi = 72;
    if (hi - lo < 14) {
        x = (14 - hi + lo) / 2;
        lo -= x;
        hi += 14 - (hi - lo) > 0 ? 14 - (hi - lo) : 0;
    }
    cv_rect(8, P0, 224, P1 - P0, RGB(16, 14, 17));
    step = len / bar > 16u ? 4u * bar : bar;
    for (i = 0; i < len; i += step)
        cv_rect(8 + (int32_t)(i * 224u / len), P0, 1, P1 - P0, DIM);
    for (i = 0; i < m->n; i++) {
        const snote_t *s = &m->s[i];
        int32_t w = (int32_t)((s->len ? s->len : 12u) * 224u / len), y = P1 - 5 - (s->note - lo) * (P1 - P0 - 8) / (hi - lo);
        uint32_t at = s->t, qt = SEQ_QUANT[m->quant % 5u];
        if (qt && m->len) {
            at = (at + qt / 2u) / qt * qt;
            at = at >= m->len ? at - m->len : at;
        }
        x = 8 + (int32_t)(at * 224u / len);
        w = w < 2 ? 2 : x + w > 232 ? 232 - x : w;
        cv_rect(x, y, w, 3, set.g[G_KBD] == 1 && s->note < set.g[G_SPLITP] ? AMBER : ROSE);
    }
    if (seq_playing())
        cv_rect(8 + (int32_t)((pos % len) * 224u / len), P0, 2, P1 - P0, WHITE);
    t[0] = 0;
    str_cat(t, "MEMORY ");
    str_num(t, mem_now + 1);
    if (m->n) {
        str_cat(t, "  ");
        str_num(t, m->n);
        str_cat(t, m->n == 1u ? " NOTE" : " NOTES");
    }
    text_right(232, 5, &FONT_XS, t, seq_recording() ? RED : ink());
    if (!m->n)
        text_mid(0, 46, 240, &FONT_XS, seq_recording() ? "PLAY: IT STARTS WITH YOU" : "REC, THEN PLAY", MID);
}

static uint32_t drops0;                  /* missed while the FM-1 was starting, before anything could sound */
static void draw_text_page(void)
{
    char t[40];
    if (page()->view == V_ABOUT) {
        cv_text(10, 26, &FONT_M, "DCO-8", WHITE);
        cv_text(10, 52, &FONT_XS, "VERSION " APP_VERSION, MID);
        t[0] = 0;
        str_cat(t, "SOUND LOAD ");
        str_num(t, (int32_t)plat_cpu_pct());
        str_cat(t, "%  DROPS ");
        str_num(t, (int32_t)(plat_xruns() - drops0));
        str_cat(t, plat_cpu2_on() ? "   2 CORES" : "   1 CORE");
        cv_text(10, 67, &FONT_XS, t, MID);
        return;
    }
    cv_text(10, 30, &FONT_XS, "USB NOW", MID);
    cv_text(90, 30, &FONT_XS, plat_usb_audio_rec() ? "TAKING SOUND" : "NOT LISTENING", plat_usb_audio_rec() ? ink() : WHITE);
    cv_text(10, 50, &FONT_XS, "CLOCK NOW", MID);
    t[0] = 0;
    str_cat(t, seq_external() ? "MIDI, " : "OWN, ");
    str_num(t, (int32_t)(seq_bpm() + 0.5f));
    cv_text(90, 50, &FONT_XS, t, WHITE);
}

static void draw_picture(void)
{
    int32_t half, k, at0 = eng_scope_at;
    for (k = 0; k < 256; k++)
        scope[k] = eng_scope[(at0 + k) & 255];
    for (half = 0; half < 2; half++) {
        const page_t *p = page();
        uint32_t i, n = 0, at = 0;
        cv_begin(240, PIC_H / 2, BG);
        cv_oy = -half * (PIC_H / 2);
        if (ui.save) {
            cv_text(10, 6, &FONT_B, "SAVE TONE AS", ink());
            for (i = 0; i < NAMELEN; i++) {
                char c[2] = {ui.name[i], 0};
                int32_t x = 12 + (int32_t)i * 18;
                cv_rect(x, 34, 16, 28, i == ui.cursor ? DEEP : DIM);
                if (i == ui.cursor)
                    cv_rect(x, 62, 16, 2, RED);
                text_mid(x, 40, 16, &FONT_B, c, WHITE);
            }
        } else {
            for (i = 0; i < NPAGE; i++)
                if (PAGE[i].sect == p->sect) {
                    if (i == ui.page)
                        at = n;
                    n++;
                }
            cv_text(10, 5, &FONT_XS, p->title, hot());
            if (n > 1u)
                for (i = 0; i < n; i++)
                    cv_rect(16 + text_w(&FONT_XS, p->title) + (int32_t)i * 8, 11, 5, 3, i == at ? WHITE : LINE);
            switch (p->view) {
            case V_PLAY: draw_play(); break;
            case V_OSC: draw_osc(); break;
            case V_FILTER: draw_filter(); break;
            case V_EGF: draw_env(P_FA, 0); break;
            case V_EGA: draw_env(P_AA, 1); break;
            case V_LFO: draw_lfo(); break;
            case V_SCOPE: draw_scope(8, 224); break;
            case V_KEYS: case V_CHORD: draw_keys(); break;
            case V_SEQ: draw_seq(); break;
            default: draw_text_page(); break;
            }
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(PIC_Y + half * (PIC_H / 2)));
        input();
    }
}

#define ROW_Y (PIC_Y + PIC_H)            /* 116 */
#define ROW_H 27
static void draw_rows(void)
{
    int32_t k, pos, zero;
    char v[32];
    const char *name;
    for (k = 0; k < 4; k++) {
        int fresh = ui.row == k;
        cv_begin(240, ROW_H, BG);
        if (ui.save) {
            static const char *const N[4] = {"SLOT", "MOVE", "LETTER", "SAVE: KEEP IT    ANY OTHER: BACK"};
            name = N[k];
            v[0] = 0;
            pos = zero = -1;
            if (k == 0) { prog_tag(NFACTORY + ui.slot, v); str_cat(v, "  "); if (user_at(ui.slot)->name[0]) { uint32_t i, n = 4; for (i = 0; i < NAMELEN && user_at(ui.slot)->name[i]; i++) v[n++] = user_at(ui.slot)->name[i]; v[n] = 0; } else str_cat(v, "EMPTY"); }
            if (k == 1) str_num(v, ui.cursor + 1);
            if (k == 2) { v[0] = ui.name[ui.cursor] == ' ' ? '_' : ui.name[ui.cursor]; v[1] = 0; }
        } else
            knob_text((uint32_t)k, &name, v, &pos, &zero);
        cv_text(10, 4, &FONT_XS, name, fresh ? WHITE : MID);
        text_right(230, 2, &FONT_B, v, fresh ? WHITE : ink());
        if (pos >= 0) {
            int32_t a = zero >= 0 ? 10 + 220 * zero / 1000 : 10, b = 10 + 220 * pos / 1000;
            cv_rect(10, 21, 220, 2, DIM);
            if (a > b) { int32_t s = a; a = b; b = s; }
            cv_rect(a, 21, b - a, 2, hot());
            if (zero >= 0)
                cv_rect(10 + 220 * zero / 1000, 19, 1, 6, LINE);
        }
        cv_blit(0, (uint32_t)(ROW_Y + k * ROW_H));
        input();
    }
}

static void draw_voices(void)            /* the eight, as loud as they are */
{
    uint32_t i;
    cv_begin(240, 16, BG);
    for (i = 0; i < 8u; i++) {
        int32_t x = 10 + (int32_t)i * 28, w = (int32_t)(eng_env(i) * 24.0f + 0.5f);
        cv_rect(x, 6, 24, 5, DIM);
        if (w)
            cv_rect(x, 6, w, 5, eng_voice_tone(i) ? AMBER : RED);
    }
    cv_blit(0, 224);
}

/* the start: eight ramps, each at its own pitch, come into tune with one another */
#define INTRO_MS 2000
static uint32_t intro_t0;
static uint8_t intro_on;
static uint16_t glow(int32_t r, int32_t gg, int32_t b, int32_t f)     /* black .. the colour, f of 256 */
{
    f = f < 0 ? 0 : f > 256 ? 256 : f;
    return RGB((uint32_t)(r * f >> 8), (uint32_t)(gg * f >> 8), (uint32_t)(b * f >> 8));
}
static void draw_intro(int32_t ms)
{
    static const int8_t OFF[8] = {-31, 22, -12, 38, -44, 15, 29, -20};
    static const uint8_t PH[8] = {20, 200, 90, 150, 60, 230, 120, 10};
    int32_t band, i, x, away = ms >= 1500 ? 0 : (1500 - ms) * (1500 - ms) / 2250;      /* 1000 .. 0 */
    for (band = 0; band < 5; band++) {
        cv_begin(240, 48, BG);
        cv_oy = -band * 48;
        for (i = 0; i < 8; i++) {
            int32_t y0 = 104 + i * 14, py = 0;
            float w = (float)away * 0.001f, turns = 4.0f + 0.06f * (float)OFF[i] * w, ph = (float)PH[i] * (1.0f / 256.0f) * w * 3.0f;
            uint16_t c = away ? glow(232, 48 + i * 8, 38, 90 + (ms - i * 40) / 5) : glow(255, 132, 112, 256);
            if (y0 < band * 48 || y0 - 11 > band * 48 + 48)
                continue;
            for (x = 0; x < 224; x += 2) {
                float p = (float)x * (1.0f / 224.0f) * turns + ph;
                int32_t y = y0 - (int32_t)((p - fm_floorf(p)) * 11.0f);
                if (x)
                    cv_line(8 + x - 2, py, 8 + x, y, c);
                py = y;
            }
        }
        text_mid(0, 30, 240, &FONT_L, "DCO-8", glow(255, 255, 255, (ms - 60) * 256 / 400));
        text_mid(0, 66, 240, &FONT_XS, "EIGHT VOICES, ONE CRYSTAL", glow(150, 142, 148, (ms - 500) * 256 / 500));
        cv_oy = 0;
        cv_blit(0, (uint32_t)band * 48u);
        if (intro_on)                    /* (the boot screen comes before there is a panel to read) */
            input();
    }
}
void app_splash(void)                    /* at power-on, before the sound is up */
{
    lcd_fill(0, 0, 240, 240, BG);
    draw_intro(0);
}

static void speak(void)                  /* a screen reader that starts listening, or asks: the whole screen */
{
    char t[200], v[32];
    const char *name;
    int32_t pos, zero, k;
    if (ann_on() && ann_where()) {
        t[0] = 0;
        str_cat(t, tone_name[ui.tone]);
        str_cat(t, ". ");
        str_cat(t, page()->title);
        for (k = 0; k < 4; k++) {
            knob_text((uint32_t)k, &name, v, &pos, &zero);
            if (name[0]) {
                str_cat(t, ". ");
                str_cat(t, name);
                str_cat(t, " ");
                str_cat(t, v);
            }
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

void app_ui_init(void)
{
    touch_on(1);
    intro_on = 1;
    intro_t0 = plat_ms();
    drops0 = plat_xruns();
    ui.redraw = 0;
}

void app_frame(void)
{
    static uint32_t last_pic, seen, last_env;
    uint32_t now = plat_ms(), s;
    input();
    speak();
    if (intro_on) {
        int32_t ms = (int32_t)(now - intro_t0);
        if (ms < INTRO_MS && !ui.redraw && !ui.keys && !ui.btn && !ui.msg_until) {
            draw_intro(ms);
            return;
        }
        intro_on = 0;
        touch_ui(ALL_UI);
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        touch_ui(1);
    }
    if (ui.row != NONE && now >= ui.row_until) {
        ui.row = NONE;
        touch_ui(4);
    }
    s = (uint32_t)seq_playing() | (uint32_t)seq_external() << 1 | (uint32_t)spk_off << 2 | (uint32_t)seq_recording() << 3 | (uint32_t)mem_now << 5;
    if (s != seen) {                     /* started, stopped, another memory, the clock or the USB listener came or went */
        seen = s;
        touch_ui(ALL_UI);
    }
    if (now - last_pic >= 40u) {         /* what moves by itself, 25 times a second */
        static uint32_t was_keys;
        static uint8_t quiet;
        uint32_t v = page()->view, i, e = 0;
        for (i = 0; i < 8u; i++)
            e = e * 31u + (uint32_t)(eng_env(i) * 24.0f + 0.5f) + 40u * eng_voice_tone(i);
        if (e != last_env) {
            last_env = e;
            touch_ui(8);
        }
        quiet = eng_voices() ? 0 : quiet < 40u ? quiet + 1u : quiet;
        if ((v == V_PLAY || v == V_SCOPE || v == V_EGF || v == V_EGA || v == V_FILTER) && quiet < 40u)
            touch_ui(2);
        if (v == V_SEQ && seq_playing())
            touch_ui(2);
        if (v == V_KEYS && ui.keys != was_keys)
            touch_ui(2);
        was_keys = ui.keys;
        if ((v == V_TEXT || v == V_ABOUT) && now - last_pic >= 500u)
            touch_ui(2);
    }
    /* The settings and what was recorded keep themselves, once nothing has been played or turned for 3 s: writing the flash
     * holds the main loop for some 40 ms, which must never fall between a finger and its note. Tones: SAVE. */
    {
        static uint32_t busy_at;
        if (ui.keys || ui.btn || !(dirty_set | dirty_mem) || seq_playing() || seq_recording() || seq_external() || eng_voices())
            busy_at = now;
        else if (now - busy_at >= 3000u) {
            uint32_t o;
            busy_at = now;
            for (o = 0; o < 4u && !(dirty_mem >> o & 1u); o++) {}
            if (o < 4u) {
                if (mem_save(o) == 0)
                    dirty_mem &= (uint8_t)~(1u << o);
            } else {
                set.mem = mem_now;
                if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0)
                    dirty_set = 0;
            }
        }
    }
    if (ui.redraw & 1u) {
        ui.redraw &= (uint8_t)~1u;
        draw_header();
    }
    if ((ui.redraw & 2u) && now - last_pic >= 40u) {
        last_pic = now;
        ui.redraw &= (uint8_t)~2u;       /* (cleared first: input() between the bands may ask for another) */
        draw_picture();
    }
    if (ui.redraw & 4u) {
        ui.redraw &= (uint8_t)~4u;
        draw_rows();
    }
    if (ui.redraw & 8u) {
        ui.redraw &= (uint8_t)~8u;
        draw_voices();
    }
}

/* --------------------------------------------------------------- backup --- */
int app_backup_playing(void) { return seq_playing(); }
void app_backup_flush(void) { if (dirty_mem | dirty_set) save_all(); }
void app_backup_hold(int on) { (void)on; }
void app_backup_restored(void)
{
    settings_load();
    mem_load();
    mem_now = mem_next = set.mem;
    tone_load(1, set.prog[1]);
    tone_load(0, set.prog[0]);
    settings_apply();
    dirty_mem = dirty_set = 0;
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "prog")) *got = set.prog[0];
    else if (!strcmp(what, "lower")) *got = set.prog[1];
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "tone")) *got = ui.tone;
    else if (!strcmp(what, "voices")) *got = (int)eng_voices();
    else if (!strcmp(what, "playing")) *got = seq_playing();
    else if (!strcmp(what, "rec")) *got = seq_recording();
    else if (!strcmp(what, "ext")) *got = seq_external();
    else if (!strcmp(what, "bpm")) *got = (int)(seq_bpm() + 0.5f);
    else if (!strcmp(what, "spk_off")) *got = spk_off;
    else if (!strcmp(what, "octave")) *got = set.octave;
    else if (!strcmp(what, "mem")) *got = mem_now;
    else if (!strcmp(what, "notes")) *got = cur()->n;
    else if (!strcmp(what, "len")) *got = cur()->len;
    else if (!strcmp(what, "dirty")) *got = dirty_mem | dirty_set;
    else if (!strcmp(what, "save")) *got = ui.save;
    else if (!strncmp(what, "note", 4)) *got = cur()->s[atoi(what + 4) % (int)NNOTE].note;
    else if (!strncmp(what, "at", 2)) *got = cur()->s[atoi(what + 2) % (int)NNOTE].t;
    else if (what[0] == 'p' && what[1] >= '0' && what[1] <= '9') *got = eng_p[0][atoi(what + 1) % NPARAM];
    else if (what[0] == 'q' && what[1] >= '0' && what[1] <= '9') *got = eng_p[1][atoi(what + 1) % NPARAM];
    else if (what[0] == 'g' && what[1] >= '0' && what[1] <= '9') *got = eng_g[atoi(what + 1) % NGLOBAL];
    else return 0;
    return 1;
}
#endif
