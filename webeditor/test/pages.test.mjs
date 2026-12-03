// The Show Tree tab (Library | Show | Workbench) drawn under a tiny fake DOM,
// and its tree, keys and controls pressed as a person would.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { Show } from '../src/show.js';
import { Session } from '../src/session.js';
import { El, installDom } from './fakedom.mjs';
import { REPO, readBytes } from './helpers.mjs';

const win = installDom();
const { mountPages, registeredPages } = await import('../src/pages.js');
await import('../src/fixturesview.js');
const stv = await import('../src/showtreeview.js');
const cues = await import('../src/cues.js');
const pal = await import('../src/palettes.js');

function setup(file = 'PadBench.qlcc', show = null)
{
    stv.resetState();
    const session = new Session(show || new Show(readBytes(join(REPO, 'test-workspaces', file)), file));
    const messages = [];
    let pages = null;
    const ctx = {
        get show() { return session.show; },
        session,
        library: null,
        message: (t, e) => messages.push([t, !!e]),
        refresh: () => pages.refresh(),
        confirm: () => true,
        prompt: (t, v) => win.prompt(t, v),
        act(label, fn)
        {
            try { return session.run(label, fn); }
            catch (e) { messages.push([e.message, true]); pages.refresh(); return undefined; }
        },
    };
    const tabs = new El('nav'), host = new El('div'), toolbar = new El('span');
    pages = mountPages(tabs, host, ctx, { toolbar, start: 'showtree' });
    session.onChange(() => pages.refresh());
    const pane = (cls) => host.find((e) => e.className.split(' ').includes(cls));
    return { session, ctx, tabs, host, toolbar, pages, messages, pane,
             showSel: () => pane('showpane').selRow(), wb: () => pane('wbpane') };
}

const keyOf = (row) => row.attrs['data-key'];

test('the tabs register along the bottom: Fixtures, Show Tree', () => {
    const { tabs } = setup();
    assert.deepEqual(registeredPages().map((p) => p.id), ['fixtures', 'showtree']);
    assert.deepEqual(tabs.all((e) => e.tagName === 'BUTTON').map((b) => b.textContent), ['Fixtures', 'Show Tree']);
    assert.equal(tabs.find((e) => e.attrs.id === 'tab-showtree').attrs['aria-selected'], 'true');
});

test('Show Tree: the tree as the app shows it; the first cue is selected and in the Workbench', () => {
    const t = setup();
    const show = t.pane('showpane');
    // Productions > cue lists > cues, the app's numbering and names.
    const prods = cues.readTree(t.session.show).productions;
    assert.ok(show.byKey(`p:${prods[0].id}`));
    const list = prods[0].lists.find((l) => l.kind === 'cues');
    assert.ok(show.byKey(`l:${list.id}`).textContent.includes(list.name));
    assert.equal(show.keys('c:').length, list.cues.length);
    assert.equal(keyOf(t.showSel()), `c:${list.cues[0].id}`);
    assert.equal(t.showSel().textContent.startsWith(`${list.cues[0].number} ${list.cues[0].name}`), true);
    // The Workbench: the cue's title and its layers.
    assert.ok(t.wb().find((e) => e.className === 'cuetitle').textContent.includes(list.cues[0].name));
    assert.equal(t.wb().all((e) => e.className.startsWith('layer') && e.attrs.role === 'listitem').length, list.cues[0].layers.length);
    // The Library: groups and palettes, palettes under their type as the app's.
    const lib = t.pane('libpane');
    assert.ok(lib.byKey('lib:groups') && lib.byKey('lib:palettes') && lib.byKey('pf:Dimmer'));
    assert.equal(lib.keys('pal:').length >= 13, true);
});

test('Show Tree: arrows move the selection, right opens, left goes to the parent, Delete deletes', () => {
    const t = setup();
    const tree = () => t.pane('showpane').find((e) => e.attrs.role === 'tree');
    const first = keyOf(t.showSel());
    tree().dispatch('keydown', { key: 'ArrowDown' });
    const second = keyOf(t.showSel());
    assert.notEqual(second, first);
    // A cue with layers opens with →; → again goes to its first layer, ← back.
    const withLayers = cues.readTree(t.session.show).productions[0].lists.find((l) => l.kind === 'cues').cues.find((c) => c.layers.length > 0);
    t.pane('showpane').byKey(`c:${withLayers.id}`).click();
    tree().dispatch('keydown', { key: 'ArrowRight' });
    assert.equal(t.showSel().attrs['aria-expanded'], 'true');
    assert.ok(t.pane('showpane').byKey(`y:${withLayers.layers[0].id}`), 'its layers show');
    tree().dispatch('keydown', { key: 'ArrowRight' });
    assert.equal(keyOf(t.showSel()), `y:${withLayers.layers[0].id}`, '→ on an open cue goes to its first layer');
    tree().dispatch('keydown', { key: 'ArrowLeft' });
    assert.equal(keyOf(t.showSel()), `c:${withLayers.id}`);
    // Delete on a layer: gone, one undo brings it back.
    t.pane('showpane').byKey(`y:${withLayers.layers[0].id}`).click();
    const n = withLayers.layers.length;
    tree().dispatch('keydown', { key: 'Delete' });
    assert.equal(cues.findCue(t.session.show, withLayers.id).cue.layers.length, n - 1);
    assert.equal(keyOf(t.showSel()), `c:${withLayers.id}`);
    t.session.undo();
    assert.equal(cues.findCue(t.session.show, withLayers.id).cue.layers.length, n);
});

