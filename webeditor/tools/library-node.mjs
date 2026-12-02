/*
  Q Light Controller Plus - qlcconsole
  webeditor/tools/library-node.mjs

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

/* The fixture library read straight from a folder of .qxf files (the tools'
   and tests' side of what the page gets from the packed library). */

import { readdirSync, readFileSync } from 'node:fs';
import { join, basename } from 'node:path';
import { describe } from './pack-fixtures.mjs';

/** A lookup (manufacturer, model) -> { bytes, file, modes } or null. The
    folder is read on the first call. */
export function libraryLookup(dir)
{
    let map = null;
    const load = () => {
        map = new Map();
        const walk = (d) => {
            for (const e of readdirSync(d, { withFileTypes: true }))
            {
                const p = join(d, e.name);
                if (e.isDirectory())
                    walk(p);
                else if (e.name.endsWith('.qxf'))
                {
                    const bytes = new Uint8Array(readFileSync(p));
                    try
                    {
                        const x = describe(bytes);
                        map.set(`${x.manufacturer}|${x.model}`, { bytes, file: basename(p), modes: x.modes });
                    }
                    catch (err)
                    {
                        // not a definition the library can offer
                    }
                }
            }
        };
        walk(dir);
    };
    return (manufacturer, model) => {
        if (map === null)
            load();
        return map.get(`${manufacturer}|${model}`) || null;
    };
}
