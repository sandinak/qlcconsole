/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/palettespage.js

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

/* Phase 5, the Palettes tab (board Q396): colour, dimmer, shutter, pan/tilt
   and aim palettes are editable; effect and gobo palettes are shown only.
   Lengths follow the Units setting (feet and inches by default). */

import { registerPage } from './pages.js';
import { h, select, textInput } from './ui.js';
import * as pal from './palettes.js';
import { formatLength, parseLength } from './units.js';

const state = { filter: 'all', newType: 'Color' };

function numberField(label, value, min, max, onset, props = {})
{
    const el = h('input', { type: 'number', value: String(value === null ? '' : value), min, max, step: 1, inputmode: 'numeric', 'aria-label': label, ...props });
    el.addEventListener('change', () => onset(el.value));
    return h('label', { class: 'field' }, h('span', { text: label }), el);
}

function lengthField(label, mm, onset)
{
    const el = textInput(formatLength(mm), (v) => {
        const parsed = parseLength(v);
        onset(parsed);
    }, { 'aria-label': label, size: 9, inputmode: 'text' });
    return h('label', { class: 'field' }, h('span', { text: label }), el);
}

function valueSummary(p)
{
    switch (p.type)
    {
        case 'Color': return p.colour ? p.colour.rgb + (p.colour.extras ? ` + W${p.colour.extras[0]} A${p.colour.extras[1]} UV${p.colour.extras[2]}` : '') : (p.raw || '');
        case 'Dimmer':
        case 'Shutter': return p.percent === null ? '' : `${p.percent} %`;
        case 'PanTilt': return p.pan === null ? '' : `pan ${p.pan}°, tilt ${p.tilt}°`;
        case 'Pan':
        case 'Tilt': return p.degrees === null ? '' : `${p.degrees}°`;
        case 'Aim': return p.target ? `${p.target.name || 'point'}: ${formatLength(p.target.x)}, ${formatLength(p.target.y)}` : 'no stage point';
        default: return p.raw || '';
    }
}

function editor(p, ctx)
{
    const act = (label, fn) => ctx.act(label, fn);
    const bad = (what) => { ctx.message(what, true); ctx.refresh(); };
    switch (p.type)
    {
        case 'Color':
        {
            const col = p.colour || { rgb: '#ffffff', extras: null };
            const picker = h('input', { type: 'color', value: col.rgb, 'aria-label': 'Colour' });
            picker.addEventListener('change', () => act('Palette colour', (s) => pal.setPaletteValue(s, p.id, { rgb: picker.value })));
            const manual = col.extras !== null;
            const ex = col.extras || [0, 0, 0];
            const setEx = (i) => (v) => {
                const next = ex.slice();
                next[i] = Number(v);
                act('Palette emitters', (s) => pal.setPaletteValue(s, p.id, { extras: next }));
            };
            return h('div', { class: 'edit' },
                h('label', { class: 'field' }, h('span', { text: 'Colour' }), picker),
                h('label', { class: 'check' },
                    h('input', { type: 'checkbox', checked: manual,
                        onchange: (ev) => act('Palette emitters', (s) => pal.setPaletteValue(s, p.id, { extras: ev.target.checked ? [0, 0, 0] : null })) }),
                    h('span', { text: 'Set White, Amber and UV by hand' })),
                manual ? h('div', { class: 'row' },
                    numberField('White', ex[0], 0, 255, setEx(0)),
                    numberField('Amber', ex[1], 0, 255, setEx(1)),
                    numberField('UV', ex[2], 0, 255, setEx(2))) : h('p', { class: 'muted', text: 'White is taken from the colour for RGBW fixtures.' }));
        }
        case 'Dimmer':
        case 'Shutter':
        {
            const range = h('input', { type: 'range', min: 0, max: 100, step: 1, value: String(p.percent === null ? 0 : p.percent), 'aria-label': 'Level in percent' });
            const out = h('output', { text: `${range.value} %` });
            range.addEventListener('input', () => { out.textContent = `${range.value} %`; });
            range.addEventListener('change', () => act('Palette level', (s) => pal.setPaletteValue(s, p.id, { percent: Number(range.value) })));
            return h('div', { class: 'edit' }, h('label', { class: 'field wide' }, h('span', { text: 'Level' }), range, out));
        }
        case 'PanTilt':
            return h('div', { class: 'edit row' },
                numberField('Pan (degrees)', p.pan, -1080, 1080, (v) => act('Palette pan', (s) => pal.setPaletteValue(s, p.id, { pan: v }))),
                numberField('Tilt (degrees)', p.tilt, -1080, 1080, (v) => act('Palette tilt', (s) => pal.setPaletteValue(s, p.id, { tilt: v }))));
        case 'Pan':
        case 'Tilt':
            return h('div', { class: 'edit' }, numberField(`${p.type} (degrees)`, p.degrees, -1080, 1080,
                (v) => act('Palette degrees', (s) => pal.setPaletteValue(s, p.id, { degrees: v }))));
        case 'Aim':
        {
            const targets = pal.readStageTargets(ctx.show);
            const t = p.target;
            const set = (axis) => (mm) => {
                if (mm === null)
                    return bad('A length reads as 12\' 6", 150", 3.8 m or 3800 mm; a bare number is in the Units setting.');
                act('Aim point', (s) => pal.setPaletteValue(s, p.id, { [axis]: mm }));
            };
            return h('div', { class: 'edit' },
                targets.length ? h('label', { class: 'field wide' }, h('span', { text: 'Stage point' }),
                    select(targets.map((x) => [x.id, `${x.name || 'Point ' + x.id}  (${formatLength(x.x)}, ${formatLength(x.y)})`]), p.targetId === null ? '' : p.targetId,
                        (v) => act('Aim point', (s) => pal.setPaletteValue(s, p.id, { targetId: Number(v) })))) : null,
                t ? h('div', { class: 'row' },
                    lengthField('Across', t.x, set('x')), lengthField('Depth', t.y, set('y')), lengthField('Height', t.z, set('z'))) : null,
                h('p', { class: 'muted', text: 'Changing the point of one that other palettes use gives this palette a point of its own.' }));
        }
        default:
            return h('p', { class: 'muted', text: p.why });
    }
}

