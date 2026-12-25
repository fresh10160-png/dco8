/* SPDX-License-Identifier: MPL-2.0 */
/* A tone: one signed byte a parameter, 0..99 as the original's display counts, under the original's names.
 * X(id, name on the panel, lowest, highest, default, how it reads). Append only: saved sounds keep their order.
 * The defaults are a plain sawtooth, everything open. */
#pragma once
enum { F_NUM, F_ONOFF, F_PULSE, F_HALF, F_FINE, F_RANGE, F_SHAPE, F_SEMI, F_ASSIGN, F_GLISS, F_DIV, F_REV,
       F_KBD, F_SPLITA, F_NOTE, F_ARP, F_OCT, F_ZONE, F_SKEYS, F_CENT, F_SPK, F_USB, F_CLOCK, F_CHAN, F_CURVE, F_LOCT, F_PCT };
#define PARAM_LIST(X) \
    X(SAW,     "SAW",             0,  1,  1, F_ONOFF) \
    X(PULSE,   "PULSE",           0,  2,  0, F_PULSE) \
    X(PW,      "PW / PWM DEPTH",  0, 99,  0, F_NUM) \
    X(SUB,     "SUB OSC",         0,  1,  0, F_ONOFF) \
    X(DCO2,    "DCO 2",           0,  1,  0, F_ONOFF) \
    X(COARSE,  "COARSE",        -50, 50,  0, F_HALF) \
    X(FINE,    "FINE",          -50, 50,  0, F_FINE) \
    X(BRASS,   "BRASS (DCO1 x DCO2)", 0, 1, 0, F_ONOFF) \
    X(NOISE,   "NOISE",           0, 99,  0, F_NUM) \
    X(RANGE,   "RANGE",           0,  2,  1, F_RANGE) \
    X(LFOPIT,  "LFO > PITCH",     0, 99,  0, F_NUM) \
    X(AUTOB,   "AUTO BEND",       0, 99,  0, F_NUM) \
    X(CUT,     "CUTOFF",          0, 99, 99, F_NUM) \
    X(RES,     "RESONANCE",       0, 99,  0, F_NUM) \
    X(EGA,     "EG AMOUNT",       0, 99,  0, F_NUM) \
    X(KCV,     "KEY FOLLOW",      0, 99,  0, F_NUM) \
    X(LFOCUT,  "LFO > CUTOFF",    0, 99,  0, F_NUM) \
    X(BENDCUT, "BEND > CUTOFF",   0, 99,  0, F_NUM) \
    X(BENDPIT, "BEND > PITCH",    0, 99, 28, F_NUM) \
    X(TRIG,    "MANDOLIN",        0,  1,  0, F_ONOFF) \
    X(FA,      "ATTACK",          0, 99,  0, F_NUM) \
    X(FD,      "DECAY",           0, 99, 50, F_NUM) \
    X(FS,      "SUSTAIN",         0, 99, 99, F_NUM) \
    X(FR,      "RELEASE",         0, 99, 30, F_NUM) \
    X(LEVEL,   "LEVEL",           0, 99, 50, F_NUM) \
    X(LFOLEV,  "LFO > LEVEL",     0, 99,  0, F_NUM) \
    X(HPF,     "HIGH-PASS",       0, 99,  0, F_NUM) \
    X(ENS,     "ENSEMBLE",        0,  1,  0, F_ONOFF) \
    X(AA,      "ATTACK",          0, 99,  0, F_NUM) \
    X(AD,      "DECAY",           0, 99, 50, F_NUM) \
    X(AS,      "SUSTAIN",         0, 99, 99, F_NUM) \
    X(AR,      "RELEASE",         0, 99, 20, F_NUM) \
    X(SPEED,   "SPEED",           0, 99, 78, F_NUM) \
    X(DELAY,   "DELAY",           0, 99,  0, F_NUM) \
    X(WAVE,    "WAVE",            0,  2,  2, F_SHAPE) \
    X(REV,     "REVERSE",         0,  1,  0, F_REV) \
    X(ASSIGN,  "KEY ASSIGN",      0,  2,  0, F_ASSIGN) \
    X(DETUNE,  "VOICES APART",    0, 99, 12, F_NUM) \
    X(PORTA,   "PORTA SPEED",     0, 99,  0, F_NUM) \
    X(GLISS,   "PORTA / GLISS",   0,  1,  0, F_GLISS) \
    X(CHORD,   "CHORD MEMORY",    0,  1,  0, F_ONOFF) \
    X(CH2,     "2ND NOTE",      -24, 24,  7, F_SEMI) \
    X(CH3,     "3RD NOTE",      -24, 24, 12, F_SEMI) \
    X(CH4,     "4TH NOTE",      -24, 24,  0, F_SEMI) \
    /* not in the original */ \
    X(VELLEV,  "VELOCITY > LEVEL",  0, 99, 40, F_NUM) \
    X(VELCUT,  "VELOCITY > CUTOFF", 0, 99,  0, F_NUM) \
    X(PRCUT,   "PRESS > CUTOFF",    0, 99,  0, F_NUM) \
    X(PRLFO,   "PRESS > LFO",       0, 99,  0, F_NUM) \
    X(DMIX,    "DELAY",             0, 99,  0, F_PCT) \
    X(DTIME,   "TIME",              0,  7,  3, F_DIV) \
    X(DFB,     "FEEDBACK",          0, 99, 40, F_PCT) \
    X(SPACE,   "SPACE",             0, 99,  0, F_PCT)

