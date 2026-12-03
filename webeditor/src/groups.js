/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/groups.js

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


/* The Groups page's actions on a Show (phase 3): folders (Path), create,
   rename and delete groups, members and their order. The head-layout grid
   editor is phase 5b: here a member is a whole fixture (all its heads) and
   the heads keep the cells they have. No DOM: the page, the tests and
   apply-edits all call these.

   A group is <FixtureGroup ID><Name/><Path/><Size X Y/><Head X Y Fixture>n</Head>...
   The engine keeps the heads by cell, row by row (QLCPoint order), so
   "order" is which member sits in which cells in that reading order. */

import { MAX_NAME } from './patch.js';

function intOf(v, fallback = 0)
{
    const n = Number(String(v === null || v === undefined ? '' : v).trim());
    return Number.isInteger(n) ? n : fallback;
}

/** "A//B/ " -> "A/B": folders are separated by "/", empty ones dropped. */
export function normalizePath(path)
{
    return String(path === null || path === undefined ? '' : path)
        .split('/').map((s) => s.replace(/[\r\n\t]+/g, ' ').trim()).filter((s) => s !== '').join('/');
}

function cleanName(name)
{
    const n = String(name === null || name === undefined ? '' : name).replace(/[\r\n\t]+/g, ' ').trim();
    if (n === '')
        throw new Error('A group name is needed');
    if (n.length > MAX_NAME)
        throw new Error(`The group name is too long (${MAX_NAME} characters at most)`);
    return n;
}

function groupEl(show, id)
{
    const g = show.groupById(Number(id));
    if (g === null)
        throw new Error(`No group ${id}`);
    return g;
}

function headsOf(g)
{
    return g.childrenNamed('Head').map((el) => ({
        el, x: intOf(el.attr('X')), y: intOf(el.attr('Y')), fixture: intOf(el.attr('Fixture'), -1),
        head: intOf(el.text().trim()),
    })).sort((a, b) => a.y - b.y || a.x - b.x);
}

/** The groups in file order: { id, name, path, members: [{ fixture, name,
    heads, known }], heads }. A member is a fixture, in the order its first
    head is read (row by row). `known` is false for a fixture not in the
    file (a venue's house fixture). */
export function listGroups(show)
{
    return show.fixtureGroups().map((g) => groupInfo(show, g));
}

export function groupInfo(show, g)
{
    const heads = headsOf(g);
    const members = [];
    for (const h of heads)
    {
        let m = members.find((x) => x.fixture === h.fixture);
        if (m === undefined)
        {
            const f = show.fixtureById(h.fixture);
            m = { fixture: h.fixture, name: f === null ? `Fixture ${h.fixture}` : (f.childText('Name') || ''),
                  heads: 0, known: f !== null };
            members.push(m);
        }
        m.heads++;
    }
    const size = g.child('Size');
    return { id: intOf(g.attr('ID'), -1), name: g.childText('Name') || '', path: g.childText('Path') || '',
             members, heads: heads.length,
             width: size === null ? 1 : intOf(size.attr('X'), 1), height: size === null ? 1 : intOf(size.attr('Y'), 1) };
}

/** The folders in use, each with the folders above it, sorted. */
export function listFolders(show)
{
    const out = new Set();
    for (const g of listGroups(show))
    {
        const parts = normalizePath(g.path).split('/').filter((s) => s !== '');
        for (let i = 1; i <= parts.length; i++)
            out.add(parts.slice(0, i).join('/'));
    }
    return [...out].sort((a, b) => a.localeCompare(b));
}

/** Create a group (empty, or in a folder). @returns its id */
export function createGroup(show, { name, path = '' })
{
    const el = show.addFixtureGroup({ name: cleanName(name), path: normalizePath(path) });
    return intOf(el.attr('ID'));
}

export function renameGroup(show, id, name)
{
    groupEl(show, id).setChildText('Name', cleanName(name));
}

/** Put a group in a folder ("" = top level). */
export function setGroupPath(show, id, path)
{
    const g = groupEl(show, id);
    const p = normalizePath(path);
    const pe = g.child('Path');
    if (p === '')
    {
        if (pe !== null)
            pe.remove();
        return;
    }
    if (pe !== null)
        pe.setText(p);
    else
    {
        // Path follows Name, as FixtureGroup::saveXML writes it.
        const name = g.child('Name');
        show.doc.insert(g, { name: 'Path', text: p }, name !== null ? { after: name } : {});
    }
}

