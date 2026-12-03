/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/cues.js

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
  Phase 4: the Show Tree's cue lists, cues and layers (docs/design/
  WEB_EDITOR.md). Reads the tree into a plain model and edits it in place
  through Show: ids from NextId, EditedBy="web" (Show sets it), no
  Collection or Chaser on anything new, an existing id never changed.

  Tracking, Release/Untrack and the look a cue plays stay the app's: the
  page edits the tree, the app's bake on open rebuilds what plays.

  Every edit checks everything first and changes the file after, or throws
  with a sentence a person can read and changes nothing. A cue's number and
  order follow engine/src/showtreenumbering.cpp (cuenumbers.js).
*/

import {
    isCueNumber, compareCueNumbers, numberAt, cueNumberAt, numberBetween,
    numberForInsertIn, normalizeNumbering,
} from './cuenumbers.js';

export const HOLD_GO = 4294967294;          // Function::infiniteSpeed(): waits for GO
const MAX_MS = 4294967293;

/* The looks this page edits: key -> the palette types that make it. */
export const LOOK_KEYS = {
    Colour: ['Color'],
    Dimmer: ['Dimmer'],
    Position: ['Pan', 'Tilt', 'PanTilt', 'Aim'],
    Shutter: ['Shutter'],
};
export const LOOK_ORDER = ['Colour', 'Dimmer', 'Position', 'Shutter'];

function ids(text)
{
    return (text || '').split(',').map((s) => s.trim()).filter((s) => s !== '' && /^\d+$/.test(s)).map(Number);
}

function uint(el, name, fallback = 0)
{
    const v = el.attr(name);
    return v !== null && /^\d+$/.test(v.trim()) ? Number(v) : fallback;
}

/* The model */

function readLook(el)
{
    return {
        el,
        key: el.attr('Key') || '',
        palettes: ids(el.attr('Palettes')),
        // Looks the page leaves to the app: a cue's own (inline) palettes,
        // None, a value.
        plain: !el.hasAttr('Own') && !el.hasAttr('None') && !el.hasAttr('Value'),
    };
}

function readLayer(el)
{
    return {
        el,
        id: Number(el.attr('ID')),
        name: el.attr('Name') || '',
        groups: ids(el.attr('Groups')),
        fixtures: ids(el.attr('Fixtures')),
        sets: ids(el.attr('Sets')),
        function: el.attr('Function'),
        parent: el.hasAttr('Parent') ? Number(el.attr('Parent')) : null,
        release: el.attr('Release') === '1',
        reusable: el.hasAttr('Reusable'),
        looks: el.childrenNamed('Look').map(readLook),
        // Only a layer that is groups and plain looks is the page's.
        editable: !el.hasAttr('Reusable') && !el.hasAttr('Function') && !el.hasAttr('Fixtures')
            && !el.hasAttr('Sets') && el.attr('Groups') !== null,
    };
}

function readCue(el)
{
    return {
        el,
        id: Number(el.attr('ID')),
        number: el.attr('Number') || '',
        name: el.attr('Name') || '',
        note: el.attr('Note') || '',
        fadeIn: uint(el, 'FadeIn'),
        fadeOut: uint(el, 'FadeOut'),
        hold: uint(el, 'Hold', HOLD_GO),
        reusable: el.hasAttr('Reusable'),
        cueLooks: el.childrenNamed('Look').length,
        layers: el.childrenNamed('Layer').map(readLayer),
    };
}

/** The tree: productions with their lists. kind 'cues' (a CueList, what the
    page edits), 'looks' (the hits) or 'subcues' (a cue's sub-cues). */
