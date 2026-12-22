#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""Writes the animated art of the README and the other pages into docs/images/brand, and puts each page's header and
footer in place.

The owl uses the proportions of firmware/src/ui/owl_face.cpp and the theme colours of ui_kit.cpp. The screens are the
real captures in docs/images, embedded, because GitHub does not let an SVG load other files. Run it again after the
screenshots change:

    python3 tools/brand.py
"""
import base64
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IMAGES = ROOT / "docs" / "images"
OUT = IMAGES / "brand"

THEMES = [("Signal", "#F0342B"), ("Tangerine", "#FF7A1A"), ("Ocean", "#1E8BFF"), ("Violet", "#8B5CF6"),
          ("Sakura", "#E0457B"), ("Forest", "#4CC38A")]
INK, PANEL, RIM, WHITE, PUPIL, TEXT, DIM = "#0B0B10", "#15151C", "#2A2A33", "#F4F2EC", "#141418", "#FFFFFF", "#A6A6B4"
FONT = "ui-rounded, 'SF Pro Rounded', 'Segoe UI', system-ui, -apple-system, sans-serif"


def colour_cycle(name, prop, seconds):
    """Keyframes that step through the theme colours, holding each."""
    share = 100 / len(THEMES)
    steps = "".join(f"{i * share:.2f}%,{(i + 1) * share - 4:.2f}%{{{prop}:{c}}}" for i, (_, c) in enumerate(THEMES))
    return f"@keyframes {name}{{{steps}100%{{{prop}:{THEMES[0][1]}}}}}.{name}{{animation:{name} {seconds}s infinite}}"


def eye(x, y):
    """One open eye: rim, white, iris, pupil and the light in it."""
    return (f'<circle cx="{x}" cy="{y}" r="60" fill="{RIM}"/><circle cx="{x}" cy="{y}" r="52" fill="{WHITE}"/>'
            f'<g class="look"><circle cx="{x}" cy="{y}" r="30" class="iris" fill="{THEMES[0][1]}"/>'
            f'<circle cx="{x}" cy="{y}" r="17" fill="{PUPIL}"/><circle cx="{x + 8}" cy="{y - 10}" r="6" fill="#fff"/></g>')


def heart(x, y):
    return (f'<circle cx="{x}" cy="{y}" r="52" fill="{WHITE}"/><g class="iris" fill="{THEMES[0][1]}">'
            f'<circle cx="{x - 10}" cy="{y - 6}" r="12"/><circle cx="{x + 10}" cy="{y - 6}" r="12"/>'
            f'<path d="M{x - 21} {y - 1}H{x + 21}L{x} {y + 23}Z"/></g>')


def arch(x, y):
    """A shut, happy eye."""
    return f'<path d="M{x - 35} {y + 6}Q{x} {y - 32} {x + 35} {y + 6}" fill="none" stroke="{WHITE}" stroke-width="9" stroke-linecap="round"/>'


def beak(x, y):
    return (f'<path class="iris" fill="{THEMES[0][1]}" d="M{x - 17} {y + 9}Q{x - 17} {y} {x} {y}Q{x + 17} {y} {x + 17} {y + 9}'
            f'Q{x + 12} {y + 32} {x} {y + 42}Q{x - 12} {y + 32} {x - 17} {y + 9}Z"/>'
            f'<path fill="#000" opacity=".26" d="M{x} {y}Q{x + 17} {y} {x + 17} {y + 9}Q{x + 12} {y + 32} {x} {y + 42}Z"/>')


def owl():
    """The face, taking turns through awake, happy and in love, drawn around (0, 0)."""
    l, r = -74, 74
    return (f'<g class="bob">'
            f'<g class="awake"><g class="blink">{eye(l, 0)}{eye(r, 0)}</g></g>'
            f'<g class="happy">{arch(l, 0)}{arch(r, 0)}</g>'
            f'<g class="love">{heart(l, 0)}{heart(r, 0)}</g>'
            f'{beak(0, 30)}</g>')


# The word as the boot animation writes it: the same points as firmware/src/ui/splash.cpp, one stroke weight.
# Each letter with when it starts and how long it takes to draw, in seconds.
LETTERS = (
    ('M88 85a26 26 0 1 1 -.1 0', 0.0, 0.7),
    ('M124 104L134 136L146 112L158 136L168 104', 0.6, 0.6),
    ('M190 76L190 130L198 137', 1.1, 0.4),
    ('M212 104L228 136L246 104L228 136L218 158L208 160', 1.5, 0.7),
)


def wordmark(x, y, scale):
    """"Owly" written by hand, letter after letter, again every few seconds."""
    style = "".join(
        f"@keyframes w{i}{{0%,{start / 12 * 100:.2f}%{{stroke-dashoffset:1;opacity:0}}{start / 12 * 100 + .1:.2f}%{{opacity:1}}"
        f"{(start + lasts) / 12 * 100:.2f}%,96%{{stroke-dashoffset:0;opacity:1}}100%{{stroke-dashoffset:0;opacity:0}}}}"
        f".w{i}{{animation:w{i} 12s ease-in-out infinite}}" for i, (_, start, lasts) in enumerate(LETTERS))
    strokes = "".join(f'<path class="w{i}" d="{d}" pathLength="1" stroke-dasharray="1 1"/>'
                      for i, (d, _, _) in enumerate(LETTERS))
    return (f'<style>{style}</style><g transform="translate({x} {y}) scale({scale}) translate(-62 -76)" fill="none" '
            f'stroke="#F5F3EE" stroke-width="9" stroke-linecap="round" stroke-linejoin="round">{strokes}</g>')


def hero():
    w, h = 1200, 420
    style = (
        colour_cycle("iris", "fill", 24) + colour_cycle("accent", "fill", 24)
        + "@keyframes blink{0%,44%,50%,100%{transform:scaleY(1)}47%{transform:scaleY(.06)}}"
          ".blink{animation:blink 4s infinite;transform-origin:0 0}"
          "@keyframes look{0%,20%{transform:translate(0,0)}30%,45%{transform:translate(12px,-3px)}"
          "55%,70%{transform:translate(-12px,3px)}80%,100%{transform:translate(0,0)}}.look{animation:look 8s infinite}"
          "@keyframes bob{0%,100%{transform:translateY(0)}50%{transform:translateY(-7px)}}.bob{animation:bob 4s ease-in-out infinite}"
          "@keyframes awake{0%,58%{opacity:1}60%,98%{opacity:0}100%{opacity:1}}.awake{animation:awake 12s infinite}"
          "@keyframes happy{0%,58%{opacity:0}60%,76%{opacity:1}78%,100%{opacity:0}}.happy{opacity:0;animation:happy 12s infinite}"
          "@keyframes love{0%,78%{opacity:0}80%,97%{opacity:1}99%,100%{opacity:0}}.love{opacity:0;animation:love 12s infinite}"
          "@keyframes twinkle{0%,100%{opacity:.15}50%{opacity:.9}}.star{animation:twinkle 3s ease-in-out infinite}"
          "@media (prefers-reduced-motion:reduce){*{animation:none!important}}")
    stars = "".join(
        f'<circle class="star" cx="{x}" cy="{y}" r="{r}" fill="{THEMES[i % len(THEMES)][1]}" style="animation-delay:{i * .37:.2f}s"/>'
        for i, (x, y, r) in enumerate([(70, 70, 4), (130, 350, 3), (520, 40, 3), (610, 380, 4), (1140, 60, 4),
                                       (1090, 360, 3), (980, 30, 2), (40, 220, 2), (690, 70, 2), (1170, 220, 3)]))
    dots = "".join(f'<circle cx="{640 + i * 34}" cy="376" r="11" fill="{c}"/>' for i, (_, c) in enumerate(THEMES))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" '
            f'aria-label="Owly, a pocket companion with an owl on it" font-family="{FONT}">'
            f'<style>{style}</style><rect width="{w}" height="{h}" rx="32" fill="{INK}"/>{stars}'
            f'<rect x="100" y="70" width="420" height="280" rx="56" fill="{PANEL}" stroke="{RIM}" stroke-width="3"/>'
            f'<g transform="translate(310 188) scale(1.12)">{owl()}</g>'
            f'{wordmark(636, 46, 2.2)}'
            f'<rect class="accent" x="632" y="248" width="96" height="9" rx="4.5" fill="{THEMES[0][1]}"/>'
            f'<text x="630" y="300" font-size="31" font-weight="600" fill="{TEXT}">The little owl for your desk and pocket</text>'
            f'<text x="630" y="340" font-size="23" fill="{DIM}">Coding agents · Phone · Music · Cards · A pet that reacts</text>'
            f'{dots}</svg>')


def data(name):
    return "data:image/png;base64," + base64.b64encode((IMAGES / f"{name}.png").read_bytes()).decode()


def device(x, y, glow, names, delay):
    """A Core2 in outline around real captures that take turns, with its three touch circles."""
    seconds = 4 * len(names)
    shots = "".join(
        f'<image class="s{len(names)}" style="animation-delay:{i * 4 + delay - seconds}s" x="16" y="16" width="320" '
        f'height="240" href="{data(n)}"/>' for i, n in enumerate(names))
    circles = "".join(f'<circle cx="{96 + i * 80}" cy="282" r="9" fill="none" stroke="#55555F" stroke-width="2.5"/>'
                      for i in range(3))
    return (f'<g transform="translate({x} {y})"><rect x="-6" y="-6" width="364" height="320" rx="34" fill="{glow}" opacity=".28"/>'
            f'<rect width="352" height="308" rx="28" fill="#1C1C24" stroke="#3A3A46" stroke-width="2"/>'
            f'<rect x="14" y="14" width="324" height="244" rx="6" fill="#000"/>'
            f'<image x="16" y="16" width="320" height="240" href="{data(names[0])}"/>{shots}{circles}</g>')


def screens():
    w, h = 1200, 392
    # A clean cut from one screen to the next: a cross-fade would print one screen over another.
    frames = "@keyframes s3{0%,33.32%{opacity:1}33.34%,100%{opacity:0}}.s3{opacity:0;animation:s3 12s infinite}"
    body = (device(36, 40, "#8B5CF6", ["claude-ask", "claude-chain", "claude-limits"], 0)
            + device(424, 40, "#E0457B", ["pet", "meet", "card"], 1)
            + device(812, 40, "#FF7A1A", ["home", "weather", "apps"], 2))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" '
            f'aria-label="Owly showing coding agents, the pet, and everyday screens">'
            f'<style>{frames}@media (prefers-reduced-motion:reduce){{*{{animation:none!important}}}}</style>'
            f'<rect width="{w}" height="{h}" rx="32" fill="{INK}"/>{body}</svg>')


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
    l, r = -74, 74
    if mood == "happy":
        eyes = arch(l, 0) + arch(r, 0)
    elif mood == "love":
        eyes = heart(l, 0) + heart(r, 0)
    elif mood == "wink":
        eyes = f'<g class="blink">{eye(l, 0)}</g>{arch(r, 0)}'
    else:
        eyes = f'<g class="blink">{eye(l, 0)}{eye(r, 0)}</g>'
    face = (eyes + beak(0, 30)).replace(THEMES[0][1], accent)
    style = ("@keyframes blink{0%,44%,50%,100%{transform:scaleY(1)}47%{transform:scaleY(.06)}}"
             ".blink{animation:blink 4s infinite;transform-origin:0 0}"
             "@keyframes bob{0%,100%{transform:translateY(0)}50%{transform:translateY(-5px)}}.bob{animation:bob 4s ease-in-out infinite}"
             "@media (prefers-reduced-motion:reduce){*{animation:none!important}}")
    dots = "".join(f'<circle cx="{1150 - i * 26}" cy="34" r="7" fill="{c}"/>' for i, (_, c) in enumerate(reversed(THEMES)))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 200" width="1200" height="200" font-family="{FONT}">'
            f'<style>{style}</style><rect width="1200" height="200" rx="28" fill="{INK}"/>'
            f'<rect x="28" y="24" width="232" height="152" rx="34" fill="{PANEL}" stroke="{RIM}" stroke-width="3"/>'
            f'<g transform="translate(144 88) scale(.6)"><g class="bob">{face}</g></g>{dots}{wordmark(1052, 130, .62)}'
            f'<text x="300" y="100" font-size="54" font-weight="800" fill="{TEXT}" letter-spacing="-1">{title}</text>'
            f'<rect x="302" y="118" width="72" height="7" rx="3.5" fill="{accent}"/>'
            f'<text x="300" y="160" font-size="26" fill="{DIM}">{line}</text></svg>')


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
    for name, svg in (("hero", hero()), ("screens", screens()), ("divider", divider())):
        (OUT / f"{name}.svg").write_text(svg + "\n", encoding="utf-8")
        print(f"wrote docs/images/brand/{name}.svg ({len(svg) // 1024} KB)")


if __name__ == "__main__":
    main()
