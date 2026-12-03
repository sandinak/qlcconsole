// Phase 4: cues, numbers, layers (webeditor/src/cues.js, cuenumbers.js).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { Show } from '../src/show.js';
import * as c from '../src/cues.js';
import * as n from '../src/cuenumbers.js';
import { REPO, readBytes, offsetsDiffer } from './helpers.mjs';

const load = (f = 'PadBench.qlcc') => new Show(readBytes(join(REPO, 'test-workspaces', f)), f);
const tree = (s) => c.readTree(s);
const list = (s, id) => c.findList(s, id).list;
const numbers = (s, id) => list(s, id).cues.map((x) => x.number);
const names = (s, id) => list(s, id).cues.map((x) => x.name);

test('numbers: the app\'s rules (compare, valid, between, insert)', () => {
    assert.ok(n.isCueNumber('0.0.4') && n.isCueNumber('12') && !n.isCueNumber('1.') && !n.isCueNumber('a') && !n.isCueNumber('1,2'));
    assert.ok(n.compareCueNumbers('0.0.4', '0.0.4.5') < 0 && n.compareCueNumbers('0.0.4.5', '0.0.5') < 0);
    assert.equal(n.compareCueNumbers('1.10', '1.9') > 0, true, 'places compare as numbers, not text');
    assert.equal(n.compareCueNumbers('2', '2.0.0'), 0);
    assert.equal(n.numberBetween('', '', []), '1');
    assert.equal(n.numberBetween('4', '', []), '5');
    assert.equal(n.numberBetween('4', '5', []), '4.5');
    assert.equal(n.numberBetween('4', '4.5', []), '4.1'.length ? '4.1' : '');   // 5-9 do not fit below 4.5
    assert.equal(n.numberBetween('', '5', []), '4');
    assert.equal(n.numberBetween('', '1', []), '0.5');
    assert.equal(n.numberBetween('', '2.1', []), '2');
    assert.equal(n.numberBetween('1.1.5', '1.1.6', ['1.1.5.5']), '1.1.5.6');
    assert.equal(n.splitNumberedName('1.2.3 - Chorus')[1], 'Chorus');
    const l = { cues: [], subOf: null, name: '01-Everybody Scream' };
    assert.equal(n.numberForInsert(l, -1), '1.0.0');
    assert.equal(n.numberForInsert({ cues: [], subOf: null, name: 'Main' }, -1), '1');
    assert.equal(n.numberForInsert({ cues: [], subOf: 5, name: '' }, -1), '1');
});

test('numbers: {S}.{P}.{II} stays in the song', () => {
    const l = { subOf: null, looks: false, name: '', cues: ['1.1.2', '1.1.5', '1.2.3', '2.0.1'].map((x, i) => ({ id: i, number: x })) };
    assert.equal(n.sectionKey('ShowPartIteration', '1.2.3'), '1');
    assert.equal(n.sectionKey('Hundreds', '215'), '200');
    assert.equal(n.numberForInsertIn(l, 'ShowPartIteration', 2, []), '1.2.4');
    // After the last cue of song 1: the plain rule says 1.2.4 too; before song 2's first cue it must not leave song 1.
    assert.equal(n.sectionKey('ShowPartIteration', n.numberForInsertIn(l, 'ShowPartIteration', 2, [])), '1');
    assert.equal(n.numberForInsertIn(l, 'None', 3, []), '2.0.2'.length ? n.numberForInsert(l, 3, []) : '');
});