export function readTree(show)
{
    const t = show.showTree();
    const out = { productions: [], hasTree: t !== null };
    if (t === null)
        return out;
    for (const p of t.childrenNamed('Production'))
    {
        const prod = {
            el: p, id: Number(p.attr('ID')), name: p.attr('Name') || '',
            numbering: normalizeNumbering(p.attr('Numbering')), lists: [],
        };
        for (const l of p.children)
        {
            const kind = l.name === 'CueList' ? 'cues' : l.name === 'Looks' ? 'looks'
                : l.name === 'SubCues' ? 'subcues' : null;
            if (kind === null)
                continue;
            prod.lists.push({
                el: l, id: Number(l.attr('ID')), name: l.attr('Name') || '', kind,
                looks: kind === 'looks',
                subOf: kind === 'subcues' && l.hasAttr('Cue') ? Number(l.attr('Cue')) : null,
                mode: l.attr('Mode') === 'Tracking' ? 'Tracking' : 'NonTracking',
                cues: l.childrenNamed('Cue').map(readCue),
            });
        }
        out.productions.push(prod);
    }
    return out;
}

/** Finders over a fresh read. */
export function findCue(show, cueId)
{
    for (const p of readTree(show).productions)
        for (const l of p.lists)
            if (l.kind === 'cues')
            {
                const c = l.cues.find((x) => x.id === cueId);
                if (c !== undefined)
                    return { production: p, list: l, cue: c };
            }
    return null;
}

export function findList(show, listId)
{
    for (const p of readTree(show).productions)
    {
        const l = p.lists.find((x) => x.id === listId && x.kind === 'cues');
        if (l !== undefined)
            return { production: p, list: l };
    }
    return null;
}

export function findLayer(show, layerId)
{
    for (const p of readTree(show).productions)
        for (const l of p.lists)
            if (l.kind === 'cues')
                for (const c of l.cues)
                {
                    const layer = c.layers.find((x) => x.id === layerId);
                    if (layer !== undefined)
                        return { production: p, list: l, cue: c, layer };
                }
    return null;
}

function mustCue(show, id)
{
    const f = findCue(show, id);
    if (f === null)
        throw new Error('That cue is not in a cue list any more.');
    return f;
}

/* Numbers */

/** Numbers the sub-cues of cue `cueId` would have if it were `number`. */
function derivedNumbers(production, cueId, number)
{
    const out = [];
    for (const s of production.lists)
        if (s.kind === 'subcues' && s.subOf === cueId)
            for (let k = 0; k < s.cues.length; k++)
                out.push(cueNumberAt(s, k, number));
    return out;
}

/** The full numbers of the sub-cues of the cues of `list`. */
export function takenNumbers(production, list)
{
    const out = [];
    for (const s of production.lists)
    {
        if (s.kind !== 'subcues')
            continue;
        const at = list.cues.findIndex((c) => c.id === s.subOf);
        if (at < 0)
            continue;
        const up = cueNumberAt(list, at);
        for (let k = 0; k < s.cues.length; k++)
            out.push(cueNumberAt(s, k, up));
    }
    return out;
}

function numberedAs(list, number, except = -1)
{
    for (let i = 0; i < list.cues.length; i++)
        if (list.cues[i].id !== except && compareCueNumbers(numberAt(list, i), number) === 0)
            return i;
    return -1;
}

function cueText(c, number)
{
    return c.name === '' ? number : `${number} ${c.name}`;
}

/** null when cue `cueId` of `list` may be numbered `number`, else why not
    (checkNumber). */
export function whyNotNumber(production, list, cueId, number)
{
    if (number === '')
        return 'A cue needs a number.';
    if (!isCueNumber(number))
        return `“${number}” isn't a cue number: digits and dots, as 4, 2.5 or 0.0.4.`;
    const taken = numberedAs(list, number, cueId);
    if (taken >= 0)
        return `${number} is taken: cue ${cueText(list.cues[taken], numberAt(list, taken))} has it.`;
    for (let i = 0; i < list.cues.length; i++)
    {
        const c = list.cues[i];
        if (c.id !== cueId && derivedNumbers(production, c.id, numberAt(list, i)).includes(number))
            return `${number} is a sub-cue of cue ${cueText(c, numberAt(list, i))}: a cue numbered so would hide it from show control.`;
    }
    for (const d of derivedNumbers(production, cueId, number))
    {
        const hit = numberedAs(list, d, cueId);
        if (hit >= 0)
            return `Its sub-cue would be ${d}, cue ${cueText(list.cues[hit], d)}'s number.`;
    }
    return null;
}

