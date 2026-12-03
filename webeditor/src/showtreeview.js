/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/showtreeview.js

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

/* The Show Tree tab, laid out as the app's: the Library (groups and
   palettes) on the left, the Show (productions > cue lists > cues > layers)
   in the middle, the Workbench on the right with what is selected: a cue's
   properties and its layer rows (group x palettes, as chips and swatches),
   a cue list, a production, a palette or a group. On a narrower screen the
   Library and the Show share the left column. Every change is one of
   cues.js's / palettes.js's edits, one undoable step through ctx.act. */

import { registerPage } from './pages.js';
import { h, select, textInput, icon, formRow, button, focus } from './ui.js';
import { treeView, revealSelected } from './tree.js';
import * as cues from './cues.js';
import { readPalettes, TYPE_LABEL } from './palettes.js';
import { listGroups } from './groups.js';
import { paletteIcon, showTreeIcon, hitIcon, png } from './icons.js';
import { paletteEditor, newPaletteSelect } from './paletteeditor.js';
import { groupEditor, groupIconFor, deleteGroup } from './groupeditor.js';

/* What is open and selected; kept across redraws (and undo). */
export const st = {
    sel: null,              // 'p:ID' production, 'l:ID' list, 'c:ID' cue, 'y:ID' layer
    lib: null,              // 'g:ID' group, 'pal:ID' palette (the Library's selection)
    focus: 'tree',          // which of the two the Workbench shows
    open: new Set(),
    libOpen: new Set(['lib:inlist', 'lib:all', 'lib:groups', 'lib:palettes']),
    layer: null,            // the Workbench's layer (id)
    left: 'show',           // narrow screens: 'show' or 'library' in the left column
    filter: '',
    seen: null,             // the show the state belongs to
};

export function resetState()
{
    st.sel = null;
    st.lib = null;
    st.focus = 'tree';
    st.open = new Set();
    st.layer = null;
    st.filter = '';
    st.seen = null;
}

const kindOf = (key) => (key === null ? '' : key.slice(0, key.indexOf(':')));
const idOf = (key) => Number(key.slice(key.indexOf(':') + 1));

function secs(ms)
{
    return `${cues.formatSeconds(ms)}s`;
}

function holdText(ms)
{
    return ms === cues.HOLD_GO ? 'GO' : cues.formatSeconds(ms);
}

function cueLabel(c, i)
{
    return `${c.number || String(i + 1)} ${c.name}`.trim();
}

function model(ctx)
{
    const show = ctx.show;
    const tree = cues.readTree(show);
    const palettes = readPalettes(show);
    const groups = listGroups(show);
    return { show, tree, palettes, groups, library: ctx.library, palById: new Map(palettes.map((p) => [p.id, p])),
             groupById: new Map(groups.map((g) => [g.id, g])) };
}

function layerLabel(m, l)
{
    if (l.name)
        return l.name;
    if (l.groups.length > 0)
        return l.groups.map((g) => (m.groupById.get(g) || { name: `Group ${g}` }).name).join(', ');
    if (l.fixtures.length > 0)
        return `${l.fixtures.length} fixture${l.fixtures.length === 1 ? '' : 's'}`;
    return 'Layer';
}

/* Where a key is in the tree: { production, list, cue, layer }. */
function locate(m, key)
{
    if (key === null)
        return null;
    const k = kindOf(key), id = idOf(key);
    for (const p of m.tree.productions)
    {
        if (k === 'p' && p.id === id)
            return { production: p };
        for (const l of p.lists)
        {
            if (k === 'l' && l.id === id)
                return { production: p, list: l };
            for (const c of l.cues)
            {
                if (k === 'c' && c.id === id)
                    return { production: p, list: l, cue: c };
                for (const y of c.layers)
                    if (k === 'y' && y.id === id)
                        return { production: p, list: l, cue: c, layer: y };
            }
        }
    }
    return null;
}

/* A fresh show (or one where the selection went): open the first
   production and list, select the first cue. */
function settle(m)
{
    if (st.seen !== m.show)
    {
        st.seen = m.show;
        if (st.sel !== null && locate(m, st.sel) === null)
            st.sel = null;
        if (st.lib !== null && !libExists(m, st.lib))
            st.lib = null;
    }
    if (st.sel === null && m.tree.productions.length > 0)
    {
        const p = m.tree.productions[0];
        st.open.add(`p:${p.id}`);
        const l = p.lists.find((x) => x.kind === 'cues');
        if (l !== undefined)
        {
            st.open.add(`l:${l.id}`);
            st.sel = l.cues.length > 0 ? `c:${l.cues[0].id}` : `l:${l.id}`;
        }
        else
            st.sel = `p:${p.id}`;
    }
    // Everything above the selection is open.
    const at = locate(m, st.sel);
    if (at !== null)
    {
        if (at.production)
            st.open.add(`p:${at.production.id}`);
        if (at.list && (at.cue || at.layer))
            st.open.add(`l:${at.list.id}`);
        if (at.layer)
            st.open.add(`c:${at.cue.id}`);
    }
}