function paletteCard(p, ctx)
{
    const act = (label, fn) => ctx.act(label, fn);
    const locked = !p.editable || p.inline;
    const sw = p.type === 'Color' && p.colour ? h('i', { class: 'sw big', style: `background:${p.colour.rgb}` }) : null;
    const head = h('div', { class: 'palhead' }, sw,
        locked ? h('strong', { text: p.name }) : textInput(p.name, (v) => act('Rename palette', (s) => pal.renamePalette(s, p.id, v)), { 'aria-label': 'Palette name' }),
        h('span', { class: 'muted', text: `${pal.TYPE_LABEL[p.type] || p.type} · ${valueSummary(p)}` }));
    const card = h('article', { class: 'pal' + (locked ? ' locked' : '') }, head);
    if (locked)
    {
        card.append(h('p', { class: 'muted', text: p.why }));
        return card;
    }
    card.append(editor(p, ctx),
        h('label', { class: 'field wide' }, h('span', { text: 'Folder' }),
            textInput(p.folder, (v) => act('Palette folder', (s) => pal.setPaletteFolder(s, p.id, v)),
                      { list: 'palfolders', placeholder: '(none)', 'aria-label': 'Folder' })));
    return card;
}

function render(host, ctx)
{
    const show = ctx.show;
    const all = pal.readPalettes(show);
    const folders = pal.folders(show);
    host.append(h('datalist', { id: 'palfolders' }, folders.map((f) => h('option', { value: f }))));
    const typesPresent = [...new Set(all.map((p) => p.type))];
    const nameBox = h('input', { type: 'text', placeholder: 'Name', 'aria-label': 'New palette name', autocomplete: 'off' });
    host.append(h('div', { class: 'bar' },
        select([['all', 'All palettes'], ...typesPresent.map((t) => [t, pal.TYPE_LABEL[t] || t])], state.filter,
            (v) => { state.filter = v; ctx.refresh(); }, { 'aria-label': 'Show palettes of type' }),
        select(pal.EDITABLE_TYPES.map((t) => [t, pal.TYPE_LABEL[t]]), state.newType, (v) => { state.newType = v; }, { 'aria-label': 'New palette type' }),
        nameBox,
        h('button', { type: 'button', text: 'New palette', onclick: () => {
            const spec = { type: state.newType, name: nameBox.value };
            ctx.act('New palette', (s) => { pal.createPalette(s, spec); });
        } })));
    host.append(h('p', { class: 'muted', text: 'Colour, dimmer, shutter, pan/tilt and aim palettes are edited here; effect and gobo palettes are shown only. '
        + 'Levels are percent (stored 0-255); an aim point follows the Units setting below.' }));
    const shown = all.filter((p) => state.filter === 'all' || p.type === state.filter);
    const byFolder = new Map();
    for (const p of shown)
    {
        const key = p.inline ? `(${pal.INLINE_FOLDER}: cues' own)` : p.folder;
        if (!byFolder.has(key))
            byFolder.set(key, []);
        byFolder.get(key).push(p);
    }
    for (const key of [...byFolder.keys()].sort((a, b) => (a === '' ? -1 : b === '' ? 1 : a.localeCompare(b))))
        host.append(h('section', { class: 'folder' }, h('h3', { text: key === '' ? 'No folder' : key }),
            byFolder.get(key).map((p) => paletteCard(p, ctx))));
    if (shown.length === 0)
        host.append(h('p', { class: 'card', text: 'No palettes yet.' }));
}

registerPage({ id: 'palettes', title: 'Palettes', render });
