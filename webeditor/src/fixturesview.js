/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/fixturesview.js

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

/* The Fixtures tab, as the app's Fixture Manager: on the left the patch by
   universe (Name, Universe, Address, Make / model) and the Fixture Groups by
   folder; on the right the selection's editor: Fixture Properties (name,
   universe, address; an overlap is said before Save works), a group (its
   fixtures in order), or Add Fixture (search the library, pick a mode, the
   next free address filled in). Each change is one undoable step. */

import { registerPage } from './pages.js';
import { h, clear, icon, formRow, button, focus } from './ui.js';
import { treeView, revealSelected } from './tree.js';
import * as patch from './patch.js';
import { listGroups, normalizePath } from './groups.js';
import { fixtureIcon, png } from './icons.js';
import { groupEditor, groupIconFor, newGroup, fixtureType, deleteGroup } from './groupeditor.js';

export const fst = {
    sel: null,          // 'f:ID', 'u:N', 'g:ID', 'gm:G:F', 'add'
    open: new Set(['root:patch', 'root:groups']),
    seen: null,
    query: '',
    filter: '',
};

export function resetState()
{
    fst.sel = null;
    fst.seen = null;
    fst.query = '';
    fst.filter = '';
    fst.open = new Set(['root:patch', 'root:groups']);
}

const kindOf = (key) => (key === null ? '' : key.split(':')[0]);

function span(f)
{
    return f.patched ? (f.channels > 1 ? `${f.address}–${f.last}` : `${f.address}`) : '—';
}

function rows(ctx, fixtures, universes, groups)
{
    const out = [];
    const open = (k) => fst.open.has(k);
    const lib = ctx.library;
    const q = fst.filter.trim().toLowerCase();
    const match = (f) => q === '' || `${f.name} ${f.manufacturer} ${f.model}`.toLowerCase().includes(q);
    const fxRow = (f, depth, key = `f:${f.id}`) => ({
        key, depth, text: f.name || '(no name)', icon: fixtureIcon(fixtureType(ctx.show, lib, f.id)),
        cols: [f.patched ? String(f.universe) : '—', f.patched ? span(f) : 'unpatched', `${f.manufacturer} ${f.model}`], selected: fst.sel === key,
        title: `${f.manufacturer} ${f.model} · ${f.mode}`,
    });
    // Fixture Groups, by folder
    out.push({ key: 'root:groups', depth: 0, text: 'Fixture Groups', icon: png('folder'), expandable: groups.length > 0,
               expanded: open('root:groups') });
    if (open('root:groups'))
    {
        const folders = new Map();
        for (const g of groups)
        {
            const fold = normalizePath(g.path);
            if (!folders.has(fold))
                folders.set(fold, []);
            folders.get(fold).push(g);
        }
        const byId = new Map(fixtures.map((f) => [f.id, f]));
        for (const fold of [...folders.keys()].sort((a, b) => (a === '' ? -1 : b === '' ? 1 : a.localeCompare(b))))
        {
            let depth = 1;
            if (fold !== '')
            {
                const fk = `gf:${fold}`;
                out.push({ key: fk, depth: 1, text: fold.split('/').join(' / '), icon: png('folder'), expandable: true, expanded: !open(`closed:${fk}`) });
                if (open(`closed:${fk}`))
                    continue;
                depth = 2;
            }
            for (const g of folders.get(fold))
            {
                const gk = `g:${g.id}`;
                out.push({ key: gk, depth, text: g.name || '(no name)', icon: groupIconFor(ctx.show, lib, g),
                           cols: ['', '', `${g.members.length} fixture${g.members.length === 1 ? '' : 's'}`],
                           expandable: g.members.length > 0, expanded: open(gk), selected: fst.sel === gk });
                if (!open(gk))
                    continue;
                for (const mbr of g.members)
                {
                    const f = byId.get(mbr.fixture);
                    if (f !== undefined)
                        out.push(fxRow(f, depth + 1, `gm:${g.id}:${f.id}`));
                    else
                        out.push({ key: `gm:${g.id}:${mbr.fixture}`, depth: depth + 1, text: mbr.name, muted: true, cols: ['', '', 'not in the patch'],
                                   selected: fst.sel === `gm:${g.id}:${mbr.fixture}` });
                }
            }
        }
    }
    // Inventory: fixtures without an address
    const staged = fixtures.filter((f) => !f.patched && match(f));
    if (staged.length > 0)
    {
        out.push({ key: 'root:inventory', depth: 0, text: `Inventory (${staged.length})`, icon: png('folder'), expandable: true, expanded: open('root:inventory') });
        if (open('root:inventory'))
            for (const f of staged)
                out.push(fxRow(f, 1));
    }
    // Universes > Universe N > its fixtures in address order
    out.push({ key: 'root:patch', depth: 0, text: 'Universes', icon: png('folder'), expandable: universes.length > 0, expanded: open('root:patch') });
    if (!open('root:patch'))
        return out;
    for (const u of universes)
    {
        const k = `u:${u.number}`;
        const here = fixtures.filter((f) => f.patched && f.universe === u.number && match(f)).sort((a, b) => a.address - b.address);
        out.push({ key: k, depth: 1, text: `Universe ${u.number}${u.name ? ' — ' + u.name : ''}`, icon: png('folder'),
                   cols: ['', '', `${u.fixtures} fixture${u.fixtures === 1 ? '' : 's'} · ${u.channelsUsed}/512 ch`],
                   expandable: here.length > 0, expanded: !open(`closed:${k}`), selected: fst.sel === k });
        if (open(`closed:${k}`))
            continue;
        for (const f of here)
            out.push(fxRow(f, 2));
    }
    return out;
}

