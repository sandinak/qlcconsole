// Phase 5: palettes (webeditor/src/palettes.js), session undo, and the edits as data.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { Show } from '../src/show.js';
import { Session } from '../src/session.js';
import { applyEdits } from '../src/edits.js';
import * as p from '../src/palettes.js';
import * as c from '../src/cues.js';
import { parseLength, formatLength } from '../src/units.js';
import { REPO, readBytes, offsetsDiffer } from './helpers.mjs';

const load = (f = 'PadBench.qlcc') => new Show(readBytes(join(REPO, 'test-workspaces', f)), f);
const get = (s, id) => p.readPalettes(s).find((x) => x.id === id);

test('colour: #rrggbb, extra emitters as the app writes them', () => {
    assert.deepEqual(p.parseColour('#ff8000'), { rgb: '#ff8000', extras: null });
    assert.deepEqual(p.parseColour('#FF8000ff0a00'), { rgb: '#ff8000', extras: [255, 10, 0] });
    assert.equal(p.parseColour('#ff80'), null);
    assert.equal(p.parseColour('red'), null);
    assert.equal(p.formatColour('#FF0000', [0, 0, 0]), '#ff0000000000');
    assert.equal(p.formatColour('#ff0000'), '#ff0000');            // auto white stays auto
    assert.equal(p.formatColour('#112233', [255, 16, 1]), '#112233ff1001');
    assert.throws(() => p.formatColour('#ff0000', [0, 0, 256]), /0 to 255/);
    assert.throws(() => p.formatColour('#ff0000', [0, 0]), /0 to 255/);
    assert.throws(() => p.formatColour('ff0000'), /#rrggbb/);
    assert.equal(p.percentToByte(100), 255);
    assert.equal(p.percentToByte(50), 128);
    assert.equal(p.byteToPercent(178), 70);
    assert.equal(p.byteToPercent(p.percentToByte(37)), 37);
});

test('create: each type as the app writes it, ids first free, EditedBy', () => {
    const s = load();
    const n = s.palettes().length;
    const before = s.paletteById(0) && new Set(s.palettes().map((e) => Number(e.attr('ID'))));
    const col = p.createPalette(s, { type: 'Color', name: 'Warm', rgb: '#FFB000', extras: [0, 0, 0], folder: 'Colours/Warm' });
    const dim = p.createPalette(s, { type: 'Dimmer', name: 'Half', percent: 50 });
    const sh = p.createPalette(s, { type: 'Shutter', name: 'Open', percent: 100 });
    const pt = p.createPalette(s, { type: 'PanTilt', name: 'Front', pan: 270, tilt: 135 });
    assert.equal(s.palettes().length, n + 4);
    for (const id of [col, dim, sh, pt])
        assert.ok(!before.has(id));
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    const raw = (id) => s.paletteById(id).raw();
    assert.match(raw(col), /^<Palette ID="\d+" Type="Color" Name="Warm" Path="Palettes\/Colours\/Warm" Folders="1" Value="#ffb000000000"\/>$/);
    assert.match(raw(dim), /Type="Dimmer" Name="Half" Value="128"\/>$/);
    assert.match(raw(sh), /Type="Shutter" Name="Open" Value="255"\/>$/);
    assert.match(raw(pt), /Type="PanTilt" Name="Front" Value="270,135"\/>$/);
    assert.equal(get(s, col).folder, 'Colours/Warm');
    assert.deepEqual(get(s, col).colour, { rgb: '#ffb000', extras: [0, 0, 0] });
    assert.equal(offsetsDiffer(s.doc), null);
    assert.throws(() => p.createPalette(s, { type: 'Color', name: ' ' }), /needs a name/);
    assert.throws(() => p.createPalette(s, { type: 'Effect', name: 'x' }), /makes/);
    assert.throws(() => p.createPalette(s, { type: 'Dimmer', name: 'x', percent: 101 }), /0 to 100/);
    assert.throws(() => p.createPalette(s, { type: 'PanTilt', name: 'x', pan: 1.5 }), /whole number/);
    assert.throws(() => p.createPalette(s, { type: 'Color', name: 'x', folder: 'Show Tree' }), /app keeps/);
});

test('Pan, Tilt, and edit each value; fanned and wheel colours handled', () => {
    const s = load();
    const pan = p.createPalette(s, { type: 'Pan', name: 'P', degrees: 90 });
    const tilt = p.createPalette(s, { type: 'Tilt', name: 'T', degrees: 45 });
    assert.equal(get(s, pan).degrees, 90);
    p.setPaletteValue(s, tilt, { degrees: 100 });
    assert.equal(s.paletteById(tilt).attr('Value'), '100');
    p.setPaletteValue(s, 5, { pan: 300 });                       // PanTilt keeps its tilt
    const pt = get(s, 5);
    assert.equal(pt.pan, 300);
    p.setPaletteValue(s, 10, { rgb: '#00ff00' });                // 13-char form kept
    assert.equal(s.paletteById(10).attr('Value'), '#00ff00000000');
    p.setPaletteValue(s, 10, { extras: [255, 0, 0] });
    assert.equal(s.paletteById(10).attr('Value'), '#00ff00ff0000');
    p.setPaletteValue(s, 0, { percent: 25 });
    assert.equal(s.paletteById(0).attr('Value'), '64');
    p.setPaletteValue(s, 3, { percent: 0 });
    assert.equal(s.paletteById(3).attr('Value'), '0');
    const w = new Show('<Workspace><Engine><Palette ID="1" Type="Color" Name="Red" ColourMacro="Red" Value="#ff0000"/>'
        + '<Palette ID="2" Type="Color" Name="Auto" Value="#102030"/></Engine></Workspace>');
    assert.throws(() => p.setPaletteValue(w, 1, { rgb: '#00ff00' }), /wheel slot/);
    p.setPaletteValue(w, 2, { rgb: '#ffffff' });
    assert.equal(w.paletteById(2).attr('Value'), '#ffffff', 'an auto-white colour stays auto');
    assert.equal(w.showTree(), null);
});

test('rename and folder: both attributes, removed together', () => {
    const s = load();
    p.renamePalette(s, 10, '  Red & "Bold"  ');
    assert.equal(s.paletteById(10).attr('Name'), 'Red & "Bold"');
    p.setPaletteFolder(s, 10, '/Colours//Warm/');
    assert.equal(s.paletteById(10).attr('Path'), 'Palettes/Colours/Warm');
    assert.equal(s.paletteById(10).attr('Folders'), '1');
    p.setPaletteFolder(s, 10, 'Palettes/Reds');
    assert.equal(s.paletteById(10).attr('Path'), 'Palettes/Reds');
    assert.deepEqual(p.folders(s), ['Reds']);
    p.setPaletteFolder(s, 10, '');
    assert.equal(s.paletteById(10).hasAttr('Path'), false);
    assert.equal(s.paletteById(10).hasAttr('Folders'), false);
    assert.throws(() => p.renamePalette(s, 10, ''), /needs a name/);
    assert.throws(() => p.renamePalette(s, 999, 'x'), /not in the show/);
    assert.equal(offsetsDiffer(s.doc), null);
});

test('effect, gobo and the rest are view-only; a cue\'s own palette is the app\'s', () => {
    const s = load();
    assert.equal(get(s, 6).editable, false);
    const before = s.toBytes();
    assert.throws(() => p.renamePalette(s, 6, 'x'), /view-only/);
    assert.throws(() => p.setPaletteValue(s, 6, { percent: 1 }), /view-only/);
    assert.throws(() => p.setPaletteFolder(s, 7, 'x'), /view-only/);
    assert.deepEqual(s.toBytes(), before);
    const w = new Show('<Workspace><Engine><Palette ID="4" Type="Dimmer" Name="own" Value="10"/><Palette ID="5" Type="Gobo" Name="g" Value="2"/>'
        + '<ShowTree NextId="3"><InlinePalettes IDs="4"/></ShowTree></Engine></Workspace>');
    assert.throws(() => p.setPaletteValue(w, 4, { percent: 5 }), /app writes it/);
    assert.equal(get(w, 5).editable, false);
});

test('aim: a stage point in millimetres, metres with three decimals in the file', () => {
    const s = load();
    const t0 = p.readStageTargets(s)[0];
    assert.deepEqual([t0.x, t0.y], [3658, 3048]);
    // Typed in the Units setting.
    assert.equal(Math.round(parseLength("12' 6\"", 'ft-in')), 3810);
    const id = p.createPalette(s, { type: 'Aim', name: 'Downstage', x: parseLength("12' 6\"", 'ft-in'), y: 1500, z: 0, folder: 'Aims' });
    const a = get(s, id);
    assert.equal(a.type, 'Aim');
    assert.deepEqual([a.target.x, a.target.y, a.target.z], [3810, 1500, 0]);
    assert.match(a.target.el.raw(), /^<StageTarget ID="1" Name="Downstage" X="3.810" Y="1.500" Z="0.000"\/>$/);
    assert.match(a.el.raw(), /Type="Aim" Name="Downstage" Path="Palettes\/Aims" Folders="1" StageTarget="1"\/>$/);
    assert.equal(a.el.hasAttr('Value'), false);
    assert.equal(formatLength(a.target.x, 'ft-in'), "12' 6\"");
    // Its own point moves where it is; a point another palette uses stays.
    p.setPaletteValue(s, id, { x: 4000 });
    assert.equal(get(s, id).target.x, 4000);
    assert.equal(get(s, id).targetId, 1);
    p.setPaletteValue(s, 12, { x: 5000 });                       // PadBench: palette 12 alone on target 0
    assert.equal(get(s, 12).target.x, 5000);
    const twin = p.createPalette(s, { type: 'Aim', name: 'Twin', targetId: 0 });
    assert.equal(get(s, twin).targetId, 0);
    p.setPaletteValue(s, twin, { y: 2000 });
    assert.notEqual(get(s, twin).targetId, 0);
    assert.equal(get(s, twin).target.y, 2000);
    assert.equal(p.readStageTargets(s).find((t) => t.id === 0).y, 3048, 'the shared point did not move');
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assert.throws(() => p.createPalette(s, { type: 'Aim', name: 'x', targetId: 99 }), /not in the show/);
    assert.throws(() => p.createPalette(s, { type: 'Aim', name: 'x', x: NaN }), /not a length/);
    assert.equal(offsetsDiffer(s.doc), null);
});

test('aim with no stage plan: refused, nothing changed', () => {
    const w = new Show('<Workspace><Engine><ShowTree NextId="3"/></Engine></Workspace>');
    assert.throws(() => p.createPalette(w, { type: 'Aim', name: 'x' }), /no stage plan/);
    assert.equal(w.isModified(), false);
});

test('a palette change alone marks the tree (EditedBy) and touches only the palette', () => {
    const s = load();
    const orig = new TextDecoder().decode(s.toBytes());
    p.renamePalette(s, 0, 'Renamed');
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    const now = s.doc.text;
    const a = orig.indexOf('<Palette ID="0"'), b = orig.indexOf('\n', a);
    const t = orig.indexOf('<ShowTree'), tEnd = orig.indexOf('>', t);
    // Outside the palette's line and the tree's start tag: identical.
    const strip = (x) => x.replace(/<Palette ID="0"[^\n]*/, '').replace(/<ShowTree[^>]*>/, '');
    assert.equal(strip(now), strip(orig));
    assert.ok(b > a && tEnd > t);
});

test('session undo: exact, redo, rollback of a failed step', () => {
    const s = new Session(load());
    const base = s.show.toBytes();
    assert.equal(s.isDirty(), false);
    const id = s.run('Add cue', (show) => c.addCue(show, 2, { name: 'one' }));
    s.run('New palette', (show) => p.createPalette(show, { type: 'Dimmer', name: 'Q', percent: 10 }));
    assert.equal(s.isDirty(), true);
    assert.equal(s.undoLabel(), 'New palette');
    assert.throws(() => s.run('Bad', (show) => {
        c.addCue(show, 2, { name: 'half' });
        c.setCueNumber(show, id, 'zzz');                         // throws after a change
    }), /isn't a cue number/);
    assert.equal(c.findList(s.show, 2).list.cues.length, 6, 'the failed step left no half-added cue');
    s.undo();
    assert.equal(s.show.palettes().length, 13);
    s.undo();
    assert.deepEqual(s.show.toBytes(), base, 'undo gives back the exact bytes');
    assert.equal(s.isDirty(), false);
    assert.equal(s.canUndo(), false);
    assert.equal(s.undo(), false);
    s.redo();
    assert.equal(c.findList(s.show, 2).list.cues.length, 6);
    assert.equal(s.canRedo(), true);
    s.redo();
    assert.equal(s.show.palettes().length, 14);
    s.undo();
    s.run('Other', (show) => c.addCue(show, 3, { name: 'x' }));
    assert.equal(s.canRedo(), false, 'a new step drops the redo');
    // A step that changes nothing is not a step.
    const n = s.undoStack.length;
    s.run('Nothing', () => {});
    assert.equal(s.undoStack.length, n);
    s.markSaved();
    assert.equal(s.isDirty(), false);
    const small = new Session(load(), { limit: 2 });
    for (let i = 0; i < 4; i++)
        small.run('a', (show) => c.addCue(show, 2, { name: String(i) }));
    assert.equal(small.undoStack.length, 2);
});

test('the edits as data: the same code the page runs (cueedits.js)', async () => {
    const s2 = load();
    const res = await applyEdits(s2, [
        { op: 'cue.add', list: 28, after: 'first', name: 'Edit cue' },
        { op: 'palette.add', spec: { type: 'Color', name: 'Web red', rgb: '#ff0000', extras: [0, 0, 0] } },
    ]);
    const cueId = res[0].id, palId = res[1].id;
    await applyEdits(s2, [
        { op: 'cue.set', cue: cueId, field: 'fadeIn', value: '2.5' },
        { op: 'cue.set', cue: cueId, field: 'hold', value: 'go' },
        { op: 'cue.set', cue: cueId, field: 'note', value: 'hi' },
        { op: 'layer.add', cue: cueId, groups: [0] },
    ]);
    const layerId = c.findCue(s2, cueId).cue.layers[0].id;
    await applyEdits(s2, [
        { op: 'layer.look', layer: layerId, key: 'Colour', palettes: [palId] },
        { op: 'layer.release', layer: layerId, release: true },
        { op: 'palette.rename', palette: palId, name: 'Web red 2' },
        { op: 'palette.folder', palette: palId, folder: 'Web' },
        { op: 'palette.set', palette: palId, spec: { rgb: '#00ff00' } },
        { op: 'cue.nudge', cue: cueId, dir: 1 },
    ]);
    const cue = c.findCue(s2, cueId).cue;
    assert.deepEqual([cue.fadeIn, cue.hold, cue.note], [2500, c.HOLD_GO, 'hi']);
    assert.deepEqual(cue.layers[0].looks.map((l) => [l.key, l.palettes]), [['Colour', [palId]]]);
    assert.equal(cue.layers[0].release, true);
    assert.equal(get(s2, palId).name, 'Web red 2');
    assert.equal(s2.showTree().attr('EditedBy'), 'web');
    await assert.rejects(applyEdits(s2, [{ op: 'cue.number', cue: cueId, number: 'q' }]), /isn't a cue number/);
    await assert.rejects(applyEdits(s2, [{ op: 'nonsense' }]), /unknown op/);
});

test('"$N" in an edit is the id an earlier edit made', async () => {
    const s = load();
    const res = await applyEdits(s, [
        { op: 'palette.add', spec: { type: 'Dimmer', name: 'R', percent: 10 } },
        { op: 'cue.add', list: 2, name: 'R' },
        { op: 'layer.add', cue: '$1', groups: [0] },
        { op: 'layer.look', layer: '$2', key: 'Dimmer', palettes: ['$0'] },
    ]);
    assert.deepEqual(c.findLayer(s, res[2].id).layer.looks.map((l) => l.palettes), [[res[0].id]]);
    await assert.rejects(applyEdits(s, [{ op: 'cue.delete', cue: '$5' }]), /not an id an earlier edit made/);
});