/** Rename a folder (and the ones under it): every group at or under
    `from` moves to `to`. @returns how many groups moved */
export function renameFolder(show, from, to)
{
    const f = normalizePath(from), t = normalizePath(to);
    if (f === '')
        throw new Error('Name the folder to rename');
    if (t === '')
        throw new Error('A folder name is needed');
    let n = 0;
    for (const g of listGroups(show))
    {
        const p = normalizePath(g.path);
        if (p === f || p.startsWith(f + '/'))
        {
            setGroupPath(show, g.id, t + p.slice(f.length));
            n++;
        }
    }
    return n;
}

/** What a delete would take with it: the cues whose layers play the group. */
export function groupUsage(show, id)
{
    const cues = [];
    for (const layer of show.layers())
    {
        if (!(layer.attr('Groups') || '').split(/[,\s]+/).includes(String(id)))
            continue;
        const cue = layer.parent;
        if (cue !== null && cue.name === 'Cue' && !cues.some((c) => c.id === intOf(cue.attr('ID'))))
            cues.push({ id: intOf(cue.attr('ID')), number: cue.attr('Number') || '', name: cue.attr('Name') || '' });
    }
    return { cues };
}

/** Delete a group. A group a cue plays is refused unless `force`: those
    layers would play nothing (they are left as they are; the app drops the
    missing group when it bakes). */
export function deleteGroup(show, id, { force = false } = {})
{
    const g = groupEl(show, id);
    const u = groupUsage(show, Number(id));
    if (u.cues.length > 0 && !force)
        throw new Error(`Cues play this group (${u.cues.map((c) => c.number || c.name).join(', ')})`);
    g.remove();
}

/* Members */

/** How many heads a fixture's mode has, from a definition's text (a .qxf):
    its <Mode Name="..."> and the <Head> elements in it, 1 when it has none.
    null when the mode is not in the text. */
export function countHeads(qxfText, modeName)
{
    const text = String(qxfText);
    let from = 0;
    for (;;)
    {
        const at = text.indexOf('<Mode', from);
        if (at < 0)
            return null;
        const end = text.indexOf('</Mode>', at);
        if (end < 0)
            return null;
        const block = text.slice(at, end);
        const m = /^<Mode\b[^>]*\bName="([^"]*)"/.exec(block);
        from = end + 7;
        if (m !== null && unescapeAttr(m[1]) === modeName)
        {
            const n = (block.match(/<Head[\s>]/g) || []).length;
            return n > 0 ? n : 1;
        }
    }
}

