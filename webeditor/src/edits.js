/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/edits.js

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
  A list of edits as data, applied to a Show: what the gate's contract test
  (engine/test/webeditor) drives through tools/apply-edits.mjs, and a
  scripted way into everything the page does.

  A target names one element:
    { "fixture": 3 } { "group": 0 } { "palette": 12 }     by ID
    { "production": 1 } { "cueList": 2 } { "cue": 5 } { "layer": 10 }
    { "showTree": true } { "engine": true } { "workspace": true }
    { "path": "Engine/Fixture[2]/Name" }   names from the root's children,
                                           [n] = the nth of that name (0-based)
  Edits:
    { "op": "setAttr",      "target": T, "name": "Name", "value": "Full" }
    { "op": "removeAttr",   "target": T, "name": "Note" }
    { "op": "setText",      "target": T, "value": "..." }
    { "op": "setChildText", "target": T, "child": "Address", "value": "40" }
    { "op": "remove",       "target": T }
    { "op": "insert",       "target": T, "element": SPEC, "after"|"before": T2 }
         SPEC = { "name": "Look", "attrs": [["Key","Colour"]], "text"|"children" }
    { "op": "addFixture", "manufacturer", "model", "mode", "name", "universe",
         "address" }   -- the definition from the library, embedded in the show
    { "op": "addGroup", "name" }
    { "op": "addPalette", "type", "name", "value" }
    { "op": "addTreeNode", "target": T, "element": SPEC, "after"|"before": T2 }
         -- a Production/CueList/Cue/Layer with the next tree ids
  The Patch and Groups pages' own actions (webeditor/src/patch.js, groups.js;
  addresses and universes 1-based, as a person reads them):
    { "op": "patch.add", "manufacturer", "model", "mode", "name", "universe", "address" }
    { "op": "patch.rename", "fixture": ID, "name" }
    { "op": "patch.readdress", "fixture": ID, "universe"?, "address"? }
    { "op": "patch.remove", "fixture": ID }
    { "op": "group.create", "name", "path"? }   { "op": "group.rename", "group": ID, "name" }
    { "op": "group.path", "group": ID, "path" }  { "op": "group.renameFolder", "from", "to" }
    { "op": "group.delete", "group": ID, "force"? }
    { "op": "group.addMember", "group": ID, "fixture": ID, "heads"? }
    { "op": "group.removeMember", "group": ID, "fixture": ID }
    { "op": "group.moveMember", "group": ID, "fixture": ID, "to": index }
  "$N" (a whole string, anywhere in an edit) is the id edit N added.
  Cues, layers and palettes (phases 4-5): the "cueList.*", "cue.*", "layer.*"
  and "palette.*" ops of cueedits.js.
*/

import * as patch from './patch.js';
import * as groups from './groups.js';

import { applyCueEdit } from './cueedits.js';

function treeKind(show, name, id)
{
    return show.treeElements(name).find((e) => Number(e.attr('ID')) === id) || null;
}

export function resolve(show, t)
{
    if (t === undefined || t === null)
        throw new Error('An edit without a target');
    let el = null;
    if (t.fixture !== undefined)
        el = show.fixtureById(Number(t.fixture));
    else if (t.group !== undefined)
        el = show.groupById(Number(t.group));
    else if (t.palette !== undefined)
        el = show.paletteById(Number(t.palette));
    else if (t.production !== undefined)
        el = treeKind(show, 'Production', Number(t.production));
    else if (t.cueList !== undefined)
        el = treeKind(show, 'CueList', Number(t.cueList));
    else if (t.cue !== undefined)
        el = treeKind(show, 'Cue', Number(t.cue));
    else if (t.layer !== undefined)
        el = treeKind(show, 'Layer', Number(t.layer));
    else if (t.showTree)
        el = show.showTree();
    else if (t.engine)
        el = show.engine;
    else if (t.workspace)
        el = show.workspace;
    else if (t.path !== undefined)
    {
        el = show.workspace;
        for (const step of String(t.path).split('/').filter((s) => s.length > 0))
        {
            const m = /^([^[\]]+)(?:\[(\d+)\])?$/.exec(step);
            if (m === null || el === null)
                throw new Error(`A bad path: ${t.path}`);
            el = el.childrenNamed(m[1])[m[2] === undefined ? 0 : Number(m[2])] || null;
        }
    }
    if (el === null)
        throw new Error(`No such element: ${JSON.stringify(t)}`);
    return el;
}

/**
 * @param {import('./show.js').Show} show
 * @param {Array<object>} edits
 * @param {{ definition?: (manufacturer: string, model: string) => Promise<{bytes: Uint8Array, file: string, modes: Array<[string, number]>, sha256: string}|null> }} ctx
 * @returns {Promise<Array<object>>} one result per edit ({ id } for an add)
 */
/* "$N" anywhere in an edit (a whole string) is the id edit N made: the new
   cue, layer, palette or list an earlier edit of the list added. */
