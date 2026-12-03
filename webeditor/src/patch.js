/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/patch.js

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


/* The Patch page's actions on a Show (phase 2): the fixtures, their
   universes and addresses, adding from the library, readdress, rename and
   remove. No DOM here: the page calls these, the tests and apply-edits call
   them too, and every change goes through Show/XmlDoc (in place, EditedBy).

   Addresses in this API are 1-based (what a person reads); the file's
   <Address> is 0-based and is converted here, once. Universes the same: the
   page says Universe 1, the file says 0. */

export const MAX_NAME = 200;

function intOf(v, fallback = 0)
{
    const n = Number(String(v === null || v === undefined ? '' : v).trim());
    return Number.isInteger(n) ? n : fallback;
}

function cleanName(name, what = 'name')
{
    const n = String(name === null || name === undefined ? '' : name).replace(/[\r\n\t]+/g, ' ').trim();
    if (n === '')
        throw new Error(`A ${what} is needed`);
    if (n.length > MAX_NAME)
        throw new Error(`The ${what} is too long (${MAX_NAME} characters at most)`);
    return n;
}

function row(el)
{
    const patched = (el.childText('Patched') || '').trim() !== 'False';
    const address = intOf(el.childText('Address'));
    const channels = intOf(el.childText('Channels'), 1);
    const universe = intOf(el.childText('Universe'));
    return {
        el, id: intOf(el.childText('ID'), -1), name: el.childText('Name') || '',
        manufacturer: el.childText('Manufacturer') || '', model: el.childText('Model') || '',
        mode: el.childText('Mode') || '', universe: universe + 1, address: address + 1,
        channels, last: address + channels, patched,
    };
}

/** The show's fixtures in file order: { id, name, manufacturer, model, mode,
    universe (1-based), address (1-based first channel), last (1-based last
    channel), channels, patched }. An unpatched (inventory) fixture claims no
    address. */
export function listFixtures(show)
{
    return show.fixtures().map(row);
}

/** The universes: those the show names, and any a fixture uses that it does
    not name. { number (1-based), name, fixtures, channelsUsed }. */
export function listUniverses(show)
{
    const out = new Map();
    const map = show.engine === null ? null : show.engine.child('InputOutputMap');
    if (map !== null)
        for (const u of map.childrenNamed('Universe'))
        {
            const n = intOf(u.attr('ID'), -1) + 1;
            if (n >= 1)
                out.set(n, { number: n, name: u.attr('Name') || '', fixtures: 0, channelsUsed: 0 });
        }
    for (const f of listFixtures(show))
    {
        if (!out.has(f.universe))
            out.set(f.universe, { number: f.universe, name: '', fixtures: 0, channelsUsed: 0 });
        const u = out.get(f.universe);
        u.fixtures++;
        if (f.patched)
            u.channelsUsed += f.channels;
    }
    return [...out.values()].sort((a, b) => a.number - b.number);
}

/** Who a span of channels would overlap: null when it is free, else the
    first fixture in the way { id, name, address, last }. `exceptId` is the
    fixture being moved (it never clashes with itself). */
export function findClash(show, universe, address, channels, exceptId = null)
{
    const a = address, z = address + channels - 1;
    for (const f of listFixtures(show))
    {
        if (!f.patched || f.universe !== universe || f.id === exceptId)
            continue;
        if (a <= f.last && f.address <= z)
            return { id: f.id, name: f.name, address: f.address, last: f.last };
    }
    return null;
}

/** The first address (1-based) at or after `from` where `channels` fit in
    the universe without overlapping a fixture, else null (it is full). */
export function nextFreeAddress(show, universe, channels, exceptId = null, from = 1)
{
    const spans = listFixtures(show)
        .filter((f) => f.patched && f.universe === universe && f.id !== exceptId)
        .sort((a, b) => a.address - b.address);
    let at = Math.max(1, from);
    for (const f of spans)
    {
        if (f.last < at)
            continue;
        if (f.address >= at + channels)
            break;
        at = f.last + 1;
    }
    return at + channels - 1 <= 512 ? at : null;
}

/** A check without a change: null when `channels` at `address` in `universe`
    is fine, else the sentence the page shows. */
export function checkPlacement(show, universe, address, channels, exceptId = null)
{
    if (!Number.isInteger(universe) || universe < 1)
        return 'Pick a universe (1 or higher)';
    if (!Number.isInteger(address) || address < 1)
        return 'The address is a number from 1 to 512';
    if (!Number.isInteger(channels) || channels < 1)
        return 'The fixture has no channels';
    if (address + channels - 1 > 512)
        return `${channels} channels from ${address} run past 512`;
    const c = findClash(show, universe, address, channels, exceptId);
    return c === null ? null : `Overlaps ${c.name} (${c.address}-${c.last})`;
}

