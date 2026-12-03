// tools/build.mjs: the page builds from what is committed (it once was not:
// .gitignore's build* rule kept build.mjs out of git), with no placeholder
// left in the service worker.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, existsSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { build } from '../tools/build.mjs';

test('the page builds: every precached file is there, the worker filled in', () => {
    const out = mkdtempSync(join(tmpdir(), 'webed-build-'));
    try
    {
        const r = build(out, () => {});
        assert.match(r.version, /^[0-9a-f]{12}$/);
        assert.match(r.library, /^[0-9a-f]{12}$/);
        const sw = readFileSync(join(out, 'sw.js'), 'utf8');
        assert.doesNotMatch(sw, /__(VERSION|LIBRARY|PRECACHE)__/);
        const list = JSON.parse(/const SHELL = (\[.*?\]);/.exec(sw)[1]);
        for (const f of list)
            assert.ok(f === './' || existsSync(join(out, f)), `${f} is precached but not built`);
        for (const f of ['index.html', 'app.js', 'xmldoc.js', 'show.js', 'manifest.webmanifest', 'fixtures/index.json',
                         'icons/group.png', 'icons/fixture.png', 'icons/folder.png'])
            assert.ok(list.includes(f), `${f} is not precached`);
        assert.ok(sw.includes(`qlcconsole-web-defs-\${LIBRARY}`), 'definitions are cached by the library version');
        assert.ok(!/clients\.claim/.test(sw), 'a new version never takes an open page over mid-session');
        // The same library builds the same library version (definitions kept).
        const again = build(out, () => {});
        assert.equal(again.library, r.library);
    }
    finally
    {
        rmSync(out, { recursive: true, force: true });
    }
});