function libExists(m, key)
{
    const k = kindOf(key), id = idOf(key);
    return k === 'g' ? m.groupById.has(id) : k === 'pal' ? m.palById.has(id) : false;
}

/* The Show: productions > cue lists > cues > layers. */
function showRows(m)
{
    const rows = [];
    const open = (k) => st.open.has(k);
    for (const p of m.tree.productions)
    {
        const pk = `p:${p.id}`;
        rows.push({ key: pk, depth: 0, text: p.name || `Production ${p.id}`, bold: true, expandable: p.lists.length > 0,
                    expanded: open(pk), selected: st.sel === pk });
        if (!open(pk))
            continue;
        for (const l of p.lists)
        {
            if (l.kind === 'subcues')
                continue;       // under their cue
            const lk = `l:${l.id}`;
            const hits = l.kind === 'looks';
            rows.push({ key: lk, depth: 1, text: hits ? (l.name || 'Hits') : (l.name || `Cue list ${l.id}`),
                        icon: hits ? hitIcon() : null, muted: hits,
                        cols: [hits ? '' : (l.mode === 'Tracking' ? 'Tracking' : 'Non-tracking')],
                        expandable: l.cues.length > 0, expanded: open(lk), selected: st.sel === lk });
            if (!open(lk))
                continue;
            l.cues.forEach((c, i) => {
                const ck = `c:${c.id}`;
                const subs = p.lists.filter((s) => s.kind === 'subcues' && s.subOf === c.id);
                rows.push({ key: ck, depth: 2, text: cueLabel(c, i), muted: hits,
                            cols: [hits ? '' : c.hold === cues.HOLD_GO ? '' : `→ ${secs(c.hold)}`],
                            expandable: c.layers.length > 0 || subs.length > 0, expanded: open(ck), selected: st.sel === ck,
                            title: c.note || null });
                if (!open(ck))
                    return;
                for (const y of c.layers)
                {
                    const yk = `y:${y.id}`;
                    rows.push({ key: yk, depth: 3, text: layerLabel(m, y), icon: layerIcon(m, y), muted: !y.editable || c.reusable,
                                cols: [y.release ? 'Release' : ''], selected: st.sel === yk });
                }
                for (const s of subs)
                    s.cues.forEach((sc, j) => rows.push({ key: `c:${sc.id}`, depth: 3, text: cueLabel(sc, j), muted: true,
                                                         selected: st.sel === `c:${sc.id}`, cols: ['sub-cue'] }));
            });
        }
    }
    return rows;
}

function layerIcon(m, y)
{
    if (y.groups.length === 1 && m.groupById.has(y.groups[0]))
        return groupIconFor(m.show, m.library, m.groupById.get(y.groups[0]));
    return png('group');
}

/* The Library: In this cue list (what its layers use, with counts), All >
   Groups, Palettes (by folder). A filter lists the matches flat. */
