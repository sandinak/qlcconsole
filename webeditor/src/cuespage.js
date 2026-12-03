/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/cuespage.js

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

/* Phase 4, the Cues tab: productions, cue lists, cues, layers. Every control
   runs one of cues.js's edits as an undoable step through ctx.act. */

import { registerPage } from './pages.js';
import { h, select, textInput } from './ui.js';
import * as cues from './cues.js';
import { readPalettes } from './palettes.js';

const state = { production: null, list: null, open: new Set() };

function holdText(ms)
{
    return ms === cues.HOLD_GO ? 'GO' : cues.formatSeconds(ms);
}

function secs(ms)
{
    return `${cues.formatSeconds(ms)} s`;
}

function summary(cue)
{
    const n = cue.layers.length;
    const bits = [`in ${secs(cue.fadeIn)}`, `out ${secs(cue.fadeOut)}`, `hold ${cue.hold === cues.HOLD_GO ? 'GO' : secs(cue.hold)}`,
                  `${n} layer${n === 1 ? '' : 's'}`];
    return bits.join(' · ');
}

/** Time fields take seconds; hold also "go" (waits for the GO button). */
function timeField(label, ms, onset, { hold = false } = {})
{
    const input = textInput(holdText(ms), (v) => {
        const t = String(v).trim();
        if (hold && /^(go|wait|infinite|∞)?$/i.test(t))
            return onset(cues.HOLD_GO);
        const parsed = cues.secondsToMs(t);
        onset(parsed === null ? NaN : parsed);
    }, { inputmode: 'decimal', 'aria-label': label, size: 6 });
    return h('label', { class: 'field' }, h('span', { text: label }), input);
}

function chip(p, onremove)
{
    const sw = p.type === 'Color' && p.colour ? h('i', { class: 'sw', style: `background:${p.colour.rgb}` }) : null;
    return h('span', { class: 'chip' }, sw, h('span', { text: p.name || `Palette ${p.id}` }),
             onremove ? h('button', { type: 'button', class: 'x', text: '×', 'aria-label': `Remove ${p.name}`, onclick: onremove }) : null);
}

function layerView(layer, cue, ctx, palettes, groups)
{
    const show = ctx.show;
    const byId = new Map(palettes.map((p) => [p.id, p]));
    const act = (label, fn) => ctx.act(label, fn);
    const row = h('div', { class: 'layer' });
    if (!layer.editable || cue.reusable)
    {
        row.append(h('p', { class: 'muted', text: `${layer.name || 'Layer'}: ${cue.reusable ? 'a reusable cue' : 'plays fixtures, a set or a function'} — change it in the app.` }));
        return row;
    }
    const picked = new Set(layer.groups);
    const groupBox = h('details', { class: 'groups' },
        h('summary', { text: 'Groups: ' + (layer.groups.map((g) => (groups.find((x) => x.id === g) || { name: `#${g}` }).name).join(', ') || 'none') }),
        h('div', { class: 'checks' }, groups.map((g) => h('label', { class: 'check' },
            h('input', {
                type: 'checkbox', checked: picked.has(g.id),
                onchange: (ev) => {
                    const next = ev.target.checked ? [...layer.groups, g.id] : layer.groups.filter((x) => x !== g.id);
                    act('Layer groups', (s) => cues.setLayerGroups(s, layer.id, next));
                },
            }), h('span', { text: g.name })))));
    const looks = cues.LOOK_ORDER.map((key) => {
        const look = layer.looks.find((l) => l.key === key);
        const have = look ? look.palettes : [];
        const choices = palettes.filter((p) => cues.lookKeyFor(p.type) === key && !p.inline && !have.includes(p.id));
        return h('div', { class: 'look' },
            h('span', { class: 'key', text: key }),
            have.map((id) => chip(byId.get(id) || { id, name: `Palette ${id}`, type: '' },
                look && look.plain ? () => act('Remove look', (s) => cues.setLayerLook(s, layer.id, key, have.filter((x) => x !== id))) : null)),
            look && !look.plain ? h('span', { class: 'muted', text: 'the cue\'s own (app)' }) : null,
            choices.length === 0 || (look && !look.plain) ? null :
                select([['', have.length ? 'add…' : 'pick…'], ...choices.map((p) => [p.id, p.folder ? `${p.name} (${p.folder})` : p.name])], '',
                    (v) => v !== '' && act('Pick palette', (s) => cues.setLayerLook(s, layer.id, key, [...have, Number(v)])),
                    { 'aria-label': `${key} palette` }));
    });
    const other = layer.looks.filter((l) => !cues.LOOK_KEYS[l.key]);
    row.append(...[
        h('div', { class: 'layerhead' },
            textInput(layer.name, (v) => act('Layer name', (s) => cues.setLayerName(s, layer.id, v)), { placeholder: 'Layer name', 'aria-label': 'Layer name' }),
            h('label', { class: 'check', title: 'In this cue the layer lets its fixtures go (tracking and untracking stay the app\'s)' },
                h('input', { type: 'checkbox', checked: layer.release, onchange: (ev) => act('Release', (s) => cues.setLayerRelease(s, layer.id, ev.target.checked)) }),
                h('span', { text: 'Release' })),
            h('button', { type: 'button', class: 'quiet', text: 'Remove layer', onclick: () => act('Remove layer', (s) => cues.deleteLayer(s, layer.id)) })),
        groupBox, ...looks,
        other.length ? h('p', { class: 'muted', text: `Also: ${other.map((l) => l.key).join(', ')} (edited in the app)` }) : null].filter((x) => x !== null));
    return row;
}

