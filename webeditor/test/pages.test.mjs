// The Cues and Palettes pages drawn under a tiny fake DOM, and their controls pressed.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { Show } from '../src/show.js';
import { Session } from '../src/session.js';
import { El, installDom } from './fakedom.mjs';
import { REPO, readBytes } from './helpers.mjs';

const win = installDom();
const { mountPages, registeredPages } = await import('../src/pages.js');
await import('../src/cuespage.js');
await import('../src/palettespage.js');
const cues = await import('../src/cues.js');
const pal = await import('../src/palettes.js');

function setup(file = 'PadBench.qlcc')
{
    const session = new Session(new Show(readBytes(join(REPO, 'test-workspaces', file)), file));
    const messages = [];
    let pages = null;
    const ctx = {
        get show() { return session.show; },
        session,
        message: (t, e) => messages.push([t, !!e]),
        refresh: () => pages.refresh(),
        act(label, fn)
        {
            try { return session.run(label, fn); }
            catch (e) { messages.push([e.message, true]); pages.refresh(); return undefined; }
        },
    };
    const tabs = new El('nav'), host = new El('div');
    pages = mountPages(tabs, host, ctx);
    session.onChange(() => pages.refresh());
    return { session, ctx, tabs, host, pages, messages };
}

test('the pages register: Cues and Palettes tabs', () => {
    const { tabs } = setup();
    assert.deepEqual(registeredPages().map((p) => p.id).filter((i) => ['cues', 'palettes'].includes(i)), ['cues', 'palettes']);
    assert.deepEqual(tabs.all((e) => e.tagName === 'BUTTON').map((b) => b.textContent).slice(-2), ['Cues', 'Palettes']);
});

test('Cues page: draws the list, edits a name, adds, nudges, opens, picks a palette', () => {
    const t = setup();
    t.pages.select('cues');
    const list = () => cues.findList(t.session.show, 2).list;
    assert.equal(t.host.all((e) => e.className === 'cue').length, 5);
    const nameInput = t.host.byLabel('Cue name')[0];
    nameInput.value = 'Renamed on the page';
    nameInput.dispatch('change');
    assert.equal(list().cues[0].name, 'Renamed on the page');
    assert.equal(t.session.show.showTree().attr('EditedBy'), 'web');
    t.host.button('+ Cue').click();
    assert.equal(list().cues.length, 6);
    assert.equal(t.host.all((e) => e.className === 'cue').length, 6);
    // Down on the first cue.
    const first = list().cues[0].id;
    t.host.byLabel('Move down')[0].click();
    assert.equal(list().cues[1].id, first);
    // A typed number that is taken is said, not done.
    const num = t.host.byLabel('Cue number')[0];
    num.value = list().cues[3].number;
    num.dispatch('change');
    assert.match(t.messages.at(-1)[0], /is taken/);
    assert.equal(t.messages.at(-1)[1], true);
    // Open the cue with a layer; pick a colour on it.
    const cue = list().cues.find((c) => c.layers.length > 0 && c.layers[0].editable);
    const idx = list().cues.findIndex((c) => c.id === cue.id);
    t.host.all((e) => e.className === 'cue')[idx].find((e) => e.tagName === 'BUTTON' && e.textContent === 'Open').click();
    const card = t.host.all((e) => e.className === 'cue')[idx];
    assert.ok(card.find((e) => e.className === 'cuebody'));
    const pick = card.byLabel('Colour palette')[0];
    if (pick)
    {
        pick.value = String(pal.readPalettes(t.session.show).find((p) => p.type === 'Color').id);
        pick.dispatch('change');
        assert.ok(cues.findCue(t.session.show, cue.id).cue.layers[0].looks.some((l) => l.key === 'Colour'));
    }
    // Undo takes steps back.
    const n = list().cues.length;
    t.host.button('+ Cue').click();
    assert.equal(list().cues.length, n + 1);
    t.session.undo();
    assert.equal(list().cues.length, n);
});