/** Give every cue without a Number the one it answers to (its position), for
    good, before cues move (materialize). */
function materialize(listEl)
{
    const cues = listEl.childrenNamed('Cue');
    cues.forEach((c, i) => {
        if (!(c.attr('Number') || '').trim())
            c.setAttr('Number', String(i + 1));
    });
}

/** Put the cue elements of a list in `order` (ids), moving only what is out
    of place: each moved cue is lifted out and put back after its
    predecessor, byte for byte, its ids kept. */
function reorder(listEl, order)
{
    const have = () => listEl.childrenNamed('Cue').map((c) => Number(c.attr('ID')));
    let cur = have();
    // The cues that keep their relative order stay: the longest increasing run.
    const rank = new Map(order.map((id, i) => [id, i]));
    const seq = cur.map((id) => rank.get(id));
    const best = [];                    // longest increasing subsequence (O(n^2) is fine here)
    const len = seq.map(() => 1), prev = seq.map(() => -1);
    for (let i = 0; i < seq.length; i++)
        for (let j = 0; j < i; j++)
            if (seq[j] < seq[i] && len[j] + 1 > len[i])
            {
                len[i] = len[j] + 1;
                prev[i] = j;
            }
    let end = len.indexOf(Math.max(0, ...len));
    while (end >= 0)
    {
        best.push(cur[end]);
        end = prev[end];
    }
    const stay = new Set(best);
    for (let i = 0; i < order.length; i++)
    {
        const id = order[i];
        if (stay.has(id))
            continue;
        const el = listEl.childrenNamed('Cue').find((c) => Number(c.attr('ID')) === id);
        const raw = el.raw();
        el.remove();
        const sibs = listEl.childrenNamed('Cue');
        const before = i === 0 ? null : sibs.find((c) => Number(c.attr('ID')) === order[i - 1]);
        if (before)
            listEl.doc.insert(listEl, raw, { after: before });
        else if (sibs.length > 0)
            listEl.doc.insert(listEl, raw, { before: sibs[0] });
        else
            listEl.doc.insert(listEl, raw);
        stay.add(id);
    }
    cur = have();
    if (cur.join() !== order.join())
        throw new Error('The cues could not be put in that order.');
}

/* Lists */

/** A new cue list in a production. Mode 'Tracking' | 'NonTracking'. */
export function addCueList(show, productionId, name, mode = 'NonTracking')
{
    const p = readTree(show).productions.find((x) => x.id === productionId);
    if (p === undefined)
        throw new Error('No such production.');
    if (!String(name).trim())
        throw new Error('A cue list needs a name.');
    if (mode !== 'Tracking' && mode !== 'NonTracking')
        throw new Error('A cue list is Tracking or NonTracking.');
    const lastList = p.lists.filter((l) => l.kind === 'cues').pop();
    const el = show.insertTreeNode(p.el, { name: 'CueList', attrs: [['Name', String(name).trim()], ['Mode', mode]] },
                                   lastList !== undefined ? { after: lastList.el } : {});
    return Number(el.attr('ID'));
}

export function renameCueList(show, listId, name)
{
    const f = findList(show, listId);
    if (f === null)
        throw new Error('No such cue list.');
    if (!String(name).trim())
        throw new Error('A cue list needs a name.');
    f.list.el.setAttr('Name', String(name).trim());
}

export function setCueListMode(show, listId, mode)
{
    const f = findList(show, listId);
    if (f === null)
        throw new Error('No such cue list.');
    if (mode !== 'Tracking' && mode !== 'NonTracking')
        throw new Error('A cue list is Tracking or NonTracking.');
    f.list.el.setAttr('Mode', mode);
}

/* Cues */

/** A new cue after cue `afterCueId` (null: first), numbered by the app's rule
    for the show's scheme. Returns the new cue's id. */
