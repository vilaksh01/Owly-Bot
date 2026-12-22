# Design guidelines

Owly's look is small and strict on purpose. A 320 x 240 screen that fits in a pocket has no room for
decoration, and every person who picks one up should find the same thing in the same place. These
pages are the contract; [`design/`](../design) holds the numbers, written from the firmware itself.

## The rules

They are the six lines at the top of [`ui_kit.h`](../firmware/src/ui/ui_kit.h):

1. **One screen answers one question within a second.**
2. **Touch targets are at least 44 px.**
3. **One brand colour.** The accent means "look here"; everything else is neutral. Green is kept for the
   two things every phone uses it for: charging and answering a call.
4. **Destructive things need a hold**; saying no is one tap.
5. **Every touch answers at once.**
6. **Back is always in the same place:** the arrow at the top left.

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

The theme has one accent and neutrals. Anything that has colours of its own (a card) makes them the way a
designer would, not from a list of hex codes: a **hue** at fixed **lightness and chroma steps** in OKLCH
([`core/colour.h`](../firmware/src/core/colour.h)), so that nine hues in a light or a dark tone agree with one
another and read the same. Words on paper are at least 7:1, small marks and the accent at least 4.5:1, and every
palette is checked in the tests. A new palette changes the hue only.

## Drawing for a small screen

The screen is drawn by a small processor, so what is cheap to draw is part of the design:

- **Flat colours.** No blending, no clipping masks, no shadows. A rounded card is one filled shape with its marks
  placed inside it.
- **Few objects.** A screen builds in well under 80 ms; the firmware prints any page that takes longer
  (`ui: page N took M ms to build`). A long list is grouped, or filtered by a search, not drawn whole.
- **Redraw only what moves.** An animation invalidates its own corner, not the screen.
- **Words that fit.** A number or an address is never scrolled or cut in the middle: it is set in the largest size
  that holds it, broken only at a space, an @ or a slash ([`core/text_fit.h`](../firmware/src/core/text_fit.h)).
- **Nothing the screen can say by itself.** No notes under a switch that explain what the switch is called.

## Words

- Short. A button is one or two words; a line of help is a few more.
- The words phones use: **Settings**, **Back**, **Delete**, **Wi-Fi**, **Bluetooth**.
- Every word goes through one table, so every word needs its nine translations
  ([LANGUAGES.md](LANGUAGES.md)).
- No instructions that the screen can show instead: a lit key is on, a dim one is off.

## Motion and feedback

A touch is answered on the same frame (colour change, then the action). Pages slide with the finger on
the apps that drag; the battery saver turns the slide off. The side lights and the hoots belong to the
owl, and are not used to decorate other screens.

## Codes people scan

A card's code is always **dark on light**, at least 4.5:1 contrast, drawn in whole pixels per module and
never inverted, whatever look or theme is chosen ([`core/cards.h`](../firmware/src/core/cards.h),
tested). A new look must pass the same test.

## Changing it

Everything here can change. These are guidelines that keep a thing used all day feeling the same from screen
to screen, not a wall. If you have a better answer, we want it.

**Just do it**, with a picture in your pull request: apps, screens for new things, wallpapers, screensavers,
owl moods and clothes, languages, card templates and palettes, themes (add to the end of the table), Lua apps.

**Talk first, because it touches every screen:** the grid, the six rules, the accent, where Back is, the home
screen's layout, the fonts, the names of things people already know. Open an issue or a draft pull request, say
what is wrong with the present one, and show a before and after in a dark theme and on e-paper, with `audit`
run on every screen it touches. If it is better, it goes in. If it is not what we would choose, we will say why,
and you can always keep it in your own build.

## Credit

Add your name where you made something ([ATTRIBUTION.md](ATTRIBUTION.md)).
