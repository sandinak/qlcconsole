// The fixture library pack: a small index, and per definition the exact
// bytes (gzipped) the page embeds.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, rmSync, readdirSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { gunzipSync } from 'node:zlib';
import { pack } from '../tools/pack-fixtures.mjs';
import { createHash } from 'node:crypto';
import { REPO } from './helpers.mjs';
import { Library } from '../src/library.js';

test('the whole library packs into a small index and one file per definition', async () => {
    const src = join(REPO, 'resources', 'fixtures');
    const out = mkdtempSync(join(tmpdir(), 'webed-pack-'));
    try
    {
        const s = pack(src, out);
        const qxf = [];
        const walk = (d) => { for (const e of readdirSync(d, { withFileTypes: true }))
            e.isDirectory() ? walk(join(d, e.name)) : e.name.endsWith('.qxf') && qxf.push(e.name); };
        walk(src);
        assert.deepEqual(s.problems, []);
        assert.equal(s.definitions, qxf.length);
        assert.ok(s.indexBytes < 400 * 1024, `index is ${s.indexBytes} bytes`);
        const index = JSON.parse(readFileSync(join(out, 'index.json'), 'utf8'));
        assert.equal(index.version, 1);
        assert.equal(index.fixtures.length, qxf.length);
        const slim = index.fixtures.find((f) => index.manufacturers[f[0]] === 'Chauvet' && f[1] === 'SlimPAR 56');
        assert.ok(slim, 'Chauvet SlimPAR 56 is listed');
        assert.equal(slim[3], 'Chauvet/Chauvet-SlimPAR-56.qxf');
        assert.deepEqual(slim[4].find((m) => m[0] === '7-Ch'), ['7-Ch', 7]);
        // Every packed file unpacks to its source's exact bytes (a sample).
        for (const f of index.fixtures.filter((_, i) => i % 97 === 0))
        {
            const gz = readFileSync(join(out, 'defs', f[3] + '.gz'));
            assert.ok(gunzipSync(gz).equals(readFileSync(join(src, f[3]))), f[3]);
        }

        // The page's side: the index, a search, a definition's exact bytes.
        const realFetch = globalThis.fetch;
        globalThis.fetch = async (url) => {
            try
            {
                return new Response(readFileSync(join(out, decodeURIComponent(url.slice('fixtures/'.length)))));
            }
            catch (e)
            {
                return new Response('', { status: 404 });
            }
        };
        try
        {
            const lib = await new Library('fixtures/').load();
            assert.equal(lib.count, qxf.length);
            assert.ok(lib.search('chauvet slimpar 56').some((e) => e.model === 'SlimPAR 56'));
            const d = await lib.definition('Chauvet', 'SlimPAR 56');
            const raw = readFileSync(join(src, 'Chauvet', 'Chauvet-SlimPAR-56.qxf'));
            assert.ok(Buffer.from(d.bytes).equals(raw));
            assert.equal(d.file, 'Chauvet-SlimPAR-56.qxf');
            assert.equal(d.sha256, createHash('sha256').update(raw).digest('hex'));
            assert.equal(await lib.definition('Nobody', 'Nothing'), null);
            // A server that sends Content-Encoding: gzip: the browser hands
            // over the bytes unpacked already.
            globalThis.fetch = async (url) => {
                const gz = readFileSync(join(out, decodeURIComponent(url.slice('fixtures/'.length))));
                return new Response(url.endsWith('.gz') ? gunzipSync(gz) : gz);
            };
            const plain = await lib.definition('Chauvet', 'SlimPAR 56');
            assert.ok(Buffer.from(plain.bytes).equals(raw));
        }
        finally
        {
            globalThis.fetch = realFetch;
        }
    }
    finally
    {
        rmSync(out, { recursive: true, force: true });
    }
});
