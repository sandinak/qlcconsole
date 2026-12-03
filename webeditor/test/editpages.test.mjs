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

// The two pages drive their actions: a tiny fake DOM (no browser, no
// packages) renders them, finds a button by its text, clicks it, types.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { Session } from '../src/session.js';
import { renderPatch } from '../src/patchpage.js';
import { renderGroups } from '../src/groupspage.js';
import * as patch from '../src/patch.js';
import { padBench, lookup, slimpar, assertOnlyChanged } from './webhelpers.mjs';

class Node_
{
    constructor(tag) { this.tag = tag; this.kids = []; this.attrs = {}; this.handlers = {}; this.value = ''; this.className = ''; this.disabled = false; this.parent = null; this.textData = null; }
    get firstChild() { return this.kids[0] || null; }
    append(...n) { for (const k of n) { k.parent = this; this.kids.push(k); } }
    removeChild(k) { this.kids.splice(this.kids.indexOf(k), 1); return k; }
    setAttribute(k, v) { this.attrs[k] = v; }
    addEventListener(t, f) { (this.handlers[t] ||= []).push(f); }
    focus() {}
    get text() { return this.textData !== null ? this.textData : this.kids.map((k) => k.text).join(''); }
    get textContent() { return this.text; }
    set textContent(v) { this.kids = []; this.textData = String(v); }
    *walk() { yield this; for (const k of this.kids) yield* k.walk(); }
    async fire(type, extra = {}) { for (const h of this.handlers[type] || []) await h({ preventDefault() {}, key: '', ...extra }); }
}
globalThis.document = {
    createElement: (t) => new Node_(t),
    createTextNode: (s) => { const n = new Node_('#text'); n.textData = String(s); return n; },
};

const button = (root, text, nth = 0) => [...root.walk()].filter((n) => n.tag === 'button' && n.text.includes(text) && !n.disabled)[nth];
const input = (root, idx) => [...root.walk()].filter((n) => n.tag === 'input' || n.tag === 'select')[idx];
async function click(n) { assert.ok(n, 'no such button'); await n.fire('click'); }
async function type(n, v) { n.value = v; await n.fire('input'); await n.fire('change'); }

function setup()
{
    const history = new Session(padBench());
    const log = { say: [], asked: [] };
    let answer = true;
    const entries = new Map();
    const lib = {
        index: {},
        search: (q) => (q.toLowerCase().includes('slimpar') ? [{ manufacturer: 'Chauvet', model: 'SlimPAR 56', type: 'Color Changer', modes: lookup('Chauvet', 'SlimPAR 56').modes }] : []),
        definition: async () => { const d = await slimpar(); return { bytes: d.bytes, file: d.file, modes: d.modes, sha256: d.sha256 }; },
    };
    const root = new Node_('div');
    const ctx = {
        show: () => history.show,
        run: (label, fn) => history.run(label, fn),
        say: (t, e) => log.say.push([t, !!e]),
        ask: (t) => { log.asked.push(t); return answer; },
        prompt: (t, v) => 'Renamed',
        library: lib,
    };
    return { history, log, root, ctx, setAnswer: (a) => { answer = a; } };
}

test('patch page: search, pick, the next free address is suggested, add', async () => {
    const { history, root, ctx, log } = setup();
    renderPatch(root, ctx);
    const original = history.show.toBytes();
    const search = input(root, 0);
    await type(search, 'slimpar');
    await click(button(root, 'SlimPAR 56'));
    const [, , name, uni, addr] = [...root.walk()].filter((n) => n.tag === 'input' || n.tag === 'select');
    assert.equal(name.value, 'SlimPAR 56');
    uni.value = '1';
    const modeSel = [...root.walk()].find((n) => n.tag === 'select');
    modeSel.value = '3-Ch';
    await modeSel.fire('change');
    const free = patch.nextFreeAddress(history.show, 1, 3);
    assert.equal(addr.value, String(free));
    // a clash is said and the button is off
    await type(addr, '5');
    const problem = [...root.walk()].find((n) => n.className === 'problem');
    assert.match(problem.text, /Overlaps Spot 1/);
    assert.equal([...root.walk()].find((n) => n.tag === 'button' && n.text === 'Add').disabled, true);
    await type(addr, String(free));
    const form = [...root.walk()].find((n) => n.tag === 'form' && n.handlers.submit);
    await form.fire('submit');
    assert.equal(history.show.fixtures().length, 6);
    assert.equal(history.show.fixtureById(5).childText('Address'), String(free - 1));
    assert.equal(history.undoStack.length, 1);
    assert.match(log.say.at(-1)[0], /Added SlimPAR 56/);
    assert.ok(root.text.includes('SlimPAR 56'));
    history.undo();
    assert.deepEqual(history.show.toBytes(), original);
});

