/*
  Q Light Controller Plus - Unit test
  webeditor/test/editpages.test.mjs

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

// The Fixtures tab (the app's Fixture Manager: the patch by universe and the
// Fixture Groups, an editor for the selection) drives its actions: a tiny
// fake DOM (no browser, no packages) renders it, clicks, types.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { Session } from '../src/session.js';
import * as patch from '../src/patch.js';
import { El, installDom } from './fakedom.mjs';
import { padBench, lookup, slimpar } from './webhelpers.mjs';

installDom();
const { mountPages } = await import('../src/pages.js');
const fv = await import('../src/fixturesview.js');
await import('../src/showtreeview.js');

/** Until `cond()` (an async step: a definition read, a head count), at most 5 s. */
async function until(cond)
{
    for (let i = 0; i < 500 && !cond(); i++)
        await new Promise((r) => setTimeout(r, 10));
}

function setup()
{
    fv.resetState();
    const history = new Session(padBench());
    const log = { say: [], asked: [] };
    let answer = true;
    const lib = {
        index: {},
        find: () => null,
        search: (q) => (q.toLowerCase().includes('slimpar') ? [{ manufacturer: 'Chauvet', model: 'SlimPAR 56', type: 'Color Changer', modes: lookup('Chauvet', 'SlimPAR 56').modes }] : []),
        definition: async () => { const d = await slimpar(); return { bytes: d.bytes, file: d.file, modes: d.modes, sha256: d.sha256 }; },
    };
    let pages = null;
    const ctx = {
        get show() { return history.show; },
        session: history,
        library: lib,
        message: (t, e) => log.say.push([t, !!e]),
        refresh: () => pages.refresh(),
        confirm: (t) => { log.asked.push(t); return answer; },
        prompt: () => 'Renamed',
        act(label, fn)
        {
            try { return history.run(label, fn); }
            catch (e) { log.say.push([e.message, true]); pages.refresh(); return undefined; }
        },
    };
    globalThis.window.prompt = () => 'Renamed';
    const tabs = new El('nav'), host = new El('div'), toolbar = new El('span');
    pages = mountPages(tabs, host, ctx, { toolbar, start: 'fixtures' });
    history.onChange(() => pages.refresh());
    const pane = (cls) => host.find((e) => e.className.split(' ').includes(cls));
    return { history, log, host, toolbar, pages, ctx, pane, ed: () => pane('wbpane'), list: () => pane('fmpane'),
             setAnswer: (a) => { answer = a; } };
}

const field = (root, label) => root.byLabel(label)[0];
function type(el, v)
{
    el.value = v;
    el.dispatch('input');
    el.dispatch('change');
}

test('Fixtures: the patch by universe with Universe and Address columns, the groups by folder', () => {
    const t = setup();
    const list = t.list();
    const head = list.find((e) => e.className === 'thead');
    assert.deepEqual(head.children.map((c) => c.textContent), ['Name', 'Universe', 'Address', 'Make / model']);
    // In the app's order: Fixture Groups, Universes > Universe 1 > fixtures.
    const keys = list.keys('');
    assert.ok(keys.indexOf('root:groups') < keys.indexOf('root:patch'));
    assert.ok(keys.includes('u:1'));
    const spot = patch.listFixtures(t.history.show).find((f) => f.name === 'Spot 1');
    const row = list.byKey(`f:${spot.id}`);
    assert.deepEqual(row.children.slice(1).map((c) => c.textContent), [String(spot.universe), `${spot.address}–${spot.last}`, `${spot.manufacturer} ${spot.model}`]);
    // The first fixture is selected, its information and properties shown.
    assert.ok(t.ed().find((e) => e.className === 'fixtureeditor'));
    assert.match(t.ed().textContent, /Manufacturer/);
});

test('Fixtures: Add Fixture: search, pick, the next free address is suggested, add', async () => {
    const t = setup();
    const original = t.history.show.toBytes();
    t.toolbar.find((e) => e.tagName === 'BUTTON' && e.textContent === 'Add Fixture…').click();
    type(field(t.ed(), 'Search the fixture library'), 'slimpar');
    t.ed().find((e) => e.tagName === 'BUTTON' && e.textContent.includes('SlimPAR 56')).click();
    const ed = t.ed();
    assert.equal(field(ed, 'Name').value, 'SlimPAR 56');
    const mode = field(ed, 'Mode');
    mode.value = '3-Ch';
    mode.dispatch('change');
    const free = patch.nextFreeAddress(t.history.show, 1, 3);
    assert.equal(field(ed, 'Address').value, String(free));
    // a clash is said and Add is off
    type(field(ed, 'Address'), '5');
    assert.match(ed.find((e) => e.className === 'problem').textContent, /Overlaps Spot 1/);
    assert.equal(ed.button('Add').disabled, true);
    type(field(ed, 'Address'), String(free));
    assert.equal(ed.button('Add').disabled, false);
    ed.find((e) => e.tagName === 'FORM' && e.listeners.submit).dispatch('submit');
    await until(() => t.history.show.fixtures().length === 6);
    assert.equal(t.history.show.fixtures().length, 6);
    assert.equal(t.history.show.fixtureById(5).childText('Address'), String(free - 1));
    assert.equal(t.history.undoStack.length, 1);
    assert.match(t.log.say.at(-1)[0], /Added SlimPAR 56/);
    // it is in the list, selected
    assert.equal(t.list().selRow().attrs['data-key'], 'f:5');
    t.history.undo();
    assert.deepEqual(t.history.show.toBytes(), original);
});