function libraryRows(m)
{
    const rows = [];
    const open = (k) => st.libOpen.has(k);
    const palRow = (p, depth, extra = '') => ({ key: `pal:${p.id}`, depth, text: p.name || `Palette ${p.id}`, icon: paletteIcon(p),
                                                cols: [extra], muted: p.inline, selected: st.lib === `pal:${p.id}`,
                                                title: TYPE_LABEL[p.type] || p.type });
    const grpRow = (g, depth, extra = '') => ({ key: `g:${g.id}`, depth, text: `${g.name} (${g.members.length})`,
                                                icon: groupIconFor(m.show, m.library, g), cols: [extra], selected: st.lib === `g:${g.id}` });
    const f = st.filter.trim().toLowerCase();
    if (f !== '')
    {
        for (const g of m.groups)
            if (g.name.toLowerCase().includes(f))
                rows.push(grpRow(g, 0));
        for (const p of m.palettes)
            if (p.name.toLowerCase().includes(f) || (TYPE_LABEL[p.type] || '').toLowerCase().includes(f))
                rows.push(palRow(p, 0));
        return rows;
    }
    // In this cue list
    const at = locate(m, st.sel);
    if (at !== null && at.list && at.list.kind === 'cues')
    {
        const used = new Map();
        for (const c of at.list.cues)
            for (const y of c.layers)
            {
                for (const g of y.groups)
                    used.set(`g:${g}`, (used.get(`g:${g}`) || 0) + 1);
                for (const lk of y.looks)
                    for (const pid of lk.palettes)
                        used.set(`pal:${pid}`, (used.get(`pal:${pid}`) || 0) + 1);
            }
        rows.push({ key: 'lib:inlist', depth: 0, text: 'In this cue list', bold: true, expandable: used.size > 0, expanded: open('lib:inlist') });
        if (open('lib:inlist'))
            for (const [k, n] of used)
            {
                const id = idOf(k);
                if (kindOf(k) === 'g' && m.groupById.has(id))
                    rows.push(grpRow(m.groupById.get(id), 1, `×${n}`));
                else if (kindOf(k) === 'pal' && m.palById.has(id))
                    rows.push(palRow(m.palById.get(id), 1, `×${n}`));
            }
    }
    rows.push({ key: 'lib:all', depth: 0, text: 'All', bold: true, expandable: true, expanded: open('lib:all') });
    if (!open('lib:all'))
        return rows;
    rows.push({ key: 'lib:groups', depth: 1, text: 'Groups', expandable: m.groups.length > 0, expanded: open('lib:groups') });
    if (open('lib:groups'))
    {
        const folders = new Map();
        for (const g of m.groups)
        {
            const fold = (g.path || '').replace(/^\/+|\/+$/g, '');
            if (!folders.has(fold))
                folders.set(fold, []);
            folders.get(fold).push(g);
        }
        for (const fold of [...folders.keys()].sort((a, b) => (a === '' ? -1 : b === '' ? 1 : a.localeCompare(b))))
        {
            if (fold === '')
            {
                for (const g of folders.get(fold))
                    rows.push(grpRow(g, 2));
                continue;
            }
            const fk = `gf:${fold}`;
            rows.push({ key: fk, depth: 2, text: fold, icon: png('folder'), expandable: true, expanded: !open(`closed:${fk}`) });
            if (!open(`closed:${fk}`))
                for (const g of folders.get(fold))
                    rows.push(grpRow(g, 3));
        }
    }
    rows.push({ key: 'lib:palettes', depth: 1, text: 'Palettes', expandable: m.palettes.length > 0, expanded: open('lib:palettes') });
    if (open('lib:palettes'))
    {
        // By type, as the app's Library (Palettes > Dimmer > Full); a cue's
        // own palettes under Show Tree.
        const types = new Map();
        for (const p of m.palettes)
        {
            const t = p.inline ? 'Show Tree' : (TYPE_LABEL[p.type] || p.type || 'Other');
            if (!types.has(t))
                types.set(t, []);
            types.get(t).push(p);
        }
        for (const t of [...types.keys()].sort((a, b) => (a === 'Show Tree' ? 1 : b === 'Show Tree' ? -1 : a.localeCompare(b))))
        {
            const fk = `pf:${t}`;
            const isOpen = !open(`closed:${fk}`);
            rows.push({ key: fk, depth: 2, text: t, expandable: true, expanded: isOpen });
            if (isOpen)
                for (const p of types.get(t))
                    rows.push(palRow(p, 3, p.folder ? p.folder : ''));
        }
    }
    return rows;
}

/* The Workbench */

function timeInput(label, ms, onset, { hold = false } = {})
{
    return textInput(holdText(ms), (v) => {
        const t = String(v).trim();
        if (hold && /^(go|wait|infinite|∞)?$/i.test(t))
            return onset(cues.HOLD_GO);
        const parsed = cues.secondsToMs(t);
        onset(parsed === null ? NaN : parsed);
    }, { inputmode: 'decimal', 'aria-label': label, size: 5, class: 'num', title: hold ? 'Seconds, or GO: waits for GO' : 'Seconds' });
}

function cueSummary(list, cue)
{
    const mode = list.mode === 'Tracking' ? 'Track' : 'Non-tracking';
    const hold = cue.hold === cues.HOLD_GO ? 'hold ∞ (waits for GO)' : `hold ${secs(cue.hold)}`;
    const own = cue.layers.length;
    return `${mode} (the list's) · fade in ${secs(cue.fadeIn)} · out ${secs(cue.fadeOut)} · ${hold} · ${own} layer${own === 1 ? '' : 's'}`;
}

function crumbs(at)
{
    return h('div', { class: 'crumbs' },
        h('span', { text: ['Show Tree', at.production && (at.production.name || 'Production'), at.list && (at.list.name || 'Cue list')]
            .filter(Boolean).join(' › ') }));
}

function chip(p, { onremove = null, onclick = null, on = false, small = false } = {})
{
    const label = p.name || `Palette ${p.id}`;
    const kids = [icon(paletteIcon(p)), h('span', { text: label })];
    if (onclick)
        return h('button', { type: 'button', class: 'chip choice' + (on ? ' on' : '') + (small ? ' small' : ''), title: `${TYPE_LABEL[p.type] || p.type}: ${label}`,
                             'aria-pressed': on ? 'true' : 'false', onclick }, ...kids);
    return h('span', { class: 'chip' }, ...kids,
             onremove ? h('button', { type: 'button', class: 'x', text: '×', title: `Take ${label} off`, 'aria-label': `Remove ${label}`, onclick: onremove }) : null);
}

