#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Writes the animated art of the README and the other pages into docs/images/brand, and puts each page's header and
footer in place.

The device in them is a 3D render of M5Stack's Core2 case with the firmware's own owl faces on its screen
(docs/images/renders/owl-*.jpg), embedded, because GitHub does not let an SVG load other files. Run it again after
those pictures change:

    python3 tools/brand.py
"""
import base64
import json
import re
from pathlib import Path

import owlhand

ROOT = Path(__file__).resolve().parent.parent
IMAGES = ROOT / "docs" / "images"
OUT = IMAGES / "brand"

THEMES = [("Signal", "#F0342B"), ("Tangerine", "#FF7A1A"), ("Ocean", "#1E8BFF"), ("Violet", "#8B5CF6"),
          ("Sakura", "#E0457B"), ("Forest", "#4CC38A")]
PAPER, INK, DIM = "#F5F5F7", "#1D1D1F", "#6E6E73"


# The word as the boot animation writes it: the same points as firmware/src/ui/splash.cpp, one stroke weight.
# Each letter with when it starts and how long it takes to draw, in seconds.
LETTERS = (
    ('M88 85a26 26 0 1 1 -.1 0', 0.0, 0.7),
    ('M124 104L134 136L146 112L158 136L168 104', 0.6, 0.6),
    ('M190 76L190 130L198 137', 1.1, 0.4),
    ('M212 104L228 136L246 104L228 136L218 158L208 160', 1.5, 0.7),
)


def wordmark(x, y, scale, still=False):
    """"Owly" written by hand: already there, then again letter after letter every few seconds."""
    style = "".join(
        f"@keyframes w{i}{{0%,{start / 12 * 100:.2f}%{{stroke-dashoffset:1;opacity:0}}{start / 12 * 100 + .1:.2f}%{{opacity:1}}"
        f"{(start + lasts) / 12 * 100:.2f}%,96%{{stroke-dashoffset:0;opacity:1}}100%{{stroke-dashoffset:0;opacity:0}}}}"
        f".w{i}{{animation:w{i} 12s ease-in-out -4s infinite}}" for i, (_, start, lasts) in enumerate(LETTERS))
    strokes = "".join(f'<path class="w{i}" d="{d}" pathLength="1" stroke-dasharray="1 1"/>'
                      for i, (d, _, _) in enumerate(LETTERS))
    if still:
        style, strokes = "", "".join(f'<path d="{d}"/>' for d, _, _ in LETTERS)
    return (f'<style>{style}</style><g transform="translate({x} {y}) scale({scale}) translate(-62 -76)" fill="none" '
            f'stroke="{INK}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round">{strokes}</g>')


# The faces the owl goes through, two seconds each.
FACES = ("awake", "happy", "love", "wink", "music", "asleep", "dizzy", "surprised")


def jpeg(name):
    return "data:image/jpeg;base64," + base64.b64encode((IMAGES / "renders" / f"{name}.jpg").read_bytes()).decode()


def picture(first, x, y, size):
    """A render of the device, floating gently, whose owl changes its face. It starts with `first`."""
    shots = json.loads((IMAGES / "renders" / "owl-faces.json").read_text())["big" if size > 340 else "small"]
    (left, top, right, bottom), k = shots["box"], size / shots["side"]
    cut = "big" if size > 340 else "small"
    order = FACES[FACES.index(first):] + FACES[:FACES.index(first)]
    turn, whole = 2, 2 * len(order)
    style = (f"@keyframes face{{0%{{opacity:1}}{100 / len(order)}%,100%{{opacity:0}}}}"
             f".face{{opacity:0;animation:face {whole}s step-end infinite}}.face.first{{opacity:1}}")
    faces = ""
    for i, mood in enumerate(order):
        face, first_face = jpeg(f"owl-face-{mood}-{cut}"), "" if i else " first"
        faces += (f'<image class="face{first_face}" style="animation-delay:{i * turn - whole}s" x="{x + left * k:.1f}" '
                  f'y="{y + top * k:.1f}" width="{(right - left) * k:.1f}" height="{(bottom - top) * k:.1f}" href="{face}"/>')
    return (f'<style>{style}</style><g class="bob"><image x="{x}" y="{y}" width="{size}" height="{size}" '
            f'href="{jpeg("owl-device-" + cut)}"/>{faces}</g>')


BOB = ("@keyframes bob{0%,100%{transform:translateY(0)}50%{transform:translateY(-4px)}}.bob{animation:bob 4s ease-in-out infinite}"
       "@media (prefers-reduced-motion:reduce){*{animation:none!important}}")


def hero():
    w, h = 1200, 420
    dots = "".join(f'<circle cx="{640 + i * 34}" cy="376" r="11" fill="{c}"/>' for i, (_, c) in enumerate(THEMES))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" '
            f'aria-label="Owly, a desk pet that works with you">'
            f'<style>{BOB}</style><rect width="{w}" height="{h}" rx="32" fill="{PAPER}"/>'
            f'{picture("awake", 90, 8, 404)}{wordmark(636, 46, 2.2)}'
            f'<rect x="632" y="248" width="96" height="9" rx="4.5" fill="{THEMES[0][1]}"/>'
            f'{owlhand.write("A desk pet that works with you", 632, 302, min(26, 26 * 530 / owlhand.width("A desk pet that works with you", 26)), INK)}'
            f'{owlhand.write("Agents, phone, music, cards and a pet", 632, 342, 18, DIM)}'
            f'{dots}</svg>')


# The headings of the web page (docs/index.html), each a picture of the words with the words as its description.
HEADINGS = ("See it, approve it, steer it", "A pet with moods", "Plug your world into it", "Your phone, your music, your cards",
            "All on board", "Questions", "Build one")


def heading(text, cap):
    wide, high = owlhand.width(text, cap) + cap * 0.4, cap * 1.75
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {wide:.0f} {high:.0f}" width="{wide:.0f}" height="{high:.0f}">'
            f'{owlhand.write(text, cap * 0.2, cap * 1.22, cap, INK)}</svg>')


def title():
    """"Owly" alone is always the boot animation's four strokes."""
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 198 98" width="297" height="147">{wordmark(7, 6, 1, still=True)}</svg>'