test('patch page: edit moves a fixture, a clash is refused; remove asks and warns', async () => {
    const { history, root, ctx, log, setAnswer } = setup();
    renderPatch(root, ctx);
    await click(button(root, 'Edit', 1));                     // Spot 2
    const [name, uni, addr] = [...root.walk()].filter((n) => n.tag === 'input').slice(-3);
    await type(addr, '10');
    assert.match([...root.walk()].find((n) => n.className === 'problem').text, /Overlaps Spot 1/);
    assert.equal([...root.walk()].find((n) => n.tag === 'button' && n.text === 'Save').disabled, true);
    await type(addr, '300');
    await type(name, 'Spot Two');
    await [...root.walk()].find((n) => n.tag === 'form' && n.handlers.submit).fire('submit');
    assert.equal(history.show.fixtureById(1).childText('Name'), 'Spot Two');
    assert.equal(history.show.fixtureById(1).childText('Address'), '299');
    // remove: the warning names the group, a no keeps it, a yes removes it
    setAnswer(false);
    await click(button(root, 'Remove', 0));
    assert.match(log.asked.at(-1), /Remove Spot 1\?\nIt is in 1 group: Spots\./);
    assert.equal(history.show.fixtures().length, 5);
    setAnswer(true);
    await click(button(root, 'Remove', 0));
    assert.equal(history.show.fixtures().length, 4);
    assert.equal(history.undoStack.length, 2);
});

test('groups page: create in a folder, add members, order, remove, delete', async () => {
    const { history, root, ctx, log, setAnswer } = setup();
    const original = history.show.toBytes();
    renderGroups(root, ctx);
    const [name, path] = [...root.walk()].filter((n) => n.tag === 'input');
    await type(name, 'Fronts');
    await type(path, 'Stage/Left');
    await [...root.walk()].find((n) => n.tag === 'form' && n.handlers.submit).fire('submit');
    const gid = Math.max(...history.show.fixtureGroups().map((g) => Number(g.attr('ID'))));
    assert.equal(history.show.groupById(gid).childText('Path'), 'Stage/Left');
    assert.ok(root.text.includes('Stage / Left'));
    // its editor is open: add two fixtures
    for (let i = 0; i < 2; i++)
    {
        const add = [...root.walk()].filter((n) => n.tag === 'form' && n.className === 'inline')[0];
        const pick = [...add.walk()].find((n) => n.tag === 'select');
        pick.value = [...pick.walk()].filter((n) => n.tag === 'option')[0].value;
        await add.fire('submit');
    }
    const members = () => history.show.groupById(gid).childrenNamed('Head').map((h) => h.attr('Fixture'));
    assert.equal(members().length, 2);
    const first = members()[0];
    await click(button(root, '↓', 0));
    assert.equal(members()[1], first);
    await click(button(root, '✕', 0));
    assert.equal(members().length, 1);
    // a rename of the folder asks for a name
    await click(button(root, 'Rename folder'));
    assert.equal(history.show.groupById(gid).childText('Path'), 'Renamed');
    // delete a group a cue plays: warned
    setAnswer(false);
    await click(button(root, 'Delete group'));
    assert.equal(history.show.groupById(gid) !== null, true);
    setAnswer(true);
    await click(button(root, 'Delete group'));
    assert.equal(history.show.groupById(gid), null);
    while (history.canUndo())
        history.undo();
    assert.deepEqual(history.show.toBytes(), original);
});