function withRefs(value, results)
{
    if (typeof value === 'string')
    {
        const m = /^\$(\d+)$/.exec(value);
        if (m === null)
            return value;
        const r = results[Number(m[1])];
        if (r === undefined || r.id === undefined)
            throw new Error(`${value} is not an id an earlier edit made`);
        return r.id;
    }
    if (Array.isArray(value))
        return value.map((v) => withRefs(v, results));
    if (value !== null && typeof value === 'object')
        return Object.fromEntries(Object.entries(value).map(([k, v]) => [k, withRefs(v, results)]));
    return value;
}

export async function applyEdits(show, edits, ctx = {})
{
    const results = [];
    for (const [i, e0] of edits.entries())
    {
        const e = e0;
        try
        {
            results.push(await applyOne(show, withRefs(e, results), ctx));
        }
        catch (err)
        {
            throw new Error(`Edit ${i} (${e.op}): ${err.message}`);
        }
    }
    return results;
}

async function applyOne(show, e, ctx)
{
    switch (e.op)
    {
        case 'setAttr':
            resolve(show, e.target).setAttr(e.name, e.value);
            return {};
        case 'removeAttr':
            resolve(show, e.target).removeAttr(e.name);
            return {};
        case 'setText':
            resolve(show, e.target).setText(e.value);
            return {};
        case 'setChildText':
            resolve(show, e.target).setChildText(e.child, e.value);
            return {};
        case 'remove':
            resolve(show, e.target).remove();
            return {};
        case 'insert':
        {
            const parent = resolve(show, e.target);
            const where = {};
            if (e.after !== undefined)
                where.after = resolve(show, e.after);
            if (e.before !== undefined)
                where.before = resolve(show, e.before);
            show.doc.insert(parent, e.element, where);
            return {};
        }
        case 'addTreeNode':
        {
            const where = {};
            if (e.after !== undefined)
                where.after = resolve(show, e.after);
            if (e.before !== undefined)
                where.before = resolve(show, e.before);
            const el = show.insertTreeNode(resolve(show, e.target), e.element, where);
            return { id: Number(el.attr('ID')) };
        }
        case 'addGroup':
        {
            const el = show.addFixtureGroup({ name: e.name, id: e.id });
            return { id: Number(el.attr('ID')) };
        }
        case 'addPalette':
        {
            const el = show.addPalette({ type: e.type, name: e.name, value: e.value, id: e.id });
            return { id: Number(el.attr('ID')) };
        }
        case 'addFixture':
        {
            if (typeof ctx.definition !== 'function')
                throw new Error('no fixture library to take the definition from');
            const def = await ctx.definition(e.manufacturer, e.model);
            if (def === null || def === undefined)
                throw new Error(`${e.manufacturer} ${e.model} is not in the library`);
            const mode = def.modes.find((m) => m[0] === e.mode);
            if (mode === undefined)
                throw new Error(`${e.manufacturer} ${e.model} has no mode "${e.mode}"`);
            show.embedDefinition({ manufacturer: e.manufacturer, model: e.model, file: def.file,
                                   bytes: def.bytes, sha256: def.sha256 });
            const el = show.addFixture({ manufacturer: e.manufacturer, model: e.model, mode: e.mode,
                                         name: e.name, universe: e.universe ?? 0, address: e.address ?? 0,
                                         channels: mode[1], id: e.id });
            return { id: Number(el.childText('ID')) };
        }
        case 'patch.add':
        {
            if (typeof ctx.definition !== 'function')
                throw new Error('no fixture library to take the definition from');
            const def = await ctx.definition(e.manufacturer, e.model);
            if (def === null || def === undefined)
                throw new Error(`${e.manufacturer} ${e.model} is not in the library`);
            return { id: patch.addFixture(show, { def: { manufacturer: e.manufacturer, model: e.model, ...def },
                                                  mode: e.mode, name: e.name, universe: e.universe ?? 1,
                                                  address: e.address ?? 1 }) };
        }
        case 'patch.rename':
            patch.renameFixture(show, e.fixture, e.name);
            return {};
        case 'patch.readdress':
            patch.readdressFixture(show, e.fixture, { universe: e.universe, address: e.address });
            return {};
        case 'patch.remove':
            patch.removeFixture(show, e.fixture);
            return {};
        case 'group.create':
            return { id: groups.createGroup(show, { name: e.name, path: e.path }) };
        case 'group.rename':
            groups.renameGroup(show, e.group, e.name);
            return {};
        case 'group.path':
            groups.setGroupPath(show, e.group, e.path);
            return {};
        case 'group.renameFolder':
            return { moved: groups.renameFolder(show, e.from, e.to) };
        case 'group.delete':
            groups.deleteGroup(show, e.group, { force: e.force === true });
            return {};
        case 'group.addMember':
            groups.addMember(show, e.group, e.fixture, e.heads);
            return {};
        case 'group.removeMember':
            groups.removeMember(show, e.group, e.fixture);
            return {};
        case 'group.moveMember':
            groups.moveMember(show, e.group, e.fixture, e.to);
            return {};
        default:
        {
            const r = applyCueEdit(show, e);       // cues, layers, palettes (phases 4-5)
            if (r !== undefined)
                return r;
            throw new Error('unknown op');
        }
    }
}
