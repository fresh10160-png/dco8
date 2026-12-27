# DCO-8

DCO-8 is an eight-voice synth for the M-VAVE FM-1, after the Kawai SX-240 of 1984. Two oscillators a voice are clocked down
from one crystal and go through a four-pole filter that saturates and sings. Three delay lines make the ensemble.

> This is a test version. It runs in a simulator and on an emulated FM-1. Nobody has tried it on a real one yet. The version before it: [0.2](firmware/dco8-0.2.fwsc). Tell us what goes wrong: [issues](https://github.com/fresh10160-png/dco8/issues).

![DCO-8 on the FM-1's screen: the sound's number in red segments, its wave beside it, and four knobs](manual/img/home.png "DCO-8 on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk, and the installer can put M-VAVE's own firmware back.

- [Listen](demo.mp3): eight of its sounds, 41 seconds.
- [Try it in the browser](emu/). It runs the same code as the FM-1, with sound.
- [Install](install/) it from Chrome or Edge, Android included, with the FM-1 connected by USB. Sounds and sequences kept in DCO-8 0.1 or 0.2 are not carried over.
- The [Manual](manual/) goes from the first minutes to every page: the sounds, split and dual, the sequencer, MIDI.
- [Back up or restore](backup/) your sounds, the sequencer's memories and the settings.
- [Download {{PKG}}](https://github.com/fresh10160-png/dco8/releases/download/v{{VERSION}}/{{PKG}}).
- The [Source](https://github.com/fresh10160-png/dco8) is under MPL-2.0, built on fm1-base and felucca-bsp. Its analog models follow OpenAM-SX240.
  [How close it is to an SX-240](https://github.com/fresh10160-png/dco8/blob/main/docs/ACCURACY.md) lists what is measured and what is different.

It lives in [fresh's playground for ungifted kids](https://ungiftedkids.github.io/), with a wavetable synth, three grooveboxes and more.

The 48 sounds are DCO-8's own; nothing of Kawai's is in it. Kawai, SX-240, M-VAVE and FM-1 are names of their owners.
DCO-8 is not affiliated with any of them.
