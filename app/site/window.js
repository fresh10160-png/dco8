/* the drawing in the window, still at a place 0 to 1 (paint) and moving once (run, over D ms; rest is where it stops). SPDX-License-Identifier: MPL-2.0 */
const c = document.getElementById("win"), still = matchMedia("(prefers-reduced-motion: reduce)").matches;
/* eight ramps off one crystal: apart at first, in tune at the end */
const O = [-31, 22, -12, 38, -44, 15, 29, -20], Q = [.08, .78, .35, .59, .23, .9, .47, .04];
const paint = s => { const W = c.width, H = c.height, g = c.getContext("2d"); g.clearRect(0, 0, W, H); g.lineJoin = "round";
  for (let i = 0; i < 8; i++) { const e = (1 - s) * (1 - i / 9), n = 4.2 + .05 * O[i] * e, ph = Q[i] * e * 2, sx = 1 - .06 * (7 - i), x0 = W * (.98 - .96 * sx), w = W * .96 * sx, y0 = H * (.24 + .098 * i), a = H * .085 * sx; let pv = null; g.beginPath();
    for (let k = 0; k <= 900; k++) { const p = k / 900 * n + ph, f = p - Math.floor(p), x = x0 + w * k / 900, y = y0 - a * f * (1.1 - .1 * f); if (pv !== null && f < pv) { g.lineTo(x, y0 - a); g.lineTo(x, y0); } k ? g.lineTo(x, y) : g.moveTo(x, y); pv = f; }
    g.strokeStyle = i === 7 ? "#fff" : `rgb(${120 + 135 * i / 6 | 0},${26 + 84 * i / 6 | 0},${22 + 72 * i / 6 | 0})`; g.lineWidth = (i === 7 ? 3.6 : 1.9) * W / 900; g.stroke(); } };
const D = 2600, rest = 1, run = u => paint(1 - Math.pow(1 - u, 2.4));