test('add a cue: S.P.II numbering, ids from NextId, no Collection, EditedBy', () => {
    const s = load();
    const next = Number(s.showTree().attr('NextId'));
    assert.deepEqual(numbers(s, 28), ['1.1.2', '1.1.5', '1.1.5.5', '1.2.3', '1.2.8']);
    const id = c.addCue(s, 28, { afterCueId: list(s, 28).cues[0].id, name: 'New one' });
    assert.ok(id >= next);
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assert.deepEqual(numbers(s, 28), ['1.1.2', '1.1.3', '1.1.5', '1.1.5.5', '1.2.3', '1.2.8']);
    const cue = list(s, 28).cues[1];
    assert.equal(cue.id, id);
    assert.equal(cue.el.hasAttr('Collection'), false);
    assert.equal(cue.fadeIn, 0);
    assert.equal(cue.hold, c.HOLD_GO);
    assert.equal(Number(s.showTree().attr('NextId')) > id, true);
    assert.equal(offsetsDiffer(s.doc), null);
    // At the end, and first.
    const last = c.addCue(s, 28, { name: 'Last' });
    assert.equal(list(s, 28).cues.at(-1).id, last);
    assert.equal(list(s, 28).cues.at(-1).number, '1.2.9');
    const first = c.addCue(s, 28, { afterCueId: 'first', name: 'First' });
    assert.equal(list(s, 28).cues[0].id, first);
    assert.ok(n.compareCueNumbers(list(s, 28).cues[0].number, list(s, 28).cues[1].number) < 0);
    // A typed number places the cue in order; a taken one is refused, nothing changes.
    const typed = c.addCue(s, 3, { name: 'Typed', number: '1.5' });
    assert.deepEqual(numbers(s, 3), ['1', '1.5', '2']);
    assert.ok(typed > 0);
    const before = s.toBytes();
    assert.throws(() => c.addCue(s, 3, { number: '2' }), /2 is taken/);
    assert.throws(() => c.addCue(s, 3, { number: 'x' }), /isn't a cue number/);
    assert.deepEqual(s.toBytes(), before);
});

test('add to a new, empty list: the list\'s leading digits start it', () => {
    const s = load();
    const lid = c.addCueList(s, 27, '07-Finale', 'Tracking');
    assert.equal(list(s, lid).mode, 'Tracking');
    assert.equal(list(s, lid).el.hasAttr('Chaser'), false, 'the app makes the chaser');
    const id = c.addCue(s, lid, { name: 'Go' });
    assert.equal(c.findCue(s, id).cue.number, '7.0.0');
    assert.throws(() => c.addCueList(s, 99, 'x'), /No such production/);
    assert.throws(() => c.addCueList(s, 27, '  '), /needs a name/);
});

test('cue fields: name, note, fades, hold; bad times refused', () => {
    const s = load();
    const id = list(s, 3).cues[0].id;
    c.setCueField(s, id, 'name', '  Hello\nthere ');
    c.setCueField(s, id, 'note', 'Line one\nline two');
    c.setCueField(s, id, 'fadeIn', c.secondsToMs('2.5'));
    c.setCueField(s, id, 'fadeOut', 3000);
    c.setCueField(s, id, 'hold', 1500);
    let cue = c.findCue(s, id).cue;
    assert.deepEqual([cue.name, cue.note, cue.fadeIn, cue.fadeOut, cue.hold], ['Hello there', 'Line one\nline two', 2500, 3000, 1500]);
    c.setCueField(s, id, 'hold', c.HOLD_GO);
    c.setCueField(s, id, 'note', '');
    cue = c.findCue(s, id).cue;
    assert.equal(cue.hold, c.HOLD_GO);
    assert.equal(cue.el.hasAttr('Note'), false);
    assert.throws(() => c.setCueField(s, id, 'fadeIn', -1), /0 or more/);
    assert.throws(() => c.setCueField(s, id, 'fadeIn', 1.5), /0 or more/);
    assert.throws(() => c.setCueField(s, id, 'hold', 4294967295), /0 or more/);
    assert.throws(() => c.setCueField(s, id, 'colour', 'x'), /No such cue field/);
    assert.equal(c.secondsToMs('abc'), null);
    assert.equal(c.secondsToMs('1,5'), 1500);
    assert.equal(c.formatSeconds(2500), '2.5');
    // The text survives XML specials.
    c.setCueField(s, id, 'name', 'A & B <"C">');
    assert.equal(c.findCue(s, id).cue.name, 'A & B <"C">');
    assert.equal(offsetsDiffer(s.doc), null);
});

test('typed number: the cue moves to its place; refused when taken or a sub-cue\'s', () => {
    const s = load();
    const ids = list(s, 2).cues.map((x) => x.id);
    c.setCueNumber(s, ids[0], '2.5');
    assert.deepEqual(numbers(s, 2), ['2', '2.5', '3', '4', '5']);
    assert.deepEqual(names(s, 2)[1], 'Follow Spot');
    assert.equal(list(s, 2).cues[1].id, ids[0], 'the same cue, same id');
    assert.throws(() => c.setCueNumber(s, ids[0], '3'), /3 is taken/);
    // Song Bench: Chorus In (1.2.3) has sub-cues 1.2.3.1...: a cue can't be 1.2.3.2.
    const chorus = list(s, 28).cues.find((x) => x.number === '1.2.3');
    const other = list(s, 28).cues.find((x) => x.number === '1.2.8');
    assert.throws(() => c.setCueNumber(s, other.id, '1.2.3.2'), /sub-cue/);
    assert.ok(chorus);
    assert.equal(offsetsDiffer(s.doc), null);
});

test('move and nudge: numbers between the new neighbours, nothing else renumbered', () => {
    const s = load();
    const ids = list(s, 2).cues.map((x) => x.id);       // 1..5
    const res = c.moveCues(s, [ids[4]], ids[0], true);   // 5 after 1
    assert.deepEqual(res, ['1.5']);
    assert.deepEqual(numbers(s, 2), ['1', '1.5', '2', '3', '4']);
    assert.equal(list(s, 2).cues[1].id, ids[4]);
    assert.deepEqual(c.moveCues(s, [ids[4]], ids[0], true), [], 'where it is already: nothing');
    c.nudgeCue(s, ids[4], 1);
    assert.equal(list(s, 2).cues[2].id, ids[4]);
    assert.ok(n.compareCueNumbers(list(s, 2).cues[1].number, list(s, 2).cues[2].number) < 0);
    assert.throws(() => c.nudgeCue(s, list(s, 2).cues[0].id, -1), /first cue/);
    assert.throws(() => c.moveCues(s, [ids[0]], ids[0]), /next to itself/);
    assert.throws(() => c.moveCues(s, [list(s, 3).cues[0].id], ids[0]), /own list/);
    // Several, to the top.
    const top = list(s, 2).cues[0].id;
    const r = c.moveCues(s, [ids[3], ids[2]].sort((a, b) => list(s, 2).cues.findIndex((x) => x.id === a) - list(s, 2).cues.findIndex((x) => x.id === b)), top, false);
    assert.equal(r.length, 2);
    const got = list(s, 2).cues.map((x) => x.number);
    assert.deepEqual([...got].sort(n.compareCueNumbers), got, 'the list stays in number order');
    assert.equal(new Set(got).size, got.length);
    assert.equal(offsetsDiffer(s.doc), null);
});

test('renumber a level', () => {
    const s = load();
    c.setCueNumber(s, list(s, 2).cues[1].id, '1.5');
    assert.deepEqual(numbers(s, 2), ['1', '1.5', '3', '4', '5']);
    const r = c.renumberLevel(s, list(s, 2).cues[0].id, 10, 10);
    assert.deepEqual(r, ['10', '10.5', '20', '30', '40'], 'a point cue follows its cue');
    assert.deepEqual(numbers(s, 2), r);
    assert.throws(() => c.renumberLevel(s, list(s, 2).cues[0].id, 10, 10), /so already/);
    assert.throws(() => c.renumberLevel(s, list(s, 2).cues[0].id, -1, 1), /Start at 0/);
    // Numbers of cues with no Number: their position, then fixed for good.
    const u = new Show('<Workspace><Engine><ShowTree NextId="9"><Production ID="1" Name="P"><CueList ID="2" Name="L" Mode="Tracking">'
        + '<Cue ID="3" Name="a"/><Cue ID="4" Number="2.5" Name="b"/><Cue ID="5" Name="c"/></CueList></Production></ShowTree></Engine></Workspace>');
    assert.deepEqual(c.findList(u, 2).list.cues.map((x) => x.number), ['', '2.5', '']);
    const id = c.addCue(u, 2, { afterCueId: 3, name: 'x' });
    assert.deepEqual(numbers(u, 2), ['1', '2', '2.5', '3'], 'unnumbered cues keep what they answered to');
    assert.ok(id >= 9);
});

test('delete a cue: includes cleaned; things that point at it are the app\'s', () => {
    const s = load();
    const ids = list(s, 2).cues.map((x) => x.id);
    s.cues().find((e) => e.attr('ID') === String(ids[1])).setAttr('Includes', `${ids[3]},${ids[2]}`);
    c.deleteCue(s, ids[3]);
    assert.equal(list(s, 2).cues.length, 4);
    assert.equal(list(s, 2).cues[1].el.attr('Includes'), String(ids[2]));
    // A hit scoped to a cue points at it: the app decides what that becomes.
    assert.throws(() => c.deleteCue(s, ids[0]), /used by a Cue \(ScopeOf\)/);
    // Sub-cues belong to their cue.
    const withSubs = Number(s.treeElements('SubCues')[0].attr('Cue'));
    assert.throws(() => c.deleteCue(s, withSubs), /used by a SubCues/);
    assert.ok(c.findCue(s, withSubs));
    assert.equal(offsetsDiffer(s.doc), null);
});

test('layers: group x palette, release, look per key, delete', () => {
    const s = load();
    const cueId = list(s, 3).cues[0].id;
    const groups = s.fixtureGroups().map((g) => Number(g.attr('ID')));
    const next = Number(s.showTree().attr('NextId'));
    const lid = c.addLayer(s, cueId, [groups[0]], ' Front ');
    assert.ok(lid >= next);
    let layer = c.findLayer(s, lid).layer;
    assert.deepEqual([layer.name, layer.groups, layer.release], ['Front', [groups[0]], false]);
    c.setLayerLook(s, lid, 'Colour', [10]);
    c.setLayerLook(s, lid, 'Dimmer', [0]);
    c.setLayerLook(s, lid, 'Position', [5, 12]);
    layer = c.findLayer(s, lid).layer;
    assert.deepEqual(layer.looks.map((l) => [l.key, l.palettes]), [['Colour', [10]], ['Dimmer', [0]], ['Position', [5, 12]]]);
    c.setLayerLook(s, lid, 'Colour', [9]);
    c.setLayerLook(s, lid, 'Dimmer', []);
    assert.deepEqual(c.findLayer(s, lid).layer.looks.map((l) => [l.key, l.palettes]), [['Colour', [9]], ['Position', [5, 12]]]);
    c.setLayerRelease(s, lid, true);
    assert.equal(c.findLayer(s, lid).layer.release, true);
    c.setLayerRelease(s, lid, false);
    assert.equal(c.findLayer(s, lid).layer.el.hasAttr('Release'), false);
    c.setLayerGroups(s, lid, groups);
    assert.deepEqual(c.findLayer(s, lid).layer.groups, groups);
    // Refusals change nothing.
    const before = s.toBytes();
    assert.throws(() => c.setLayerLook(s, lid, 'Colour', [0]), /Dimmer palette/);
    assert.throws(() => c.setLayerLook(s, lid, 'Colour', [999]), /not in the show/);
    assert.throws(() => c.setLayerLook(s, lid, 'Colour', [9, 9]), /twice/);
    assert.throws(() => c.setLayerLook(s, lid, 'Effect.Color', [6]), /app's/);
    assert.throws(() => c.setLayerLook(s, lid, 'Position', [6]), /Effect palette/);
    assert.throws(() => c.addLayer(s, cueId, [999]), /not in the show/);
    assert.throws(() => c.addLayer(s, cueId, []), /at least one group/);
    assert.deepEqual(s.toBytes(), before);
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    c.deleteLayer(s, lid);
    assert.equal(c.findLayer(s, lid), null);
    assert.equal(offsetsDiffer(s.doc), null);
});

test('a layer that is not just groups, a reusable cue, an own palette: the app\'s', () => {
    const s = new Show('<Workspace><Engine><FixtureGroup ID="0"/><Palette ID="1" Type="Color" Name="r" Value="#ff0000"/>'
        + '<ShowTree NextId="20"><Production ID="1" Name="P"><CueList ID="2" Name="L" Mode="Tracking">'
        + '<Cue ID="3" Number="1" Name="a" Reusable="9"><Layer ID="4" Groups="0"/></Cue>'
        + '<Cue ID="5" Number="2" Name="b"><Layer ID="6" Fixtures="3"/><Layer ID="7" Groups="0"><Look Key="Colour" Palettes="1" Own="30"/></Layer></Cue>'
        + '</CueList></Production></ShowTree></Engine></Workspace>');
    assert.throws(() => c.addLayer(s, 3, [0]), /reusable/);
    assert.throws(() => c.setLayerRelease(s, 4, true), /reusable/);
    assert.throws(() => c.setLayerGroups(s, 6, [0]), /not just groups/);
    assert.throws(() => c.setLayerLook(s, 7, 'Colour', []), /own palette/);
    assert.equal(s.isModified(), false);
});

test('the tree ids: new nodes from NextId, existing ids never change', () => {
    const s = load();
    const idsBefore = s.treeElements('Cue').map((e) => e.attr('ID')).concat(s.treeElements('Layer').map((e) => e.attr('ID')));
    const a = c.addCue(s, 2, { name: 'a' });
    const b = c.addLayer(s, a, [0]);
    const d = c.addCue(s, 2, { name: 'd' });
    assert.ok(a < b && b < d);
    const all = s.treeElements('Cue').concat(s.treeElements('Layer')).map((e) => e.attr('ID'));
    for (const id of idsBefore)
        assert.ok(all.includes(id));
    assert.equal(new Set(all).size, all.length, 'no id twice');
    c.nudgeCue(s, a, 1);
    c.setCueNumber(s, d, '1.5');
    assert.equal(s.treeElements('Cue').filter((e) => e.attr('ID') === String(a)).length, 1);
});

test('an existing EditedBy stays, byte safety: only the tree changes', () => {
    const s = load();
    const orig = s.toBytes();
    s.showTree().setAttr('EditedBy', 'web');
    c.addCue(s, 2, { name: 'z' });
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assert.equal((s.doc.text.match(/EditedBy=/g) || []).length, 1);
    const text = s.doc.text;
    const ranges = s.doc.changedByteRanges();
    assert.ok(ranges.length >= 1);
    // Everything before the Show Tree and after it is the input's.
    const dec = new TextDecoder();
    const o = dec.decode(orig);
    const cut = o.indexOf('<ShowTree');
    assert.equal(text.slice(0, cut), o.slice(0, cut));
    const tail = o.indexOf('</ShowTree>');
    assert.equal(text.slice(text.indexOf('</ShowTree>')), o.slice(tail));
});

test('every sample show with a tree: add, move, number, layer, undo-safe', () => {
    for (const f of ['PadBench.qlcc', 'DanceHysteria-0.1.qlcc'])
    {
        const s = load(f);
        const t = tree(s);
        const l = t.productions.flatMap((p) => p.lists).find((x) => x.kind === 'cues' && x.cues.length >= 2);
        if (!l)
            continue;
        const id = c.addCue(s, l.id, { afterCueId: l.cues[0].id, name: 'Web' });
        c.setCueField(s, id, 'fadeIn', 2000);
        const g = Number(s.fixtureGroups()[0].attr('ID'));
        c.addLayer(s, id, [g]);
        c.moveCues(s, [id], l.cues[l.cues.length - 1].id, true);
        const now = list(s, l.id).cues;
        assert.equal(now.at(-1).id, id, f);
        assert.deepEqual(now.map((x) => x.number).sort(n.compareCueNumbers), now.map((x) => x.number), f);
        assert.equal(offsetsDiffer(s.doc), null, f);
        const again = new Show(s.toBytes(), f);
        assert.equal(c.findCue(again, id).cue.fadeIn, 2000, f);
    }
});
