/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/groupeditor.js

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

/* A fixture group in the editor pane, as the app's group editor: its name
   and folder, its fixtures in order (up / down, Remove from Group), Add
   Fixture to Group, Delete. A member is a whole fixture; the head-layout
   grid is phase 5b. Used by the Fixtures page and the Show Tree's Library. */

import { h, select, textInput, icon, formRow, button } from './ui.js';
import * as groups from './groups.js';
import { MAX_NAME } from './patch.js';
import { groupIcon, fixtureIcon } from './icons.js';

const types = new WeakMap();      // show -> "maker\nmodel" -> type

/** The type of a fixture's definition (Color Changer, Moving Head, ...):
    the library's, else the definition the show embeds, else ''. */
export function fixtureType(show, library, fixtureId)
{
    const f = show.fixtureById(fixtureId);
    if (f === null)
        return '';
    const maker = f.childText('Manufacturer'), model = f.childText('Model');
    if (library && library.index)
    {
        const e = library.find(maker, model);
        if (e !== null)
            return e.type;
    }
    if (!types.has(show))
        types.set(show, new Map());
    const known = types.get(show);
    const key = `${maker}\n${model}`;
    if (!known.has(key))
    {
        let type = '';
        const d = show.embeddedDefinitions().find((x) => x.attr('Manufacturer') === maker && x.attr('Model') === model);
        if (d !== undefined)
        {
            let text = d.text();
            if (d.attr('Encoding') === 'base64')
                try { text = new TextDecoder().decode(Uint8Array.from(atob(text.replace(/\s+/g, '')), (c) => c.charCodeAt(0))); }
                catch (e) { text = ''; }
            const m = /<Type>([^<]*)<\/Type>/.exec(text);
            type = m ? m[1].trim() : '';
        }
        known.set(key, type);
    }
    return known.get(key);
}

export function groupIconFor(show, library, g)
{
    return groupIcon(g.members.map((m) => fixtureType(show, library, m.fixture)));
}