function cueCard(cue, index, list, ctx, palettes, groups)
{
    const act = (label, fn) => ctx.act(label, fn);
    const open = state.open.has(cue.id);
    const timeSet = (field) => (ms) => {
        if (Number.isNaN(ms))
            return ctx.message('A time is 0 or more seconds, as 2 or 1.5 (hold also GO).', true), ctx.refresh();
        act('Cue time', (s) => cues.setCueField(s, cue.id, field, ms));
    };
    const head = h('div', { class: 'cuehead' },
        textInput(cue.number || String(index + 1), (v) => act('Cue number', (s) => cues.setCueNumber(s, cue.id, v)),
                  { class: 'num', 'aria-label': 'Cue number', inputmode: 'decimal', size: 8 }),
        textInput(cue.name, (v) => act('Cue name', (s) => cues.setCueField(s, cue.id, 'name', v)),
                  { class: 'name', placeholder: 'Name', 'aria-label': 'Cue name' }),
        h('button', { type: 'button', text: '▲', title: 'Move up', 'aria-label': 'Move up', disabled: index === 0,
                      onclick: () => act('Move cue', (s) => cues.nudgeCue(s, cue.id, -1)) }),
        h('button', { type: 'button', text: '▼', title: 'Move down', 'aria-label': 'Move down', disabled: index === list.cues.length - 1,
                      onclick: () => act('Move cue', (s) => cues.nudgeCue(s, cue.id, 1)) }),
        h('button', { type: 'button', class: 'quiet', text: open ? 'Close' : 'Open', 'aria-expanded': open ? 'true' : 'false',
                      onclick: () => { open ? state.open.delete(cue.id) : state.open.add(cue.id); ctx.refresh(); } }));
    const card = h('article', { class: 'cue' }, head, h('p', { class: 'muted sum', text: summary(cue) }));
    if (cue.layers.length > 0 && !open)
        card.append(h('p', { class: 'muted sum', text: cue.layers.map((l) => l.name || (l.groups.length ? `${l.groups.length} group${l.groups.length === 1 ? '' : 's'}` : 'layer')).join(' · ') }));
    if (!open)
        return card;
    const body = h('div', { class: 'cuebody' },
        h('div', { class: 'times' },
            timeField('Fade in (s)', cue.fadeIn, timeSet('fadeIn')),
            timeField('Fade out (s)', cue.fadeOut, timeSet('fadeOut')),
            timeField('Hold (s or GO)', cue.hold, timeSet('hold'), { hold: true })),
        h('label', { class: 'field wide' }, h('span', { text: 'Notes' }),
            (() => {
                const t = h('textarea', { rows: 2, 'aria-label': 'Cue notes' });
                t.value = cue.note;
                t.addEventListener('change', () => act('Cue note', (s) => cues.setCueField(s, cue.id, 'note', t.value)));
                return t;
            })()),
        h('h4', { text: 'Layers (group × palette)' }),
        cue.layers.map((l) => layerView(l, cue, ctx, palettes, groups)),
        cue.reusable ? null : addLayerBox(cue, ctx, groups),
        h('div', { class: 'row' },
            h('button', { type: 'button', text: '+ Cue below', onclick: () => act('Add cue', (s) => { state.open.add(cues.addCue(s, list.id, { afterCueId: cue.id })); }) }),
            h('button', { type: 'button', class: 'quiet', text: 'Renumber this level…', onclick: () => renumber(cue, ctx) }),
            h('button', { type: 'button', class: 'danger', text: 'Delete cue', onclick: () => {
                if (window.confirm(`Delete cue ${cue.number}${cue.name ? ' ' + cue.name : ''}?`))
                    act('Delete cue', (s) => cues.deleteCue(s, cue.id));
            } })));
    card.append(body);
    return card;
}

