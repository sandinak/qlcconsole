# qlcconsole Web Editor

A page that opens a qlcconsole show file (`.qlcc`, or a QLC+ `.qxw`) in the
browser, edits a defined part of it and saves it back, for school-managed
Chromebooks that can not run the app. The plan, the subset and the phases:
[docs/design/WEB_EDITOR.md](../docs/design/WEB_EDITOR.md).

This is **phases 1-5** laid out as the app (board Q405 A): the core (open,
save in place, offline, the fixture library packed for the page) and two
tabs along the bottom, as the app's: **Fixtures** (the Fixture Manager's
list: patch by universe, Fixture Groups; Fixture Properties, Add Fixture,
the group editor) and **Show Tree** (the Library, the Show, the Workbench:
cues, layers as group x palette chips, palettes). Each tab is registered
with `src/pages.js` and edits through the one `Session` (`src/session.js`),
so there is one undo for both. The phases after them build on the API
below.

Needs **node 20 or later** to build and test (`brew install node`,
`sudo apt install nodejs`, or https://nodejs.org). The page itself needs
no node: it is static files, no framework, nothing from a CDN.

## Build, run, test

```sh
node webeditor/tools/build.mjs        # -> webeditor/dist/ (never committed)
node webeditor/tools/serve.mjs        # http://localhost:8080/
cd webeditor && npm test              # the node tests (no npm packages needed)
```

`dist/` holds the page's files from `src/`, `fixtures/index.json` and
`fixtures/defs/<maker>/<file>.qxf.gz` (packed from `resources/fixtures` by
`tools/pack-fixtures.mjs`), and `sw.js` with its version and file list. A
service worker needs http(s): open the page through `serve.mjs`, not as a
file.

In the gate, `engine/test/webeditor` (WebEditor_Test) runs the node tests
and the contract test: `tools/apply-edits.mjs` edits sample shows with the
page's own code, then the engine opens the result as the app does, checks
the edits took and that nothing else moved, saves and opens it again. It
finds node on PATH, in /opt/homebrew/bin, /usr/local/bin or /usr/bin, or at
`QLC_NODE`; without node 20+ it **fails** and says how to install it.

## Try it locally

```sh
git checkout feat/web-editor-patch      # a branch of the repo; needs node 20+
node webeditor/tools/build.mjs          # webeditor/dist/ (packs the 1,792 fixtures; ~20 s)
node webeditor/tools/serve.mjs          # http://localhost:8080/
```

Hosted: <https://qlcconsole.org/edit/> (published with `tools/site/publish-webeditor.sh`).

Open <http://localhost:8080/> in Chrome (or Safari on an iPad: same network,
`http://<this computer's address>:8080/`; a service worker needs http, so
the offline copy installs only on localhost or https). **Open…**, pick a
`.qlcc` (`test-workspaces/PadBench.qlcc` is a small one), then:

- **Show Tree** (the tab it opens on): click a cue in the Show, or move with
  the arrow keys (→ opens, ← closes). The Workbench shows its number, name,
  fade, hold and note, its layers, and for the layer picked its groups and a
  row of palette chips per look: click one to set it, × to take it off.
  **+ Cue List**, **+ Cue**, **+ Layer**, **Delete** (or ⌫) in the toolbar.
  Click a palette or a group in the Library to edit it; **+ Palette** makes
  one. ⌘F goes to the Library's filter, F2 to the selection's name.
- **Fixtures**: the patch by universe (Name, Universe, Address, Make /
  model). Click a fixture to rename or move it (an overlap is said before
  Save works); **Delete…** warns when groups, cues or scenes use it. **Add
  Fixture…**: search the library (try "slimpar"), pick a mode, the next free
  address is filled in, **Add**. **+ Group**, then name it, give it a folder,
  add and order its fixtures. Addresses and universes are 1-based, as in the
  app.
- **Undo** / **Redo** (or Ctrl/Cmd+Z, Shift+Z) go back through the session's
  steps (40); **Save** (Ctrl/Cmd+S) writes the file in place where the browser
  allows it, else downloads it. Open the saved file in qlcconsole: it bakes the
  edited Show Tree once and says so in the footer.

The actions are `src/patch.js`, `src/groups.js`, `src/cues.js`,
`src/palettes.js` (no DOM: what the tests and `apply-edits` call: `{"op":
"patch.add"}`, `group.create`, ...). A member of a group is a whole fixture
(all its heads, in the first free cells as the app places them); the
head-layout grid is phase 5b. Deleting a group a cue plays leaves the cue's
layer naming a missing group: the app's bake drops it, and the page asks
first.

## Files

