/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/groupspage.js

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

/* The Groups page (phase 3): folders, groups, members and their order.
   The head-layout grid is phase 5b; here a member is a whole fixture. */

import { el, field, clear } from './dom.js';
import * as groups from './groups.js';
import { MAX_NAME } from './patch.js';

const sel = { id: null };      // the group open for editing (kept across redraws)

export function renderGroups(root, ctx)
{
    clear(root);
    const show = ctx.show();
    const all = groups.listGroups(show);
    if (sel.id !== null && !all.some((g) => g.id === sel.id))
        sel.id = null;
    root.append(el('h2', {}, 'Groups'));
    root.append(newGroupPanel(root, ctx));

    // Groups under their folders, folders in order.
    const byFolder = new Map();
    for (const g of all)
    {
        const f = groups.normalizePath(g.path);
        if (!byFolder.has(f))
            byFolder.set(f, []);
        byFolder.get(f).push(g);
    }
    const card = el('section', { class: 'card' }, el('h3', {}, `Groups (${all.length})`));
    if (all.length === 0)
        card.append(el('p', { class: 'muted' }, 'This show has no groups. Make one above.'));
    for (const folder of [...byFolder.keys()].sort((a, b) => a.localeCompare(b)))
    {
        const box = el('div', { class: 'folder' });
        if (folder !== '')
            box.append(el('div', { class: 'folderhead' }, el('strong', {}, folder.split('/').join(' / ')),
                el('button', { type: 'button', class: 'secondary small', onclick: () => renameFolder(root, ctx, folder) }, 'Rename folder')));
        for (const g of byFolder.get(folder))
            box.append(groupRow(root, ctx, g));
        card.append(box);
    }
    root.append(card);
}

function renameFolder(root, ctx, folder)
{
    const to = ctx.prompt(`Rename folder "${folder}" to:`, folder);
    if (to === null || groups.normalizePath(to) === folder)
        return;
    try
    {
        const n = ctx.run(`Rename folder ${folder}`, (s) => groups.renameFolder(s, folder, to));
        ctx.say(`Renamed the folder (${n} group${n === 1 ? '' : 's'}).`);
    }
    catch (e)
    {
        ctx.say(e.message, true);
    }
    renderGroups(root, ctx);
}

function newGroupPanel(root, ctx)
{
    const name = el('input', { type: 'text', maxlength: MAX_NAME, autocomplete: 'off', placeholder: 'Group name' });
    const list = el('datalist', { id: 'folders' }, groups.listFolders(ctx.show()).map((f) => el('option', { value: f })));
    const path = el('input', { type: 'text', list: 'folders', autocomplete: 'off', placeholder: 'Folder (optional), e.g. Front/Spots' });
    const problem = el('div', { class: 'problem', role: 'alert' });
    return el('section', { class: 'card' }, el('h3', {}, 'New group'),
        el('form', { class: 'editor', onsubmit: (ev) => {
            ev.preventDefault();
            try
            {
                const id = ctx.run(`Create group ${name.value.trim()}`, (s) => groups.createGroup(s, { name: name.value, path: path.value }));
                sel.id = id;
                ctx.say(`Created ${name.value.trim()}. Add its fixtures below.`);
                renderGroups(root, ctx);
            }
            catch (e)
            {
                problem.textContent = e.message;
            }
        } }, field('Name', name), field('Folder', path), list, problem,
        el('div', { class: 'buttons' }, el('button', { type: 'submit' }, 'Create'))));
}

function groupRow(root, ctx, g)
{
    const open = sel.id === g.id;
    const row = el('div', { class: 'group' + (open ? ' open' : '') });
    row.append(el('button', { type: 'button', class: 'grouphead', 'aria-expanded': String(open), onclick: () => {
        sel.id = open ? null : g.id;
        renderGroups(root, ctx);
    } }, el('strong', {}, g.name || '(no name)'),
        el('span', { class: 'muted' }, ` ${g.members.length} fixture${g.members.length === 1 ? '' : 's'}`)));
    if (open)
        row.append(groupEditor(root, ctx, g));
    return row;
}

