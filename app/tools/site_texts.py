#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The site in the firmware's own colours, over what fm1-base's make_site.py built: the front page (app/site/index.html), the
installer (the base's script as it is, around app/site/install.html), the manual with its chapters at its top, and the
emulator and the backup with a way home. app/tools/site_texts.py VERSION OUT_DIR"""
import base64, html, re, shutil, sys, tomllib
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]; HERE = ROOT / "app/site"; version, out = sys.argv[1], Path(sys.argv[2])
C = tomllib.loads((ROOT / "app/fm1.toml").read_text(encoding="utf-8")); NAME, REPO = C["name"], C["repo"].rstrip("/")
THEME = "#2a100d"          # the browser's bar
PAPER = ('#f6f2f1', '#e9e0de', '#cdbfbc', '#241210', '#664e4a', '#e5402c', '#f8d5cf', '#241210', '#e4d9d6', '#a92613')   # the manual: paper, sheet, rule, ink, muted; hot, its tint; cool, its tint; hot as text
DARK = "--ground: #170d0c; --ink: #fdf5f3; --muted: #cdbdb9; --rule: #5a201a; --accent: #ff5a45; --accent-ink: #ff8a78; --on-accent: #160504; --teal: #ff5a45; --card: #000000; --bad: #ffb0a2; --focus: #fdf5f3;"
read = lambda n: (HERE / n).read_text(encoding="utf-8")
def once(s, a, b):
    assert s.count(a) == 1, f"{s.count(a)} x {a[:70]!r}"
    return s.replace(a, b)
def fill(s):
    for k, v in {"NAME": NAME, "VERSION": version, "PKG": f"{NAME.lower()}-{version}.fwsc", "REPO": REPO}.items(): s = s.replace("{{" + k + "}}", v)
    assert "{{" not in s, re.findall(r"\{\{\w+\}\}", s)
    return s
theme = lambda fonts: read("theme.css").replace("FONTS", fonts)
TEST = read("test.html").strip() if (HERE / "test.html").exists() else ""   # a version not yet tried on the real thing says so first
ICON = '<link rel="icon" href="../img/icon.svg" type="image/svg+xml">\n<meta name="theme-color" content="' + THEME + '">\n'
(out / "img").mkdir(exist_ok=True); shutil.copy(ROOT / "docs/img/poster.png", out / "img/poster.png"); shutil.copy(HERE / "icon.svg", out / "img/icon.svg")
# the front page
(out / "index.html").write_text(fill(read("index.html").replace("/*THEME*/", theme("fonts")).replace("/*WINDOW*/", read("window.js")).replace("<!--TEST-->", TEST)), encoding="utf-8")
# the installer, with this folder's words added to the script's two languages
EN = {"title": f"Install {NAME}", "s1": "Back up", "s1t": f"Installing can lose what the FM-1 keeps now. If {NAME} is on it, save yours here first. If another firmware is, use the backup that one offers.",
      "s2": "Firmware", "on": "Switch the FM-1 on, at least half charged, whatever firmware it runs.", "cable": "Connect it by USB to this phone or computer, with a cable that carries data.",
      "press": "Press Install and allow MIDI when the browser asks. Leave the cable in until this page says Done.", "option": "Option: a recovery menu",
      "s3": "Play", "s3t": f"{NAME} starts by itself. The manual goes on from there with the first minutes.", "read": "Read the manual", "shown": "The progress is shown at the top.", "crash": "The FM-1 does not start, or crashed"}
JA = {"title": f"{NAME} のインストール", "s1": "バックアップ", "s1t": f"インストールすると、FM-1 に保存したものが消えることがあります。{NAME} が入っている場合は、先にここで保存してください。別のファームウェアの場合は、そのファームウェアのバックアップを使ってください。",
      "s2": "ファームウェア", "on": "FM-1 の電源を入れます。充電は半分以上あれば、今のファームウェアは何でもかまいません。", "cable": "スマートフォンかパソコンに USB でつなぎます。データ通信ができるケーブルを使ってください。",
      "press": "「インストール」を押し、ブラウザが求めたら MIDI を許可します。このページに「完了しました」と出るまで、ケーブルを抜かないでください。", "option": "オプション: 復旧メニュー",
      "s3": "演奏", "s3t": f"{NAME} は自動で起動します。続きはマニュアル（英語）の First minutes へ。", "read": "マニュアルを読む", "shown": "進行状況はページの上に表示されます。", "crash": "FM-1 が起動しない、またはクラッシュした"}
assert EN.keys() == JA.keys()
p = out / "install/index.html"; s = p.read_text(encoding="utf-8")
a = s.index('<script type="module">'); script = s[a:s.index("</script>", a) + 9]
quote = lambda v: '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
for lang, words in (("ja", JA), ("en", EN)):
    i = script.index(f"  {lang}: {{\n"); e = script.index("\n  },", i); part = script[i:e]
    for k in words: assert not re.search(rf"[\s{{,]{k}:", part), f"{lang}: {k} is the base's"
    part = re.sub(r'confirmbak: "(?:[^"\\]|\\.)*"', lambda m: "confirmbak: " + quote(words["s1t"]), part, count=1)
    script = script[:i] + part.replace(f"  {lang}: {{\n", f"  {lang}: {{\n    " + ", ".join(f"{k}: {quote(v)}" for k, v in words.items()) + ",\n", 1) + script[e:]
body = fill(read("install.html").replace("<!--TEST-->", TEST.replace('href="firmware/', 'href="../firmware/')))
for i in set(re.findall(r'\$\("([\w-]+)"\)', script)): assert f'id="{i}"' in body, f"installer: no #{i}"
for k in set(re.findall(r'data-t="(\w+)"', body)): assert len(re.findall(rf"[\s{{,]{k}: \"", script)) >= 2, f"installer: no words for {k}"
p.write_text('<!doctype html>\n<!-- SPDX-License-Identifier: MPL-2.0. The script: Copyright (C) 2026 Charles Vestal, Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (fm1-base, web/installer.html) -->\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n'
             f'<title>Install {NAME}</title>\n<meta name="description" content="Put {NAME} on an M-VAVE FM-1 over USB, from Chrome or Edge.">\n{ICON}<style>\n' + theme("../fonts") + read("install.css") + "</style>\n</head>\n" + body + script + "\n<script>\n" + read("window.js") + read("install.js") + "</script>\n</body>\n</html>\n", encoding="utf-8")
# the manual, in the same colours, its chapters before the first one, the pages in the order the front page has them
p = out / "manual/index.html"; s = p.read_text(encoding="utf-8"); K = PAPER
s, n = re.subn(r"--paper: #\w+; --sheet: #\w+; --rule: #\w+; --ink: #\w+; --muted: #\w+;", f"--paper: {K[0]}; --sheet: {K[1]}; --rule: {K[2]}; --ink: {K[3]}; --muted: {K[4]};", s); assert n == 1
s, n = re.subn(r"--hot: #\w+; --hot-t: #\w+; --cool: #\w+; --cool-t: #\w+;", f"--hot: {K[5]}; --hot-t: {K[6]}; --cool: {K[7]}; --cool-t: {K[8]};", s); assert n == 1
s, n = re.subn(r"--hot-ink: #\w+;", f"--hot-ink: {K[9]};", s); assert n == 1
s = once(s, "</style>", "td:first-child { font-weight: 700; padding-right: 1.2rem; }\n</style>")
s = once(s, '<a href="../emu/">Emulator</a><a href="../install/">Install</a>', '<a href="../install/">Install</a><a href="../emu/">Emulator</a>')
s = re.sub(r'<meta name="description"[^>]*>\n?', "", s); s = once(s, "</title>", f'</title>\n<meta name="description" content="The manual for {NAME}, a firmware for the M-VAVE FM-1.">\n' + ICON.rstrip("\n"))
heads = re.findall(r'<h2 id="([^"]+)">(.*?)</h2>', s); assert heads and heads[0][0] == "install", heads
s = once(s, '<h2 id="install">', '<nav class="contents" aria-label="Contents"><h2 id="contents">Contents</h2><ol>' + "".join(f'<li><a href="#{i}">{h}</a></li>' for i, h in heads) + '</ol></nav>\n<h2 id="install">')
p.write_text(s, encoding="utf-8")
# the emulator and the backup, in the same colours, whatever the browser's theme, with a way home
dark = ':root, :root:not([data-theme="light"]) { ' + DARK + " color-scheme: dark; }\n"
p = out / "emu/index.html"; s = p.read_text(encoding="utf-8")
s = once(once(s, "</style>", dark + "header p { flex-basis: 100%; }\n</style>"), "</title>\n", "</title>\n" + ICON)
s = once(s, f"<h1>{NAME}</h1>", f'<p><a href="../">{NAME}</a></p>\n  <h1>{NAME}, in the browser</h1>\n  <p>The same code the FM-1 runs, with sound.</p>')
p.write_text(s, encoding="utf-8")
p = out / "backup/index.html"; s = p.read_text(encoding="utf-8")
s = once(once(s, "</style>", dark + "button, label.pick { border-radius: 7px; padding: .7em 1.3em; } .card { border-radius: 8px; }\n</style>"), "</title>\n", "</title>\n" + ICON)
s = once(s, f"<h1>Back up {NAME}</h1>", f'<p><a href="../">{NAME}</a></p>\n<h1>Back up {NAME}</h1>')
p.write_text(s, encoding="utf-8")
# the fonts inside the pages, and nothing drawn before they are ready: no other font shows, first or later
def fonts(narrow, more=""):
    face = lambda family, weight, f: f'@font-face {{ font-family: {family}; font-weight: {weight}; font-display: block; src: url(data:font/woff2;base64,{base64.b64encode((out / "fonts" / (f + ".woff2")).read_bytes()).decode()}) format("woff2"); }}\n'
    return ("<style>\n" + face("Barlow", 400, "Barlow-400") + face("Barlow", 600, "Barlow-600") + (face(narrow, 600, "BarlowSemiCondensed-600") + face(narrow, 700, "BarlowSemiCondensed-700") if narrow else "")
            + "code, kbd, pre, textarea { font-family: inherit !important; } ::file-selector-button { font: inherit; }\n.wait body { visibility: hidden; }\n" + more + "</style>\n"
            '<script>(d => { const c = d.documentElement.classList, go = () => c.remove("wait"); c.add("wait"); setTimeout(go, 1000); Promise.all([...d.fonts].map(f => f.load())).then(go, go); })(document);</script>\n')
for page, narrow, more in (("index.html", "BarlowSC", ""), ("install/index.html", "BarlowSC", ""), ("manual/index.html", None, 'html body { font-family: Barlow, "Helvetica Neue", Helvetica, Arial, sans-serif; }\n'),
                           ("emu/index.html", "'Barlow Semi Condensed'", ""), ("backup/index.html", "'Barlow Semi Condensed'", "")):
    p = out / page
    if not p.exists(): continue
    s = p.read_text(encoding="utf-8").replace('<link rel="stylesheet" href="../fonts/fonts.css">\n', "").replace(" → ", " > "); assert "<style>" in s, page
    p.write_text(s.replace("<style>", fonts(narrow, more) + "<style>", 1), encoding="utf-8")
