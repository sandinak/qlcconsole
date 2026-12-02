// Every sample show: open + save with no edits = the same bytes, and an
// edit changes its own element's bytes and nothing else.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { basename } from 'node:path';
import { Show } from '../src/show.js';
import { sampleShows, readBytes, offsetsDiffer } from './helpers.mjs';

const shows = sampleShows();

test('there are sample shows to check', () => {
    assert.ok(shows.length >= 3, `only ${shows.length} sample shows found`);
});

for (const path of shows)
{
    const name = basename(path);

    test(`${name}: open and save is byte-identical`, () => {
        const bytes = readBytes(path);
        const show = new Show(bytes, name);
        const out = show.toBytes();
        assert.equal(out.length, bytes.length);
        assert.ok(Buffer.from(out).equals(Buffer.from(bytes)));
        assert.equal(show.isModified(), false);
    });

    test(`${name}: an edit changes only its element`, () => {
        const bytes = readBytes(path);
        const show = new Show(bytes, name);
        // The element to edit: a fixture, else a palette, else a function, else the Engine.
        const el = show.fixtures()[0] || show.palettes()[0] || show.functions()[0] || show.engine;
        const before = new TextDecoder().decode(bytes);
        const start = el.start, end = el.end;
        const tree = show.showTree();
        const treeTag = tree === null ? null : [tree.start, tree.openEnd];
        if (el.name === 'Fixture')
            el.setChildText('Name', 'Edited <by> the web & "co"');
        else
            el.setAttr('Name', 'Edited <by> the web & "co"');
        // Every changed range is inside the element, or the ShowTree's start
        // tag (EditedBy="web": the tree's layers play the fixtures).
        const changes = show.doc.changes;
        assert.ok(changes.length >= 1 && changes.length <= 2, `${changes.length} changes`);
        for (const c of changes)
            assert.ok((c.o0 >= start && c.o1 <= end) || (treeTag !== null && c.o0 >= treeTag[0] && c.o1 <= treeTag[1]),
                      `a change at ${c.o0}-${c.o1} is outside the element (${start}-${end})`);
        // and the bytes between the changes are the same
        const after = show.doc.text;
        let po = 0, pc = 0;
        for (const c of changes)
        {
            assert.equal(after.slice(pc, c.c0), before.slice(po, c.o0));
            po = c.o1;
            pc = c.c1;
        }
        assert.equal(after.slice(pc), before.slice(po));
        if (tree !== null && (el.name === 'Fixture' || el.name === 'Palette'))
            assert.equal(show.showTree().attr('EditedBy'), 'web');
        assert.equal(offsetsDiffer(show.doc), null);
        // and it reads back
        const again = new Show(show.toBytes(), name);
        const el2 = again.fixtures()[0] || again.palettes()[0] || again.functions()[0] || again.engine;
        assert.equal(el.name === 'Fixture' ? el2.childText('Name') : el2.attr('Name'), 'Edited <by> the web & "co"');
    });
}
