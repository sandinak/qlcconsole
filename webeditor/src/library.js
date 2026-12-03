/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/library.js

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

/* The packed fixture library (tools/pack-fixtures.mjs) in the page: the
   index at start, a definition's exact bytes when one is picked. */

import { sha256Hex } from './show.js';

export class Library
{
    constructor(base = 'fixtures/')
    {
        this.base = base;
        this.index = null;
    }

    async load()
    {
        if (this.index !== null)
            return this;
        const r = await fetch(this.base + 'index.json');
        if (!r.ok)
            throw new Error(`The fixture library is not there (${r.status})`);
        this.index = await r.json();
        return this;
    }

    get count()
    {
        return this.index === null ? 0 : this.index.fixtures.length;
    }

    /** { manufacturer, model, type, path, modes: [[name, channels]] } */
    entry(row)
    {
        return { manufacturer: this.index.manufacturers[row[0]], model: row[1], type: row[2],
                 path: row[3], modes: row[4] };
    }

    find(manufacturer, model)
    {
        const row = this.index.fixtures.find((f) => this.index.manufacturers[f[0]] === manufacturer && f[1] === model);
        return row === undefined ? null : this.entry(row);
    }

    /** Every word of the query in "manufacturer model type". */
    search(query, limit = 50)
    {
        const words = String(query).toLowerCase().split(/\s+/).filter((w) => w.length > 0);
        const out = [];
        for (const row of this.index.fixtures)
        {
            const hay = `${this.index.manufacturers[row[0]]} ${row[1]} ${row[2]}`.toLowerCase();
            if (words.every((w) => hay.includes(w)))
            {
                out.push(this.entry(row));
                if (out.length >= limit)
                    break;
            }
        }
        return out;
    }

    /** The definition's bytes, exactly as in the app's library, ready for
        Show.embedDefinition(). */
    async definition(manufacturer, model)
    {
        const e = this.find(manufacturer, model);
        if (e === null)
            return null;
        const url = this.base + 'defs/' + e.path.split('/').map(encodeURIComponent).join('/') + '.gz';
        const r = await fetch(url);
        if (!r.ok)
            throw new Error(`${manufacturer} ${model}: the definition could not be fetched (${r.status})`);
        let bytes = new Uint8Array(await r.arrayBuffer());
        // A server that sends .gz with Content-Encoding: gzip has the browser
        // unpack it already: only gzip's magic number means it is still packed.
        if (bytes.length >= 2 && bytes[0] === 0x1f && bytes[1] === 0x8b)
        {
            const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
            bytes = new Uint8Array(await new Response(stream).arrayBuffer());
        }
        return { bytes, file: e.path.split('/').pop(), modes: e.modes, sha256: await sha256Hex(bytes) };
    }
}