export function addCue(show, listId, { afterCueId = null, name = '', number = null } = {})
{
    const f = findList(show, listId);
    if (f === null)
        throw new Error('No such cue list.');
    const { production, list } = f;
    let after = list.cues.length - 1;
    if (afterCueId === 'first')
        after = -1;
    else if (afterCueId !== null && afterCueId !== undefined)
    {
        after = list.cues.findIndex((c) => c.id === afterCueId);
        if (after < 0)
            throw new Error('The cue to add after is not in this list.');
    }
    let num;
    if (number !== null && number !== undefined && String(number).trim() !== '')
    {
        num = String(number).trim();
        const why = whyNotNumber(production, list, -1, num);
        if (why !== null)
            throw new Error(why);
        after = -1;
        while (after + 1 < list.cues.length && compareCueNumbers(numberAt(list, after + 1), num) < 0)
            after++;
    }
    else
    {
        num = numberForInsertIn(list, production.numbering, after, takenNumbers(production, list));
        const why = whyNotNumber(production, list, -1, num);
        if (why !== null)
            throw new Error(why);
    }
    const nm = cleanText(name);
    materialize(list.el);
    const spec = {
        name: 'Cue',
        attrs: [['Number', num], ['Name', nm], ['FadeIn', '0'], ['FadeOut', '0'], ['Hold', String(HOLD_GO)]],
    };
    const prev = after >= 0 ? list.el.childrenNamed('Cue')[after] : null;
    const first = list.el.childrenNamed('Cue')[0];
    const where = prev ? { after: prev } : first ? { before: first } : {};
    return Number(show.insertTreeNode(list.el, spec, where).attr('ID'));
}

function cleanText(s)
{
    return String(s === undefined || s === null ? '' : s).replace(/[\r\n]+/g, ' ').trim();
}

/** Seconds as the page types them -> ms (0 to 4294967 s). */
export function secondsToMs(text)
{
    const t = String(text).trim().replace(',', '.');
    if (!/^\d+(\.\d+)?$/.test(t))
        return null;
    const ms = Math.round(Number(t) * 1000);
    return ms <= MAX_MS ? ms : null;
}

export function formatSeconds(ms)
{
    return String(Number((ms / 1000).toFixed(3)));
}

/** name | note | fadeIn | fadeOut | hold. Times in ms; hold HOLD_GO waits for GO. */
export function setCueField(show, cueId, field, value)
{
    const { cue } = mustCue(show, cueId);
    switch (field)
    {
        case 'name':
            cue.el.setAttr('Name', cleanText(value));
            break;
        case 'note':
        {
            const v = String(value === undefined || value === null ? '' : value).replace(/\r\n?/g, '\n').trim();
            if (v === '')
                cue.el.removeAttr('Note');
            else
                cue.el.setAttr('Note', v);
            break;
        }
        case 'fadeIn':
        case 'fadeOut':
        case 'hold':
        {
            const ms = Number(value);
            if (!Number.isInteger(ms) || ms < 0 || (ms > MAX_MS && !(field === 'hold' && ms === HOLD_GO)))
                throw new Error('A time is 0 or more seconds.');
            cue.el.setAttr({ fadeIn: 'FadeIn', fadeOut: 'FadeOut', hold: 'Hold' }[field], String(ms));
            break;
        }
        default:
            throw new Error(`No such cue field: ${field}`);
    }
}

/** A typed number: refused when taken; the cue moves to its place in the
    number order (applyNumber). */
export function setCueNumber(show, cueId, number)
{
    const { production, list, cue } = mustCue(show, cueId);
    const n = String(number).trim();
    const why = whyNotNumber(production, list, cueId, n);
    if (why !== null)
        throw new Error(why);
    materialize(list.el);
    cue.el.setAttr('Number', n);
    const others = list.cues.filter((c) => c.id !== cueId)
        .map((c, i) => ({ id: c.id, number: c.number || String(list.cues.indexOf(c) + 1) }));
    let at = 0;
    while (at < others.length && compareCueNumbers(others[at].number, n) < 0)
        at++;
    const order = others.map((c) => c.id);
    order.splice(at, 0, cueId);
    reorder(list.el, order);
}

