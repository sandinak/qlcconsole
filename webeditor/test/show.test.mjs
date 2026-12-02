// The show layer: where things are, ids as the app gives them, the
// EditedBy mark, embedded definitions.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { Show, fitsCDATA, sha256Hex } from '../src/show.js';
import { REPO, readBytes, offsetsDiffer } from './helpers.mjs';

const padBench = () => new Show(readBytes(join(REPO, 'test-workspaces', 'PadBench.qlcc')), 'PadBench.qlcc');

test('PadBench: counts and name', () => {
    const s = padBench();
    assert.deepEqual(s.counts(), { fixtures: 5, groups: 2, palettes: 13, cues: 18, cueLists: 4, functions: 36 });
    assert.equal(s.name(), 'Pad Bench');
    assert.equal(s.fixtureById(2).childText('Name'), 'Shutter Spot');
    assert.equal(s.paletteById(12).attr('Type'), 'Aim');
});

test('ids: fixture after the last one, groups and palettes the first free', () => {
    const s = new Show('<Workspace><Engine><Fixture><ID>3</ID></Fixture><Fixture><ID>7</ID></Fixture>'
                       + '<Fixture><ID>1</ID></Fixture><FixtureGroup ID="0"/><FixtureGroup ID="2"/>'
                       + '<Palette ID="1"/><Function ID="0"/></Engine></Workspace>');
    assert.equal(s.newFixtureId(), 2);       // the last loaded is 1; 1 is taken
    assert.equal(s.newGroupId(), 1);
    assert.equal(s.newPaletteId(), 0);
    assert.equal(s.newFunctionId(), 1);
});

test('the tree id: NextId, raised over the ids in the tree, then moved on', () => {
    const s = padBench();
    const next = s.newTreeId();
    assert.equal(next, 46);
    assert.equal(s.showTree().attr('NextId'), '47');
    const t = new Show('<Workspace><Engine><ShowTree NextId="2"><Production ID="9"/></ShowTree></Engine></Workspace>');
    assert.equal(t.newTreeId(), 10);
});

test('EditedBy="web" when the tree or a palette changes, not for a fixture', () => {
    let s = padBench();
    s.fixtures()[0].setChildText('Name', 'X');
    s.addFixtureGroup({ name: 'New' });
    assert.equal(s.showTree().attr('EditedBy'), null);
    s.cues()[0].setAttr('Name', 'Renamed');
    assert.equal(s.showTree().attr('EditedBy'), 'web');

    s = padBench();
    s.paletteById(0).setAttr('Value', '200');
    assert.equal(s.showTree().attr('EditedBy'), 'web');

    s = padBench();
    s.addPalette({ type: 'Dimmer', name: 'Low', value: '30' });
    assert.equal(s.showTree().attr('EditedBy'), 'web');
    assert.equal(offsetsDiffer(s.doc), null);

    s = padBench();
    s.paletteById(3).remove();
    assert.equal(s.showTree().attr('EditedBy'), 'web');
});

test('new elements go where the app writes them', () => {
    const s = padBench();
    const f = s.addFixture({ manufacturer: 'Chauvet', model: 'SlimPAR 56', mode: '7-Ch', name: 'Wash 3',
                             universe: 0, address: 111, channels: 7 });
    assert.equal(f.childText('ID'), '5');
    assert.equal(s.engine.children[s.engine.children.indexOf(f) + 1].name, 'FixtureGroup');
    const g = s.addFixtureGroup({ name: 'All' });
    assert.equal(g.attr('ID'), '2');
    assert.equal(s.engine.children[s.engine.children.indexOf(g) + 1].name, 'Palette');
    const p = s.addPalette({ type: 'Color', name: 'Green', value: '#00ff00000000' });
    assert.equal(p.attr('ID'), '13');
    assert.equal(s.engine.children[s.engine.children.indexOf(p) + 1].name, 'Function');
    const nl = s.doc.newline;     // a Windows checkout may have CRLF
    assert.ok(s.doc.text.includes(`${nl}  <Fixture>${nl}   <Manufacturer>Chauvet</Manufacturer>${nl}`));
    assert.equal(offsetsDiffer(s.doc), null);
});

test('embedding a definition as ShowEmbedding::saveXML does', async () => {
    const s = padBench();
    const bytes = readBytes(join(REPO, 'resources', 'fixtures', 'Chauvet', 'Chauvet-SlimPAR-56.qxf'));
    const sha = await sha256Hex(bytes);
    const el = s.embedDefinition({ manufacturer: 'Chauvet', model: 'SlimPAR 56', file: 'Chauvet-SlimPAR-56.qxf',
                                   bytes, sha256: sha, embedded: new Date('2026-12-02T10:00:00Z') });
    assert.equal(el.parent.name, 'Embedded');
    assert.equal(el.attr('SHA256'), sha);
    assert.equal(el.attr('Embedded'), '2026-12-02T10:00:00Z');
    if (bytes.includes(13))      // CRLF (a Windows checkout): base64, as the app does
        assert.equal(el.text(), Buffer.from(bytes).toString('base64'));
    else
        assert.equal(el.text(), new TextDecoder().decode(bytes));  // CDATA, exact
    assert.equal(s.embedDefinition({ manufacturer: 'Chauvet', model: 'SlimPAR 56', file: 'x', bytes, sha256: sha }), null);
    assert.equal(offsetsDiffer(s.doc), null);

    // No <Embedded> yet: one is made after <Creator>.
    const t = new Show('<Workspace>\n <Creator/>\n <Engine/>\n</Workspace>\n');
    t.embedDefinition({ manufacturer: 'M', model: 'X', file: 'M-X.qxf', bytes: new TextEncoder().encode('a\r\nb'), sha256: 'h' });
    const d = t.embeddedDefinitions()[0];
    assert.equal(d.attr('Encoding'), 'base64');       // a CR does not survive CDATA
    assert.equal(d.text(), Buffer.from('a\r\nb').toString('base64'));
    assert.deepEqual(t.workspace.children.map((c) => c.name), ['Creator', 'Embedded', 'Engine']);
});

test('fitsCDATA is the app\'s rule', () => {
    const e = (s) => new TextEncoder().encode(s);
    assert.equal(fitsCDATA(e('ok\n\tfine')), 'ok\n\tfine');
    assert.equal(fitsCDATA(e('a]]>b')), null);
    assert.equal(fitsCDATA(e('a\rb')), null);
    assert.equal(fitsCDATA(e('a\u0001b')), null);
    assert.equal(fitsCDATA(new Uint8Array([0xc3])), null);
});