def slug(text):
    return re.sub(r"[^a-z]+", "-", text.lower()).strip("-")


def divider():
    """A thin line of the theme colours, to separate the page's parts."""
    bars = "".join(f'<rect x="{342 + i * 88}" y="4" width="76" height="6" rx="3" fill="{c}"/>'
                   for i, (_, c) in enumerate(THEMES))
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 14" width="1200" height="14">{bars}</svg>'


# Every page that wears a header: its file, the line under the title, its colour and the owl's face.
# Agent instructions, issue forms and the legal notices stay plain.
PAGES = {
    "CHANGELOG.md": ("What is new in each version", 1, "happy"),
    "CODE_OF_CONDUCT.md": ("How we treat each other", 4, "happy"),
    "CONTRIBUTING.md": ("Your first change, and every one after", 3, "love"),
    "CONTRIBUTORS.md": ("The people who make Owly", 4, "love"),
    "GOVERNANCE.md": ("Who decides, and how", 2, "awake"),
    "SECURITY.md": ("Reporting a problem in private", 0, "awake"),
    "SUPPORT.md": ("Where to ask", 5, "happy"),
    "design/README.md": ("Colours, grid and type, taken from the code", 4, "awake"),
    "docs/ARCHITECTURE.md": ("Layers, and what may use what", 2, "awake"),
    "docs/AUTOMATION.md": ("Trigger things, and be told things", 1, "wink"),
    "docs/COMMUNITY.md": ("Share what you made", 4, "love"),
    "docs/DECISIONS.md": ("What was chosen, and why", 2, "awake"),
    "docs/DESIGN.md": ("How Owly looks, and why", 3, "happy"),
    "docs/ENGINEERING.md": ("Tests, review and what stays stable", 5, "awake"),
    "docs/EXTENDING.md": ("Scripts, apps, themes and drivers", 1, "wink"),
    "docs/FEATURES.md": ("The full list, and what has been tried", 3, "happy"),
    "docs/HARDWARE.md": ("The board, and what each part does", 2, "awake"),
    "docs/LANGUAGES.md": ("Ten languages, and how to add one", 4, "happy"),
    "docs/OWL.md": ("Every face, and what brings it out", 0, "love"),
    "docs/PORTING.md": ("Bring Owly to a board you own", 1, "wink"),
    "docs/PROTOCOL.md": ("The messages Owly speaks", 2, "awake"),
    "docs/README.md": ("Find the page you need", 3, "happy"),
    "docs/RELEASE.md": ("The checklist before a version goes out", 0, "awake"),
    "docs/RELIABILITY.md": ("How it stays up, and what is unproven", 5, "awake"),
    "docs/ROADMAP.md": ("What we would like to build", 3, "wink"),
    "docs/SCREENS.md": ("The whole interface, screen by screen", 1, "love"),
    "docs/TESTING.md": ("Try it, and tell us", 1, "happy"),
    "docs/TROUBLESHOOTING.md": ("When something does not work", 0, "wink"),
    "docs/USER_GUIDE.md": ("Everything about using your Owly", 3, "happy"),
    "docs/learn/README.md": ("Seven short programs, from hello to a pet", 4, "love"),
}
NO_FOOTER = {"CHANGELOG.md"}  # the release page is made from its sections, and a footer would end up there
FOOTER = "<!-- owly:footer -->"