/* Fixture Properties: a form, as the app's dialog (Save checks the whole
   placement at once; an overlap is said and Save is off). */
function fixtureEditor(ctx, f)
{
    const box = h('div', { class: 'fixtureeditor', 'data-fixture': f.id });
    const type = fixtureType(ctx.show, ctx.library, f.id);
    box.append(h('h2', { class: 'infohead' }, icon(fixtureIcon(type), { width: 24, height: 24 }), h('span', { text: f.name || '(no name)' })));
    box.append(h('dl', { class: 'info' },
        [['Manufacturer', f.manufacturer], ['Model', f.model], ['Mode', f.mode], ['Type', type || '—'],
         ['Patch', f.patched ? `Universe ${f.universe}, address ${span(f)}` : 'Unpatched -- in the inventory'],
         ['Channels', String(f.channels)]].map(([k, v]) => h('div', {}, h('dt', { text: k }), h('dd', { text: v })))));
    box.append(h('h3', { class: 'infobar', text: 'Fixture Properties' }));
    const name = h('input', { type: 'text', value: f.name, maxlength: patch.MAX_NAME, autocomplete: 'off', 'aria-label': 'Name', id: 'wb-name' });
    const uni = h('input', { type: 'number', min: 1, step: 1, value: String(f.universe), inputmode: 'numeric', 'aria-label': 'Universe' });
    const addr = h('input', { type: 'number', min: 1, max: 512, step: 1, value: f.patched ? String(f.address) : '', inputmode: 'numeric', 'aria-label': 'Address' });
    const problem = h('div', { class: 'problem', role: 'alert' });
    const ok = h('button', { type: 'submit', class: 'default', text: 'Save' });
    const check = () => {
        const p = f.patched ? patch.checkPlacement(ctx.show, Number(uni.value), Number(addr.value), f.channels, f.id) : null;
        problem.textContent = p || '';
        ok.disabled = p !== null || name.value.trim() === '';
    };
    for (const i of [name, uni, addr])
        i.addEventListener('input', check);
    const free = button('Next Free', () => {
        const a = patch.nextFreeAddress(ctx.show, Number(uni.value), f.channels, f.id);
        if (a === null)
            problem.textContent = `Universe ${uni.value} has no room for ${f.channels} channels`;
        else
        {
            addr.value = String(a);
            check();
        }
    }, { title: 'The first free address in this universe' });
    const form = h('form', { class: 'form', onsubmit: (ev) => {
        ev.preventDefault();
        check();
        if (ok.disabled)
            return;
        const r = ctx.act(`Edit ${f.name}`, (s) => {
            if (name.value.trim() !== f.name)
                patch.renameFixture(s, f.id, name.value);
            if (f.patched)
                patch.readdressFixture(s, f.id, { universe: Number(uni.value), address: Number(addr.value) });
            return true;
        });
        if (r)
            ctx.message(`Saved ${name.value.trim()}.`);
    } },
        formRow('Name', name),
        f.patched ? formRow('Universe', uni) : null,
        f.patched ? formRow('Address', h('span', { class: 'inline' }, addr, free), `${f.channels} channel${f.channels === 1 ? '' : 's'}: ${f.address}–${f.last} now`)
            : formRow('Address', h('span', { class: 'muted', text: 'In the Inventory: patch it in the app.' })),
        problem,
        h('div', { class: 'buttons' }, ok, button('Revert', () => ctx.refresh())));
    box.append(form);
    const u = patch.fixtureUsage(ctx.show, f.id);
    if (u.groups.length > 0)
        box.append(h('h3', { text: 'In groups' }), h('div', { class: 'chips' }, u.groups.map((g) => button(g.name, () => { fst.sel = `g:${g.id}`; ctx.refresh(); }, { class: 'chip choice' }))));
    box.append(h('div', { class: 'buttons end' }, button('Delete…', () => removeFixture(ctx, f), { class: 'danger' })));
    check();
    return box;
}