function unescapeAttr(s)
{
    return s.replace(/&(lt|gt|amp|quot|apos|#\d+);/g, (m, e) =>
        ({ lt: '<', gt: '>', amp: '&', quot: '"', apos: "'" })[e] || String.fromCharCode(Number(e.slice(1))));
}

/** The head count of a fixture of the show from the definition the show
    embeds, else null (the caller may know it from the library). */
export function embeddedHeadCount(show, fixtureId)
{
    const f = show.fixtureById(Number(fixtureId));
    if (f === null)
        return null;
    const d = show.embeddedDefinitions().find((x) => x.attr('Manufacturer') === f.childText('Manufacturer')
                                                     && x.attr('Model') === f.childText('Model'));
    if (d === undefined)
        return null;
    let text = d.text();
    if (d.attr('Encoding') === 'base64')
    {
        try
        {
            text = new TextDecoder().decode(Uint8Array.from(atob(text.replace(/\s+/g, '')), (c) => c.charCodeAt(0)));
        }
        catch (e)
        {
            return null;
        }
    }
    return countHeads(text, f.childText('Mode') || '');
}

/** Add a fixture to a group: all its heads, in the first free cells (row by
    row, as the app's own "add to group"), the group growing a row when it
    is full. `heads`: how many (the definition's; 1 when the page does not
    know). A fixture already a member is refused. */
export function addMember(show, groupId, fixtureId, heads)
{
    const g = groupEl(show, groupId);
    const fid = Number(fixtureId);
    if (show.fixtureById(fid) === null)
        throw new Error(`No fixture ${fixtureId}`);
    if (headsOf(g).some((h) => h.fixture === fid))
        throw new Error('The fixture is already in the group');
    let n = heads === undefined || heads === null ? embeddedHeadCount(show, fid) : Number(heads);
    if (n === null || !Number.isInteger(n) || n < 1)
        n = 1;
    const size = g.child('Size');
    let w = size === null ? 1 : Math.max(1, intOf(size.attr('X'), 1));
    let h = size === null ? 1 : Math.max(1, intOf(size.attr('Y'), 1));
    const taken = new Set(headsOf(g).map((x) => `${x.x},${x.y}`));
    const cells = [];
    for (let y = 0; cells.length < n; y++)
        for (let x = 0; x < w && cells.length < n; x++)
            if (!taken.has(`${x},${y}`))
                cells.push([x, y]);
    const maxY = Math.max(...cells.map((c) => c[1])) + 1;
    // The Size first (a head outside it is read, but the grid should hold it).
    if (maxY > h)
    {
        h = maxY;
        if (size !== null)
            size.setAttr('Y', String(h));
        else
            show.doc.insert(g, { name: 'Size', attrs: [['X', String(w)], ['Y', String(h)]] },
                            g.child('Name') !== null ? { after: g.child('Path') || g.child('Name') } : {});
    }
    // Heads go after the last head (or after Size), keeping the file's order.
    let after = g.childrenNamed('Head').pop() || g.child('Size');
    cells.forEach(([x, y], i) => {
        after = show.doc.insert(g, { name: 'Head', attrs: [['X', String(x)], ['Y', String(y)], ['Fixture', String(fid)]],
                                     text: String(i) }, after ? { after } : {});
    });
}

export function removeMember(show, groupId, fixtureId)
{
    const g = groupEl(show, groupId);
    const mine = g.childrenNamed('Head').filter((h) => intOf(h.attr('Fixture'), -1) === Number(fixtureId));
    if (mine.length === 0)
        throw new Error('The fixture is not in the group');
    for (const h of mine)
        h.remove();
}

/** Move a member to position `to` (0-based) among the members. The cells
    stay where they are (and their sub-group tags with them); the fixtures
    are dealt into them again in the new order, each fixture's heads in
    head order. */
export function moveMember(show, groupId, fixtureId, to)
{
    const g = groupEl(show, groupId);
    const heads = headsOf(g);                    // reading order = the cells
    const order = [];
    for (const h of heads)
        if (!order.includes(h.fixture))
            order.push(h.fixture);
    const from = order.indexOf(Number(fixtureId));
    if (from < 0)
        throw new Error('The fixture is not in the group');
    const target = Math.max(0, Math.min(order.length - 1, Number(to)));
    if (!Number.isInteger(target))
        throw new Error('Move to a position in the group');
    if (target === from)
        return;
    order.splice(target, 0, order.splice(from, 1)[0]);
    const deal = [];
    for (const fid of order)
        for (const h of heads.filter((x) => x.fixture === fid).sort((a, b) => a.head - b.head))
            deal.push({ fixture: h.fixture, head: h.head });
    heads.forEach((cell, i) => {
        const d = deal[i];
        if (cell.fixture !== d.fixture)
            cell.el.setAttr('Fixture', String(d.fixture));
        if (cell.head !== d.head)
            cell.el.setText(String(d.head));
    });
}

/** The head count of a fixture: from the definition the show embeds, else
    the library's (fetched; offline it may be missing), else 1. */
export async function headsFor(show, fixtureId, library)
{
    const e = embeddedHeadCount(show, fixtureId);
    if (e !== null)
        return e;
    const f = show.fixtureById(Number(fixtureId));
    if (f === null || library === null || library === undefined || library.index === null)
        return 1;
    try
    {
        const d = await library.definition(f.childText('Manufacturer'), f.childText('Model'));
        if (d !== null)
            return countHeads(new TextDecoder().decode(d.bytes), f.childText('Mode') || '') || 1;
    }
    catch (err)
    {
        // offline and never fetched: one head
    }
    return 1;
}