/* A layer row in the Workbench's list, its looks under it as the app's. */
function layerRows(m, cue, ctx)
{
    const box = h('div', { class: 'layers', role: 'list', 'aria-label': 'Layers' });
    for (const y of cue.layers)
    {
        const on = st.layer === y.id;
        const looks = y.looks.map((lk) => {
            const ps = lk.palettes.map((id) => m.palById.get(id)).filter(Boolean);
            return h('div', { class: 'lookrow' },
                ps.length > 0 ? icon(paletteIcon(ps[0])) : h('span', { class: 'ic' }),
                h('span', { class: 'lkey', text: lk.key }),
                h('span', { class: 'lval', text: ps.length > 0 ? ps.map((p) => p.name).join(', ') : lk.plain ? '—' : 'the cue\'s own' }));
        });
        box.append(h('div', {
            class: 'layer' + (on ? ' sel' : '') + (!y.editable || cue.reusable ? ' muted' : ''), role: 'listitem',
            'data-layer': y.id,
            onclick: () => { st.layer = y.id; st.sel = `y:${y.id}`; st.focus = 'tree'; ctx.refresh(); },
        }, h('div', { class: 'layerhead' }, icon(layerIcon(m, y)), h('span', { class: 'lname', text: layerLabel(m, y) }),
             y.release ? h('span', { class: 'tag', text: 'Release' }) : null),
           ...looks));
    }
    if (cue.layers.length === 0)
        box.append(h('p', { class: 'muted', text: 'No layers yet. + Layer puts a group on this cue.' }));
    return box;
}

function addLayerSelect(m, cue, ctx, props = {})
{
    return select([['', '+ Layer'], ...m.groups.map((g) => [g.id, g.name])], '', (v) => {
        if (v === '')
            return;
        const id = ctx.act('Add layer', (s) => cues.addLayer(s, cue.id, [Number(v)]));
        if (id !== undefined)
        {
            st.layer = id;
            st.sel = `y:${id}`;
            ctx.refresh();
        }
    }, { 'aria-label': 'Add a layer on a group', class: 'menubtn', disabled: cue.reusable || m.groups.length === 0, ...props });
}

/* The selected layer's properties: its groups, Release, a row per look
   with its palette chips and the palettes it could take. */
function layerProps(m, at, y, ctx)
{
    const cue = at.cue;
    const act = (label, fn) => ctx.act(label, fn);
    const box = h('div', { class: 'layerprops', 'data-layer': y.id });
    box.append(h('h3', { text: `${layerLabel(m, y)} in cue ${cueLabel(cue, at.list.cues.indexOf(cue))}` }));
    if (!y.editable || cue.reusable)
    {
        box.append(h('p', { class: 'muted', text: cue.reusable ? 'A reusable cue: its layers are the same in every use. Change it in the app.'
            : 'This layer plays fixtures, a set or a function: change it in the app.' }));
        return box;
    }
    const picked = new Set(y.groups);
    box.append(h('div', { class: 'form' },
        formRow('Name', textInput(y.name, (v) => act('Layer name', (s) => cues.setLayerName(s, y.id, v)),
                                  { placeholder: layerLabel(m, y), 'aria-label': 'Layer name', id: 'wb-layername' })),
        formRow('Contains', h('div', { class: 'chips', role: 'group', 'aria-label': 'Groups' },
            y.groups.map((gid) => {
                const g = m.groupById.get(gid) || { id: gid, name: `Group ${gid}`, members: [] };
                return h('span', { class: 'chip' }, icon(groupIconFor(m.show, m.library, g)), h('span', { text: `${g.name} (${g.members.length})` }),
                    y.groups.length > 1 ? h('button', { type: 'button', class: 'x', text: '×', title: `Take ${g.name} off the layer`, 'aria-label': `Remove ${g.name}`,
                        onclick: () => act('Layer groups', (s) => cues.setLayerGroups(s, y.id, y.groups.filter((x) => x !== gid))) }) : null);
            }),
            m.groups.some((g) => !picked.has(g.id)) ? select([['', '+ Group'], ...m.groups.filter((g) => !picked.has(g.id)).map((g) => [g.id, `${g.name} (${g.members.length})`])], '',
                (v) => { if (v !== '') act('Layer groups', (s) => cues.setLayerGroups(s, y.id, [...y.groups, Number(v)])); },
                { 'aria-label': 'Add a group to the layer', class: 'menubtn small' }) : null)),
        formRow('', h('label', { class: 'check' },
            h('input', { type: 'checkbox', checked: y.release, 'aria-label': 'Release',
                         onchange: (ev) => act('Release', (s) => cues.setLayerRelease(s, y.id, ev.target.checked)) }),
            h('span', { text: 'Release: in this cue, then lets go' })))));
    const table = h('div', { class: 'props' });
    for (const key of cues.LOOK_ORDER)
    {
        const look = y.looks.find((l) => l.key === key);
        const have = look ? look.palettes : [];
        const own = look && !look.plain;
        const choices = m.palettes.filter((p) => cues.lookKeyFor(p.type) === key && !p.inline);
        const set = (ids, label) => act(label, (s) => cues.setLayerLook(s, y.id, key, ids));
        table.append(h('div', { class: 'proprow', 'data-key': key },
            h('span', { class: 'pkey', text: key }),
            h('span', { class: 'pval' },
                have.length === 0 ? h('span', { class: 'muted', text: '—' }) : null,
                ...have.map((id) => chip(m.palById.get(id) || { id, name: `Palette ${id}`, type: '' },
                                         { onremove: own ? null : () => set(have.filter((x) => x !== id), 'Remove look') })),
                own ? h('span', { class: 'muted', text: 'the cue\'s own (app)' }) : null),
            own || choices.length === 0 ? h('span', { class: 'pchoices muted', text: own ? '' : `no ${key.toLowerCase()} palettes yet` })
                : h('span', { class: 'pchoices', role: 'group', 'aria-label': `${key} palettes` },
                    choices.map((p) => chip(p, { small: true, on: have.includes(p.id),
                        onclick: () => set(have.includes(p.id) ? have.filter((x) => x !== p.id) : [p.id], 'Pick palette') })))));
    }
    box.append(table);
    const other = y.looks.filter((l) => !cues.LOOK_KEYS[l.key]);
    if (other.length > 0)
        box.append(h('p', { class: 'muted', text: `Also: ${other.map((l) => l.key).join(', ')} (edited in the app)` }));
    box.append(h('div', { class: 'buttons' },
        button('Delete Layer', () => {
            if (ctx.act('Delete layer', (s) => { cues.deleteLayer(s, y.id); return true; }))
            {
                st.layer = null;
                st.sel = `c:${cue.id}`;
                ctx.message('Deleted the layer. Undo brings it back.');
                ctx.refresh();
            }
        }, { class: 'danger' })));
    return box;
}