test('Show Tree: a cue\'s name, number, + Cue, move; a taken number is said, not done', () => {
    const t = setup();
    const list = () => cues.readTree(t.session.show).productions[0].lists.find((l) => l.kind === 'cues');
    const id0 = list().cues[0].id;
    const name = t.wb().byLabel('Cue name')[0];
    name.value = 'Renamed on the page';
    name.dispatch('change');
    assert.equal(list().cues[0].name, 'Renamed on the page');
    assert.equal(t.session.show.showTree().attr('EditedBy'), 'web');
    assert.ok(t.showSel().textContent.includes('Renamed on the page'), 'the tree says the new name');
    // + Cue (the toolbar) goes after the selected cue and is selected.
    const n = list().cues.length;
    t.toolbar.button('+ Cue').click();
    assert.equal(list().cues.length, n + 1);
    assert.equal(keyOf(t.showSel()), `c:${list().cues[1].id}`);
    // Down on the first cue.
    t.pane('showpane').byKey(`c:${id0}`).click();
    t.wb().byLabel('Move down')[0].click();
    assert.equal(list().cues[1].id, id0);
    // A typed number that is taken.
    const num = t.wb().byLabel('Cue number')[0];
    num.value = list().cues[3].number;
    num.dispatch('change');
    assert.match(t.messages.at(-1)[0], /is taken/);
    assert.equal(t.messages.at(-1)[1], true);
    // Undo takes steps back.
    t.session.undo();
    assert.equal(list().cues[0].id, id0);
});

test('Show Tree: a layer\'s palettes are chips; picking one sets the look, × takes it off', () => {
    const t = setup();
    const c = cues.readTree(t.session.show).productions[0].lists.find((l) => l.kind === 'cues').cues.find((x) => x.layers.some((y) => y.editable));
    const y = c.layers.find((l) => l.editable);
    t.pane('showpane').byKey(`c:${c.id}`).click();
    t.wb().find((e) => e.attrs['data-layer'] === String(y.id) && e.attrs.role === 'listitem').click();
    const row = () => t.wb().find((e) => e.className === 'proprow' && e.attrs['data-key'] === 'Colour');
    const red = pal.readPalettes(t.session.show).find((p) => p.name === 'Red');
    const chip = row().find((e) => e.tagName === 'BUTTON' && e.textContent === 'Red');
    assert.ok(chip, 'the colour palettes are offered as chips');
    chip.click();
    const look = () => cues.findLayer(t.session.show, y.id).layer.looks.find((l) => l.key === 'Colour');
    assert.deepEqual(look().palettes, [red.id]);
    assert.equal(row().find((e) => e.tagName === 'BUTTON' && e.textContent === 'Red').attrs['aria-pressed'], 'true');
    // The layer row in the Workbench says it.
    assert.ok(t.wb().find((e) => e.attrs['data-layer'] === String(y.id) && e.attrs.role === 'listitem').textContent.includes('Red'));
    row().byLabel('Remove Red')[0].click();
    assert.equal(look(), undefined);
    // + Layer (the toolbar) on a group: a new layer, selected.
    const sel = t.toolbar.byLabel('Add a layer on a group')[0];
    const n = cues.findCue(t.session.show, c.id).cue.layers.length;
    sel.value = String(t.session.show.fixtureGroups()[0].attr('ID'));
    sel.dispatch('change');
    assert.equal(cues.findCue(t.session.show, c.id).cue.layers.length, n + 1);
    assert.match(keyOf(t.showSel()), /^y:/);
});

test('Show Tree: time fields, hold GO, a bad time is said', () => {
    const t = setup();
    const c0 = cues.readTree(t.session.show).productions[0].lists.find((l) => l.kind === 'cues').cues[0];
    const field = (l) => t.wb().byLabel(l)[0];
    field('Fade in').value = '2.5';
    field('Fade in').dispatch('change');
    assert.equal(cues.findCue(t.session.show, c0.id).cue.fadeIn, 2500);
    field('Hold').value = '4';
    field('Hold').dispatch('change');
    assert.equal(cues.findCue(t.session.show, c0.id).cue.hold, 4000);
    field('Hold').value = 'GO';
    field('Hold').dispatch('change');
    assert.equal(cues.findCue(t.session.show, c0.id).cue.hold, cues.HOLD_GO);
    field('Fade out').value = 'soon';
    field('Fade out').dispatch('change');
    assert.match(t.messages.at(-1)[0], /0 or more seconds/);
});

test('Show Tree: a show with no tree says so', () => {
    const t = setup(null, new Show('<Workspace><Engine/></Workspace>'));
    assert.match(t.host.textContent, /no Show Tree/);
});

