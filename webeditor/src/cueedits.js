/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/cueedits.js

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
  Phases 4 and 5 as edits in data (the same ones the page's buttons run),
  for edits.js / tools/apply-edits.mjs and the gate's contract test:

    { "op": "cueList.add",    "production": 1, "name": "Act 2", "mode": "Tracking" }
    { "op": "cueList.rename", "list": 2, "name": "..." }
    { "op": "cue.add",        "list": 2, "after": 3 | "first" | omitted (last), "name": "...", "number": "4.1" }
    { "op": "cue.set",        "cue": 3, "field": "name|note|fadeIn|fadeOut|hold", "value": ... }
                              (times in seconds as text or number; hold "go" waits for GO)
    { "op": "cue.number",     "cue": 3, "number": "2.5" }
    { "op": "cue.move",       "cues": [3], "anchor": 5, "after": true }
    { "op": "cue.nudge",      "cue": 3, "dir": -1 }
    { "op": "cue.renumber",   "cue": 3, "start": 1, "step": 1 }
    { "op": "cue.delete",     "cue": 3 }
    { "op": "layer.add",      "cue": 3, "groups": [0, 1], "name": "Washes" }
    { "op": "layer.groups",   "layer": 4, "groups": [0] }
    { "op": "layer.name",     "layer": 4, "name": "..." }
    { "op": "layer.release",  "layer": 4, "release": true }
    { "op": "layer.look",     "layer": 4, "key": "Colour", "palettes": [1] }   [] removes it
    { "op": "layer.delete",   "layer": 4 }
    { "op": "palette.add",    "spec": { "type": "Color", "name": "Red", "rgb": "#ff0000", ... } }
    { "op": "palette.set",    "palette": 1, "spec": { ... } }
    { "op": "palette.rename", "palette": 1, "name": "..." }
    { "op": "palette.folder", "palette": 1, "folder": "Reds/Warm" }
*/

import * as cues from './cues.js';
import * as pal from './palettes.js';

function seconds(v)
{
    const ms = typeof v === 'number' ? Math.round(v * 1000) : cues.secondsToMs(v);
    if (ms === null || !Number.isFinite(ms) || ms < 0)
        throw new Error('A time is 0 or more seconds.');
    return ms;
}

/** Applies one cue / layer / palette edit; undefined when `e` is not one. */
export function applyCueEdit(show, e)
{
    switch (e.op)
    {
        case 'cueList.add':
            return { id: cues.addCueList(show, e.production, e.name, e.mode) };
        case 'cueList.rename':
            cues.renameCueList(show, e.list, e.name);
            return {};
        case 'cueList.mode':
            cues.setCueListMode(show, e.list, e.mode);
            return {};
        case 'cue.add':
            return { id: cues.addCue(show, e.list, { afterCueId: e.after === undefined ? null : e.after, name: e.name, number: e.number }) };
        case 'cue.set':
        {
            const timed = ['fadeIn', 'fadeOut', 'hold'].includes(e.field);
            let value = e.value;
            if (timed)
                value = e.field === 'hold' && /^(go|wait|infinite)$/i.test(String(e.value)) ? cues.HOLD_GO : seconds(e.value);
            cues.setCueField(show, e.cue, e.field, value);
            return {};
        }
        case 'cue.number':
            cues.setCueNumber(show, e.cue, e.number);
            return {};
        case 'cue.move':
            return { numbers: cues.moveCues(show, e.cues, e.anchor, !!e.after) };
        case 'cue.nudge':
            return { numbers: cues.nudgeCue(show, e.cue, e.dir < 0 ? -1 : 1) };
        case 'cue.renumber':
            return { numbers: cues.renumberLevel(show, e.cue, e.start, e.step) };
        case 'cue.delete':
            cues.deleteCue(show, e.cue);
            return {};
        case 'layer.add':
            return { id: cues.addLayer(show, e.cue, e.groups, e.name) };
        case 'layer.groups':
            cues.setLayerGroups(show, e.layer, e.groups);
            return {};
        case 'layer.name':
            cues.setLayerName(show, e.layer, e.name);
            return {};
        case 'layer.release':
            cues.setLayerRelease(show, e.layer, !!e.release);
            return {};
        case 'layer.look':
            cues.setLayerLook(show, e.layer, e.key, e.palettes);
            return {};
        case 'layer.delete':
            cues.deleteLayer(show, e.layer);
            return {};
        case 'palette.add':
            return { id: pal.createPalette(show, e.spec) };
        case 'palette.set':
            pal.setPaletteValue(show, e.palette, e.spec);
            return {};
        case 'palette.rename':
            pal.renamePalette(show, e.palette, e.name);
            return {};
        case 'palette.folder':
            pal.setPaletteFolder(show, e.palette, e.folder);
            return {};
        default:
            return undefined;
    }
}
