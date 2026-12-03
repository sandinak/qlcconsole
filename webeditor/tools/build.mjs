#!/usr/bin/env node
/*
  Q Light Controller Plus - qlcconsole
  webeditor/tools/build.mjs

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
  Builds the static page into webeditor/dist/ (a build product, never
  committed): the page's files from src/, the fixture library packed from
  resources/fixtures, the app's icons from resources/icons/png, and the
  service worker with its version and list.

    node webeditor/tools/build.mjs [--out DIR]
*/

import { readdirSync, readFileSync, writeFileSync, mkdirSync, copyFileSync, rmSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createHash } from 'node:crypto';
import { pack } from './pack-fixtures.mjs';
import { PNG_ICONS } from '../src/icons.js';

const HERE = dirname(fileURLToPath(import.meta.url));
const WEB = join(HERE, '..');
const REPO = join(WEB, '..');

export function build(out = join(WEB, 'dist'), log = console.log)
{
    rmSync(out, { recursive: true, force: true });
    mkdirSync(out, { recursive: true });
    const src = join(WEB, 'src');
    const shell = [];
    const hash = createHash('sha256');
    for (const f of readdirSync(src).sort())
    {
        if (f === 'sw.js')
            continue;
        copyFileSync(join(src, f), join(out, f));
        shell.push(f);
        hash.update(f).update(readFileSync(join(src, f)));
    }
    // The app's own icons (resources/icons/png), the ones the page uses.
    mkdirSync(join(out, 'icons'), { recursive: true });
    for (const name of PNG_ICONS)
    {
        const f = `icons/${name}.png`;
        copyFileSync(join(REPO, 'resources', 'icons', 'png', `${name}.png`), join(out, f));
        shell.push(f);
        hash.update(f).update(readFileSync(join(out, f)));
    }
    const stats = pack(join(REPO, 'resources', 'fixtures'), join(out, 'fixtures'), { log });
    const indexBytes = readFileSync(join(out, 'fixtures', 'index.json'));
    hash.update(indexBytes);
    const version = hash.digest('hex').slice(0, 12);
    // The library's own version: its index and every packed definition.
    const lib = createHash('sha256').update(indexBytes);
    for (const row of JSON.parse(indexBytes).fixtures)
        lib.update(row[3]).update(readFileSync(join(out, 'fixtures', 'defs', row[3] + '.gz')));
    const library = lib.digest('hex').slice(0, 12);
    const precache = ['./', ...shell, 'fixtures/index.json'];
    const sw = readFileSync(join(src, 'sw.js'), 'utf8')
        .replace("'__VERSION__'", JSON.stringify(version))
        .replace("'__LIBRARY__'", JSON.stringify(library))
        .replace('__PRECACHE__', JSON.stringify(precache));
    writeFileSync(join(out, 'sw.js'), sw);
    if (/__(VERSION|LIBRARY|PRECACHE)__/.test(sw))
        throw new Error('sw.js still has a placeholder');
    log(`webeditor/dist built: version ${version}, library ${library}, ${shell.length + 1} page files`);
    return { version, library, ...stats };
}

if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1])
{
    const args = process.argv.slice(2);
    const i = args.indexOf('--out');
    build(i >= 0 ? args[i + 1] : undefined);
}