def header(title, line, colour, mood):
    accent = THEMES[colour][1]
    dots = "".join(f'<circle cx="{1150 - i * 26}" cy="34" r="7" fill="{c}"/>' for i, (_, c) in enumerate(reversed(THEMES)))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 200" width="1200" height="200" role="img" aria-label="{title}">'
            f'<style>{BOB}</style><rect width="1200" height="200" rx="28" fill="{PAPER}"/>'
            f'{picture(mood, 56, 14, 172)}{dots}{wordmark(1052, 130, .62)}'
            f'{owlhand.write(title, 304, 98, min(46, 46 * 640 / owlhand.width(title, 46)), INK)}'
            f'<rect x="302" y="118" width="72" height="7" rx="3.5" fill="{accent}"/>'
            f'{owlhand.write(line, 304, 160, min(21, 21 * 800 / owlhand.width(line, 21)), DIM)}</svg>')


def dress(path, line, colour, mood):
    """Gives a page its header in place of the plain title, and the links at its foot. Running it again changes nothing."""
    page = ROOT / path
    text = page.read_text(encoding="utf-8")
    slug = path[:-3].replace("/", "-").replace("_", "-").lower()
    up = "../" * path.count("/")
    head = re.search(r'^# (.+)$|^<h1 align="center"><img src="[^"]+" alt="([^"]+)"', text, re.M)
    title = head.group(1) or head.group(2)
    (OUT / "pages" / f"{slug}.svg").write_text(header(title, line, colour, mood) + "\n", encoding="utf-8")
    if head.group(1):
        image = f'<h1 align="center"><img src="{up}docs/images/brand/pages/{slug}.svg" alt="{title}" width="100%"></h1>'
        text = text[:head.start()] + image + text[head.end():]
    text = text.split(FOOTER)[0].rstrip() + "\n"
    if path not in NO_FOOTER:
        links = " &nbsp;·&nbsp; ".join(f'<a href="{up}{target}">{name}</a>' for name, target in (
            ("Owly", "README.md"), ("All pages", "docs/README.md"), ("User guide", "docs/USER_GUIDE.md"),
            ("Community", "docs/COMMUNITY.md"), ("Contribute", "CONTRIBUTING.md")))
        text += (f'\n{FOOTER}\n<p align="center"><img src="{up}docs/images/brand/divider.svg" width="100%" alt=""></p>\n'
                 f'<p align="center">{links}</p>\n')
    page.write_text(text, encoding="utf-8")


def main():
    (OUT / "pages").mkdir(parents=True, exist_ok=True)
    for path, look in PAGES.items():
        dress(path, *look)
    (OUT / "words").mkdir(exist_ok=True)
    (OUT / "words" / "owly.svg").write_text(title() + "\n", encoding="utf-8")
    for text in HEADINGS:
        (OUT / "words" / f"{slug(text)}.svg").write_text(heading(text, 24) + "\n", encoding="utf-8")
    for name, svg in (("hero", hero()), ("divider", divider())):
        (OUT / f"{name}.svg").write_text(svg + "\n", encoding="utf-8")
        print(f"wrote docs/images/brand/{name}.svg ({len(svg) // 1024} KB)")


if __name__ == "__main__":
    main()
