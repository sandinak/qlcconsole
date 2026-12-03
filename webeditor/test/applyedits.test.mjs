// tools/apply-edits.mjs, as the engine's webeditor_test runs it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, writeFileSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { execFileSync, spawnSync } from 'node:child_process';
import { Show } from '../src/show.js';
import { REPO, offsetsDiffer } from './helpers.mjs';

const CLI = join(REPO, 'webeditor', 'tools', 'apply-edits.mjs');

test('apply-edits: a list of edits, a fixture from the library embedded', () => {
    const dir = mkdtempSync(join(tmpdir(), 'webed-apply-'));
    try
    {
        const edits = [
            { op: 'setChildText', target: { fixture: 1 }, child: 'Name', value: 'Spot Two' },
            { op: 'setChildText', target: { fixture: 1 }, child: 'Address', value: '200' },
            { op: 'setAttr', target: { cue: 6 }, name: 'Name', value: 'Two Looks' },
            { op: 'addFixture', manufacturer: 'Chauvet', model: 'SlimPAR 56', mode: '3-Ch',
              name: 'Wash 3', universe: 1, address: 0 },
            { op: 'addPalette', type: 'Dimmer', name: 'Low', value: '30' },
            { op: 'addTreeNode', target: { cueList: 2 }, element: { name: 'Cue', attrs: [['Number', '6'], ['Name', 'Web']] } },
        ];
        writeFileSync(join(dir, 'e.json'), JSON.stringify(edits));
        const out = execFileSync(process.execPath, [CLI, join(REPO, 'test-workspaces', 'PadBench.qlcc'),
                                                    join(dir, 'e.json'), join(dir, 'out.qlcc')], { encoding: 'utf8' });
        const r = JSON.parse(out);
        assert.equal(r.ok, true);
        assert.equal(r.results[3].id, 5);
        assert.equal(r.results[4].id, 13);
        assert.equal(r.results[5].id, 46);
        const s = new Show(new Uint8Array(readFileSync(join(dir, 'out.qlcc'))), 'out.qlcc');
        assert.equal(offsetsDiffer(s.doc), null);
        assert.equal(s.fixtureById(1).childText('Name'), 'Spot Two');
        assert.equal(s.fixtureById(5).childText('Channels'), '3');
        assert.equal(s.embeddedDefinitions().length, 1);
        assert.equal(s.showTree().attr('EditedBy'), 'web');

        // A bad edit: exit 1, nothing written over.
        writeFileSync(join(dir, 'bad.json'), JSON.stringify([{ op: 'remove', target: { fixture: 99 } }]));
        const bad = spawnSync(process.execPath, [CLI, join(dir, 'out.qlcc'), join(dir, 'bad.json'), join(dir, 'bad.qlcc')],
                              { encoding: 'utf8' });
        assert.equal(bad.status, 1);
        assert.match(bad.stdout, /No such element/);
    }
    finally
    {
        rmSync(dir, { recursive: true, force: true });
    }
});
