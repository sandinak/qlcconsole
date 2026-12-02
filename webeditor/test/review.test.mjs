// The review of fd5b3468c (B1, S1-S5, S10 and the nits), each as a test
// that fails on that commit. From the reviewer's probe1-3.mjs.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { XmlDoc, escapeAttr, escapeText, decodeEntities } from '../src/xmldoc.js';
import { Show } from '../src/show.js';
import { applyEdits } from '../src/edits.js';
import { REPO, readBytes, offsetsDiffer } from './helpers.mjs';

const ok = (d) => assert.equal(offsetsDiffer(d), null);
const padBench = () => new Show(readBytes(join(REPO, 'test-workspaces', 'PadBench.qlcc')), 'PadBench.qlcc');

/* B1: an empty attribute value */

test('B1: an empty attribute value set, then set again', () => {
    const d = new XmlDoc('<r><a x="" y="1"/></r>');
    const a = d.root.children[0];
    a.setAttr('x', 'abc');
    assert.equal(a.attr('x'), 'abc');
    ok(d);
    a.setAttr('x', 'Z');
    assert.equal(d.text, '<r><a x="Z" y="1"/></r>');
    ok(d);
});

test('B1: empty in single quotes, and a new attribute set to "" then changed', () => {
    const d = new XmlDoc("<r><a x=''/></r>");
    const a = d.root.children[0];
    a.setAttr('x', "it's");
    a.setAttr('y', '2');
    ok(d);
    a.setAttr('z', '');
    ok(d);
    a.setAttr('z', '9');
    a.setAttr('x', '');
    a.setAttr('x', 'q');
    assert.equal(d.text, `<r><a x='q' y="2" z="9"/></r>`);
    ok(d);
    d.root.setAttr('a', '');
    d.root.setAttr('a', 'x');
    assert.equal(d.text, `<r a="x"><a x='q' y="2" z="9"/></r>`);
    ok(d);
});

test('B1: PadBench NetworkServer Name="" (the reviewer\'s probe3)', () => {
    const s = padBench();
    const target = [...s.doc.root.descendants()].find((el) => el.attr('Name') === '');
    assert.ok(target, 'an empty Name is there');
    target.setAttr('Name', 'Intro');
    assert.equal(target.attr('Name'), 'Intro');
    target.setAttr('Name', 'Intro');
    target.setAttr('Name', 'Verse');
    assert.equal(target.attr('Name'), 'Verse');
    assert.ok(s.doc.text.includes('Name="Verse"') && !s.doc.text.includes('IntroIntro'));
    ok(s.doc);
});

/* S1: characters XML can not hold */

test('S1: control characters and U+FFFE/FFFF are dropped, a lone surrogate replaced', () => {
    assert.equal(escapeAttr('a\u0001b\u000bc￾d￿'), 'abcd');
    assert.equal(escapeText('a\u0000b\u000cc\tz'), 'abc\tz');
    assert.equal(escapeText('x\uD800y\uDC00z𝄞'), 'x�y�z𝄞');
    const d = new XmlDoc('<r><a/></r>');
    d.root.children[0].setAttr('k', 'v\u0002');
    d.root.children[0].setText('t\u0007');
    assert.equal(d.text, '<r><a k="v">t</a></r>');
});

test('nit: a character reference XML can not hold is an XmlError', () => {
    assert.throws(() => decodeEntities('&#xFFFFFF;'), { name: 'XmlError' });
    assert.throws(() => decodeEntities('&#0;'), { name: 'XmlError' });
});

test('nit: names are checked', () => {
    const d = new XmlDoc('<r/>');
    assert.throws(() => d.root.setAttr('a b', '1'), /not a valid attribute name/);
    assert.throws(() => d.root.setAttr('x"=y', '1'), /not a valid attribute name/);
    assert.throws(() => d.insert(d.root, { name: '1x' }), /not a valid element name/);
    assert.equal(d.isModified(), false);
});

test('nit: a DOCTYPE internal subset with a comment', () => {
    const d = new XmlDoc("<!DOCTYPE r [ <!-- don't --> <!ENTITY e 'v'> ]>\n<r><a/></r>");
    d.root.children[0].setAttr('k', '1');
    ok(d);
});

/* S2: the guard */