function removeFixture(ctx, f)
{
    const u = patch.fixtureUsage(ctx.show, f.id);
    const lines = [`Remove ${f.name}?`];
    if (u.groups.length > 0)
        lines.push(`It is in ${u.groups.length} group${u.groups.length === 1 ? '' : 's'}: ${u.groups.map((g) => g.name).join(', ')}.`);
    if (u.cues.length > 0)
        lines.push(`${u.cues.length} cue${u.cues.length === 1 ? '' : 's'} play${u.cues.length === 1 ? 's' : ''} those groups: ${u.cues.slice(0, 6).map((c) => c.number || c.name).join(', ')}${u.cues.length > 6 ? ', ...' : ''}.`);
    if (u.functions.length > 0)
        lines.push(`${u.functions.length} scene${u.functions.length === 1 ? '' : 's'} or effect${u.functions.length === 1 ? '' : 's'} mention${u.functions.length === 1 ? 's' : ''} it.`);
    lines.push('You can undo this.');
    if (!ctx.confirm(lines.join('\n')))
        return;
    if (ctx.act(`Remove ${f.name}`, (s) => { patch.removeFixture(s, f.id); return true; }))
    {
        fst.sel = null;
        ctx.message(`Removed ${f.name}.`);
        ctx.refresh();
    }
}