/** Move cues (ids, in list order) before or after cue `anchorId`; they take
    numbers between their new neighbours (D23), nothing else is renumbered
    (applyMove). */
export function moveCues(show, cueIds, anchorId, after = false)
{
    const f = mustCue(show, anchorId);
    const { production, list } = f;
    if (cueIds.length === 0 || cueIds.includes(anchorId))
        throw new Error('A cue can not move next to itself.');
    for (const id of cueIds)
        if (!list.cues.some((c) => c.id === id))
            throw new Error('Cues move within their own list.');
    const sorted = list.cues.filter((c) => cueIds.includes(c.id));
    const remaining = list.cues.filter((c) => !cueIds.includes(c.id));
    let at = remaining.findIndex((c) => c.id === anchorId);
    if (after)
        at++;
    const order = [];
    remaining.forEach((c, i) => {
        if (i === at)
            sorted.forEach((m) => order.push(m.id));
        order.push(c.id);
    });
    if (at === remaining.length)
        sorted.forEach((m) => order.push(m.id));
    if (order.join() === list.cues.map((c) => c.id).join())
        return [];                      // where they are already

    const num = (c) => (c.number || String(list.cues.indexOf(c) + 1));
    const usedList = [];
    for (const c of remaining)
    {
        usedList.push(num(c));
        usedList.push(...derivedNumbers(production, c.id, num(c)));
    }
    let prev = at > 0 ? num(remaining[at - 1]) : '';
    const next = at < remaining.length ? num(remaining[at]) : '';
    const numbers = new Map();
    for (const c of sorted)
    {
        const n = numberBetween(prev, next, usedList);
        if (n === '')
            throw new Error(`No number fits between ${prev || 'the top'} and ${next || 'the end'}: Renumber this level to make room, then move again.`);
        const derived = derivedNumbers(production, c.id, n);
        for (const d of derived)
            if (usedList.some((u) => compareCueNumbers(d, u) === 0))
                throw new Error(`Its sub-cue would be ${d}, a number in use: Renumber this level first.`);
        numbers.set(c.id, n);
        usedList.push(n, ...derived);
        prev = n;
    }
    materialize(list.el);
    for (const c of list.el.childrenNamed('Cue'))
        if (numbers.has(Number(c.attr('ID'))))
            c.setAttr('Number', numbers.get(Number(c.attr('ID'))));
    reorder(list.el, order);
    return sorted.map((c) => numbers.get(c.id));
}

/** Move one cue up (-1) or down (+1) one place. */
export function nudgeCue(show, cueId, dir)
{
    const { list } = mustCue(show, cueId);
    const i = list.cues.findIndex((c) => c.id === cueId);
    const j = i + dir;
    if (j < 0 || j >= list.cues.length)
        throw new Error(dir < 0 ? 'It is the first cue.' : 'It is the last cue.');
    return moveCues(show, [cueId], list.cues[j].id, dir > 0);
}

/** Renumber the level of cue `cueId`: its siblings take start, start+step...
    in list order, in their last place; point cues under them follow
    (applyRenumber). */