const base = '<Workspace>\n <Creator/>\n <Engine>\n  <Palette ID="4" Type="Dimmer" Name="inline" Value="9"/>\n'
           + '  <Palette ID="5" Type="Dimmer" Name="mine" Value="9"/>\n'
           + '  <Function ID="7" Type="Scene" Name="gen"/>\n  <Function ID="8" Type="Scene" Name="own"/>\n'
           + '  <ShowTree NextId="5">\n   <Production ID="1"/>\n'
           + '   <Generated Scenes="7" Collections="" Chasers=""/>\n   <InlinePalettes IDs="4"/>\n  </ShowTree>\n'
           + ' </Engine>\n</Workspace>\n';

async function refused(edits, pattern)
{
    const s = new Show(base);
    await assert.rejects(applyEdits(s, edits), pattern);
    assert.equal(s.isModified(), false, 'a refused edit changes nothing');
    assert.equal(s.doc.text, base);
}

test('S2: the tree, the engine and the root are not removed', async () => {
    await refused([{ op: 'remove', target: { showTree: true } }], /can not be removed/);
    await refused([{ op: 'remove', target: { engine: true } }], /can not be removed/);
    await refused([{ op: 'remove', target: { path: 'Engine/ShowTree/Generated' } }], /app's to write/);
    await refused([{ op: 'remove', target: { path: 'Engine/Function[0]' } }], /generated/);
    await refused([{ op: 'remove', target: { palette: 4 } }], /inline/);
    // an own palette or function may go
    const s = new Show(base);
    await applyEdits(s, [{ op: 'remove', target: { palette: 5 } }]);
    assert.equal(s.paletteById(5), null);
});

test('S2: a raw insert is parsed before the guard looks at it', async () => {
    await refused([{ op: 'insert', target: { engine: true }, element: '<!-- x --><Function ID="9" Type="Scene"/>' }],
                  /exactly one element/);
    await refused([{ op: 'insert', target: { engine: true }, element: '<Function ID="9" Type="Scene"/>' }],
                  /does not write functions/);
    await refused([{ op: 'insert', target: { engine: true }, element: '<Fixture><Function ID="9"/></Fixture>' }],
                  /does not write functions/);
    await refused([{ op: 'insert', target: { engine: true }, element: { name: 'X', children: [{ name: 'Generated' }] } }],
                  /app's to write/);
});

/* S3: a failed insert changes nothing */

test('S3: a bad insert leaves the file as it was', async () => {
    await refused([{ op: 'insert', target: { engine: true }, element: '<A/><B/>' }], /not one well-formed element|exactly one element/);
    await refused([{ op: 'insert', target: { engine: true }, element: '<A>' }], /not one well-formed element/);
    await refused([{ op: 'insert', target: { path: 'Engine/ShowTree/Production' }, element: '<A x=1/>' }],
                  /not one well-formed/);
});

test('S3: insertTreeNode moves NextId on only when the node went in', () => {
    const s = padBench();
    const list = s.cueLists()[0];
    assert.throws(() => s.insertTreeNode(list, { name: 'Cue', attrs: { Name: 'x' }, children: [{ name: 'Layer', attrs: { Collection: '1' }, children: ['<bad'] }] }));
    assert.equal(s.showTree().attr('NextId'), '46');
    assert.equal(s.isModified(), false);
});

/* S4: a removed element is not edited */

test('S4: an element removed is refused, never written into a neighbour', () => {
    const d = new XmlDoc('<r>\n <a/>\n <b x="1"/>\n <c y="2"/>\n</r>');
    const a = d.root.children[0];
    const inner = d.root.children[1];
    a.remove();
    assert.throws(() => a.setAttr('z', 'LONGVALUE'), /no longer in the file/);
    assert.throws(() => a.setText('t'), /no longer in the file/);
    assert.throws(() => d.insert(a, { name: 'k' }), /no longer in the file/);
    inner.remove();
    assert.throws(() => inner.remove(), /no longer in the file/);
    assert.equal(d.text, '<r>\n <c y="2"/>\n</r>');
    ok(d);
});

/* S5: setText over a comment or CDATA */

test('S5: text is not set over a comment or CDATA', () => {
    const d = new XmlDoc('<r><n><!-- keep me -->Old</n><m><![CDATA[x]]></m></r>');
    assert.throws(() => d.root.children[0].setText('New'), /comment, CDATA/);
    assert.throws(() => d.root.children[1].setText('New'), /comment, CDATA/);
    assert.equal(d.isModified(), false);
});

/* S10: addFixture checks the address */

test('S10: a new fixture must fit the universe and not overlap', () => {
    const s = padBench();
    const add = (address, universe = 0, channels = 7) => s.addFixture({ manufacturer: 'Chauvet', model: 'SlimPAR 56',
        mode: '7-Ch', name: 'W', universe, address, channels });
    assert.throws(() => add(-1), /does not fit/);
    assert.throws(() => add(510), /does not fit/);              // 511..517
    assert.throws(() => add(100), /overlaps Wash 1/);           // Wash 1 is 97..103 (0-based)
    assert.throws(() => add(0, 0, 0), /can not be patched/);
    assert.equal(s.isModified(), false);
    assert.equal(add(505).childText('Address'), '505');         // 506..512: fits
    assert.equal(add(0, 1).childText('Universe'), '1');         // another universe is free
    assert.throws(() => s.addFixture({ manufacturer: 'M', model: 'X', mode: 'm', name: 'n', universe: 2,
                                       address: 0, channels: 1, id: 0 }), /already there/);
});

/* S6: effects' <Fixture> references are not fixture ids */

test('S6: an effect\'s <Fixture> reference does not take an id', () => {
    const s = new Show('<Workspace><Engine><Fixture><ID>0</ID></Fixture>'
                       + '<Function ID="1" Type="EFX"><Fixture><ID>1</ID><Head>0</Head></Fixture></Function>'
                       + '<StagedFixtures><Fixture><ID>2</ID></Fixture></StagedFixtures></Engine></Workspace>');
    assert.equal(s.newFixtureId(), 1);
});

/* nits: the tree's id range, <Original> function references */

test('nit: tree ids stop at 4294967294 and skip <Original ID>', () => {
    const s = new Show('<Workspace><Engine><ShowTree NextId="3"><Production ID="1">'
                       + '<Original ID="900"/></Production></ShowTree></Engine></Workspace>');
    assert.equal(s.newTreeId(), 3);
    const full = new Show('<Workspace><Engine><ShowTree NextId="4294967294"/></Engine></Workspace>');
    assert.equal(full.newTreeId(), 4294967294);
    assert.throws(() => full.newTreeId(), /run out of ids/);
});

/* S8 support: the changed ranges as bytes */

test('changedByteRanges: the original ranges replaced, everything else the same', () => {
    const src = '<r>\n <a x="é"/>\n <b/>\n <c/>\n</r>\n';
    const d = new XmlDoc(new TextEncoder().encode(src));
    d.root.children[0].setAttr('x', 'ü2');
    d.root.children[2].remove();
    d.insert(d.root, { name: 'n' }, { after: d.root.children[0] });
    d.root.children[0].setAttr('y', '1');
    const inB = new TextEncoder().encode(src), outB = d.toBytes();
    const r = d.changedByteRanges();
    let pi = 0, po = 0;
    for (const c of r)
    {
        assert.deepEqual(Buffer.from(outB.slice(po, c.out[0])), Buffer.from(inB.slice(pi, c.in[0])));
        pi = c.in[1];
        po = c.out[1];
    }
    assert.deepEqual(Buffer.from(outB.slice(po)), Buffer.from(inB.slice(pi)));
    assert.ok(r.length >= 2);
});

/* Phase 0 (cc2ce5737): a mark the app kept is never taken away */

test('an existing EditedBy mark stays through every edit and a save', () => {
    const src = '<Workspace>\n <Engine>\n  <Palette ID="0" Type="Dimmer" Name="Full" Value="255"/>\n'
              + '  <ShowTree NextId="3" EditedBy="web">\n   <Production ID="1" Name="P"/>\n  </ShowTree>\n'
              + ' </Engine>\n</Workspace>\n';
    const s = new Show(src);
    const t = s.showTree();
    assert.throws(() => t.removeAttr('EditedBy'), /app's to clear/);
    assert.throws(() => t.setAttr('EditedBy', ''), /app's to clear/);
    assert.throws(() => t.setAttr('EditedBy', 'app'), /app's to clear/);
    s.paletteById(0).setAttr('Name', 'Fuller');
    s.productions()[0].setAttr('Name', 'Q');
    s.markTreeEdited();
    const again = new Show(s.toBytes());
    assert.equal(again.showTree().attr('EditedBy'), 'web');
    assert.equal((again.doc.text.match(/EditedBy=/g) || []).length, 1);
    // an edit through the edit list can not take it away either
    return assert.rejects(applyEdits(again, [{ op: 'removeAttr', target: { showTree: true }, name: 'EditedBy' }]),
                          /app's to clear/);
});