/* Add Fixture: search the library, pick, mode, name, universe, address. */
function addPanel(ctx)
{
    const box = h('div', { class: 'addfixture' });
    box.append(h('div', { class: 'wbhead' }, icon('icons/edit_add.png', { width: 32, height: 32, class: 'ic big' }),
        h('div', { class: 'wbtitle' }, h('h2', { text: 'Add Fixture' }),
          h('div', { class: 'muted', text: 'From the fixture library; its definition goes into the show file.' }))));
    const q = h('input', { type: 'search', placeholder: 'Search the library: maker, model, type', autocomplete: 'off',
                           'aria-label': 'Search the fixture library', value: fst.query, id: 'add-search' });
    const results = h('div', { class: 'results', role: 'list' });
    const picked = h('div', { class: 'picked' });
    box.append(q, results, picked);
    const lib = ctx.library;
    const search = () => {
        fst.query = q.value;
        clear(results);
        if (lib === null || lib === undefined || lib.index === null || lib.index === undefined)
        {
            results.append(h('p', { class: 'muted', text: 'The fixture library is not loaded.' }));
            return;
        }
        const text = q.value.trim();
        if (text.length < 2)
            return;
        const found = lib.search(text, 40);
        if (found.length === 0)
            results.append(h('p', { class: 'muted', text: 'Nothing matches.' }));
        for (const e of found)
            results.append(h('button', { type: 'button', class: 'result', role: 'listitem', onclick: () => pick(e) },
                icon(fixtureIcon(e.type)), h('strong', { text: `${e.manufacturer} ${e.model}` }),
                h('span', { class: 'muted', text: ` ${e.type} · ${e.modes.length} mode${e.modes.length === 1 ? '' : 's'}` })));
    };
    q.addEventListener('input', search);
    const pick = (entry) => {
        clear(picked);
        const mode = h('select', { 'aria-label': 'Mode' }, entry.modes.map((m) => h('option', { value: m[0], text: `${m[0]} (${m[1]} ch)` })));
        mode.value = entry.modes.length > 0 ? entry.modes[0][0] : '';
        const name = h('input', { type: 'text', value: entry.model, maxlength: patch.MAX_NAME, autocomplete: 'off', 'aria-label': 'Name' });
        const known = patch.listUniverses(ctx.show).map((u) => u.number);
        const uni = h('input', { type: 'number', min: 1, step: 1, value: String(known.length > 0 ? known[0] : 1), inputmode: 'numeric', 'aria-label': 'Universe' });
        const addr = h('input', { type: 'number', min: 1, max: 512, step: 1, inputmode: 'numeric', 'aria-label': 'Address' });
        const problem = h('div', { class: 'problem', role: 'alert' });
        const go = h('button', { type: 'submit', class: 'default', text: 'Add' });
        const channels = () => (entry.modes.find((m) => m[0] === mode.value) || [0, 1])[1];
        const check = () => {
            const p = patch.checkPlacement(ctx.show, Number(uni.value), Number(addr.value), channels());
            problem.textContent = p || '';
            go.disabled = p !== null;
        };
        const suggest = () => {
            const a = patch.nextFreeAddress(ctx.show, Number(uni.value), channels());
            addr.value = a === null ? '' : String(a);
            check();
        };
        mode.addEventListener('change', suggest);
        uni.addEventListener('input', suggest);
        addr.addEventListener('input', check);
        const form = h('form', { class: 'form', onsubmit: async (ev) => {
            ev.preventDefault();
            go.disabled = true;
            try
            {
                const d = await lib.definition(entry.manufacturer, entry.model);
                if (d === null)
                    throw new Error('The definition is not in the library');
                const label = name.value.trim() || entry.model;
                const id = ctx.session.run(`Add ${label}`, (s) => patch.addFixture(s, {
                    def: { manufacturer: entry.manufacturer, model: entry.model, ...d },
                    mode: mode.value, name: name.value, universe: Number(uni.value), address: Number(addr.value) }));
                fst.query = '';
                fst.sel = id === undefined || id === null ? null : `f:${id}`;
                ctx.message(`Added ${label} at universe ${uni.value}, address ${addr.value}.`);
                ctx.refresh();
            }
            catch (e)
            {
                problem.textContent = /fetch|network|Failed/i.test(e.message)
                    ? `The definition could not be loaded (${e.message}). Offline? A definition not used before is not stored.` : e.message;
                go.disabled = false;
            }
        } },
            h('p', {}, icon(fixtureIcon(entry.type)), h('strong', { text: ` ${entry.manufacturer} ${entry.model}` }), h('span', { class: 'muted', text: ` ${entry.type}` })),
            formRow('Mode', mode), formRow('Name', name), formRow('Universe', uni), formRow('Address', addr, 'filled in with the next free one'),
            problem, h('div', { class: 'buttons' }, go, button('Cancel', () => clear(picked))));
        picked.append(form);
        suggest();
        clear(results);
    };
    if (fst.query.trim().length >= 2)
        search();
    return box;
}

