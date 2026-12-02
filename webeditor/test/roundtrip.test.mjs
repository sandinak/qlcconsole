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
        if (el.name === 'Fixture')
            el.setChildText('Name', 'Edited <by> the web & "co"');
        else
            el.setAttr('Name', 'Edited <by> the web & "co"');
        const after = show.doc.text;
        const grown = after.length - before.length;
        assert.equal(after.slice(0, start), before.slice(0, start), 'bytes before the element changed');
        assert.equal(after.slice(end + grown), before.slice(end), 'bytes after the element changed');
        assert.notEqual(after.slice(start, end + grown), before.slice(start, end));
        assert.equal(offsetsDiffer(show.doc), null);
        // and it reads back
        const again = new Show(show.toBytes(), name);
        const el2 = again.fixtures()[0] || again.palettes()[0] || again.functions()[0] || again.engine;
        assert.equal(el.name === 'Fixture' ? el2.childText('Name') : el2.attr('Name'), 'Edited <by> the web & "co"');
    });
}
