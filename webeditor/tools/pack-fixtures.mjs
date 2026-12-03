#!/usr/bin/env node
/*
  Q Light Controller Plus - qlcconsole
  webeditor/tools/pack-fixtures.mjs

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
  Packs the app's fixture library (resources/fixtures/**\/*.qxf) for the web
  editor: one small index the page loads at start, and one gzip file per
  definition, fetched when a student picks it.

    node webeditor/tools/pack-fixtures.mjs [--src resources/fixtures] [--out webeditor/dist/fixtures]

  index.json:
    { "version": 1, "count": N,
      "manufacturers": ["ADB", ...],
      "fixtures": [[manufacturerIndex, "Model", "Type", "path/in/library.qxf",
                    [["Mode name", channels], ...]], ...] }
  defs/<path>.gz: the .qxf's exact bytes, gzipped. The page embeds those
  bytes (their SHA-256 is the app's check), so they are never rewritten;
  gzip only makes the download small (DecompressionStream in the page).
*/

import { readdirSync, readFileSync, writeFileSync, mkdirSync, rmSync, statSync } from 'node:fs';
import { join, dirname, relative, sep } from 'node:path';
import { fileURLToPath } from 'node:url';
import { gzipSync } from 'node:zlib';
import { XmlDoc } from '../src/xmldoc.js';

const HERE = dirname(fileURLToPath(import.meta.url));
const REPO = join(HERE, '..', '..');

function walk(dir, out = [])
{
    for (const e of readdirSync(dir, { withFileTypes: true }))
    {
        const p = join(dir, e.name);
        if (e.isDirectory())
            walk(p, out);
        else if (e.name.endsWith('.qxf'))
            out.push(p);
    }
    return out;
}

/** What the page needs to list one definition. */
export function describe(bytes)
{
    const doc = new XmlDoc(bytes);
    const root = doc.root;
    if (root.name !== 'FixtureDefinition')
        throw new Error(`root is <${root.name}>`);
    const manufacturer = (root.childText('Manufacturer') || '').trim();
    const model = (root.childText('Model') || '').trim();
    const type = (root.childText('Type') || '').trim();
    const modes = root.childrenNamed('Mode').map((m) => [m.attr('Name') || '', m.childrenNamed('Channel').length]);
    if (!manufacturer || !model)
        throw new Error('no Manufacturer or Model');
    return { manufacturer, model, type, modes };
}

export function pack(src, out, { log = () => {} } = {})
{
    const files = walk(src).sort();
    rmSync(out, { recursive: true, force: true });
    mkdirSync(join(out, 'defs'), { recursive: true });
    const manufacturers = [];
    const mIndex = new Map();
    const fixtures = [];
    const problems = [];
    let raw = 0, packed = 0;
    for (const f of files)
    {
        const rel = relative(src, f).split(sep).join('/');
        const bytes = readFileSync(f);
        let d;
        try
        {
            d = describe(new Uint8Array(bytes));
        }
        catch (e)
        {
            problems.push(`${rel}: ${e.message}`);
            continue;
        }
        if (!mIndex.has(d.manufacturer))
        {
            mIndex.set(d.manufacturer, manufacturers.length);
            manufacturers.push(d.manufacturer);
        }
        fixtures.push([mIndex.get(d.manufacturer), d.model, d.type, rel, d.modes]);
        const gz = gzipSync(bytes, { level: 9 });
        const target = join(out, 'defs', rel + '.gz');
        mkdirSync(dirname(target), { recursive: true });
        writeFileSync(target, gz);
        raw += bytes.length;
        packed += gz.length;
    }
    const index = { version: 1, count: fixtures.length, manufacturers, fixtures };
    const json = JSON.stringify(index);
    writeFileSync(join(out, 'index.json'), json);
    const stats = { definitions: fixtures.length, indexBytes: json.length, rawBytes: raw, packedBytes: packed, problems };
    log(`${fixtures.length} definitions: index ${(json.length / 1024).toFixed(0)} KB, `
        + `definitions ${(raw / 1048576).toFixed(1)} MB -> ${(packed / 1048576).toFixed(1)} MB gzipped`);
    for (const p of problems)
        log(`skipped ${p}`);
    return stats;
}

if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1])
{
    const args = process.argv.slice(2);
    const opt = (name, def) => {
        const i = args.indexOf(name);
        return i >= 0 && args[i + 1] ? args[i + 1] : def;
    };
    const src = opt('--src', join(REPO, 'resources', 'fixtures'));
    const out = opt('--out', join(REPO, 'webeditor', 'dist', 'fixtures'));
    if (!statSync(src, { throwIfNoEntry: false }))
    {
        console.error(`No fixture library at ${src}`);
        process.exit(1);
    }
    const s = pack(src, out, { log: (m) => console.log(m) });
    process.exit(s.definitions > 0 ? 0 : 1);
}