export function renumberLevel(show, cueId, start, step)
{
    const { production, list, cue } = mustCue(show, cueId);
    if (!Number.isInteger(start) || !Number.isInteger(step) || start < 0 || step < 1)
        throw new Error('Start at 0 or more, in steps of 1 or more.');
    const num = (c, i) => c.number || String(i + 1);
    const before = list.cues.map((c, i) => num(c, i));
    const wasInOrder = before.every((n, i) => i === 0 || compareCueNumbers(before[i - 1], n) < 0);
    const cueNum = num(cue, list.cues.indexOf(cue));
    const level = cueNum.split('.');
    const depth = level.length;
    const prefix = level.slice(0, depth - 1);
    const startsWith = (ps, pre) => ps.length >= pre.length && pre.every((p, i) => Number(ps[i]) === Number(p));

    const oldSib = [], newSib = [];
    list.cues.forEach((c, i) => {
        const ps = num(c, i).split('.');
        if (ps.length === depth && startsWith(ps, prefix))
        {
            oldSib.push(ps);
            newSib.push([...prefix, String(start + step * (oldSib.length - 1))].join('.'));
        }
    });
    const after = list.cues.map((c, i) => {
        const ps = num(c, i).split('.');
        for (let s = 0; s < oldSib.length; s++)
            if (startsWith(ps, oldSib[s]))
                return [...newSib[s].split('.'), ...ps.slice(depth)].join('.');
        return num(c, i);
    });
    // One number each, sub-cues included, still in order.
    for (let i = 0; i < after.length; i++)
    {
        for (let j = i + 1; j < after.length; j++)
            if (compareCueNumbers(after[i], after[j]) === 0)
                throw new Error(`Two cues would be ${after[i]}: renumber with another start or step.`);
        for (const d of derivedNumbers(production, list.cues[i].id, after[i]))
            if (after.some((n) => compareCueNumbers(n, d) === 0))
                throw new Error(`Sub-cue ${d} would be a cue's number: renumber with another start or step.`);
    }
    if (wasInOrder && !after.every((n, i) => i === 0 || compareCueNumbers(after[i - 1], n) < 0))
        throw new Error('That would put this level out of order with the cues around it: renumber with another start or step.');
    if (after.join() === before.join())
        throw new Error('This level is numbered so already.');
    materialize(list.el);
    list.el.childrenNamed('Cue').forEach((c, i) => c.setAttr('Number', after[i]));
    return after;
}

/** Delete a cue. The app's own rule: it leaves the other cues' includes
    and the list's base; a cue other things point at (sub-cues, a song head,
    a script anchor, a hit's scope) is left to the app. */
export function deleteCue(show, cueId)
{
    const { list, cue } = mustCue(show, cueId);
    const t = show.showTree();
    const stack = [t];
    while (stack.length > 0)
    {
        const el = stack.pop();
        for (const c of el.children)
        {
            if (c.name === 'Function' || c === cue.el)
                continue;
            for (const a of ['Cue', 'Base', 'ScopeOf', 'Parent'])
                if (c.attr(a) === String(cueId) && !(a === 'Parent' && c.name === 'Layer'))
                    throw new Error(`Cue ${cueText(cue, cue.number)} is used by a ${c.name} (${a}): delete it in the app, which knows what to do with that.`);
            stack.push(c);
        }
    }
    for (const c of list.cues)
    {
        const inc = ids(c.el.attr('Includes'));
        if (c.id !== cueId && inc.includes(cueId))
        {
            const rest = inc.filter((x) => x !== cueId);
            if (rest.length === 0)
                c.el.removeAttr('Includes');
            else
                c.el.setAttr('Includes', rest.join(','));
        }
    }
    cue.el.remove();
}

/* Layers: group x palette */

function editableCue(cue)
{
    if (cue.reusable)
        throw new Error('This cue is a reusable one (its layers are the same in every use): change it in the app.');
}

function checkGroups(show, groups)
{
    if (!Array.isArray(groups) || groups.length === 0)
        throw new Error('A layer needs at least one group.');
    const seen = new Set();
    for (const g of groups)
    {
        if (!Number.isInteger(g) || show.groupById(g) === null)
            throw new Error(`Group ${g} is not in the show.`);
        if (seen.has(g))
            throw new Error('A group is picked twice.');
        seen.add(g);
    }
}

/** A new layer on a cue: the groups it lights (ids), optionally a name. */
export function addLayer(show, cueId, groups, name = '')
{
    const { cue } = mustCue(show, cueId);
    editableCue(cue);
    checkGroups(show, groups);
    const attrs = [];
    if (cleanText(name) !== '')
        attrs.push(['Name', cleanText(name)]);
    attrs.push(['Groups', groups.join(',')]);
    const last = cue.el.children[cue.el.children.length - 1];
    return Number(show.insertTreeNode(cue.el, { name: 'Layer', attrs }, last ? { after: last } : {}).attr('ID'));
}

