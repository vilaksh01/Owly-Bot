<h1 align="center"><img src="../docs/images/brand/pages/docs-design.svg" alt="Design guidelines" width="100%"></h1>

A 320 x 240 screen has no room for decoration, so Owly keeps its look small and strict, and everything is in the same place
on every screen. This page is the contract. [`design/`](../design) holds the numbers, written from the firmware itself.

## The rules

They are the six lines at the top of [`ui_kit.h`](../firmware/src/ui/ui_kit.h):

1. One screen answers one question within a second.
2. Touch targets are at least 44 px.
3. One brand colour. The accent means "look here" and everything else is neutral, but for the apps' icons, which have a
   colour each. Green is kept for charging, answering a call, and a yes.
4. Destructive things need a hold. Saying no is one tap.
5. Every touch answers at once.
6. Back is always in the same place: the arrow at the top left.

## The grid

| | |
|---|---|
| Screen | 320 x 240 px |
| Margin | 8 px between the edge and anything you can press |
| Bottom | 232 px: no key reaches below it |
| Main key | 44 px high |
| Type | 12, 14, 16 and 20 px; digits at 40 px |

See [`design/grid.svg`](../design/grid.svg). Colours and type come from `pal` and `SIGNAL`, never a
literal, so that all eleven themes (dark, light and e-paper) work. [`design/themes.svg`](../design/themes.svg)
shows each theme's colours.

## Colour

The theme has one accent and neutrals. Anything with colours of its own, such as a card, makes them from a hue at fixed
lightness and chroma steps in OKLCH, not from a list of hex codes
([`core/look/colour.h`](../firmware/src/core/look/colour.h)), so the nine hues look alike in a light or a dark tone. Words on paper are at least 7:1, small marks and the accent at least 4.5:1, and every
palette is checked in the tests. A new palette changes the hue only.

### App icons

An app is found by its colour before its name is read, so each has a hue of its own on a round disc, with one object in white and
at most two details in another colour. The hues share their lightness and chroma ([`core/look/app_tone.h`](../firmware/src/core/look/app_tone.h)),
so they look like one set, and the object is at least 3:1 on its disc for every hue (tested). A new app picks a hue its
neighbours do not have, in [`ui/app_art.cpp`](../firmware/src/ui/app_art.cpp). A Lua app that names no colour gets one from its icon
or its name. On e-paper the icons are plain, and inside an app they stay in the theme's colours.

As bubbles, the apps lie on a honeycomb. They are full size around the middle and shrink towards the edges, closing up as
they do, so none overlap. The sums are in [`core/look/bubbles.cpp`](../firmware/src/core/look/bubbles.cpp). Each icon is drawn once
and then copied at its size, about 30 frames a second on a Core2. Most of a frame is the wire to the panel.

## Drawing for a small screen

The screen is drawn by a small processor, so what is cheap to draw is part of the design:

- Use flat colours. No blending (but for the ring of light), no clipping masks, no shadows. A rounded card is one filled shape with its marks
  placed inside it.
- Use few objects. Most screens build in under 80 ms, and the firmware prints any page that takes longer
  (`ui: page N took M ms to build`). A long list is grouped, or filtered by a search, not drawn whole.
- Redraw only what moves. An animation invalidates its own corner, not the screen.
- Make words fit. A number or an address is never scrolled or cut in the middle: it is set in the largest size
  that holds it, broken only at a space, an @ or a slash ([`core/text/text_fit.h`](../firmware/src/core/text/text_fit.h)).
- Do not explain what the screen already shows. No notes under a switch that explain what the switch is called.

## Words

- Short. A button is one or two words; a line of help is a few more.
- The words phones use: **Settings**, **Back**, **Delete**, **Wi-Fi**, **Bluetooth**.
- Every word goes through one table, so every word needs its nine translations
  ([LANGUAGES.md](LANGUAGES.md)).
- No instructions that the screen can show instead: a lit key is on, a dim one is off.

## Motion and feedback

A touch is answered on the same frame (colour change, then the action). Pages slide with the finger on
the apps that drag; the battery saver turns the slide off. The hoots belong to the owl, and are not used
on other screens.

### The light

Owly has one light: a ring that runs round the edge of the screen and on through the side lights, so that both show the same
moment ([`core/look/edge_light.h`](../firmware/src/core/look/edge_light.h)). It is the one place where colours blend, and it always means
something. Its colours are the theme's accent and its neighbours, or those of the song:

| Light | Means |
|---|---|
| Colours flowing round | An agent is working (on the Agents page only) |
| The accent, breathing | Something needs you |
| Green, rising | You said yes |
| Red, draining | You said no |
| One comet, in the app's colour | Something arrived |
| Colours that swell with your voice | The microphone is on (the side lights are red) |
| Pulses climbing the sides | Music, on the player page |
| A slow breath, on the side lights only | All is calm. It follows the owl's mood: quick when it plays, dim when it sleeps, pink in love, red when angry |

A frame takes 12.6 ms on a Core2 and only the edge is sent, so it runs at about 35 frames a second. Either battery saver turns it off, and so does
**Lights with screen on**. The side lights are drawn by a task of their own, 125 times a second, with steps finer than an LED has
([`core/look/lamp_light.h`](../firmware/src/core/look/lamp_light.h)), so a slow breath stays smooth while a page is being built. On battery, a light that would go on fades after eight seconds. E-paper has none. To see one, send
`edge work` over USB (or `ask`, `yes`, `no`, `news`, `voice`, `music`, `calm`), and `owl 7` for a mood.

## Codes people scan

A card's code is always **dark on light**, at least 4.5:1 contrast, drawn in whole pixels per module and
never inverted, whatever look or theme is chosen ([`core/data/cards.h`](../firmware/src/core/data/cards.h),
tested). A new look must pass the same test.

## Changing it

Everything here can change. These are guidelines that keep the screens alike, not a wall. If you have a better answer, we want to hear it.

You can just do it, with a picture in your pull request: apps, screens for new things, wallpapers, screensavers,
owl moods and clothes, languages, card templates and palettes, themes (add to the end of the table), Lua apps.

Talk first if it touches every screen: the grid, the six rules, the accent, where Back is, the home
screen's layout, the fonts, the names of things people already know. Open an issue or a draft pull request, say
what is wrong with the present one, and show a before and after in a dark theme and on e-paper, with `audit`
run on every screen it touches. If it is better, it goes in. If it is not what we would choose, we will say why,
and you can always keep it in your own build.

## Credit

Add your name where you made something ([CONTRIBUTING.md](../CONTRIBUTING.md#credit)).

<!-- owly:footer -->
<p align="center"><img src="../docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="../README.md">Owly</a> &nbsp;·&nbsp; <a href="../docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="../docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="../docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="../CONTRIBUTING.md">Contribute</a></p>