test('Fixtures: Fixture Properties moves a fixture, a clash is refused; Delete asks and warns', () => {
    const t = setup();
    t.list().byKey('f:1').click();                        // Spot 2
    let ed = t.ed();
    type(field(ed, 'Address'), '10');
    assert.match(ed.find((e) => e.className === 'problem').textContent, /Overlaps Spot 1/);
    assert.equal(ed.button('Save').disabled, true);
    type(field(ed, 'Address'), '300');
    type(field(ed, 'Name'), 'Spot Two');
    ed.find((e) => e.tagName === 'FORM' && e.listeners.submit).dispatch('submit');
    assert.equal(t.history.show.fixtureById(1).childText('Name'), 'Spot Two');
    assert.equal(t.history.show.fixtureById(1).childText('Address'), '299');
    assert.ok(t.list().byKey('f:1').textContent.includes('Spot Two'));
    // Delete: the warning names the group, a no keeps it, a yes removes it
    t.list().byKey('f:0').click();
    t.setAnswer(false);
    t.ed().button('Delete…').click();
    assert.match(t.log.asked.at(-1), /Remove Spot 1\?\nIt is in 1 group: Spots\./);
    assert.equal(t.history.show.fixtures().length, 5);
    t.setAnswer(true);
    t.ed().button('Delete…').click();
    assert.equal(t.history.show.fixtures().length, 4);
    assert.equal(t.history.undoStack.length, 2);
    // ⌫ in the list deletes too (asks first)
    const tree = t.list().find((e) => e.attrs.role === 'tree');
    t.list().byKey('f:1').click();
    tree.dispatch('keydown', { key: 'Backspace' });
    assert.equal(t.history.show.fixtures().length, 3);
});

test('Fixtures: + Group, rename, folder, add members, order, remove, delete', async () => {
    const t = setup();
    const original = t.history.show.toBytes();
    t.toolbar.find((e) => e.tagName === 'BUTTON' && e.textContent === '+ Group').click();
    const gid = Math.max(...t.history.show.fixtureGroups().map((g) => Number(g.attr('ID'))));
    assert.equal(t.history.show.groupById(gid).childText('Name'), 'New Group');
    assert.equal(t.list().selRow().attrs['data-key'], `g:${gid}`);
    const name = field(t.ed(), 'Group name');
    name.value = 'Fronts';
    name.dispatch('change');
    const folder = field(t.ed(), 'Folder');
    folder.value = 'Stage/Left';
    folder.dispatch('change');
    assert.equal(t.history.show.groupById(gid).childText('Name'), 'Fronts');
    assert.equal(t.history.show.groupById(gid).childText('Path'), 'Stage/Left');
    assert.ok(t.list().byKey('gf:Stage/Left').textContent.includes('Stage / Left'));
    // add two fixtures
    const members = () => t.history.show.groupById(gid).childrenNamed('Head').map((h) => h.attr('Fixture'));
    for (let i = 0; i < 2; i++)
    {
        const pick = field(t.ed(), 'Fixture to add');
        pick.value = pick.children.filter((o) => o.value !== '')[0].value;
        pick.dispatch('change');
        await until(() => new Set(members()).size === i + 1);
    }
    assert.equal(members().length, 2);
    const first = members()[0];
    t.ed().byLabel(t.ed().all((e) => /^Move .* down$/.test(e.attrs['aria-label'] || ''))[0].attrs['aria-label'])[0].click();
    assert.equal(members()[1], first);
    t.ed().all((e) => /^Remove .* from the group$/.test(e.attrs['aria-label'] || ''))[0].click();
    assert.equal(members().length, 1);
    // Rename Folder… asks for a name
    t.ed().button('Rename Folder…').click();
    assert.equal(t.history.show.groupById(gid).childText('Path'), 'Renamed');
    // Delete Group…: a no keeps it, a yes deletes it
    t.setAnswer(false);
    t.ed().button('Delete Group…').click();
    assert.notEqual(t.history.show.groupById(gid), null);
    t.setAnswer(true);
    t.ed().button('Delete Group…').click();
    assert.equal(t.history.show.groupById(gid), null);
    while (t.history.canUndo())
        t.history.undo();
    assert.deepEqual(t.history.show.toBytes(), original);
});