function groupEditor(root, ctx, g)
{
    const box = el('div', { class: 'editor' });
    const name = el('input', { type: 'text', value: g.name, maxlength: MAX_NAME, autocomplete: 'off' });
    const path = el('input', { type: 'text', value: g.path, autocomplete: 'off' });
    const problem = el('div', { class: 'problem', role: 'alert' });
    box.append(el('form', { onsubmit: (ev) => {
        ev.preventDefault();
        try
        {
            ctx.run(`Edit group ${g.name}`, (s) => {
                if (name.value.trim() !== g.name)
                    groups.renameGroup(s, g.id, name.value);
                if (groups.normalizePath(path.value) !== groups.normalizePath(g.path))
                    groups.setGroupPath(s, g.id, path.value);
            });
            ctx.say('Saved.');
            renderGroups(root, ctx);
        }
        catch (e)
        {
            problem.textContent = e.message;
        }
    } }, field('Name', name), field('Folder', path, 'folders are separated by /'), problem,
        el('div', { class: 'buttons' }, el('button', { type: 'submit' }, 'Save name and folder'))));

    // Members, in order
    const members = el('ol', { class: 'members' });
    g.members.forEach((m, i) => members.append(el('li', {},
        el('span', { class: 'mname' }, m.name, m.heads > 1 ? el('span', { class: 'muted' }, ` (${m.heads} heads)`) : null,
           m.known ? null : el('span', { class: 'muted' }, ' (not in the patch)')),
        el('span', { class: 'buttons' },
            el('button', { type: 'button', class: 'secondary icon', 'aria-label': `Move ${m.name} up`, disabled: i === 0,
                           onclick: () => move(m, i - 1) }, '↑'),
            el('button', { type: 'button', class: 'secondary icon', 'aria-label': `Move ${m.name} down`, disabled: i === g.members.length - 1,
                           onclick: () => move(m, i + 1) }, '↓'),
            el('button', { type: 'button', class: 'danger icon', 'aria-label': `Remove ${m.name} from the group`,
                           onclick: () => act(`Remove ${m.name} from ${g.name}`, (s) => groups.removeMember(s, g.id, m.fixture)) }, '✕')))));
    const act = (label, fn) => {
        try
        {
            ctx.run(label, fn);
        }
        catch (e)
        {
            ctx.say(e.message, true);
        }
        renderGroups(root, ctx);
    };
    const move = (m, to) => act(`Move ${m.name}`, (s) => groups.moveMember(s, g.id, m.fixture, to));
    box.append(el('h4', {}, 'Fixtures in this group'),
               g.members.length === 0 ? el('p', { class: 'muted' }, 'Empty. Add fixtures below.') : members);

    // Add
    const inGroup = new Set(g.members.map((m) => m.fixture));
    const free = ctx.show().fixtures().map((f) => ({ id: Number(f.childText('ID')), name: f.childText('Name') || '' }))
        .filter((f) => !inGroup.has(f.id));
    if (free.length > 0)
    {
        const pick = el('select', { 'aria-label': 'Fixture to add' }, free.map((f) => el('option', { value: String(f.id) }, f.name)));
        box.append(el('form', { class: 'inline', onsubmit: async (ev) => {
            ev.preventDefault();
            const id = Number(pick.value);
            const heads = await groups.headsFor(ctx.show(), id, ctx.library);
            act(`Add to ${g.name}`, (s) => groups.addMember(s, g.id, id, heads));
        } }, field('Add a fixture', pick), el('button', { type: 'submit' }, 'Add')));
        const rest = free.length > 1 ? el('button', { type: 'button', class: 'secondary', onclick: async () => {
            const picks = [];
            for (const f of free)
                picks.push([f.id, await groups.headsFor(ctx.show(), f.id, ctx.library)]);
            act(`Add all to ${g.name}`, (s) => { for (const [id, h] of picks) groups.addMember(s, g.id, id, h); });
        } }, `Add all ${free.length} others`) : null;
        if (rest !== null)
            box.append(el('div', { class: 'buttons' }, rest));
    }

    // Delete
    box.append(el('div', { class: 'buttons' }, el('button', { type: 'button', class: 'danger', onclick: () => {
        const u = groups.groupUsage(ctx.show(), g.id);
        const text = u.cues.length > 0
            ? `Delete ${g.name}?\n${u.cues.length} cue${u.cues.length === 1 ? '' : 's'} play${u.cues.length === 1 ? 's' : ''} it (${u.cues.slice(0, 6).map((c) => c.number || c.name).join(', ')}). Those layers will play nothing.\nYou can undo this.`
            : `Delete ${g.name}?\nYou can undo this.`;
        if (!ctx.ask(text))
            return;
        sel.id = null;
        act(`Delete ${g.name}`, (s) => groups.deleteGroup(s, g.id, { force: true }));
    } }, 'Delete group')));
    return box;
}
