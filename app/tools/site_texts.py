#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""What fm1-base's site leaves for the firmware to say: what each page is about, for search engines and for a link that is
passed on, and the manual's chapters at its top. app/tools/site_texts.py OUT_DIR"""
import html, re, shutil, sys, tomllib
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]; out = Path(sys.argv[1]); C = tomllib.loads((ROOT / "app/fm1.toml").read_text(encoding="utf-8")); NAME, SITE = C["name"], C["site"]
what = {"index.html": f"{NAME}, {C['tagline']}: a firmware for the M-VAVE FM-1. Free and open source.",
        "manual/index.html": f"The manual for {NAME}, a firmware for the M-VAVE FM-1.",
        "install/index.html": f"Put {NAME} on an M-VAVE FM-1 over USB, from Chrome or Edge."}
(out / "img").mkdir(exist_ok=True); shutil.copy(ROOT / "docs/img/poster.png", out / "img/poster.png")
for page, text in what.items():
    p = out / page
    if not p.exists(): continue
    s = p.read_text(encoding="utf-8"); s = re.sub(r'<meta name="description"[^>]*>\n?|<meta property="og:[^>]*>\n?', "", s); t = html.escape(text, quote=True)
    m = f'<meta name="description" content="{t}">\n'
    if page == "index.html": m += "".join(f'<meta property="og:{k}" content="{html.escape(v, quote=True)}">\n' for k, v in (("title", NAME), ("description", text), ("type", "website"), ("url", SITE), ("image", SITE + "img/poster.png")))
    assert s.count("</title>") == 1, page; s = s.replace("</title>", "</title>\n" + m.rstrip("\n"), 1)
    if page.startswith("manual"):
        heads = re.findall(r'<h2 id="([^"]+)">(.*?)</h2>', s); assert heads and heads[0][0] == "install", heads
        s = s.replace('<h2 id="install">', '<nav class="contents" aria-label="Contents"><h2 id="contents">Contents</h2><ol>' + "".join(f'<li><a href="#{i}">{h}</a></li>' for i, h in heads) + '</ol></nav>\n<h2 id="install">', 1)
    p.write_text(s, encoding="utf-8")