function cueEditor(m, at, ctx)
{
    const { list, cue } = at;
    const act = (label, fn) => ctx.act(label, fn);
    const idx = list.cues.indexOf(cue);
    const ro = list.kind !== 'cues';
    const timeSet = (field) => (ms) => {
        if (Number.isNaN(ms))
            return ctx.message('A time is 0 or more seconds, as 2 or 1.5 (hold also GO).', true), ctx.refresh();
        act('Cue time', (s) => cues.setCueField(s, cue.id, field, ms));
    };
    if (st.layer === null || !cue.layers.some((y) => y.id === st.layer))
        st.layer = cue.layers.length > 0 ? cue.layers[0].id : null;
    const wb = h('div', { class: 'cueeditor', 'data-cue': cue.id });
    wb.append(crumbs(at));
    wb.append(h('div', { class: 'wbhead' },
        h('div', { class: 'wbtitle' },
            h('h2', { class: 'cuetitle', text: cueLabel(cue, idx) }),
            h('div', { class: 'muted', text: ro ? 'A hit or a sub-cue: edited in the app.' : cueSummary(list, cue) })),
        h('span', { class: 'kindtag', text: list.kind === 'looks' ? 'HIT' : 'CUE' })));
    if (ro)
        return wb;
    const note = h('textarea', { rows: 1, 'aria-label': 'Note', placeholder: 'What this cue is for' });
    note.value = cue.note;
    note.addEventListener('change', () => act('Cue note', (s) => cues.setCueField(s, cue.id, 'note', note.value)));
    const props = h('div', { class: 'form cueprops' },
        formRow('Number', textInput(cue.number || String(idx + 1), (v) => act('Cue number', (s) => cues.setCueNumber(s, cue.id, v)),
                                    { class: 'num', 'aria-label': 'Cue number', inputmode: 'decimal', size: 8 })),
        formRow('Name', textInput(cue.name, (v) => act('Cue name', (s) => cues.setCueField(s, cue.id, 'name', v)),
                                  { 'aria-label': 'Cue name', id: 'wb-name' })),
        formRow('Fade', h('span', { class: 'times' }, h('span', { text: 'in' }), timeInput('Fade in', cue.fadeIn, timeSet('fadeIn')), h('span', { text: 's  out' }),
                                timeInput('Fade out', cue.fadeOut, timeSet('fadeOut')), h('span', { text: 's' }))),
        formRow('Hold', timeInput('Hold', cue.hold, timeSet('hold'), { hold: true }), 's, or GO: waits for GO'),
        formRow('Note', note));
    const layersCol = h('div', { class: 'wbcol' },
        h('h3', { text: 'Cue' }), props,
        h('h3', { text: 'Layers' }),
        h('p', { class: 'muted small', text: 'Its layers. Click a row to edit it: its groups and palettes.' }),
        layerRows(m, cue, ctx),
        h('div', { class: 'buttons' },
            cue.reusable ? null : addLayerSelect(m, cue, ctx),
            button('▲', () => act('Move cue', (s) => cues.nudgeCue(s, cue.id, -1)), { title: 'Move the cue up', 'aria-label': 'Move up', disabled: idx === 0 }),
            button('▼', () => act('Move cue', (s) => cues.nudgeCue(s, cue.id, 1)), { title: 'Move the cue down', 'aria-label': 'Move down', disabled: idx === list.cues.length - 1 }),
            button('Renumber This Level…', () => renumber(cue, ctx)),
            button('Delete Cue', () => deleteSelected(ctx, `c:${cue.id}`), { class: 'danger' })));
    const y = cue.layers.find((l) => l.id === st.layer);
    const propsCol = h('div', { class: 'wbcol' },
        y ? layerProps(m, at, y, ctx)
            : h('p', { class: 'muted hintbox', text: cue.reusable ? 'A reusable cue: change its layers in the app.'
                : 'Pick a layer to set its groups and palettes, or + Layer to put a group on this cue.' }));
    wb.append(h('div', { class: 'wbcols' }, layersCol, propsCol));
    return wb;
}

