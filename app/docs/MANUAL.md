# DCO-8

DCO-8 is an eight-voice synth for the M-VAVE FM-1, after the Kawai SX-240 of 1984. It lives on the FM-1 alone, no phone needed.

## Install

Back up your own sounds from the firmware you have now: DCO-8 can overwrite them when it saves. Connect the FM-1, switched on and at
least half charged, by USB to a computer or an Android phone, open the [installer](https://fresh10160-png.github.io/dco8/install/) in
Chrome or Edge, and leave the cable alone until it is done.

**Coming from DCO-8 0.1 or 0.2:** the sounds and sequences you kept there are not carried over. 0.3 was written again from nothing.

## First minutes

1. Turn PRESETS: A1 to F8 are DCO-8's sounds, G1 to P8 yours.
2. On HOME turn KNOB 1 and 2, the cutoff and the resonance. From 88 up the filter sings by itself.
3. Press SEQ, then REC, and play. It starts with your first key; REC again and it goes round.

## The controls

| Control | What it does |
| --- | --- |
| PRESETS | the next sound |
| ALGORITHM | the next bank |
| SELECT | the next page |
| KNOB 1 to 4 | the four rows on the screen; a fast turn goes further |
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

## Sounds

**EDIT** has the two oscillators, the filter and the loudness. A voice is a saw, a pulse, a moving pulse and a sub; DCO 2 is tuned by
half steps and in cents. BRASS lets the first oscillator through only while the second is up.

**Split and dual.** HOME twice, KEYBOARD: SPLIT gives the keys below SPLIT POINT to the lower tone, DUAL gives every key both. Each has
its own sound: press SEL, then turn PRESETS. SPLIT ASSIGN says how many voices each has. SPREAD (HOME, third page) moves them apart:
at 99 the lower is left and the upper right, as on the original's two outputs.

![A split: the lower tone amber, the upper red](img/split.png "HOME, PERFORMANCE")

**Keys.** POLY-8 gives a key one voice, POLY-4 two, MONO all of them; VOICES APART detunes them. CHORD MEMORY plays up to three more
notes with every key. HOLD keeps a chord until you play the next. ARP plays it note by note: up, down, both ways or as you played it.

## Patterns and steps

DCO-8 has no steps: its sequencer keeps what you play. There are eight memories of up to 288 notes.

1. SEQ, choose a MEMORY, press REC, play. It starts with your first key.
2. REC again: the take becomes whole bars and plays round. PLAY stops it.
3. REC while it plays: what you add goes on top.

![The sequencer: a bar of ten notes](img/seq.png "SEQ")

- STRAIGHTEN moves the notes to the grid as they play; AS PLAYED brings them back.
- CLICK counts a bar in and ticks while you record. BEATS A BAR can change while the memory is empty.
- KEYS: TRANSPOSE moves the memory to the key you press, START IT plays it for as long as you hold one. In a split only the
  lower keys do that, and the upper ones play.
- ERASE MEMORY wants a second turn.

## Songs

LINK goes on to the next memory that is not empty, so the memories play one after another.

## Effects and the finish

FX has the ENSEMBLE, three moving delay lines as on the original, then a delay and SPACE, a room, which the original did not have.

## Saving and files

- **Tones** are kept only when you press SAVE. INIT THE TONE (GLO) wants a second turn.
- **Memories and settings** keep themselves three seconds after the last note.
- The [backup page](https://fresh10160-png.github.io/dco8/backup/) copies your sounds, the memories and the settings to a file, and back.

## With other gear

- **The sound over USB**: GLO, SOUND OUT. SPEAKER RESTS FOR USB: the FM-1's own speaker is quiet while a phone or computer takes the
  sound. USB LEVEL FULL: the recording is at full level, wherever MASTER is.
- **MIDI over USB**: notes, velocity, pressure, pitch bend, mod wheel (LFO to pitch), pedal (64). CC 70 pulse width, 71 resonance, 72
  release, 73 attack, 74 cutoff, 75 envelope amount, 91 space, 93 ensemble, 94 delay.
- **Clock**: DCO-8 follows a MIDI clock with start and stop.

## Close to the original, and not

- **From what is written down** about an SX-240: the clock divided down to every pitch, the filter's and the envelopes' laws, the
  ensemble. They follow Alan Marcero's OpenAM-SX240.
- **Never compared** with a real SX-240: none was at hand.
- **Not from 1984:** velocity, pressure, arpeggio, delay, space, USB sound, MIDI clock and the sustain pedal.
- **Not Kawai's:** the 48 sounds are DCO-8's own.

[More about it](https://github.com/fresh10160-png/dco8/blob/main/docs/ACCURACY.md).

## Back to another firmware

The [installer](https://fresh10160-png.github.io/dco8/install/) puts M-VAVE's own firmware back; any other FM-1 firmware goes on from its own page.

DCO-8 is not affiliated with Kawai or M-VAVE. You install it at your own risk.