function addLayerBox(cue, ctx, groups)
{
    if (groups.length === 0)
        return h('p', { class: 'muted', text: 'This show has no groups to put on a layer yet.' });
    return h('div', { class: 'row' }, select([['', '+ Layer on a group…'], ...groups.map((g) => [g.id, g.name])], '',
        (v) => v !== '' && ctx.act('Add layer', (s) => cues.addLayer(s, cue.id, [Number(v)])), { 'aria-label': 'Add a layer on a group' }));
}

function renumber(cue, ctx)
{
    const start = window.prompt('Renumber this level: start at', '1');
    if (start === null)
        return;
    const step = window.prompt('in steps of', '1');
    if (step === null)
        return;
    ctx.act('Renumber', (s) => cues.renumberLevel(s, cue.id, Number(start), Number(step)));
}

function render(host, ctx)
{
    const show = ctx.show;
    const tree = cues.readTree(show);
    if (!tree.hasTree || tree.productions.length === 0)
    {
        host.append(h('p', { class: 'card', text: 'This show has no Show Tree (no cue lists). Make one in the app first.' }));
        return;
    }
    if (!tree.productions.some((p) => p.id === state.production))
        state.production = tree.productions[0].id;
    const prod = tree.productions.find((p) => p.id === state.production);
    const lists = prod.lists.filter((l) => l.kind === 'cues');
    if (!lists.some((l) => l.id === state.list))
        state.list = lists.length ? lists[0].id : null;
    const list = lists.find((l) => l.id === state.list) || null;
    const groups = show.fixtureGroups().map((g) => ({ id: Number(g.attr('ID')), name: g.childText('Name') || `Group ${g.attr('ID')}` }));
    const palettes = readPalettes(show).filter((p) => p.editable || cues.lookKeyFor(p.type) !== null);

    const bar = h('div', { class: 'bar' },
        tree.productions.length > 1 ? select(tree.productions.map((p) => [p.id, p.name || `Production ${p.id}`]), prod.id,
            (v) => { state.production = Number(v); ctx.refresh(); }, { 'aria-label': 'Production' }) : h('strong', { text: prod.name }),
        lists.length ? select(lists.map((l) => [l.id, l.name || `List ${l.id}`]), state.list, (v) => { state.list = Number(v); ctx.refresh(); }, { 'aria-label': 'Cue list' }) : null,
        h('button', { type: 'button', text: 'New list…', onclick: () => {
            const name = window.prompt('Name the new cue list (as 03-Finale):', '');
            if (name !== null)
                ctx.act('New cue list', (s) => { state.list = cues.addCueList(s, prod.id, name); });
        } }),
        list ? h('button', { type: 'button', class: 'quiet', text: 'Rename…', onclick: () => {
            const name = window.prompt('Cue list name:', list.name);
            if (name !== null)
                ctx.act('Rename list', (s) => cues.renameCueList(s, list.id, name));
        } }) : null,
        list ? select([['NonTracking', 'Non-tracking'], ['Tracking', 'Tracking']], list.mode,
            (v) => ctx.act('List mode', (s) => cues.setCueListMode(s, list.id, v)), { 'aria-label': 'Cue list mode' }) : null);
    host.append(bar);
    if (list === null)
    {
        host.append(h('p', { class: 'card', text: 'This production has no cue lists.' }));
        return;
    }
    host.append(h('p', { class: 'muted', text: `Numbering: ${prod.numbering === 'ShowPartIteration' ? 'show.part.iteration (S.P.II)' : prod.numbering}. `
        + 'Cues play in number order; the app decides what tracks.' }));
    host.append(h('div', { class: 'cues' }, list.cues.map((c, i) => cueCard(c, i, list, ctx, palettes, groups))));
    host.append(h('div', { class: 'row' },
        h('button', { type: 'button', text: '+ Cue', onclick: () => ctx.act('Add cue', (s) => { state.open.add(cues.addCue(s, list.id, {})); }) })));
}

registerPage({ id: 'cues', title: 'Cues', render });
