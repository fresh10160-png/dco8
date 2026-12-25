# DCO-8

A firmware that turns the M-VAVE FM-1 into an eight-voice synth after the Kawai SX-240 (1984): two crystal-clocked
oscillators a voice, an SSM 2044 type filter, the BRASS modulator, the triple ensemble, split and dual, and a sequencer
with eight memories. 48 sounds of its own, room for 80 of yours.

![DCO-8's PLAY page](docs/img/home.png)

- **Two DCOs a voice.** Saw, pulse, moving pulse, sub; a second one with coarse and fine tuning; BRASS lets the first
  through only while the second is up. Every pitch is a whole count of one 3.99 MHz crystal.
- **A four-pole filter that saturates** and sings from RESONANCE 88 up, with its own envelope, keyboard and LFO.
- **Split and dual.** Two tones at once, each with its own voices, volume, octave and hold. SEL turns the knobs to the other.
- **Chord memory, poly-8, poly-4, mono, portamento and glissando**, in each tone.
- **A sequencer you play into.** REC waits for your first key. Eight memories, up to 288 notes each, straightened only as
  they play back. They link, repeat, transpose from the keys or start from them.
- **Not from 1984:** velocity, pressure, arpeggio, delay, space, USB sound, MIDI clock and the sustain pedal.

[The manual](app/docs/MANUAL.md) · [How close it is](docs/ACCURACY.md) · [Licences](LICENSING.md)

## Install

Open the install page in Chrome or Edge (Android included) with the FM-1 on USB. DCO-8 0.1 and 0.2 are updated in place;
sounds and sequences saved in them are not carried over.

## Build

```sh
git clone --recursive https://github.com/fresh10160-png/dco8
cd dco8
base/tools/setup_toolchain.sh        # once: JieLi's compiler and SDK
./build.sh --host                    # the simulator: app/build/host/dco-8_host
./build.sh                           # the package: app/build/dco-8.fwsc
tests/run_tests.sh
```

`app/dsp/engine.c` is the sound, `app/dsp/seq.c` the notes and the sequencer, `app/app.c` the screen and the panel.

## Licence

DCO-8 is MPL-2.0. It stands on fm1-base by Charles Vestal and felucca-bsp by Leo Kuroshita, and its analog models follow
OpenAM-SX240 by Alan Marcero (MIT). It contains no ROM, samples or patches of Kawai's. Kawai, SX-240, M-VAVE and FM-1 are
names of their owners, and none of them has anything to do with DCO-8.
