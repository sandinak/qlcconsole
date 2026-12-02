// The in-place XML layer: tokenizer edge cases and offsets kept across edits.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { XmlDoc, decodeEntities, escapeAttr } from '../src/xmldoc.js';
import { offsetsDiffer } from './helpers.mjs';

const enc = (s) => new TextEncoder().encode(s);

test('an untouched document saves as the very bytes it opened', () => {
    const b = enc('﻿<?xml version="1.0"?>\r\n<!DOCTYPE W [ <!ENTITY x "y"> ]>\r\n<W a=\'1\' b = "2">\r\n <!-- c > -->\r\n <X><![CDATA[a<b]]>&amp;</X>\r\n</W>\r\n');
    const d = new XmlDoc(b);
    assert.equal(d.toBytes(), b);
    assert.equal(d.root.attr('a'), '1');
    assert.equal(d.root.attr('b'), '2');
    assert.equal(d.root.child('X').text(), 'a<b&');
    assert.equal(d.newline, '\r\n');
});

test('entities and attribute normalization read as XML says', () => {
    assert.equal(decodeEntities('&lt;&gt;&amp;&quot;&apos;&#65;&#x42;'), '<>&"\'AB');
    const d = new XmlDoc('<W a="x&#10;y" b="p\tq"/>');
    assert.equal(d.root.attr('a'), 'x\ny');
    assert.equal(d.root.attr('b'), 'p q');
    assert.equal(escapeAttr('a"<&>\n'), 'a&quot;&lt;&amp;&gt;&#10;');
});

test('a value with ">" in it does not end the tag', () => {
    const d = new XmlDoc('<W><A v="1>2"/><B/></W>');
    assert.deepEqual(d.root.children.map((c) => c.name), ['A', 'B']);
    assert.equal(d.root.child('A').attr('v'), '1>2');
});

test('broken XML is refused with a line number', () => {
    assert.throws(() => new XmlDoc('<W>\n<A>\n</W>'), /does not match.*line 3/);
    assert.throws(() => new XmlDoc('<W a=1/>'), /not quoted/);
    assert.throws(() => new XmlDoc(new Uint8Array([0x3c, 0x57, 0xff, 0x2f, 0x3e])), /not UTF-8/);
});

test('setAttr changes the value only, in the file\'s quotes', () => {
    const d = new XmlDoc("<W>\n <A x='1' y=\"2\"/>\n</W>\n");
    const a = d.root.child('A');
    a.setAttr('x', "it's");
    a.setAttr('y', '3');
    a.setAttr('z', 'new');
    assert.equal(d.text, "<W>\n <A x='it&apos;s' y=\"3\" z=\"new\"/>\n</W>\n");
    assert.equal(a.attr('x'), "it's");
    assert.equal(offsetsDiffer(d), null);
    a.removeAttr('y');
    assert.equal(d.text, "<W>\n <A x='it&apos;s' z=\"new\"/>\n</W>\n");
    assert.equal(offsetsDiffer(d), null);
});

test('setting the same value is no change', () => {
    const b = enc('<W><A x="1"/></W>');
    const d = new XmlDoc(b);
    d.root.child('A').setAttr('x', '1');
    assert.equal(d.isModified(), false);
    assert.equal(d.toBytes(), b);
});

test('setText opens a self-closing element and escapes', () => {
    const d = new XmlDoc('<W>\n <N/>\n <M>old</M>\n</W>');
    d.root.child('N').setText('a<b');
    d.root.child('M').setText('');
    assert.equal(d.text, '<W>\n <N>a&lt;b</N>\n <M></M>\n</W>');
    assert.equal(offsetsDiffer(d), null);
    assert.equal(d.root.child('N').text(), 'a<b');
});

test('insert follows the file\'s indentation, everywhere it can go', () => {
    const d = new XmlDoc('<W>\n  <L ID="1">\n    <K a="1"/>\n  </L>\n  <E/>\n  <F></F>\n</W>\n');
    const l = d.root.child('L');
    d.insert(l, { name: 'K', attrs: [['a', '2']] });
    d.insert(l, { name: 'K', attrs: { a: '0' } }, { before: l.children[0] });
    d.insert(d.root.child('E'), { name: 'X', children: [{ name: 'Y', text: 't' }] });
    d.insert(d.root.child('F'), { name: 'Z' });
    assert.equal(d.text, '<W>\n  <L ID="1">\n    <K a="0"/>\n    <K a="1"/>\n    <K a="2"/>\n  </L>\n'
                         + '  <E>\n    <X>\n      <Y>t</Y>\n    </X>\n  </E>\n  <F>\n    <Z/>\n  </F>\n</W>\n');
    assert.equal(offsetsDiffer(d), null);
});

test('remove takes the element and its line, nothing else', () => {
    const d = new XmlDoc('<W>\r\n <A/>\r\n <B>\r\n  <C/>\r\n </B>\r\n <D/>\r\n</W>');
    d.root.child('B').remove();
    assert.equal(d.text, '<W>\r\n <A/>\r\n <D/>\r\n</W>');
    assert.equal(offsetsDiffer(d), null);
    d.insert(d.root, { name: 'E' });
    assert.equal(d.text, '<W>\r\n <A/>\r\n <D/>\r\n <E/>\r\n</W>');
});

test('many mixed edits keep every offset right', () => {
    const d = new XmlDoc('<W>\n <A n="1">\n  <B/>\n  <C>t</C>\n </A>\n <A n="2"/>\n</W>\n');
    for (let i = 0; i < 30; i++)
    {
        const a = d.root.children[i % d.root.children.length];
        a.setAttr('n', 'v' + i);
        d.insert(a, { name: 'K', attrs: { i: String(i) } });
        if (i % 3 === 0)
            a.children[0].remove();
        if (i % 4 === 0)
            d.insert(d.root, { name: 'A', attrs: { n: 'x' } }, { before: d.root.children[0] });
        assert.equal(offsetsDiffer(d), null, `after edit ${i}`);
    }
});

test('changedByteRanges: removals next to each other cover all they took', () => {
    const text = '<a>\n <b>1</b>\n <b>2</b>\n <b>3</b>\n <c/>\n</a>';
    const d = new XmlDoc(text);
    const bytes = new TextEncoder().encode(text);
    for (const b of d.root.childrenNamed('b').slice(0, 2))
        b.remove();
    d.root.child('c').setAttr('x', '1');
    const out = d.toBytes();
    let pi = 0, po = 0;
    for (const c of d.changedByteRanges())
    {
        assert.deepEqual(out.subarray(po, c.out[0]), bytes.subarray(pi, c.in[0]));
        pi = c.in[1];
        po = c.out[1];
    }
    assert.deepEqual(out.subarray(po), bytes.subarray(pi));
    // an insert into text a change inserted keeps the original span
    const e = new XmlDoc('<a>\n <b/>\n</a>');
    const n = e.insert(e.root, { name: 'x' }, { after: e.root.child('b') });
    e.insert(n, { name: 'y' });
    assert.deepEqual(e.changedByteRanges().map((c) => c.in), [[9, 9]]);
});
