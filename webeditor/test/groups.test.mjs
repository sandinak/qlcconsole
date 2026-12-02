/*
  Q Light Controller Plus - Unit test
  webeditor/test/groups.test.mjs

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

// The Groups page's actions (phase 3): folders, create/rename/delete,
// members and their order; byte-safety of everything not edited.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { Show } from '../src/show.js';
import * as groups from '../src/groups.js';
import * as patch from '../src/patch.js';
import { padBench, bigShow, slimpar, assertOnlyChanged } from './webhelpers.mjs';

const names = (s, id) => groups.groupInfo(s, s.groupById(id)).members.map((m) => m.fixture);

test('list: PadBench groups and members', () => {
    const s = padBench();
    const l = groups.listGroups(s);
    assert.deepEqual(l.map((g) => [g.id, g.name, g.path]), [[0, 'Spots', ''], [1, 'Wash', '']]);
    assert.deepEqual(l[0].members.map((m) => [m.fixture, m.name, m.heads, m.known]), [[0, 'Spot 1', 1, true], [1, 'Spot 2', 1, true]]);
    assert.deepEqual(groups.listFolders(s), []);
});

test('create: in a folder, the first free id, a byte-safe insert', () => {
    const s = padBench();
    const original = s.toBytes();
    const id = groups.createGroup(s, { name: ' Fronts <1> ', path: ' Stage // Left/ ' });
    assert.equal(id, 2);
    const g = groups.groupInfo(s, s.groupById(id));
    assert.deepEqual([g.name, g.path, g.members.length], ['Fronts <1>', 'Stage/Left', 0]);
    assert.deepEqual(groups.listFolders(s), ['Stage', 'Stage/Left']);
    assert.throws(() => groups.createGroup(s, { name: '' }), /name is needed/);
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assertOnlyChanged(s, original);
    // the XML is what the app writes: Name, Path, Size
    const el = s.groupById(id);
    assert.deepEqual(el.children.map((c) => c.name), ['Name', 'Path', 'Size']);
});

test('rename, folder, delete', () => {
    const s = padBench();
    const original = s.toBytes();
    groups.renameGroup(s, 0, 'Fronts');
    groups.setGroupPath(s, 0, 'FOH/Spots');
    groups.setGroupPath(s, 1, 'FOH');
    assert.deepEqual(s.groupById(0).children.map((c) => c.name).slice(0, 3), ['Name', 'Path', 'Size']);
    assert.equal(groups.renameFolder(s, 'FOH', 'Front'), 2);
    assert.deepEqual(groups.listGroups(s).map((g) => g.path), ['Front/Spots', 'Front']);
    groups.setGroupPath(s, 1, '');
    assert.equal(s.groupById(1).child('Path'), null);
    assert.throws(() => groups.renameFolder(s, '', 'x'), /Name the folder/);
    // a group a cue plays is refused without force
    assert.ok(groups.groupUsage(s, 0).cues.length > 0);
    assert.throws(() => groups.deleteGroup(s, 0), /Cues play this group/);
    assert.ok(s.groupById(0));
    assert.equal(s.groupById(0).childText('Name'), 'Fronts');
    groups.deleteGroup(s, 0, { force: true });
    assert.equal(s.groupById(0), null);
    const fresh = groups.createGroup(s, { name: 'Tmp' });
    assert.equal(fresh, 0);                                      // the first free id
    groups.deleteGroup(s, fresh, { force: true });               // (a cue's layer still names id 0)
    assert.equal(s.groupById(fresh), null);
    assertOnlyChanged(s, original);
});

test('members: add (cells row by row, Size grows), remove, no duplicates', async () => {
    const s = padBench();
    const original = s.toBytes();
    const id = groups.createGroup(s, { name: 'New' });
    groups.addMember(s, id, 2);
    groups.addMember(s, id, 3);
    groups.addMember(s, id, 4);
    const g = s.groupById(id);
    assert.deepEqual(g.childrenNamed('Head').map((h) => [h.attr('X'), h.attr('Y'), h.attr('Fixture'), h.text()]),
                     [['0', '0', '2', '0'], ['0', '1', '3', '0'], ['0', '2', '4', '0']]);
    assert.equal(g.child('Size').attr('Y'), '3');
    assert.throws(() => groups.addMember(s, id, 3), /already in the group/);
    assert.throws(() => groups.addMember(s, id, 99), /No fixture 99/);
    groups.removeMember(s, id, 3);
    assert.deepEqual(names(s, id), [2, 4]);
    assert.throws(() => groups.removeMember(s, id, 3), /not in the group/);
    // the freed cell is the next one used
    groups.addMember(s, id, 3);
    assert.equal(g.childrenNamed('Head').find((h) => h.attr('Fixture') === '3').attr('Y'), '1');
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assertOnlyChanged(s, original);
});

test('a multi-head fixture takes a cell per head (definition text, or the page\'s count)', () => {
    const s = padBench();
    const id = groups.createGroup(s, { name: 'Bar' });
    groups.addMember(s, id, 2, 4);
    assert.deepEqual(s.groupById(id).childrenNamed('Head').map((h) => h.text()), ['0', '1', '2', '3']);
    const q = '<FixtureDefinition><Mode Name="A"><Channel Number="0">x</Channel></Mode>'
        + '<Mode Name="Wide"><Head><Channel>0</Channel></Head><Head><Channel>1</Channel></Head><Head><Channel>2</Channel></Head></Mode></FixtureDefinition>';
    assert.equal(groups.countHeads(q, 'Wide'), 3);
    assert.equal(groups.countHeads(q, 'A'), 1);
    assert.equal(groups.countHeads(q, 'None'), null);
});

test('the embedded definition says how many heads', async () => {
    const s = padBench();
    const def = await slimpar();
    const fid = patch.addFixture(s, { def, mode: '3-Ch', name: 'W', universe: 1, address: 400 });
    assert.equal(groups.embeddedHeadCount(s, fid), 1);
    assert.equal(groups.embeddedHeadCount(s, 0), null);          // PadBench embeds nothing
});

test('order: move a member; cells and sub-groups stay', () => {
    const s = new Show('<Workspace><Engine>'
        + '<Fixture><ID>0</ID><Name>A</Name></Fixture><Fixture><ID>1</ID><Name>B</Name></Fixture><Fixture><ID>2</ID><Name>C</Name></Fixture>'
        + '<FixtureGroup ID="0"><Name>G</Name><Size X="4" Y="1"/>'
        + '<Head X="0" Y="0" Fixture="0">0</Head><Head X="1" Y="0" SubGroup="7" Fixture="1">0</Head>'
        + '<Head X="3" Y="0" Fixture="2">0</Head></FixtureGroup></Engine></Workspace>');
    const original = s.toBytes();
    groups.moveMember(s, 0, 2, 0);
    assert.deepEqual(names(s, 0), [2, 0, 1]);
    const heads = s.groupById(0).childrenNamed('Head').map((h) => [h.attr('X'), h.attr('Fixture'), h.attr('SubGroup')]);
    assert.deepEqual(heads, [['0', '2', null], ['1', '0', '7'], ['3', '1', null]]);   // cells fixed, SubGroup stays on its cell
    groups.moveMember(s, 0, 2, 99);                                                     // clamps to the end
    assert.deepEqual(names(s, 0), [0, 1, 2]);
    assert.deepEqual(s.toBytes(), original);                                            // back to the same bytes
    groups.moveMember(s, 0, 1, 1);                                                      // no move: no change
    assert.deepEqual(s.toBytes(), original);
    assert.throws(() => groups.moveMember(s, 0, 5, 0), /not in the group/);
});

test('order with multi-head members keeps each fixture\'s heads in order', () => {
    const s = new Show('<Workspace><Engine><Fixture><ID>0</ID></Fixture><Fixture><ID>1</ID></Fixture>'
        + '<FixtureGroup ID="0"><Name>G</Name><Size X="3" Y="1"/>'
        + '<Head X="0" Y="0" Fixture="0">0</Head><Head X="1" Y="0" Fixture="0">1</Head><Head X="2" Y="0" Fixture="1">0</Head>'
        + '</FixtureGroup></Engine></Workspace>');
    groups.moveMember(s, 0, 1, 0);
    assert.deepEqual(s.groupById(0).childrenNamed('Head').map((h) => [h.attr('X'), h.attr('Fixture'), h.text()]),
                     [['0', '1', '0'], ['1', '0', '0'], ['2', '0', '1']]);
});

test('removing a fixture from the patch empties it from the group; big show stays byte-safe', () => {
    const s = bigShow();
    const original = s.toBytes();
    const first = groups.listGroups(s)[0];
    const m = first.members[0];
    groups.removeMember(s, first.id, m.fixture);
    groups.setGroupPath(s, first.id, 'Imported');
    groups.renameGroup(s, first.id, 'Renamed');
    assertOnlyChanged(s, original);
});
