# DCO-8

> **Version 0.3.0 is a test version.** It runs in a simulator and on an emulated FM-1. Nobody has tried it on a real one yet.
> Before it: [0.2](https://fresh10160-png.github.io/dco8/firmware/dco8-0.2.fwsc).
> Please report what goes wrong in the [issues](https://github.com/fresh10160-png/dco8/issues).

An eight-voice synth for the M-VAVE FM-1, after the Kawai SX-240 of 1984.

![DCO-8: eight ramps coming into tune, and three of its screens](docs/img/poster.png)

**[Install](https://fresh10160-png.github.io/dco8/install/)** · **[Read about it](https://fresh10160-png.github.io/dco8/)** ·
**[Try it in the browser](https://fresh10160-png.github.io/dco8/emu/)** · **[Manual](https://fresh10160-png.github.io/dco8/manual/)** · **[All of the playground](https://ungiftedkids.github.io/)**

- **Two DCOs a voice.** Saw, pulse, moving pulse, sub; a second one with coarse and fine tuning; BRASS lets the first
  through only while the second is up. Every pitch is a whole count of one 3.99 MHz crystal.
- **A four-pole filter that saturates** and sings from RESONANCE 88 up, with its own envelope, keyboard and LFO.
- **Split and dual.** Two tones at once, each with its own voices, volume, octave and hold. SEL turns the knobs to the other.
- **Chord memory, poly-8, poly-4, mono, portamento and glissando**, in each tone.
- **A sequencer you play into.** REC waits for your first key. Eight memories, up to 288 notes each, straightened only as
  they play back. They link, repeat, transpose from the keys or start from them.
- **Not from 1984:** velocity, pressure, arpeggio, delay, space, USB sound, MIDI clock and the sustain pedal.

Sounds and sequences kept in DCO-8 0.1 or 0.2 are not carried over: 0.3 was written again from nothing.
[docs/ACCURACY.md](docs/ACCURACY.md) says what it follows, what is measured, and what is different.

## Tested

In fm1-base's simulator and in [fm1-emu](https://github.com/joakimeriksson/fm1-emu)'s emulation of the chip: eight notes on each
of the 48 sounds without a late block, both cores at work. Not yet on a real FM-1, and never beside a real SX-240.

## What is where

- `app/dsp/engine.c` the sound, `app/dsp/seq.c` the notes and the sequencer, `app/app.c` the screen and the panel
- `app/tools/` makes the tones
- `app/site/` the site's pages, built by `app/tools/site.sh`
- `docs/ACCURACY.md` how close it is; `tests/` the tests on a computer
- `base/` [fm1-base](https://github.com/charlesvestal/fm1-base), a submodule

## Build

```sh
git clone --recursive https://github.com/fresh10160-png/dco8
cd dco8
base/tools/get_toolchain.sh; base/tools/setup_toolchain.sh   # once: JieLi's compiler and SDK
./build.sh --host                    # the simulator: app/build/host/dco-8_host
./build.sh                           # the package: app/build/dco-8.fwsc
tests/run_tests.sh
```

## Licence

DCO-8 is MPL-2.0. It stands on fm1-base by Charles Vestal and felucca-bsp by Leo Kuroshita, and its analog models follow
OpenAM-SX240 by Alan Marcero (MIT). It contains no ROM, samples or patches of Kawai's. Kawai, SX-240, M-VAVE and FM-1 are
names of their owners, and none of them has anything to do with DCO-8.