function universeView(ctx, n, universes, fixtures)
{
    const u = universes.find((x) => x.number === n);
    const here = fixtures.filter((f) => f.patched && f.universe === n);
    return h('div', {},
        h('div', { class: 'wbhead' }, icon(png('input_output'), { width: 32, height: 32, class: 'ic big' }),
          h('div', { class: 'wbtitle' }, h('h2', { text: `Universe ${n}${u && u.name ? ' — ' + u.name : ''}` }),
            h('div', { class: 'muted', text: `${here.length} fixture${here.length === 1 ? '' : 's'} · ${u ? u.channelsUsed : 0} of 512 channels used` }))),
        h('div', { class: 'buttons' }, button('Add Fixture…', () => { fst.sel = 'add'; ctx.refresh(); })),
        h('p', { class: 'muted', text: 'Where a universe goes (Art-Net, sACN, a USB interface) is set in the app, in Connections.' }));
}

const panes = { list: null, ed: null, tree: null };

function render(host, ctx)
{
    const show = ctx.show;
    if (fst.seen !== show)
    {
        fst.seen = show;
        if (fst.sel !== null && fst.sel !== 'add' && !exists(show, fst.sel))
            fst.sel = null;
    }
    const fixtures = patch.listFixtures(show);
    const universes = patch.listUniverses(show);
    const groups = listGroups(show);
    if (fst.sel === null)
        fst.sel = fixtures.length > 0 ? `f:${fixtures[0].id}` : 'add';
    const keep = { list: panes.list && typeof panes.list.scrollTop === 'number' ? panes.list.scrollTop : 0,
                   ed: panes.ed && typeof panes.ed.scrollTop === 'number' ? panes.ed.scrollTop : 0 };

    const filter = h('input', { type: 'search', class: 'filter', placeholder: 'Search fixtures…', 'aria-label': 'Search fixtures',
                                value: fst.filter, id: 'fm-filter' });
    filter.addEventListener('input', () => {
        fst.filter = filter.value;
        ctx.refresh();
    });
    const toggle = (k) => {
        const closedByDefault = k.startsWith('u:') || k.startsWith('gf:');
        const flag = closedByDefault ? `closed:${k}` : k;
        if (fst.open.has(flag))
            fst.open.delete(flag);
        else
            fst.open.add(flag);
        ctx.refresh();
    };
    const tree = treeView({
        label: 'Fixtures', idPrefix: 'fm', rows: rows(ctx, fixtures, universes, groups),
        columns: [['Name', 'minmax(9em, 1.3fr)'], ['Universe', '5.5em'], ['Address', '6.5em'], ['Make / model', 'minmax(8em, 1fr)']],
        onSelect: (k) => {
            if (k.startsWith('root:'))
                return toggle(k);
            if (k.startsWith('gf:'))
                return toggle(k);
            fst.sel = k;
            ctx.refresh();
        },
        onToggle: toggle,
        onKey: (ev, k) => {
            if ((ev.key === 'Delete' || ev.key === 'Backspace') && k !== null)
            {
                deleteSelected(ctx, k);
                return true;
            }
            if (ev.key === 'F2' && typeof document !== 'undefined' && document.getElementById)
            {
                const el = document.getElementById('wb-name');
                focus(el);
                if (el && el.select)
                    el.select();
                return true;
            }
            return false;
        },
        empty: 'This show has no fixtures yet: Add Fixture…',
    });
    let editor;
    const k = kindOf(fst.sel);
    if (fst.sel === 'add')
        editor = addPanel(ctx);
    else if (k === 'f' || k === 'gm')
    {
        const id = Number(fst.sel.split(':').pop());
        const f = fixtures.find((x) => x.id === id);
        editor = f ? fixtureEditor(ctx, f) : h('p', { class: 'muted', text: 'That fixture is not in the patch.' });
    }
    else if (k === 'g')
        editor = groupEditor(Number(fst.sel.split(':')[1]), groupCtx(ctx));
    else if (k === 'u')
        editor = universeView(ctx, Number(fst.sel.split(':')[1]), universes, fixtures);
    else
        editor = h('p', { class: 'muted hintbox', text: 'Pick a fixture or a group.' });

    const listPane = h('div', { class: 'pane fmpane' },
        h('div', { class: 'panebar' }, filter),
        h('div', { class: 'panescroll' }, tree));
    const edPane = h('div', { class: 'pane wbpane' }, h('div', { class: 'panescroll wbscroll' }, editor));
    host.append(h('div', { class: 'fixtures' }, listPane, edPane));
    panes.list = listPane.children ? listPane.children[1] : null;
    panes.ed = edPane.children ? edPane.children[0] : null;
    panes.tree = tree;
    for (const [key, p] of Object.entries({ list: panes.list, ed: panes.ed }))
        if (p !== null && typeof p.scrollTop === 'number')
            p.scrollTop = keep[key];
    revealSelected(tree);
    if (fst.sel === 'add' && typeof document !== 'undefined' && document.getElementById && document.activeElement === document.body)
        focus(document.getElementById('add-search'));
}