function listEditor(m, at, ctx)
{
    const { list } = at;
    const act = (label, fn) => ctx.act(label, fn);
    const wb = h('div', { class: 'listeditor' }, crumbs(at));
    wb.append(h('div', { class: 'wbhead' },
        h('div', { class: 'wbtitle' }, h('h2', { text: list.name || 'Cue list' }),
          h('div', { class: 'muted', text: `${list.cues.length} cue${list.cues.length === 1 ? '' : 's'}` })),
        h('span', { class: 'kindtag', text: list.kind === 'looks' ? 'HITS' : 'CUE LIST' })));
    if (list.kind !== 'cues')
    {
        wb.append(h('p', { class: 'muted', text: 'Hits are made and edited in the app.' }));
        return wb;
    }
    wb.append(h('div', { class: 'form' },
        formRow('Name', textInput(list.name, (v) => act('Rename list', (s) => cues.renameCueList(s, list.id, v)),
                                  { 'aria-label': 'Cue list name', id: 'wb-name' })),
        formRow('Mode', select([['Tracking', 'Tracking'], ['NonTracking', 'Non-tracking']], list.mode,
                               (v) => act('List mode', (s) => cues.setCueListMode(s, list.id, v)), { 'aria-label': 'Cue list mode' }),
                'Tracking: a cue keeps what earlier cues set until it changes it'),
        formRow('Numbering', h('span', { text: at.production.numbering === 'ShowPartIteration' ? 'show.part.iteration (S.P.II)' : at.production.numbering }))),
        h('div', { class: 'buttons' }, button('+ Cue', () => newCue(ctx))));
    return wb;
}

function productionEditor(m, at, ctx)
{
    const p = at.production;
    const lists = p.lists.filter((l) => l.kind === 'cues');
    return h('div', { class: 'prodeditor' }, crumbs(at),
        h('div', { class: 'wbhead' },
            h('div', { class: 'wbtitle' }, h('h2', { text: p.name || 'Production' }),
              h('div', { class: 'muted', text: `${lists.length} cue list${lists.length === 1 ? '' : 's'} · numbering ${p.numbering}` })),
            h('span', { class: 'kindtag', text: 'PRODUCTION' })),
        h('div', { class: 'buttons' }, button('+ Cue List', () => newList(ctx))),
        h('p', { class: 'muted', text: 'A production is renamed, and its numbering set, in the app.' }));
}

function workbench(m, ctx)
{
    if (st.focus === 'lib' && st.lib !== null)
    {
        const lctx = libCtx(ctx);
        return kindOf(st.lib) === 'pal' ? paletteEditor(idOf(st.lib), lctx) : groupEditor(idOf(st.lib), lctx);
    }
    const at = locate(m, st.sel);
    if (at === null)
        return h('p', { class: 'muted hintbox', text: m.tree.productions.length === 0
            ? 'This show has no Show Tree (no cue lists). Make one in the app first.' : 'Pick a cue in the Show.' });
    if (at.layer)
    {
        st.layer = at.layer.id;
        return cueEditor(m, at, ctx);
    }
    if (at.cue)
        return cueEditor(m, at, ctx);
    if (at.list)
        return listEditor(m, at, ctx);
    return productionEditor(m, at, ctx);
}

