# How close it is

DCO-8 has never been compared with a real SX-240. It follows what is written down about one: OpenAM-SX240's analysis of its
circuits, and the numbers measured on DCO-8 0.2. What follows is measured on DCO-8 itself (`tests/engine_test.c`).

| | the number on the screen | what it does |
|---|---|---|
| Pitch | | 3.99234 MHz divided by a whole number; 16' halves the clock, 4' the count |
| CUTOFF | 0 .. 99 | 31 Hz x 2^(0.0988 n): 480 Hz at 40, 7.4 kHz at 80 |
| KEY FOLLOW | 71 | an octave an octave, turning around C1 |
| EG AMOUNT | 0 .. 99 | up to 5.9 octaves |
| RESONANCE | 88 and up | it sings by itself |
| Envelopes | 0 .. 99 | capacitors: 4 ms x 2^(0.104 n) to 1/e, 0.15 s at 50, 5 s at 99 |
| LFO SPEED | 0 .. 99 | 0.03 .. 10 Hz; triangle, saw, square (the square rises from the note, 12.4 semitones at 99) |
| LFO DELAY | 60 | 0.32 s; AUTO BEND takes as long, from up to 7 semitones below |
| HIGH-PASS | 0 .. 99 | 6 dB an octave, 8 Hz .. 3 kHz |
| Ensemble | | three delay lines, 1.0 .. 2.9 ms, swept at 0.66 and 6.6 Hz in three phases; no dry sound left |

On purpose not as in 1984: LEVEL is squared (the original's knob is straight, and most of its use sits in the lowest
quarter), the noise is louder, the ensemble does not hiss, and the software comes by 125 times a second, not 122.