function exists(show, key)
{
    const p = key.split(':');
    if (p[0] === 'f' || p[0] === 'gm')
        return show.fixtureById(Number(p[p.length - 1])) !== null;
    if (p[0] === 'g')
        return show.groupById(Number(p[1])) !== null;
    return p[0] === 'u';
}

function groupCtx(ctx)
{
    return {
        get show() { return ctx.show; },
        act: (l, f) => ctx.act(l, f),
        message: (t, e) => ctx.message(t, e),
        refresh: () => ctx.refresh(),
        library: ctx.library,
        confirm: (t) => ctx.confirm(t),
        deleted: () => { fst.sel = null; ctx.refresh(); },
    };
}

export function deleteSelected(ctx, key = fst.sel)
{
    if (key === null || key === 'add')
        return;
    const p = key.split(':');
    if (p[0] === 'f' || p[0] === 'gm')
    {
        const f = patch.listFixtures(ctx.show).find((x) => x.id === Number(p[p.length - 1]));
        if (f !== undefined)
            removeFixture(ctx, f);
    }
    else if (p[0] === 'g')
    {
        const g = listGroups(ctx.show).find((x) => x.id === Number(p[1]));
        if (g !== undefined)
            deleteGroup(g, groupCtx(ctx));
    }
}

function toolbar(ctx)
{
    return [
        h('button', { type: 'button', onclick: () => { fst.sel = 'add'; ctx.refresh(); }, title: 'Add a fixture from the library' },
          icon('icons/edit_add.png'), h('span', { text: 'Add Fixture…' })),
        h('button', { type: 'button', title: 'A new, empty fixture group', onclick: () => {
            const id = newGroup(groupCtx(ctx));
            if (id !== undefined)
            {
                fst.sel = `g:${id}`;
                ctx.refresh();
            }
        } }, icon('icons/group.png'), h('span', { text: '+ Group' })),
        h('button', { type: 'button', title: 'Delete the selected fixture or group (asks first)', onclick: () => deleteSelected(ctx) },
          icon('icons/edit_remove.png'), h('span', { text: 'Delete…' })),
    ];
}

registerPage({ id: 'fixtures', title: 'Fixtures', icon: () => png('fixture'), render, toolbar });
