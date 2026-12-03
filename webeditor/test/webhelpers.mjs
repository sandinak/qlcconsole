/*
  Q Light Controller Plus - Unit test
  webeditor/test/webhelpers.mjs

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

import assert from 'node:assert/strict';
import { join } from 'node:path';
import { Show, sha256Hex } from '../src/show.js';
import { REPO, readBytes, offsetsDiffer } from './helpers.mjs';
import { libraryLookup } from '../tools/library-node.mjs';

export const lookup = libraryLookup(join(REPO, 'resources', 'fixtures'));
export async function slimpar()
{
    const d = lookup('Chauvet', 'SlimPAR 56');
    return { manufacturer: 'Chauvet', model: 'SlimPAR 56', ...d, sha256: await sha256Hex(d.bytes) };
}
export const padBench = () => new Show(readBytes(join(REPO, 'test-workspaces', 'PadBench.qlcc')), 'PadBench.qlcc');
export const bigShow = () => new Show(readBytes(join(REPO, 'test-workspaces', 'DanceHysteria-0.1.qlcc')), 'D.qlcc');

/** Every byte of the saved file outside the changed ranges is the input's. */
export function assertOnlyChanged(show, original)
{
    const out = show.toBytes();
    let pi = 0, po = 0;
    for (const c of show.doc.changedByteRanges())
    {
        const [i0, i1] = c.in, [o0, o1] = c.out;
        assert.deepEqual(out.subarray(po, o0), original.subarray(pi, i0), `bytes ${pi}-${i0} moved`);
        pi = i1; po = o1;
    }
    assert.deepEqual(out.subarray(po), original.subarray(pi), 'the tail moved');
    assert.equal(offsetsDiffer(show.doc), null);
}