test('Cues page: time fields, hold GO, a bad time is said', () => {
    const t = setup();
    t.pages.select('cues');
    const c0 = cues.findList(t.session.show, 2).list.cues[0];
    t.host.all((e) => e.className === 'cue')[0].find((e) => e.textContent === 'Open').click();
    const fin = t.host.byLabel('Fade in (s)')[0];
    fin.value = '2.5';
    fin.dispatch('change');
    assert.equal(cues.findCue(t.session.show, c0.id).cue.fadeIn, 2500);
    const hold = t.host.byLabel('Hold (s or GO)')[0];
    hold.value = '4';
    hold.dispatch('change');
    assert.equal(cues.findCue(t.session.show, c0.id).cue.hold, 4000);
    t.host.byLabel('Hold (s or GO)')[0].value = 'GO';
    t.host.byLabel('Hold (s or GO)')[0].dispatch('change');
    assert.equal(cues.findCue(t.session.show, c0.id).cue.hold, cues.HOLD_GO);
    const bad = t.host.byLabel('Fade out (s)')[0];
    bad.value = 'soon';
    bad.dispatch('change');
    assert.match(t.messages.at(-1)[0], /0 or more seconds/);
});

test('Cues page: a show with no tree says so', () => {
    const session = new Session(new Show('<Workspace><Engine/></Workspace>'));
    const host = new El('div');
    const ctx = { get show() { return session.show; }, session, message() {}, refresh() {}, act() {} };
    const m = mountPages(new El('nav'), host, ctx);
    m.select('cues');
    assert.match(host.textContent, /no Show Tree/);
});

test('Palettes page: draws, edits a level, makes a colour, aim in the Units setting', () => {
    const t = setup();
    t.pages.select('palettes');
    assert.ok(t.host.all((e) => e.className.startsWith('pal')).length >= 13);
    // View-only ones say why.
    assert.ok(t.host.all((e) => e.className === 'pal locked').length >= 3);
    // A dimmer.
    const range = t.host.find((e) => e.attrs['aria-label'] === 'Level in percent');
    range.value = '40';
    range.dispatch('change');
    assert.equal(pal.readPalettes(t.session.show).find((p) => p.type === 'Dimmer' && p.percent === 40) !== undefined, true);
    // A new colour.
    const sel = t.host.byLabel('New palette type')[0];
    sel.value = 'Color';
    sel.dispatch('change');
    const nameBox = t.host.byLabel('New palette name')[0];
    nameBox.value = 'Page red';
    t.host.button('New palette').click();
    const made = pal.readPalettes(t.session.show).find((p) => p.name === 'Page red');
    assert.equal(made.type, 'Color');
    const picker = t.host.find((e) => e.attrs['aria-label'] === 'Colour' && e.tagName === 'INPUT' && e.attrs.type === 'color'
                              && e.value === '#ffffff');
    assert.ok(picker);
    // An aim: a length typed in feet and inches.
    const aim = pal.readPalettes(t.session.show).find((p) => p.type === 'Aim');
    const across = t.host.byLabel('Across')[0];
    across.value = "10' 6\"";
    across.dispatch('change');
    assert.equal(pal.readPalettes(t.session.show).find((p) => p.id === aim.id).target.x, 3200);
    across.value = 'far';
    across.dispatch('change');
    assert.match(t.messages.at(-1)[0], /A length reads as/);
});

test('Palettes page: the Show Tree page holds shows with inline palettes as locked', () => {
    const w = new Show('<Workspace><Engine><Palette ID="4" Type="Dimmer" Name="own" Value="10"/>'
        + '<ShowTree NextId="3"><InlinePalettes IDs="4"/></ShowTree></Engine></Workspace>');
    const session = new Session(w);
    const host = new El('div');
    const ctx = { get show() { return session.show; }, session, message() {}, refresh() {}, act() {} };
    mountPages(new El('nav'), host, ctx).select('palettes');
    assert.ok(host.all((e) => e.className === 'pal locked').length === 1);
    assert.match(host.textContent, /cues' own/);
});
