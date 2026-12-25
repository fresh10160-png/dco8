/* SPDX-License-Identifier: MPL-2.0 */
/* The synth: eight voices of two DCOs, a four-pole filter and an amplifier each, two tones to share them out to (upper and
 * lower), a high-pass and an amplifier a tone, the ensemble, then delay and space. No I/O of its own: seq.c feeds it
 * notes, app.c edits the tones. */
#pragma once
#include <stdint.h>
#include "params.h"

#define NVOICE 8
#define CB 32u                              /* control block: 32 frames, 0.73 ms */
enum { UPPER, LOWER };

extern volatile int8_t eng_p[2][NPARAM];    /* the tones being played (the UI writes bytes, the render reads them) */
extern volatile int8_t eng_g[NGLOBAL];      /* the instrument */

void eng_init(void);
void eng_two_cores(int (*run)(void (*)(uint32_t), uint32_t), int (*wait)(void));     /* who takes half the voices (plat_cpu2_run, _wait) */
/* src: who plays, 0 the keys, 1 the sequencer; each lets go of its own notes only */
void eng_on(uint32_t tone, uint32_t src, int32_t note, uint32_t vel);
void eng_off(uint32_t tone, uint32_t src, const uint32_t set[4]);    /* bit n & 31 of set[n / 32]: several at once */
void eng_pressure(int32_t note, uint32_t v);          /* note < 0: every voice */
void eng_bend(float x);                     /* the wheel, -1..1: the tone says what it bends */
void eng_wheel(uint32_t v);                 /* the LFO to the pitch, on top of the tone's own */
void eng_all_off(void);                     /* let every note go */
void eng_panic(void);                       /* silence now */
void eng_tempo(float bpm);
void eng_click(int accent);                 /* the sequencer's metronome */
void eng_render(float *l, float *r);        /* CB frames, full scale +-1 */

/* what the numbers mean */
float eng_cut_hz(int32_t v);
float eng_eg_tau(int32_t v);                 /* seconds to 1/e */
float eng_lfo_hz(int32_t v);
float eng_lfo_delay(int32_t v);
float eng_hpf_hz(int32_t v);
float eng_duty(int32_t pulse, int32_t pw, float lfo);
float eng_div_beats(uint32_t i);

float eng_env(uint32_t voice);              /* a voice's amplifier envelope now, 0..1 */
uint32_t eng_voice_tone(uint32_t voice);
float eng_newest(uint32_t tone, int amp);   /* the newest voice of a tone: its filter or amplifier envelope */
uint32_t eng_voices(void);                  /* how many sound */
extern int8_t eng_scope[256];               /* the last 256 samples of the output, ~11 kHz apart */
extern volatile uint8_t eng_scope_at;
