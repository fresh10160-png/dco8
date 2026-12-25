# DCO-8: the manual

## The panel

| Control | What it does |
| --- | --- |
| PRESETS | the next sound: A1 .. F8 are DCO-8's, G1 .. P8 yours |
| ALGORITHM | the next bank |
| SELECT | the next page |
| KNOB 1 .. 4 | the four rows on the screen; a fast turn goes further |
| HOME | PLAY, PERFORMANCE, PLAYING |
| EDIT | DCO 1, DCO 2, SOURCE, VCF, VCF MOD, VCA |
| ENV, LFO, FX | the envelopes, the LFO and where it goes, ensemble, delay and space |
| SEL | KEYS, CHORD MEMORY, TOUCH; in split or dual: the knobs to the upper or the lower tone |
| ARP, SEQ, GLO | arpeggio, sequencer, setup |
| SAVE | keep the tone in a slot of yours (on SEQ and GLO: the memories and settings) |
| OCT- and OCT+ together | all notes off |

A second press of a button is its next page. The eight bars at the bottom are the voices: red the upper tone's, amber the
lower's.

![HOME: the sound's number, its wave and four knobs](img/home.png "HOME")

![EDIT, VCF: the filter's curve, and behind it where its envelope has it now](img/vcf.png "EDIT, VCF")

## Split and dual

HOME twice, KEYBOARD: SPLIT gives the keys below SPLIT POINT to the lower tone, DUAL gives every key both. Each has its own
sound: press SEL, then turn PRESETS. SPLIT ASSIGN says how many voices each has. SPREAD (HOME, third page) moves them apart:
at 99 the lower is left and the upper right, as on the original's two outputs.

![A split: the lower tone amber, the upper red](img/split.png "HOME, PERFORMANCE")

## Keys

POLY-8 gives a key one voice, POLY-4 two, MONO all of them; VOICES APART detunes them. CHORD MEMORY plays up to three more
notes with every key. HOLD keeps a chord until you play the next.

## The sequencer

1. SEQ, choose a MEMORY, press REC, play. It starts with your first key.
2. REC again: the take becomes whole bars and plays round. PLAY stops it.
3. REC while it plays: what you add goes on top.

![The sequencer: a bar of ten notes](img/seq.png "SEQ")

- STRAIGHTEN moves the notes to the grid as they play; AS PLAYED brings them back.
- CLICK counts a bar in and ticks while you record. BEATS A BAR can change while the memory is empty.
- KEYS: TRANSPOSE moves the memory to the key you press, START IT plays it for as long as you hold one. In a split only the
  lower keys do that, and the upper ones play.
- LINK goes on to the next memory that is not empty.
- ERASE MEMORY and INIT THE TONE want a second turn.

Memories and settings keep themselves three seconds after the last note. Tones only when you press SAVE.

## MIDI (USB)

Notes, velocity, pressure, pitch bend, mod wheel (LFO to pitch), pedal (64). CC 70 pulse width, 71 resonance, 72 release,
73 attack, 74 cutoff, 75 envelope amount, 91 space, 93 ensemble, 94 delay. DCO-8 follows a MIDI clock with start and stop.
