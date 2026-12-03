#!/usr/bin/env node
/*
  Q Light Controller Plus - qlcconsole
  webeditor/tools/apply-edits.mjs

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

/*
  Applies a JSON list of edits (webeditor/src/edits.js) to a show file with
  the web editor's own code, headless:

    node webeditor/tools/apply-edits.mjs IN.qlcc EDITS.json OUT.qlcc [--library DIR]

  --library: where addFixture finds definitions (default resources/fixtures).
  Prints one JSON line: { "ok": true, "results": [...], "modified": bool,
  "changes": [{ "in": [a, b], "out": [c, d] }, ...] } -- the input's bytes
  [a, b) became the output's [c, d); nothing else differs.
  Exit 0 on success, 1 on a bad edit, 2 on a usage error.
*/

import { readFileSync, writeFileSync } from 'node:fs';
import { join, dirname, basename } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Show, sha256Hex } from '../src/show.js';
import { applyEdits } from '../src/edits.js';
import { libraryLookup } from './library-node.mjs';

const REPO = join(dirname(fileURLToPath(import.meta.url)), '..', '..');

async function main(argv)
{
    const args = [...argv];
    let library = join(REPO, 'resources', 'fixtures');
    const li = args.indexOf('--library');
    if (li >= 0)
    {
        library = args[li + 1];
        args.splice(li, 2);
    }
    if (args.length !== 3)
    {
        console.error('usage: apply-edits.mjs IN.qlcc EDITS.json OUT.qlcc [--library DIR]');
        return 2;
    }
    const [inPath, editsPath, outPath] = args;
    const show = new Show(new Uint8Array(readFileSync(inPath)), basename(inPath));
    const edits = JSON.parse(readFileSync(editsPath, 'utf8'));
    if (!Array.isArray(edits))
        throw new Error('The edits file must hold a JSON list');
    const lookup = libraryLookup(library);
    const results = await applyEdits(show, edits, {
        definition: async (m, model) => {
            const d = lookup(m, model);
            return d === null ? null : { ...d, sha256: await sha256Hex(d.bytes) };
        },
    });
    writeFileSync(outPath, show.toBytes());
    // changes: the original file's byte ranges replaced, and where they are
    // in the saved file; every other byte is the same (the gate test checks).
    console.log(JSON.stringify({ ok: true, results, modified: show.isModified(),
                                 changes: show.doc.changedByteRanges() }));
    return 0;
}

main(process.argv.slice(2)).then((rc) => process.exit(rc), (err) => {
    console.log(JSON.stringify({ ok: false, error: err.message }));
    console.error(err.message);
    process.exit(1);
});
