#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""DCO-8's 48 factory tones -> tones.h. Only what differs from params.h's defaults is written here. All of them are DCO-8's own,
made on it; none is Kawai's. LEVEL comes from levels.txt (level.py measures and sets it)."""
import re
from pathlib import Path
R = Path(__file__).resolve().parents[1]
DEF = [(m[1], int(m[2]), int(m[3]), int(m[4])) for m in re.finditer(r'X\((\w+),\s*"[^"]*",\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),', (R / "dsp/params.h").read_text().split("#define GLOBAL_LIST")[0])]
vcf = lambda c, r=0, e=0, k=35: dict(CUT=c, RES=r, EGA=e, KCV=k)
feg = lambda a, d, s, r: dict(FA=a, FD=d, FS=s, FR=r)
aeg = lambda a, d, s, r: dict(AA=a, AD=d, AS=s, AR=r)
pwm = lambda d, sp=62: dict(PULSE=2, PW=d, SPEED=sp)
pls = lambda w: dict(PULSE=1, PW=w)
two = lambda st=0, ct=0, x=0: dict(DCO2=1, COARSE=round(st * 2), FINE=round(ct / 3), BRASS=x)
vib = lambda n, sp=89, d=62: dict(LFOPIT=n, SPEED=sp, DELAY=d)
chord = lambda *n: dict(CHORD=1, **{f"CH{i + 2}": (n[i] if i < len(n) else 0) for i in range(3)})
echo = lambda m, t=3, f=40: dict(DMIX=m, DTIME=t, DFB=f)
E8, U4, MONO = dict(ENS=1), dict(ASSIGN=1), dict(ASSIGN=2)
def T(name, *parts, **k):
    d = {}
    for p in parts: d.update(p)
    return name, {**d, **k}