function mustLayer(show, layerId)
{
    const f = findLayer(show, layerId);
    if (f === null)
        throw new Error('That layer is not in the tree any more.');
    editableCue(f.cue);
    if (!f.layer.editable)
        throw new Error('This layer plays fixtures, a set or a function (not just groups): change it in the app.');
    return f;
}

export function setLayerGroups(show, layerId, groups)
{
    const { layer } = mustLayer(show, layerId);
    checkGroups(show, groups);
    layer.el.setAttr('Groups', groups.join(','));
}

export function setLayerName(show, layerId, name)
{
    const { layer } = mustLayer(show, layerId);
    const n = cleanText(name);
    if (n === '')
        layer.el.removeAttr('Name');
    else
        layer.el.setAttr('Name', n);
}

/** Release: this layer lets its fixtures go in this cue. Whether it is
    tracked or untracked stays the app's. */
export function setLayerRelease(show, layerId, release)
{
    const { layer } = mustLayer(show, layerId);
    if (release)
        layer.el.setAttr('Release', '1');
    else
        layer.el.removeAttr('Release');
}

/** The layer and the layers under it (Parent chain). */
function withChildren(cue, layerId)
{
    const out = [layerId];
    for (let k = 0; k < out.length; k++)
        for (const l of cue.layers)
            if (l.parent === out[k] && !out.includes(l.id))
                out.push(l.id);
    return out;
}

export function deleteLayer(show, layerId)
{
    const { cue, layer } = mustLayer(show, layerId);
    for (const id of withChildren(cue, layer.id).reverse())
        cue.layers.find((l) => l.id === id).el.remove();
}

/** The look key a palette of this type is played as (keyForPalette). */
export function lookKeyFor(paletteType)
{
    for (const [k, types] of Object.entries(LOOK_KEYS))
        if (types.includes(paletteType))
            return k;
    return null;
}

/** Set a layer's look for `key` to these palettes (ids). [] removes it. */
export function setLayerLook(show, layerId, key, paletteIds)
{
    const { layer } = mustLayer(show, layerId);
    if (!LOOK_KEYS[key])
        throw new Error(`The page edits ${LOOK_ORDER.join(', ')} looks: ${key} is the app's.`);
    const seen = new Set();
    for (const id of paletteIds)
    {
        const p = show.paletteById(id);
        if (p === null)
            throw new Error(`Palette ${id} is not in the show.`);
        if (lookKeyFor(p.attr('Type')) !== key)
            throw new Error(`“${p.attr('Name') || id}” is a ${p.attr('Type')} palette: it is not a ${key} look.`);
        if (show.inlinePaletteIds().has(id))
            throw new Error(`“${p.attr('Name') || id}” belongs to a cue: the app writes it.`);
        if (seen.has(id))
            throw new Error('A palette is picked twice.');
        seen.add(id);
    }
    const have = layer.looks.filter((l) => l.key === key);
    if (have.some((l) => !l.plain))
        throw new Error(`This ${key} look holds a cue's own palette: change it in the app.`);
    if (paletteIds.length === 0)
    {
        for (const l of have)
            l.el.remove();
        return;
    }
    const value = paletteIds.join(',');
    if (have.length > 0)
    {
        have[0].el.setAttr('Palettes', value);
        for (const extra of have.slice(1))
            extra.el.remove();
        return;
    }
    // After the layer's last look, in the app's key order where it can.
    const looks = layer.el.childrenNamed('Look');
    const last = looks[looks.length - 1];
    const spec = { name: 'Look', attrs: [['Key', key], ['Palettes', value]] };
    if (last !== undefined)
        show.insertTreeNode(layer.el, spec, { after: last });
    else
        show.insertTreeNode(layer.el, spec);
}