test('Library: a palette opens in the Workbench; level, a new colour, aim in the Units setting', () => {
    const t = setup();
    const lib = t.pane('libpane');
    const dim = pal.readPalettes(t.session.show).find((p) => p.type === 'Dimmer');
    lib.byKey(`pal:${dim.id}`).click();
    assert.ok(t.wb().find((e) => e.attrs['data-palette'] === String(dim.id)));
    const range = t.wb().byLabel('Level in percent')[0];
    range.value = '40';
    range.dispatch('change');
    assert.equal(pal.readPalettes(t.session.show).find((p) => p.id === dim.id).percent, 40);
    t.wb().button('75 %').click();
    assert.equal(pal.readPalettes(t.session.show).find((p) => p.id === dim.id).percent, 75);
    // + Palette: a colour, named for you, selected; a stage colour sets it.
    const sel = t.pane('libpane').byLabel('New palette type')[0];
    sel.value = 'Color';
    sel.dispatch('change');
    const made = pal.readPalettes(t.session.show).find((p) => p.name === 'New colour');
    assert.equal(made.type, 'Color');
    assert.ok(t.wb().find((e) => e.attrs['aria-label'] === 'Colour' && e.attrs.type === 'color' && e.value === '#ffffff'));
    t.wb().byLabel('Lavender')[0].click();
    assert.equal(pal.readPalettes(t.session.show).find((p) => p.id === made.id).colour.rgb, '#be96ff');
    assert.equal(t.wb().find((e) => e.className === 'colourname').textContent, 'Lavender');
    // Used by: the cues that play a palette.
    const blue = pal.readPalettes(t.session.show).find((p) => p.name === 'Blue');
    t.pane('libpane').byKey(`pal:${blue.id}`).click();
    assert.match(t.wb().find((e) => e.className === 'usedby').textContent, /^Used by: (?!nothing)/);
    // An aim: a length typed in feet and inches.
    const aim = pal.readPalettes(t.session.show).find((p) => p.type === 'Aim');
    t.pane('libpane').byKey(`pal:${aim.id}`).click();
    const across = t.wb().byLabel('Across')[0];
    across.value = "10' 6\"";
    across.dispatch('change');
    assert.equal(pal.readPalettes(t.session.show).find((p) => p.id === aim.id).target.x, 3200);
    t.wb().byLabel('Across')[0].value = 'far';
    t.wb().byLabel('Across')[0].dispatch('change');
    assert.match(t.messages.at(-1)[0], /A length reads as/);
    // View-only types say why.
    const fx = pal.readPalettes(t.session.show).find((p) => p.type === 'Effect');
    t.pane('libpane').byKey(`pal:${fx.id}`).click();
    assert.ok(t.wb().find((e) => e.className === 'pal locked'));
    assert.match(t.wb().textContent, /view-only/);
});

test('Library: a cue\'s own (inline) palettes are under Show Tree and locked', () => {
    const t = setup(null, new Show('<Workspace><Engine><Palette ID="4" Type="Dimmer" Name="own" Value="10"/>'
        + '<ShowTree NextId="3"><InlinePalettes IDs="4"/></ShowTree></Engine></Workspace>'));
    const lib = t.pane('libpane');
    assert.ok(lib.byKey('pf:Show Tree'));
    lib.byKey('pal:4').click();
    assert.ok(t.wb().find((e) => e.className === 'pal locked'));
    assert.match(t.wb().textContent, /A cue keeps this one itself/);
});

test('Library: a filter lists the matches; a group opens its editor', () => {
    const t = setup();
    const f = t.pane('libpane').byLabel('Filter the Library')[0];
    f.value = 'spot';
    f.dispatch('input');
    const keys = t.pane('libpane').keys('');
    assert.ok(keys.length > 0 && keys.every((k) => /^(g|pal):/.test(k)));
    const g = keys.find((k) => k.startsWith('g:'));
    t.pane('libpane').byKey(g).click();
    assert.ok(t.wb().find((e) => e.attrs['data-group'] === g.slice(2)));
});

test('icons: the app\'s, drawn as ItemIcons draws them', async () => {
    const icons = await import('../src/icons.js');
    const red = pal.readPalettes(setup().session.show).find((p) => p.name === 'Red');
    assert.match(decodeURIComponent(icons.paletteIcon(red)), /fill="#ff0000"/);
    assert.match(decodeURIComponent(icons.intensityIcon(50)), /A13 13 0 0 1 16\.00 29\.00/, 'half a dial');
    assert.equal(icons.groupIcon(['Moving Head', 'Moving Head']).startsWith('data:image/svg+xml'), true);
    assert.equal(icons.groupIcon(['Moving Head', 'Dimmer']), 'icons/group.png', 'mixed kinds: the app\'s group.png');
    assert.equal(icons.fixtureIcon('Dimmer'), 'icons/dimmer.png');
    for (const n of icons.PNG_ICONS)
        assert.ok(readBytes(join(REPO, 'resources', 'icons', 'png', `${n}.png`)).length > 0, n);
});
