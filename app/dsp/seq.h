/* SPDX-License-Identifier: MPL-2.0 */
/* Notes in (keys, MIDI), where they go (upper, lower, both), pedal, hold, the arpeggiator, the sequencer with its eight
 * memories, and their clock; runs inside the render. */
#pragma once
#include <stdint.h>

#define PPQ 96u                              /* ticks a beat; a MIDI clock is 4 */
#define NMEM 8u
#define NNOTE 288u                           /* notes a memory holds */
typedef struct { uint16_t t, len; uint8_t note, vel; } snote_t;
typedef struct {                             /* a memory: what was played, when, to 1/96 of a beat */
    uint16_t n, len;                         /* notes; ticks */
    uint8_t bpm, beat, quant, rsv;           /* 40..240; beats a bar; how the playback straightens it: an index of QUANT */
    snote_t s[NNOTE];
} memory_t;
extern memory_t mem[NMEM];
extern volatile uint8_t mem_now, mem_next;   /* the memory playing or shown; the one that follows when it ends */
extern const uint8_t SEQ_QUANT[5];           /* ticks: 0 as played */

enum { SQ_ON, SQ_OFF, SQ_PRESS, SQ_ALLOFF, SQ_PANIC, SQ_PLAY, SQ_STOP, SQ_REC, SQ_SHARE };
void seq_send(uint32_t type, uint32_t a, uint32_t b);   /* from the main loop */
void seq_midi(uint32_t pkt);                 /* a USB-MIDI packet, inside the render */
void seq_run(void);                          /* once a control block, before eng_render */
void seq_clear(memory_t *m);

int seq_playing(void);
int seq_recording(void);                     /* 0 no, 1 waiting for the first key, 2 counting in, 3 recording */
int seq_external(void);                      /* an external clock leads */
float seq_pos(void);                         /* where the memory is, in ticks */
float seq_bpm(void);
int seq_taken(void);                         /* a recording changed a memory since the last call */
int seq_full(void);                          /* and it was full */