function libCtx(ctx)
{
    return {
        get show() { return ctx.show; },
        act: (l, f) => ctx.act(l, f),
        message: (t, e) => ctx.message(t, e),
        refresh: () => ctx.refresh(),
        library: ctx.library,
        confirm: (t) => ctx.confirm(t),
        deleted: () => { st.lib = null; st.focus = 'tree'; ctx.refresh(); },
    };
}

/* Toolbar actions (also the keys) */

function currentAt(ctx)
{
    const m = model(ctx);
    return { m, at: locate(m, st.sel) };
}

export function newList(ctx)
{
    const { m, at } = currentAt(ctx);
    const prod = at !== null ? at.production : m.tree.productions[0];
    if (prod === undefined)
        return ctx.message('This show has no production: make the first one in the app.', true);
    const name = ctx.prompt('Name the new cue list (a leading number numbers its cues, as 03-Finale):', '');
    if (name === null)
        return;
    const id = ctx.act('New cue list', (s) => cues.addCueList(s, prod.id, name, 'Tracking'));
    if (id !== undefined)
    {
        st.sel = `l:${id}`;
        st.focus = 'tree';
        ctx.refresh();
    }
}

export function newCue(ctx)
{
    const { at } = currentAt(ctx);
    if (at === null || !at.list || at.list.kind !== 'cues')
        return ctx.message('Pick a cue list or a cue first: the new cue goes after the selected one.', true);
    const id = ctx.act('Add cue', (s) => cues.addCue(s, at.list.id, { afterCueId: at.cue ? at.cue.id : null }));
    if (id !== undefined)
    {
        st.sel = `c:${id}`;
        st.layer = null;
        st.focus = 'tree';
        ctx.refresh();
    }
}

function renumber(cue, ctx)
{
    const start = ctx.prompt('Renumber this level: start at', '1');
    if (start === null)
        return;
    const step = ctx.prompt('in steps of', '1');
    if (step === null)
        return;
    ctx.act('Renumber', (s) => cues.renumberLevel(s, cue.id, Number(start), Number(step)));
}

/** ⌫ / Delete: the selected cue or layer, as the app (Undo brings it back);
    a list or a production is deleted in the app. */
export function deleteSelected(ctx, key = st.focus === 'lib' ? st.lib : st.sel)
{
    if (key === null)
        return;
    const m = model(ctx);
    if (kindOf(key) === 'g' || kindOf(key) === 'pal')
    {
        if (kindOf(key) === 'g')
        {
            const g = m.groupById.get(idOf(key));
            if (g !== undefined)
                deleteGroup(g, libCtx(ctx));
            return;
        }
        return ctx.message('A palette is deleted in the app (Build ▸ Palettes): it may be used by scenes the page can not see.', true);
    }
    const at = locate(m, key);
    if (at === null)
        return;
    if (at.layer)
    {
        if (ctx.act('Delete layer', (s) => { cues.deleteLayer(s, at.layer.id); return true; }))
        {
            st.sel = `c:${at.cue.id}`;
            st.layer = null;
            ctx.message('Deleted the layer. Undo brings it back.');
            ctx.refresh();
        }
        return;
    }
    if (at.cue)
    {
        const i = at.list.cues.indexOf(at.cue);
        const next = at.list.cues[i + 1] || at.list.cues[i - 1] || null;
        if (ctx.act('Delete cue', (s) => { cues.deleteCue(s, at.cue.id); return true; }))
        {
            st.sel = next === null ? `l:${at.list.id}` : `c:${next.id}`;
            st.layer = null;
            ctx.message(`Deleted cue ${cueLabel(at.cue, i)}. Undo brings it back.`);
            ctx.refresh();
        }
        return;
    }
    ctx.message(at.list ? 'A cue list is deleted in the app.' : 'A production is deleted in the app.', true);
}

/* The page */

const panes = { lib: null, show: null, wb: null, tree: null, libTree: null };