/* the instrument: what belongs to no tone. Kept in the settings */
#define GLOBAL_LIST(X) \
    X(KBD,     "KEYBOARD",        0,  2,  0, F_KBD) \
    X(SPLITA,  "SPLIT ASSIGN",    0,  2,  1, F_SPLITA) \
    X(SPLITP,  "SPLIT POINT",    36, 96, 65, F_NOTE) \
    X(LOWVOL,  "LOWER VOLUME",    0, 99, 70, F_NUM) \
    X(HOLDU,   "HOLD UPPER",      0,  1,  0, F_ONOFF) \
    X(HOLDL,   "HOLD LOWER",      0,  1,  0, F_ONOFF) \
    X(LOCT,    "LOWER OCTAVE",   -2,  2,  0, F_LOCT) \
    X(ARPM,    "ARPEGGIO",        0,  4,  0, F_ARP) \
    X(ARPD,    "RATE",            0,  7,  1, F_DIV) \
    X(ARPO,    "OCTAVES",         1,  4,  1, F_OCT) \
    X(ARPG,    "GATE",            5, 99, 50, F_NUM) \
    X(ARPK,    "PLAYED BY",       0,  2,  0, F_ZONE) \
    X(SKEYS,   "KEYS",            0,  2,  0, F_SKEYS) \
    X(REPEAT,  "REPEAT",          0,  1,  1, F_ONOFF) \
    X(LINK,    "LINK",            0,  1,  0, F_ONOFF) \
    X(CLICK,   "CLICK",           0,  1,  0, F_ONOFF) \
    X(TUNE,    "MASTER TUNE",   -50, 50,  0, F_CENT) \
    X(SPREAD,  "SPREAD",          0, 99, 45, F_NUM) \
    X(VINT,    "TOLERANCE",       0, 99, 35, F_NUM) \
    X(SPK,     "SPEAKER",         0,  1,  1, F_SPK) \
    X(USB,     "USB LEVEL",       0,  1,  1, F_USB) \
    X(CLOCK,   "CLOCK",           0,  1,  1, F_CLOCK) \
    X(CHAN,    "MIDI CHANNEL",    0, 16,  0, F_CHAN) \
    X(CURVE,   "KEY FORCE",      -5,  5,  0, F_CURVE)

#define X(id, name, lo, hi, def, fmt) P_##id,
enum { PARAM_LIST(X) NPARAM };
#undef X
#define X(id, name, lo, hi, def, fmt) G_##id,
enum { GLOBAL_LIST(X) NGLOBAL };
#undef X
