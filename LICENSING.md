# Licences

DCO-8 is MPL-2.0 (`LICENSE`): everything in `app/`, `docs/` and `tests/`.

It is built on:

- [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita:
  MPL-2.0, in `base/`.
- [m-bootloader](https://github.com/jvitkauskas/m-bootloader): `firmware/m-bootloader-LICENSE.txt`.
- [OpenAM-SX240](https://github.com/alanmarcero/OpenAM-SX240) by Alan Marcero, MIT, below: the laws of the SX-240's circuits in
  `app/dsp/engine.c` (clock dividers, switched-resistor envelopes, SSM 2044 currents, the ensemble's lines and their clocks) follow it.

The 48 sounds are DCO-8's own. `firmware/dco8-0.2.fwsc` is an earlier DCO-8, whose source is lost; from 0.3 on it was
written again from nothing.

Kawai, SX-240, M-VAVE and FM-1 are names of their owners. DCO-8 is not affiliated with any of them.

## OpenAM-SX240

```
MIT License

Copyright (c) 2026 Alan Marcero

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