/**
  ctx: { show, act(label, fn) -> result|undefined, message, refresh, library,
         confirm(text) -> bool, deleted() (the group went) }
*/
export function groupEditor(id, ctx)
{
    const show = ctx.show;
    const g = groups.listGroups(show).find((x) => x.id === id);
    if (g === undefined)
        return h('p', { class: 'muted', text: 'That group is no longer in the show.' });
    const act = (label, fn) => ctx.act(label, fn);
    const box = h('div', { class: 'groupeditor', 'data-group': g.id });
    box.append(h('div', { class: 'wbhead' },
        icon(groupIconFor(show, ctx.library, g), { width: 32, height: 32, class: 'ic big' }),
        h('div', { class: 'wbtitle' },
            textInput(g.name, (v) => act(`Rename ${g.name}`, (s) => groups.renameGroup(s, g.id, v)),
                      { 'aria-label': 'Group name', class: 'titleedit', maxlength: MAX_NAME, id: 'wb-name' }),
            h('div', { class: 'muted', text: `${g.members.length} fixture${g.members.length === 1 ? '' : 's'} · ${g.heads} head${g.heads === 1 ? '' : 's'}` })),
        h('span', { class: 'kindtag', text: 'GROUP' })));
    box.append(h('div', { class: 'form' },
        formRow('Folder', h('span', { class: 'inline' },
            textInput(g.path, (v) => {
                if (groups.normalizePath(v) !== groups.normalizePath(g.path))
                    act(`Move ${g.name}`, (s) => groups.setGroupPath(s, g.id, v));
            }, { 'aria-label': 'Folder', list: 'groupfolders', placeholder: 'Fixture Groups (no folder)' }),
            g.path ? button('Rename Folder…', () => {
                const to = window.prompt(`Rename folder "${g.path}" to:`, g.path);
                if (to !== null && groups.normalizePath(to) !== groups.normalizePath(g.path))
                {
                    const n = act(`Rename folder ${g.path}`, (s) => groups.renameFolder(s, g.path, to));
                    if (n !== undefined)
                        ctx.message(`Renamed the folder (${n} group${n === 1 ? '' : 's'}).`);
                }
            }) : null), 'folders are separated by /')),
        h('datalist', { id: 'groupfolders' }, groups.listFolders(show).map((f) => h('option', { value: f }))));

    // Members, in order (the order the app's group plays them in)
    const list = h('div', { class: 'members', role: 'list', 'aria-label': 'Fixtures in this group' });
    g.members.forEach((m, i) => list.append(h('div', { class: 'mrow', role: 'listitem' },
        icon(fixtureIcon(fixtureType(show, ctx.library, m.fixture))),
        h('span', { class: 'mname', text: m.name }),
        h('span', { class: 'muted', text: m.known ? (m.heads > 1 ? `${m.heads} heads` : '') : 'not in the patch' }),
        h('span', { class: 'mbtns' },
            h('button', { type: 'button', class: 'icon', 'aria-label': `Move ${m.name} up`, title: 'Move Up', disabled: i === 0,
                          onclick: () => act(`Move ${m.name}`, (s) => groups.moveMember(s, g.id, m.fixture, i - 1)) }, icon('icons/up.png')),
            h('button', { type: 'button', class: 'icon', 'aria-label': `Move ${m.name} down`, title: 'Move Down', disabled: i === g.members.length - 1,
                          onclick: () => act(`Move ${m.name}`, (s) => groups.moveMember(s, g.id, m.fixture, i + 1)) }, icon('icons/down.png')),
            h('button', { type: 'button', class: 'icon', 'aria-label': `Remove ${m.name} from the group`, title: 'Remove from Group',
                          onclick: () => act(`Remove ${m.name} from ${g.name}`, (s) => groups.removeMember(s, g.id, m.fixture)) }, icon('icons/edit_remove.png'))))));
    box.append(h('h3', { text: 'Fixtures in this group' }),
               g.members.length === 0 ? h('p', { class: 'muted', text: 'Empty. Add fixtures below.' }) : list);

    // Add Fixture to Group
    const inGroup = new Set(g.members.map((m) => m.fixture));
    const free = show.fixtures().map((f) => ({ id: Number(f.childText('ID')), name: f.childText('Name') || '' }))
        .filter((f) => !inGroup.has(f.id));
    const addOne = async (fid) => {
        const heads = await groups.headsFor(ctx.show, fid, ctx.library);
        act(`Add to ${g.name}`, (s) => groups.addMember(s, g.id, fid, heads));
    };
    if (free.length > 0)
        box.append(h('div', { class: 'buttons' },
            select([['', 'Add Fixture to Group…'], ...free.map((f) => [f.id, f.name])], '', (v) => { if (v !== '') addOne(Number(v)); },
                   { 'aria-label': 'Fixture to add', class: 'menubtn' }),
            free.length > 1 ? button(`Add All ${free.length} Others`, async () => {
                const picks = [];
                for (const f of free)
                    picks.push([f.id, await groups.headsFor(ctx.show, f.id, ctx.library)]);
                act(`Add all to ${g.name}`, (s) => { for (const [fid, hd] of picks) groups.addMember(s, g.id, fid, hd); });
            }) : null));

    box.append(h('div', { class: 'buttons end' }, button('Delete Group…', () => deleteGroup(g, ctx), { class: 'danger' })));
    return box;
}

export function deleteGroup(g, ctx)
{
    const u = groups.groupUsage(ctx.show, g.id);
    const text = u.cues.length > 0
        ? `Delete ${g.name}?\n${u.cues.length} cue${u.cues.length === 1 ? '' : 's'} play${u.cues.length === 1 ? 's' : ''} it (${u.cues.slice(0, 6).map((c) => c.number || c.name).join(', ')}). Those layers will play nothing.\nUndo brings it back.`
        : `Delete ${g.name}?\nUndo brings it back.`;
    if (!ctx.confirm(text))
        return false;
    const r = ctx.act(`Delete ${g.name}`, (s) => { groups.deleteGroup(s, g.id, { force: true }); return true; });
    if (r)
    {
        ctx.message(`Deleted ${g.name}.`);
        if (ctx.deleted)
            ctx.deleted();
    }
    return r === true;
}

/** "+ Group": a new group (in `folder`), named for you; returns its id. */
export function newGroup(ctx, folder = '')
{
    const names = new Set(groups.listGroups(ctx.show).map((g) => g.name));
    let name = 'New Group';
    for (let i = 2; names.has(name); i++)
        name = `New Group ${i}`;
    return ctx.act(`Create group ${name}`, (s) => groups.createGroup(s, { name, path: folder }));
}
