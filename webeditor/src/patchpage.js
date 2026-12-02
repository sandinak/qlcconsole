/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/patchpage.js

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

/* The Patch page (phase 2): the show's fixtures and universes, add from the
   fixture library, rename, readdress, remove. Every change is an action of
   patch.js run as one undoable step. Big targets, no hover-only actions. */

import { el, field, clear } from './dom.js';
import * as patch from './patch.js';

/** @param {HTMLElement} root
    @param {{ show: () => import('./show.js').Show, run: Function, library: object, say: Function, ask: Function }} ctx */
export function renderPatch(root, ctx)
{
    clear(root);
    const show = ctx.show();
    const fixtures = patch.listFixtures(show);
    const universes = patch.listUniverses(show);

    root.append(el('h2', {}, 'Patch'));

    // Universes
    root.append(el('section', { class: 'card' }, el('h3', {}, 'Universes'),
        universes.length === 0 ? el('p', { class: 'muted' }, 'No fixtures are patched yet.')
        : el('ul', { class: 'chips' }, universes.map((u) => el('li', {},
            el('strong', {}, `Universe ${u.number}`), u.name ? ` ${u.name}` : '',
            el('span', { class: 'muted' }, ` · ${u.fixtures} fixture${u.fixtures === 1 ? '' : 's'} · ${u.channelsUsed}/512 channels`))))));

    root.append(addPanel(root, ctx, universes));

    // The fixtures
    const list = el('div', { class: 'rows', role: 'list' });
    if (fixtures.length === 0)
        list.append(el('p', { class: 'muted' }, 'This show has no fixtures. Add one above.'));
    for (const f of fixtures)
        list.append(fixtureRow(root, ctx, f));
    root.append(el('section', { class: 'card' }, el('h3', {}, `Fixtures (${fixtures.length})`), list));
}

function rerender(root, ctx)
{
    renderPatch(root, ctx);
}

function span(f)
{
    return f.patched ? `${f.address}-${f.last}` : 'not patched';
}

function fixtureRow(root, ctx, f)
{
    const row = el('div', { class: 'row', role: 'listitem' });
    const show = () => {
        clear(row);
        row.append(
            el('div', { class: 'main' }, el('strong', {}, f.name || '(no name)'),
               el('div', { class: 'muted' }, `${f.manufacturer} ${f.model} · ${f.mode}`)),
            el('div', { class: 'where' }, `Universe ${f.universe}`, el('br'), span(f)),
            el('div', { class: 'buttons' },
               el('button', { type: 'button', class: 'secondary', onclick: edit }, 'Edit'),
               el('button', { type: 'button', class: 'danger', onclick: remove }, 'Remove')));
    };
    const edit = () => {
        clear(row);
        const name = el('input', { type: 'text', value: f.name, maxlength: patch.MAX_NAME, autocomplete: 'off' });
        const uni = el('input', { type: 'number', min: 1, step: 1, value: String(f.universe), inputmode: 'numeric' });
        const addr = el('input', { type: 'number', min: 1, max: 512, step: 1, value: String(f.address), inputmode: 'numeric' });
        const problem = el('div', { class: 'problem', role: 'alert' });
        const ok = el('button', { type: 'submit' }, 'Save');
        const check = () => {
            const p = f.patched ? patch.checkPlacement(ctx.show(), Number(uni.value), Number(addr.value), f.channels, f.id) : null;
            problem.textContent = p || '';
            ok.disabled = p !== null || name.value.trim() === '';
        };
        for (const i of [name, uni, addr])
            i.addEventListener('input', check);
        const free = el('button', { type: 'button', class: 'secondary', onclick: () => {
            const a = patch.nextFreeAddress(ctx.show(), Number(uni.value), f.channels, f.id);
            if (a === null)
                problem.textContent = `Universe ${uni.value} has no room for ${f.channels} channels`;
            else
            {
                addr.value = String(a);
                check();
            }
        } }, 'Next free');
        const form = el('form', { class: 'editor', onsubmit: (ev) => {
            ev.preventDefault();
            try
            {
                ctx.run(`Edit ${f.name}`, (s) => {
                    if (name.value.trim() !== f.name)
                        patch.renameFixture(s, f.id, name.value);
                    patch.readdressFixture(s, f.id, { universe: Number(uni.value), address: Number(addr.value) });
                });
                ctx.say(`Saved ${name.value.trim()}.`);
                rerender(root, ctx);
            }
            catch (e)
            {
                problem.textContent = e.message;
            }
        }, onkeydown: (ev) => { if (ev.key === 'Escape') show(); } },
            field('Name', name), field('Universe', uni),
            field('Address', addr, `${f.channels} channel${f.channels === 1 ? '' : 's'}`), free, problem,
            el('div', { class: 'buttons' }, ok, el('button', { type: 'button', class: 'secondary', onclick: show }, 'Cancel')));
        row.append(form);
        check();
        name.focus();
    };
    const remove = () => {
        const u = patch.fixtureUsage(ctx.show(), f.id);
        const lines = [`Remove ${f.name}?`];
        if (u.groups.length > 0)
            lines.push(`It is in ${u.groups.length} group${u.groups.length === 1 ? '' : 's'}: ${u.groups.map((g) => g.name).join(', ')}.`);
        if (u.cues.length > 0)
            lines.push(`${u.cues.length} cue${u.cues.length === 1 ? '' : 's'} play${u.cues.length === 1 ? 's' : ''} those groups: ${u.cues.slice(0, 6).map((c) => c.number || c.name).join(', ')}${u.cues.length > 6 ? ', ...' : ''}.`);
        if (u.functions.length > 0)
            lines.push(`${u.functions.length} scene${u.functions.length === 1 ? '' : 's'} or effect${u.functions.length === 1 ? '' : 's'} mention${u.functions.length === 1 ? 's' : ''} it.`);
        lines.push('You can undo this.');
        if (!ctx.ask(lines.join('\n')))
            return;
        try
        {
            ctx.run(`Remove ${f.name}`, (s) => patch.removeFixture(s, f.id));
            ctx.say(`Removed ${f.name}.`);
        }
        catch (e)
        {
            ctx.say(e.message, true);
        }
        rerender(root, ctx);
    };
    show();
    return row;
}