TONES = [
 # A: a walk through the instrument
 T("NINETEEN84", pwm(70, 58), two(0, 6), vcf(43, 18, 34), feg(58, 74, 45, 66), aeg(48, 70, 85, 64), E8, SPACE=30),
 T("GLASS ARCADE", dict(SAW=0), pls(60), two(12, 3), vcf(38, 30, 46, 50), feg(0, 60, 0, 58), aeg(0, 72, 20, 60), E8, echo(38, 5), VELCUT=40),
 T("RED ALERT", pls(20), two(0, 12, 1), vcf(40, 10, 48, 40), feg(28, 58, 45, 40), aeg(12, 60, 90, 38), VELCUT=30, SPACE=26),
 T("NIGHT BUS", dict(SUB=1), pls(30), two(0, 6), vcf(22, 38, 44, 35), feg(0, 46, 10, 30), aeg(0, 60, 75, 28), MONO, RANGE=0, DETUNE=22),
 T("WARM RAIN", dict(SAW=0, SUB=1), pwm(85, 66), vcf(48, 6, 14), feg(44, 70, 40, 60), aeg(40, 60, 95, 66), E8, SPACE=36),
 T("ZAGREB 5AM", two(0, 9), vcf(30, 36, 40, 20), feg(0, 52, 0, 50), aeg(0, 58, 0, 52), chord(3, 7, 10), E8, echo(44, 5, 48), SPACE=30, HPF=30),
 T("ORGAN DONOR", dict(SAW=0, SUB=1), pls(0), two(19, 0), vcf(66, 0, 0, 50), aeg(0, 40, 99, 18), E8, VELLEV=0),
 T("LASER TAG", MONO, pls(45), two(7, 0), vcf(46, 30, 34, 60), feg(0, 60, 40, 40), aeg(0, 50, 95, 34), vib(12, 90, 66), PORTA=48, DETUNE=30, **echo(34, 3)),
 # B: strings and pads
 T("SILK ROOM", two(0, 6), vcf(58, 0, 10, 40), feg(54, 70, 50, 60), aeg(52, 60, 95, 68), E8, HPF=38, SPACE=34),
 T("LOW STRINGS", dict(SUB=1), vcf(47, 0, 12, 30), feg(50, 70, 60, 60), aeg(50, 60, 95, 62), E8, RANGE=0),
 T("PAPER MOON", dict(SAW=0), pwm(60, 70), two(12, 3), vcf(46, 10, 18, 50), feg(64, 76, 30, 72), aeg(58, 70, 90, 72), E8, SPACE=44),
 T("SLOW COMET", U4, pwm(80, 54), two(0, 12), vcf(24, 44, 56, 30), feg(80, 84, 30, 78), aeg(56, 70, 95, 76), E8, DETUNE=34, SPACE=46),
 T("FROST", dict(SAW=0, NOISE=30), pls(76), two(24, 0), vcf(60, 24, 10, 70), feg(56, 74, 20, 70), aeg(54, 70, 80, 74), E8, HPF=52, SPACE=56),
 T("HUM", dict(SAW=0, SUB=1), vcf(44, 0, 6, 40), feg(50, 60, 50, 60), aeg(46, 60, 99, 66), vib(4, 86, 70), E8, SPACE=36),
 T("TIDE", two(0, 6), vcf(48, 26, 0, 35), dict(LFOCUT=99, SPEED=40), aeg(60, 60, 99, 74), E8, SPACE=40),
 T("CHOIR LOFT", dict(SAW=0), pls(66), two(0, 6), vcf(50, 52, 8, 24), feg(50, 66, 60, 60), aeg(48, 60, 95, 64), vib(5, 88, 66), E8, SPACE=50),
 # C: brass, stabs, chords
 T("BIG BADGE", U4, two(0, 9, 1), vcf(38, 6, 50, 35), feg(34, 62, 50, 44), aeg(18, 60, 95, 42), DETUNE=30, VELCUT=30, SPACE=22),
 T("SOFT HORN", dict(SAW=0), pls(24), vcf(37, 4, 34, 50), feg(46, 64, 50, 44), aeg(36, 60, 95, 44), vib(5, 88, 68), E8),
 T("STAB 91", chord(3, 7, 12), two(0, 12), vcf(34, 26, 46, 20), feg(0, 44, 0, 40), aeg(0, 48, 0, 44), HPF=34, SPACE=38),
 T("MARCHING", pls(10), two(12, 0, 1), vcf(42, 8, 44, 40), feg(20, 50, 45, 34), aeg(8, 56, 88, 32), VELCUT=34),
 T("WAREHOUSE", chord(5, 7, 12), dict(SAW=0), pls(40), vcf(30, 46, 44, 20), feg(0, 50, 0, 46), aeg(0, 54, 0, 48), E8, echo(46, 3, 50), HPF=36),
 T("BUZZ CUT", two(7, 0, 1), dict(SAW=0), vcf(56, 16, 24, 50), feg(10, 54, 40, 36), aeg(4, 56, 92, 32)),
 T("SWELLHEAD", two(0, 9), pls(30), vcf(24, 30, 64, 30), feg(72, 70, 60, 58), aeg(40, 60, 99, 56), E8, SPACE=30),
 T("OCTAVE CLUB", dict(SUB=1), two(12, 0), vcf(40, 20, 38, 35), feg(0, 48, 14, 36), aeg(0, 52, 50, 34), VELCUT=36, SPACE=20),
 # D: keys, bells, plucks
 T("TOY PIANO", dict(SAW=0), pls(56), two(24, 0), vcf(46, 6, 36, 60), feg(0, 52, 0, 48), aeg(0, 66, 0, 52), VELCUT=44),
 T("RUBBER KEYS", dict(SAW=0, SUB=1), pls(12), vcf(32, 10, 40, 50), feg(0, 50, 0, 40), aeg(0, 72, 0, 44), E8, VELCUT=50, VELLEV=60),
 T("TELEGRAPH", pls(80), dict(SAW=0), vcf(50, 0, 30, 60), feg(0, 56, 10, 34), aeg(0, 62, 0, 28), HPF=44, VELCUT=40),
 T("BRASS BELL", dict(SAW=0), two(15.5, 6, 1), vcf(62, 0, 20, 71), feg(0, 68, 0, 66), aeg(0, 76, 0, 72), RANGE=2, SPACE=40, HPF=56),
 T("COLD CHIME", dict(SAW=0), two(19, -9, 1), pls(70), vcf(52, 34, 24, 71), feg(0, 62, 0, 62), aeg(0, 72, 0, 70), E8, echo(40, 5, 44), RANGE=2, HPF=60),
 T("PLUCKED", pls(50), vcf(30, 34, 50, 45), feg(0, 40, 0, 36), aeg(0, 58, 0, 50), VELCUT=40, SPACE=28),
 T("HARP FARM", two(12, 0), vcf(40, 8, 40, 55), feg(0, 50, 0, 50), aeg(0, 66, 0, 62), E8, echo(34, 4, 46), VELCUT=36),
 T("MANDO", dict(SAW=0, TRIG=1), pls(62), vcf(48, 14, 30, 50), feg(0, 40, 0, 40), aeg(0, 48, 0, 44), SPEED=94, WAVE=0),
 # E: basses
 T("BASEMENT", MONO, dict(SUB=1), vcf(18, 24, 46, 30), feg(0, 44, 0, 30), aeg(0, 62, 70, 26), RANGE=0, DETUNE=10),
 T("ACID TEST", MONO, vcf(16, 80, 52, 30), feg(0, 46, 0, 34), aeg(0, 60, 80, 20), RANGE=0, DETUNE=0, PORTA=26, VELCUT=60, DTIME=1, DMIX=20),
 T("SOLID SUB", dict(SAW=0, SUB=1), pls(0), vcf(28, 0, 10, 50), feg(0, 40, 0, 30), aeg(0, 50, 95, 24), RANGE=0),
 T("REESE HOUSE", MONO, two(0, 18), vcf(34, 10, 12, 20), feg(0, 70, 30, 40), aeg(0, 50, 99, 30), RANGE=0, DETUNE=46),
 T("FM-1 FINGER", dict(SAW=0), pls(28), vcf(26, 18, 36, 40), feg(0, 38, 14, 26), aeg(0, 60, 40, 24), RANGE=0, VELCUT=44, VELLEV=50),
 T("CAR PARK", MONO, dict(SUB=1), pls(36), two(0, 9), vcf(14, 58, 60, 20), feg(0, 54, 0, 40), aeg(0, 60, 80, 30), RANGE=0, DETUNE=26),
 T("SLAP CHIP", pls(66), vcf(24, 30, 62, 35), feg(0, 34, 0, 24), aeg(0, 54, 30, 22), RANGE=0, VELCUT=56),
 T("LONG FALL", MONO, dict(SAW=0, SUB=1), pls(0), vcf(32, 0, 20, 40), feg(0, 60, 0, 60), aeg(0, 78, 0, 60), RANGE=0, AUTOB=0),
 # F: leads and the odd ones
 T("WHISTLER", MONO, dict(SAW=0, SUB=1), vcf(40, 62, 10, 71), aeg(20, 50, 99, 40), vib(8, 90, 64), PORTA=52, RANGE=2, DETUNE=8, **echo(40, 5)),
 T("SOLO SAW", MONO, two(0, 12), vcf(52, 14, 20, 60), feg(0, 60, 50, 40), aeg(0, 50, 99, 32), vib(9, 90, 66), PORTA=36, DETUNE=26, **echo(32, 3)),
 T("RING FENCE", MONO, dict(SAW=0), two(8.5, 0, 1), vcf(54, 34, 24, 50), feg(0, 64, 30, 44), aeg(0, 50, 95, 36), PORTA=30, HPF=40, **echo(36, 5)),
 T("STAIRCASE", dict(SAW=0), pls(40), two(12, 0), vcf(50, 20, 20, 50), aeg(0, 50, 90, 36), PORTA=62, GLISS=1, **echo(34, 1, 50)),
 T("SIREN", dict(SAW=0, SUB=1), pls(20), vcf(54, 20, 0, 50), aeg(20, 50, 99, 50), dict(LFOPIT=70, SPEED=52, WAVE=2), SPACE=40),
 T("RADIO TOWER", dict(SAW=0), two(0, 0), dict(LFOPIT=61, SPEED=93, WAVE=0), vcf(50, 20, 10, 50), aeg(0, 60, 80, 40), HPF=50, **echo(44, 3, 56)),
 T("WIND TUNNEL", dict(SAW=0, NOISE=99), vcf(42, 74, 0, 71), dict(LFOCUT=60, SPEED=46), aeg(66, 60, 99, 74), SPACE=60),
 T("DROP POD", dict(AUTOB=99, DELAY=72, NOISE=40), pls(40), two(0, 15), vcf(36, 50, 50, 20), feg(0, 70, 0, 64), aeg(0, 74, 0, 66), SPACE=50),
]
def main():
    lv = {}
    f = R / "tools/levels.txt"
    if f.exists(): lv = {a: int(b) for a, b in (l.split("\t") for l in f.read_text().splitlines())}
    out = ["/* SPDX-License-Identifier: MPL-2.0 */", "/* generated by tools/make_tones.py: do not edit */", "#pragma once", f"#define NFACTORY {len(TONES)}u", "static const tonemem_t FACTORY[NFACTORY] = {"]
    assert len(TONES) == 48 and len({n for n, _ in TONES}) == 48
    for n, d in TONES:
        d = {k: v for k, v in d.items() if not k.endswith("_")}
        d.setdefault("LEVEL", lv.get(n, 50))
        assert len(n) <= 12, n
        bad = set(d) - {q[0] for q in DEF}; assert not bad, (n, bad)
        v = []
        for k, lo, hi, de in DEF:
            x = d.get(k, de); assert lo <= x <= hi, (n, k, x); v.append(str(x))
        out.append('    {"%s", {%s}},' % (n, ", ".join(v)))
    (R / "tones.h").write_text("\n".join(out + ["};", ""]))
if __name__ == "__main__": main()