| File | What |
|---|---|
| `src/xmldoc.js` | The XML document that edits in place (below) |
| `src/show.js` | The show on top of it: fixtures, groups, palettes, the Show Tree, ids, the EditedBy mark, embedded definitions |
| `src/edits.js` | Edits as JSON data (what apply-edits and the gate test drive) |
| `src/library.js` | The packed fixture library in the page |
| `src/units.js` | Lengths in the Units setting, feet and inches by default |
| `src/patch.js`, `src/groups.js` | The Patch and Groups actions |
| `src/session.js`, `src/pages.js` | The one undo (the show's bytes per step) and the page registry every page uses |
| `src/cuenumbers.js` | Cue numbers: the app's rules (compare, between, insert, S.P.II sections), ported |
| `src/cues.js` | Phase 4: the tree as a model; add, set, number, move, renumber, delete cues; layers (group x palette), Release |
| `src/palettes.js` | Phase 5: palette values as the app writes them; create, edit, rename, folder; aim stage points |
| `src/cueedits.js` | The cue / layer / palette edits as data (`cue.add`, `layer.look`, `palette.add`...), run by `edits.js`; `"$N"` is the id edit N made |
| `src/session.js` | Session undo / redo (bytes before each step; a failed step is rolled back) |
| `src/pages.js`, `ui.js`, `tree.js` | The tabs along the bottom (a tab registers itself with `registerPage`; `ctx.act(label, fn)` is one undoable step), DOM helpers, the app's tree view (columns, disclosure, keys) |
| `src/showtreeview.js` | The Show Tree tab: Library, Show, Workbench (a cue, its layers and palette chips; a list; a production) |
| `src/fixturesview.js` | The Fixtures tab: the Fixture Manager's list, Fixture Properties, Add Fixture |
| `src/paletteeditor.js`, `src/groupeditor.js` | A palette and a group in the editor pane (used by both tabs) |
| `src/icons.js` | The app's icons: its painted ones (ItemIcons) as SVG, its PNGs (copied from `resources/icons/png` by the build) |
| `src/app.js`, `index.html`, `styles.css`, `sw.js`, `manifest.webmanifest` | The page shell: toolbar, status bar, the app's colours (light, and its Blue theme for dark) |
| `tools/build.mjs`, `pack-fixtures.mjs`, `serve.mjs`, `apply-edits.mjs` | Build, library pack, local server, headless edits |
| `test/*.test.mjs` | node:test tests |

## How a file stays byte-identical

The page never re-serializes a show from a model. `XmlDoc` keeps the file's
text as it came and a tokenizer records, for every element, where its
pieces are in that text: the start tag, each attribute's name and value, the
content, the end tag. An edit replaces only the characters it changes (one
attribute value, one element's text, one new element's range, one removed
element's line) and moves the offsets after it. Whitespace, attribute order
and quotes, entities, CDATA, comments, the DOCTYPE and every element the
page does not know are therefore never touched. With no edit, `toBytes()`
returns the very bytes that were opened; after an edit the text is encoded
as UTF-8 again, which gives back the same bytes for every untouched
character (the file is opened as strict UTF-8, its BOM kept). The tests
check that every sample show saves identical, that an edit changes only its
element's bytes, and that the kept offsets always equal a fresh parse.

New elements are written the way the app writes them (QXmlStreamWriter's
escaping), indented like their siblings, with the file's own line ending.

## The API the later phases use

```js
import { Show, sha256Hex } from './show.js';
const show = new Show(bytes, 'My Show.qlcc');
show.fixtures(); show.fixtureGroups(); show.palettes();       // Engine's own children
show.productions(); show.cueLists(); show.cues(); show.layers(); show.looks();
show.fixtureById(3); show.groupById(0); show.paletteById(12);
el.attr('Name'); el.setAttr('Name', 'x'); el.removeAttr('Note');
el.childText('Address'); el.setChildText('Address', '40'); el.text(); el.setText('...');
show.doc.insert(parent, { name: 'Look', attrs: [['Key', 'Colour'], ['Palettes', '9']] },
                { after: el } /* or { before: el }, or last */);
el.remove();
show.addFixture({...}); show.addFixtureGroup({...}); show.addPalette({...});
show.newFixtureId(); show.newGroupId(); show.newPaletteId(); show.newTreeId();
show.insertTreeNode(cueList, { name: 'Cue', attrs: [['Number', '6'], ['Name', 'Top']] });  // ids from NextId
show.markTreeEdited();          // set by the API itself; for anything done another way
show.generatedFunctionIds();
show.embedDefinition({ manufacturer, model, file, bytes, sha256 });
show.toBytes();
```

Things to know:

- **Definitions vs references.** A `<Palette ID=../>` or `<FixtureGroup
  ID=../>` inside a `<Function>` is a reference; the definitions are
  `Engine`'s own children. `show.palettes()` etc. return only definitions.
- **Ids.** Groups, palettes and functions get the first free id from 0, as
  `Doc::create*Id()`. A fixture gets the first free id at or above the
  file's last fixture's: the app would take the lowest free id from 0, but
  the page picks higher on purpose, because a venue's house fixtures in a
  `*.venues.xml` sidecar reserve ids the page can not see. Taken: the
  patch's, staged and in-file venue house fixtures' ids, never an effect's
  `<Fixture>` reference.
  `newTreeId()` takes `ShowTree NextId`, raised over every id in the tree,
  and moves NextId on.
- **EditedBy.** Any change inside `Engine > ShowTree`, or to a palette, a
  fixture or a group (what the tree's layers play: a fixture's mode and
  address, a group's members and heads), or one of those added or removed,
  sets `<ShowTree EditedBy="web">`, so the app bakes the tree when it opens
  the file (phase 0). A mark already there is never removed or changed:
  the app keeps it through a save when it could not rebuild a damaged
  show, and only the app clears it. The page never writes generated scenes, collections or chasers:
  `Show` refuses (throws, nothing changed) any edit to a function listed
  in `<ShowTree><Generated>`, to a function inside the tree, to the
  `<Generated>` and `<InlinePalettes>` lists, removing the tree, Engine,
  the root, an inline palette or anything holding one of those, and any
  new `<Function>` (raw XML is parsed before it is judged).
  Existing cue, layer and list ids are never changed; `insertTreeNode`
  gives a new node (and its node children) ids from NextId and refuses a
  cue's `Collection` or a list's `Chaser`: the app's bake makes those.
- **Addresses** in `<Fixture><Address>` are 0-based (DMX address 1 is `0`);
  a page shows them 1-based.
- **Embedding.** `embedDefinition` writes `<Embedded><FixtureDefinition
  Manufacturer Model File SHA256 From="web" Embedded>` with the `.qxf`'s
  exact bytes in CDATA, or base64 when CDATA can not hold them (a CR, `]]>`,
  a control character), as `ShowEmbedding::saveXML`. `<Embedded>` goes
  after `<Creator>`, before `<Engine>`. A definition the show already
  carries is left as it is. On a computer with the same library the app
  finds the copy identical and says nothing.
- **Every edit is all or nothing.** A new element is parsed on its own
  before a byte changes; an edit to an element already removed, or text set
  over a comment or CDATA, is refused. Characters XML can not hold are
  dropped (a lone surrogate becomes U+FFFD), names are checked.
- **addFixture** refuses an address outside 1-512 for its channels and an
  overlap in its universe (the app would drop the fixture).
- **`doc.changedByteRanges()`** lists the original byte ranges replaced and
  where they are in the saved file; apply-edits prints it and the gate test
  checks every other byte is the input's.
- **Lengths** go through `units.js` (`formatLength`, `parseLength`), never
  a hard-coded unit; storage stays millimetres.
- **Offline.** The shell and the library index are cached on install (from
  the network, not the HTTP cache); a definition is cached once fetched,
  kept across page versions until the library itself changes. A
  definition never fetched is not available offline. A new page version
  waits until the person reloads ("New version: reload" in the footer), so
  an open page never mixes two versions' files.

## Cues and palettes (phases 4 and 5)

Both pages edit through `cues.js` / `palettes.js`, which check everything
before the file changes and throw a sentence a person can read, so a
refusal changes nothing. What they keep to:

- **The tree only.** Tracking, Release/Untrack and what a cue plays are the
  app's: a layer's `Release` is the flag, nothing is computed. A new cue,
  list or layer gets ids from `NextId`, never a `Collection` or `Chaser`;
  an existing id is never changed; a cue moved in the list is the same
  element (same bytes, same ids) in its new place. `EditedBy="web"` is set
  by any change to the tree, a palette, a fixture or a group, or to a stage
  point an aim palette uses.
- **Numbers** follow `showtreenumbering.cpp`: digits and dots, compared part
  by part as numbers (0.0.4 < 0.0.4.5 < 0.0.5, 1.10 > 1.9); a typed number
  that is taken, or that a sub-cue's 4.1 holds, is refused; a typed number
  moves the cue to its place; a move numbers the cue between its new
  neighbours (D23) and renumbers nothing else; a new cue stays in its song
  under S.P.II (`ShowPartIteration`) or Hundreds; Renumber this level takes
  start and step. A cue with no Number answers to its position; it is
  numbered for good before cues move.
- **Left to the app:** deleting a cue that sub-cues, a song head, a script
  anchor or a hit's scope point at; a reusable cue's layers; a layer that
  plays fixtures, a set or a function; a look holding a cue's own (inline)
  palette. The page says so and changes nothing.
- **Palettes.** Colour `#rrggbb`, or `#rrggbbWWAAUV` (White, Amber, UV bytes;
  the 7-character form means "white from RGB" and stays that way until the
  extras are set by hand); dimmer and shutter 0-100 % shown, 0-255 stored;
  pan/tilt whole degrees; an aim palette is `StageTarget="id"` and the point
  is a `<StageTarget X Y Z>` in `Engine > Monitor`, which the **file stores
  in metres with three decimals** (a millimetre exactly); the page holds
  and shows millimetres in the Units setting. A point only this palette
  aims at moves in place; one anything else uses stays, and the palette gets
  a point of its own. Effect, gobo, zoom, beam, strobe and formation
  palettes are view-only. A folder is `Path="Palettes/<folder>"` with
  `Folders="1"`.
- **Undo** is per session: `Session.run` keeps the bytes from before each
  step (40 at most), so undo is exact, and a step that throws half way is put
  back whole.
- **Touch.** 44 px targets under a finger (`any-pointer: coarse`), the
  app's denser rows with a mouse; no hover-only action, no drag (move
  up/down buttons); a text field commits on change and the redraw waits
  until the pointer is up so the next tap is not lost; the focus stays on
  the element it was on (by id) across a redraw.