/** Add a fixture from a library definition and embed that definition.
    @param def  { manufacturer, model, file, bytes, sha256, modes: [[name, channels]] }
    @returns the new fixture's id */
export function addFixture(show, { def, mode, name, universe, address })
{
    if (def === null || def === undefined)
        throw new Error('Pick a fixture first');
    const m = def.modes.find((x) => x[0] === mode);
    if (m === undefined)
        throw new Error(`${def.manufacturer} ${def.model} has no mode "${mode}"`);
    const fname = cleanName(name === undefined || name === null || String(name).trim() === '' ? def.model : name, 'fixture name');
    const problem = checkPlacement(show, Number(universe), Number(address), m[1]);
    if (problem !== null)
        throw new Error(problem);
    // Nothing changes when the fixture is refused (checked above); the
    // definition goes in first so a saved file never has a fixture without it.
    show.embedDefinition({ manufacturer: def.manufacturer, model: def.model, file: def.file,
                           bytes: def.bytes, sha256: def.sha256 });
    const el = show.addFixture({ manufacturer: def.manufacturer, model: def.model, mode, name: fname,
                                 universe: Number(universe) - 1, address: Number(address) - 1, channels: m[1] });
    return intOf(el.childText('ID'));
}

function fixtureEl(show, id)
{
    const el = show.fixtureById(Number(id));
    if (el === null)
        throw new Error(`No fixture ${id}`);
    return el;
}

export function renameFixture(show, id, name)
{
    fixtureEl(show, id).setChildText('Name', cleanName(name, 'fixture name'));
}

/** Move a fixture to another universe and/or address (1-based). Omitted: unchanged. */
export function readdressFixture(show, id, { universe, address })
{
    const el = fixtureEl(show, id);
    const f = row(el);
    const u = universe === undefined ? f.universe : Number(universe);
    const a = address === undefined ? f.address : Number(address);
    if (f.patched)
    {
        const problem = checkPlacement(show, u, a, f.channels, f.id);
        if (problem !== null)
            throw new Error(problem);
    }
    else if (!Number.isInteger(u) || u < 1 || !Number.isInteger(a) || a < 1 || a + f.channels - 1 > 512)
        throw new Error('That address does not fit in a universe (1-512)');
    if (u !== f.universe)
        el.setChildText('Universe', String(u - 1));
    if (a !== f.address)
        el.setChildText('Address', String(a - 1));
}

/** What would be affected by removing a fixture: the groups it is a member
    of, the cues whose layers play those groups, and the functions (scenes,
    effects) that mention it. */
export function fixtureUsage(show, id)
{
    const groups = [];
    for (const g of show.fixtureGroups())
        if (g.childrenNamed('Head').some((h) => intOf(h.attr('Fixture'), -1) === id))
            groups.push({ id: intOf(g.attr('ID'), -1), name: g.childText('Name') || '' });
    const gids = new Set(groups.map((g) => String(g.id)));
    const cues = [];
    for (const layer of show.layers())
    {
        const used = (layer.attr('Groups') || '').split(/[,\s]+/).some((v) => gids.has(v));
        if (!used || layer.parent === null || layer.parent.name !== 'Cue')
            continue;
        const cue = layer.parent;
        if (!cues.some((c) => c.id === intOf(cue.attr('ID'))))
            cues.push({ id: intOf(cue.attr('ID')), number: cue.attr('Number') || '', name: cue.attr('Name') || '' });
    }
    const gen = show.generatedFunctionIds();
    const fns = new Set();
    for (const f of show.functions())
    {
        if (gen.has(intOf(f.attr('ID'), -1)))
            continue;
        for (const v of f.descendants('FixtureVal'))
            if (intOf(v.attr('ID'), -1) === id)
                fns.add(f.attr('Name') || `Function ${f.attr('ID')}`);
    }
    return { groups, cues, functions: [...fns] };
}

/** Remove a fixture, and its heads from every group (as the app does).
    A show's own functions that mention it are left as they are: the app
    ignores a value for a fixture that is gone. */
export function removeFixture(show, id)
{
    const el = fixtureEl(show, id);
    for (const g of show.fixtureGroups())
        for (const h of g.childrenNamed('Head'))
            if (intOf(h.attr('Fixture'), -1) === Number(id))
                h.remove();
    el.remove();
}