function render(host, ctx)
{
    const m = model(ctx);
    settle(m);
    const scroll = (p) => (p !== null && typeof p.scrollTop === 'number' ? p.scrollTop : 0);
    const keep = { lib: scroll(panes.lib), show: scroll(panes.show), wb: scroll(panes.wb) };

    const select = (key) => {
        if (key.startsWith('lib:') || key.startsWith('gf:') || key.startsWith('pf:'))
        {
            toggleLib(key);
            return;
        }
        if (key.startsWith('g:') || key.startsWith('pal:'))
        {
            st.lib = key;
            st.focus = 'lib';
        }
        else
        {
            st.sel = key;
            st.focus = 'tree';
            if (key.startsWith('y:'))
                st.layer = idOf(key);
            else if (key.startsWith('c:'))
                st.layer = null;
        }
        ctx.refresh();
    };
    const toggle = (key) => {
        if (st.open.has(key))
            st.open.delete(key);
        else
            st.open.add(key);
        ctx.refresh();
    };
    const toggleLib = (key) => {
        const flag = key.startsWith('pf:') || key.startsWith('gf:') ? `closed:${key}` : key;
        if (st.libOpen.has(flag))
            st.libOpen.delete(flag);
        else
            st.libOpen.add(flag);
        ctx.refresh();
    };
    const onKey = (ev, key) => {
        if (ev.key === 'Delete' || ev.key === 'Backspace')
        {
            deleteSelected(ctx, key);
            return true;
        }
        if (ev.key === 'F2')
        {
            focusName();
            return true;
        }
        return false;
    };

    const filter = h('input', { type: 'search', class: 'filter', placeholder: 'Filter the Library', 'aria-label': 'Filter the Library',
                                value: st.filter, id: 'lib-filter' });
    filter.addEventListener('input', () => { st.filter = filter.value; ctx.refresh(); });
    const libTree = treeView({ label: 'Library', idPrefix: 'lib', rows: libraryRows(m), columns: [['Library', '1fr'], ['', 'auto']],
                               onSelect: select, onToggle: (k) => toggleLib(k), onKey,
                               empty: 'Nothing matches.' });
    const showTree = treeView({ label: 'Show', idPrefix: 'st', rows: showRows(m), columns: [['Show', '1fr'], ['', '7.5em']],
                                onSelect: select, onToggle: toggle, onKey,
                                onActivate: (k) => { if (k.startsWith('c:') || k.startsWith('l:') || k.startsWith('p:')) toggle(k); else focusName(); },
                                empty: 'This show has no Show Tree (no cue lists). Make one in the app first.' });
    const libPane = h('div', { class: 'pane libpane', 'aria-label': 'Library' },
        h('div', { class: 'panebar' }, filter, newPaletteSelect(ctx, (id) => { st.lib = `pal:${id}`; st.focus = 'lib'; ctx.refresh(); })),
        h('div', { class: 'panescroll' }, libTree));
    const showPane = h('div', { class: 'pane showpane', 'aria-label': 'Show' }, h('div', { class: 'panescroll' }, showTree));
    const wbPane = h('div', { class: 'pane wbpane', 'aria-label': 'Workbench' }, h('div', { class: 'panescroll wbscroll' }, workbench(m, ctx)));
    const sw = h('div', { class: 'leftswitch', role: 'tablist', 'aria-label': 'Left pane' },
        ['show', 'library'].map((k) => h('button', { type: 'button', role: 'tab', 'aria-selected': st.left === k ? 'true' : 'false', class: st.left === k ? 'on' : '',
                                                     text: k === 'show' ? 'Show' : 'Library', onclick: () => { st.left = k; ctx.refresh(); } })));
    host.append(h('div', { class: `showtree left-${st.left}` }, sw, libPane, showPane, wbPane));
    panes.lib = libPane.children ? libPane.children[1] : null;
    panes.show = showPane.children ? showPane.children[0] : null;
    panes.wb = wbPane.children ? wbPane.children[0] : null;
    panes.tree = showTree;
    panes.libTree = libTree;
    for (const [k, p] of Object.entries({ lib: panes.lib, show: panes.show, wb: panes.wb }))
        if (p !== null && typeof p.scrollTop === 'number')
            p.scrollTop = keep[k];
    revealSelected(showTree);
}

function focusName()
{
    if (typeof document === 'undefined' || !document.getElementById)
        return;
    const el = document.getElementById('wb-layername') || document.getElementById('wb-name');
    if (el !== null)
    {
        focus(el);
        if (el.select)
            el.select();
    }
}

function toolbar(ctx)
{
    const { m, at } = currentAt(ctx);
    const cue = at !== null && at.cue ? at.cue : null;
    return [
        button('+ Cue List', () => newList(ctx), { title: 'A new cue list in the selected production' }),
        button('+ Cue', () => newCue(ctx), { title: 'A new cue after the selected one, numbered for you (never renumbers)' }),
        cue !== null && !cue.reusable && at.list.kind === 'cues' ? addLayerSelect(m, cue, ctx, { title: 'A layer on a group' })
            : button('+ Layer', () => ctx.message('Pick a cue first: a layer puts a group on it.', true), { title: 'A layer on a group' }),
        button('Delete', () => deleteSelected(ctx), { title: 'Delete the selected cue or layer (Undo brings it back)' }),
    ];
}

function onKey(ev, ctx)
{
    const mod = ev.metaKey || ev.ctrlKey;
    if (mod && ev.key.toLowerCase() === 'f' && typeof document !== 'undefined' && document.getElementById)
    {
        st.left = 'library';
        ctx.refresh();
        focus(document.getElementById('lib-filter'));
        return true;
    }
    return false;
}

registerPage({ id: 'showtree', title: 'Show Tree', icon: showTreeIcon, render, toolbar, onKey });
