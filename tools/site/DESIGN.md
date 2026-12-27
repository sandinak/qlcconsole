# qlcconsole.org design

The look of the site's own parts: the front page (`home.html`), the top
bar and the footer (`HEADER` / `FOOTER` in `load.py`). Inner pages are
still the theme's (twentytwentyfive) with `STYLE` from build.py.

**Idea:** the stage at night. Charcoal bands where the app's dark
screenshots sit, white bands for reading, and one amber taken from the
lamp in the logo for the action and the few marks that matter.

| Token | Value | Role |
|---|---|---|
| stage | `#16181c` | hero, "call GO" band, top bar, footer |
| stink / stsoft | `#f1efe9` / `#b4b7bd` | text / quiet text on stage |
| bg / alt | `#ffffff` / `#f4f4f2` | reading bands |
| ink / soft | `#16181c` / `#4f545c` | text / quiet text on light |
| line | `#dcdcd8` | borders on light |
| link | `#2454c4` | links on light (`#ffc27a` on stage) |
| amber | `#ff9f2e` (hover `#ffb257`) | primary button, step tags, check marks, focus ring |
| amberink | `#1b1206` | text on amber |

- **Type:** Manrope (the theme's, served by the site: no third-party
  fonts). Titles 800, h1 34-54 px, h2 28-40 px, h3 21 px; body 17 px,
  lede 18-21 px; nothing under 14 px.
- **Space:** bands pad 44-96 px tall, gutters max(5vw, 16px), content
  max 1240 px.
- **Shape:** radius 10 px buttons, 12 px screenshots and panels, pills
  999 px. One shadow, under screenshots.
- **Buttons:** primary = amber fill; secondary = 2 px outline in the
  text colour. 48 px tall. One primary per band.
- **Pictures:** real screenshots from the app only, framed as `.shot`;
  first one eager, the rest `loading="lazy"`. No stock art, no emoji.
- **Light only:** the site doesn't follow the OS dark mode (the theme
  doesn't); the stage bands give it its dark.
- Copy: every claim from README.md or a release post. No invented
  numbers, quotes or users.