/* Add: search the library, pick, mode, universe, address (the next free
   one is filled in, a clash is said before the button works). */
function addPanel(root, ctx, universes)
{
    const box = el('section', { class: 'card' }, el('h3', {}, 'Add a fixture'));
    const q = el('input', { type: 'search', placeholder: 'Search the library: maker, model, type', autocomplete: 'off',
                            'aria-label': 'Search the fixture library' });
    const results = el('ul', { class: 'results' });
    const picked = el('div', {});
    box.append(q, results, picked);
    const lib = ctx.library;
    const search = () => {
        clear(results);
        if (lib === null || lib.index === null || lib.index === undefined)
        {
            results.append(el('li', { class: 'muted' }, 'The fixture library is not loaded.'));
            return;
        }
        const text = q.value.trim();
        if (text.length < 2)
            return;
        const found = lib.search(text, 40);
        if (found.length === 0)
            results.append(el('li', { class: 'muted' }, 'Nothing matches.'));
        for (const e of found)
            results.append(el('li', {}, el('button', { type: 'button', class: 'pick', onclick: () => pick(e) },
                el('strong', {}, `${e.manufacturer} ${e.model}`), el('span', { class: 'muted' }, ` ${e.type} · ${e.modes.length} mode${e.modes.length === 1 ? '' : 's'}`))));
    };
    q.addEventListener('input', search);

    const pick = (entry) => {
        clear(picked);
        const mode = el('select', { 'aria-label': 'Mode' }, entry.modes.map((m) =>
            el('option', { value: m[0] }, `${m[0]} (${m[1]} ch)`)));
        const name = el('input', { type: 'text', value: entry.model, maxlength: patch.MAX_NAME, autocomplete: 'off' });
        const known = patch.listUniverses(ctx.show()).map((u) => u.number);
        const uni = el('input', { type: 'number', min: 1, step: 1, value: String(known.length > 0 ? known[0] : 1), inputmode: 'numeric' });
        const addr = el('input', { type: 'number', min: 1, max: 512, step: 1, inputmode: 'numeric' });
        const problem = el('div', { class: 'problem', role: 'alert' });
        const go = el('button', { type: 'submit' }, 'Add');
        const channels = () => (entry.modes.find((m) => m[0] === mode.value) || [0, 1])[1];
        const suggest = () => {
            const a = patch.nextFreeAddress(ctx.show(), Number(uni.value), channels());
            addr.value = a === null ? '' : String(a);
            check();
        };
        const check = () => {
            const p = patch.checkPlacement(ctx.show(), Number(uni.value), Number(addr.value), channels());
            problem.textContent = p || '';
            go.disabled = p !== null;
        };
        mode.addEventListener('change', suggest);
        uni.addEventListener('input', suggest);
        addr.addEventListener('input', check);
        const form = el('form', { class: 'editor', onsubmit: async (ev) => {
            ev.preventDefault();
            go.disabled = true;
            try
            {
                const d = await lib.definition(entry.manufacturer, entry.model);
                if (d === null)
                    throw new Error('The definition is not in the library');
                ctx.run(`Add ${name.value.trim() || entry.model}`, (s) => patch.addFixture(s, {
                    def: { manufacturer: entry.manufacturer, model: entry.model, ...d },
                    mode: mode.value, name: name.value, universe: Number(uni.value), address: Number(addr.value) }));
                ctx.say(`Added ${name.value.trim() || entry.model} at universe ${uni.value}, address ${addr.value}.`);
                q.value = '';
                rerender(root, ctx);
            }
            catch (e)
            {
                problem.textContent = /fetch|network|Failed/i.test(e.message)
                    ? `The definition could not be loaded (${e.message}). Offline? A definition not used before is not stored.` : e.message;
                go.disabled = false;
            }
        } },
            el('p', {}, el('strong', {}, `${entry.manufacturer} ${entry.model}`), el('span', { class: 'muted' }, ` ${entry.type}`)),
            field('Mode', mode), field('Name', name), field('Universe', uni), field('Address', addr, 'filled in with the next free one'),
            problem, el('div', { class: 'buttons' }, go,
                el('button', { type: 'button', class: 'secondary', onclick: () => clear(picked) }, 'Cancel')));
        picked.append(form);
        suggest();
        clear(results);
    };
    return box;
}
