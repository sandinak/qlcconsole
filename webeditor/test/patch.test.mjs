/*
  Q Light Controller Plus - Unit test
  webeditor/test/patch.test.mjs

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


// The Patch page's actions (phase 2): list, clash, next free address, add,
// readdress, rename, remove; byte-safety of everything not edited.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { Show } from '../src/show.js';
import * as patch from '../src/patch.js';
import { Session } from '../src/session.js';
import { slimpar, padBench, bigShow, assertOnlyChanged } from './webhelpers.mjs';

test('list: PadBench fixtures, 1-based', () => {
    const rows = patch.listFixtures(padBench());
    assert.equal(rows.length, 5);
    assert.deepEqual([rows[0].name, rows[0].universe, rows[0].address, rows[0].last, rows[0].channels],
                     ['Spot 1', 1, 1, 38, 38]);
    assert.equal(rows[1].address, 39);
    assert.equal(rows[2].model, 'Focus Spot Three Z');
    assert.equal(rows[2].mode, '21 Channel');
});

test('universes: the named ones, and the ones fixtures use', () => {
    const u = patch.listUniverses(padBench());
    assert.deepEqual(u.slice(0, 2).map((x) => [x.number, x.name]), [[1, 'U01-Bench'], [2, 'U02-Pad']]);
    assert.equal(u.reduce((n, x) => n + x.fixtures, 0), 5);
    const s = new Show('<Workspace><Engine><Fixture><ID>0</ID><Universe>4</Universe><Address>0</Address><Channels>3</Channels></Fixture></Engine></Workspace>');
    assert.deepEqual(patch.listUniverses(s).map((x) => [x.number, x.channelsUsed]), [[5, 3]]);
});

test('clash and next free address', () => {
    const s = padBench();
    const u1 = patch.listFixtures(s).filter((f) => f.universe === 1);
    const end = Math.max(...u1.map((f) => f.last));
    assert.equal(patch.nextFreeAddress(s, 1, 3), end + 1);
    assert.equal(patch.findClash(s, 1, 1, 3).name, 'Spot 1');
    assert.equal(patch.findClash(s, 1, 38, 2).name, 'Spot 1');
    assert.equal(patch.findClash(s, 1, 39, 1).name, 'Spot 2');
    assert.equal(patch.findClash(s, 1, 1, 3, 0), null);             // itself excepted
    assert.equal(patch.findClash(s, 3, 1, 512), null);              // an empty universe
    assert.equal(patch.nextFreeAddress(s, 3, 512), 1);
    assert.equal(patch.nextFreeAddress(s, 1, 512), null);
    assert.match(patch.checkPlacement(s, 1, 511, 3), /past 512/);
    assert.match(patch.checkPlacement(s, 1, 0, 3), /1 to 512/);
    assert.match(patch.checkPlacement(s, 1, 5, 3), /Overlaps Spot 1 \(1-38\)/);
    assert.equal(patch.checkPlacement(s, 1, end + 1, 3), null);
    // A gap between two fixtures is found, one that is too small is not.
    const g = new Show('<Workspace><Engine>'
        + '<Fixture><ID>0</ID><Name>A</Name><Universe>0</Universe><Address>0</Address><Channels>10</Channels></Fixture>'
        + '<Fixture><ID>1</ID><Name>B</Name><Universe>0</Universe><Address>12</Address><Channels>10</Channels></Fixture>'
        + '<Fixture><ID>2</ID><Name>C</Name><Universe>0</Universe><Address>30</Address><Channels>5</Channels><Patched>False</Patched></Fixture>'
        + '</Engine></Workspace>');
    assert.equal(patch.nextFreeAddress(g, 1, 2), 11);
    assert.equal(patch.nextFreeAddress(g, 1, 3), 23);
    assert.equal(patch.findClash(g, 1, 31, 2), null);               // unpatched claims nothing
});

test('add: embeds the definition, the file stays byte-identical elsewhere', async () => {
    const s = padBench();
    const original = s.toBytes();
    const def = await slimpar();
    const at = patch.nextFreeAddress(s, 1, 3);
    const id = patch.addFixture(s, { def, mode: '3-Ch', name: 'Wash 9', universe: 1, address: at });
    assert.equal(id, 5);
    const el = s.fixtureById(id);
    assert.equal(el.childText('Address'), String(at - 1));          // 0-based in the file
    assert.equal(el.childText('Universe'), '0');
    assert.equal(el.childText('Channels'), '3');
    assert.equal(s.embeddedDefinitions().length, 1);
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assertOnlyChanged(s, original);
    // refused: a clash, a bad mode, past 512, no name: nothing changes
    const before = s.toBytes();
    assert.throws(() => patch.addFixture(s, { def, mode: '3-Ch', name: 'X', universe: 1, address: at }), /Overlaps Wash 9/);
    assert.throws(() => patch.addFixture(s, { def, mode: 'Nope', name: 'X', universe: 1, address: 400 }), /no mode/);
    assert.throws(() => patch.addFixture(s, { def, mode: '3-Ch', name: 'X', universe: 1, address: 511 }), /past 512/);
    assert.throws(() => patch.addFixture(s, { def, mode: '3-Ch', name: 'X', universe: 0, address: 5 }), /universe/);
    assert.deepEqual(s.toBytes(), before);
    // a blank name takes the model; a second of the same type embeds once
    const id2 = patch.addFixture(s, { def, mode: '3-Ch', name: '  ', universe: 2, address: 1 });
    assert.equal(s.fixtureById(id2).childText('Name'), 'SlimPAR 56');
    assert.equal(s.embeddedDefinitions().length, 1);
});

test('add to a big show: only the new elements are written', async () => {
    const s = bigShow();
    const original = s.toBytes();
    const def = await slimpar();
    const free = patch.nextFreeAddress(s, 1, 3);
    patch.addFixture(s, { def, mode: '3-Ch', name: 'Web', universe: 1, address: free ?? 1 });
    assertOnlyChanged(s, original);
});

test('rename and readdress', () => {
    const s = padBench();
    const original = s.toBytes();
    patch.renameFixture(s, 1, '  Spot <Two> & "co" ');
    assert.equal(s.fixtureById(1).childText('Name'), 'Spot <Two> & "co"');
    assert.throws(() => patch.renameFixture(s, 1, '   '), /name is needed/);
    assert.throws(() => patch.renameFixture(s, 99, 'x'), /No fixture 99/);
    patch.readdressFixture(s, 1, { address: 200 });
    assert.equal(s.fixtureById(1).childText('Address'), '199');
    patch.readdressFixture(s, 1, { universe: 2 });
    assert.equal(s.fixtureById(1).childText('Universe'), '1');
    // onto another fixture: refused, unchanged
    const before = s.toBytes();
    assert.throws(() => patch.readdressFixture(s, 1, { universe: 1, address: 10 }), /Overlaps Spot 1/);
    assert.throws(() => patch.readdressFixture(s, 1, { address: 600 }), /past 512/);
    assert.deepEqual(s.toBytes(), before);
    // to where it already is: not a clash with itself, nothing written
    patch.readdressFixture(s, 1, { address: 200 });
    assert.deepEqual(s.toBytes(), before);
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assertOnlyChanged(s, original);
});

test('remove: usage first, then the fixture and its heads go', () => {
    const s = padBench();
    const original = s.toBytes();
    const u = patch.fixtureUsage(s, 0);
    assert.deepEqual(u.groups.map((g) => g.name), ['Spots']);
    assert.ok(u.cues.length > 0);
    assert.ok(u.functions.length >= 0);
    assert.deepEqual(patch.fixtureUsage(s, 2).groups, []);
    patch.removeFixture(s, 0);
    assert.equal(s.fixtureById(0), null);
    assert.equal(s.fixtures().length, 4);
    assert.equal(s.groupById(0).childrenNamed('Head').length, 1);
    assert.equal(s.groupById(1).childrenNamed('Head').length, 2);
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assertOnlyChanged(s, original);
    assert.throws(() => patch.removeFixture(s, 0), /No fixture 0/);
});

test('undo and redo, in steps; a failed action leaves no step', async () => {
    const h = new Session(padBench());
    const original = h.show.toBytes();
    const def = await slimpar();
    h.run('Add Wash', (s) => patch.addFixture(s, { def, mode: '3-Ch', name: 'W', universe: 1, address: 300 }));
    h.run('Rename', (s) => patch.renameFixture(s, 1, 'Renamed'));
    assert.equal(h.isDirty(), true);
    assert.equal(h.undoLabel(), 'Rename');
    assert.throws(() => h.run('Bad', (s) => patch.renameFixture(s, 1, '')));
    assert.equal(h.undoStack.length, 2);
    // an action that fails half way is rolled back
    assert.throws(() => h.run('Half', (s) => { patch.renameFixture(s, 2, 'Half'); patch.renameFixture(s, 99, 'x'); }));
    assert.equal(h.show.fixtureById(2).childText('Name'), 'Shutter Spot');
    assert.equal(h.undo(), true);
    assert.equal(h.redoLabel(), 'Rename');
    assert.equal(h.show.fixtureById(1).childText('Name'), 'Spot 2');
    assert.equal(h.show.fixtureById(5).childText('Name'), 'W');
    assert.equal(h.redo(), true);
    assert.equal(h.show.fixtureById(1).childText('Name'), 'Renamed');
    h.undo();
    h.undo();
    assert.deepEqual(h.show.toBytes(), original);
    assert.equal(h.isDirty(), false);
    assert.equal(h.undo(), false);
    h.run('Rename', (s) => patch.renameFixture(s, 1, 'A'));
    assert.equal(h.canRedo(), false);
    h.markSaved();
    assert.equal(h.isDirty(), false);
    h.undo();
    assert.equal(h.isDirty(), true);
});

test('the show is never rebuilt: an edit is a few byte ranges', async () => {
    const s = bigShow();
    const original = s.toBytes();
    patch.renameFixture(s, 5, 'Renamed');
    patch.readdressFixture(s, 5, { universe: 9, address: 5 });
    assertOnlyChanged(s, original);
    assert.ok(s.doc.changedByteRanges().length <= 4);
});
