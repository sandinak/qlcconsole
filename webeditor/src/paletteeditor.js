/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/paletteeditor.js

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

/* A palette in the Workbench pane (board Q396): colour from the app's stage
   colours (PaletteNaming::stageColours()) or the picker, dimmer and shutter
   in percent, pan/tilt in degrees, aim at a stage point in the Units
   setting. Effect, gobo, zoom, beam, strobe and formation palettes are
   shown only. Every change is one undoable step through ctx.act. */

import { h, select, textInput, icon, formRow } from './ui.js';
import * as pal from './palettes.js';
import { paletteIcon } from './icons.js';
import { formatLength, parseLength } from './units.js';
import { readTree } from './cues.js';

/* PaletteNaming::stageColours(), eight to a row as the app's picker. */
export const STAGE_COLOURS = [
    ['Red', '#ff0000'], ['Orange', '#ff7800'], ['Amber', '#ffb000'], ['Yellow', '#ffff00'],
    ['Lime', '#96ff00'], ['Green', '#00ff00'], ['Cyan', '#00ffff'], ['Blue', '#0000ff'],
    ['Magenta', '#ff00ff'], ['Pink', '#ff0080'], ['Surprise Pink', '#ff78aa'], ['Lavender', '#be96ff'],
    ['Warm White', '#ffd296'], ['Congo Blue', '#28008c'], ['Sky Blue', '#00a0ff'], ['Teal', '#00ff96'],
    ['White', '#ffffff'], ['Violet', '#aa00ff'], ['Tungsten 3200K', '#ffbe6e'], ['Candle', '#ff9329'],
    ['Daylight 5600K', '#fff0e1'], ['Cool White', '#d2e1ff'], ['Moonlight', '#96afff'], ['Sodium Vapour', '#ffa03c'],
    ['Cool Fluorescent', '#c8ffdc'], ['Warm Fluorescent', '#ffe1a0'], ['Mercury Vapour', '#96dce6'], ['Blacklight', '#5a00c8'],
    ['Pale Skin', '#ffe0c8'], ['Flesh', '#ffcdaa'], ['Warm Skin', '#f0af82'], ['Deep Skin', '#af6e4b'],
    ['Bastard Amber', '#ffc86e'], ['Straw', '#ffe678'], ['Gold', '#ffc832'], ['Salmon', '#ff7864'],
    ['Peach', '#ffaa82'], ['Deep Red', '#a00000'], ['Deep Blue', '#0000a0'], ['Primary Green', '#00963c'],
    ['Steel Blue', '#6496e6'], ['Ice Blue', '#b4e6ff'], ['Light Rose', '#ffb4c8'], ['Light Lavender', '#d7beff'],
    ['Turquoise', '#00dcc8'], ['Dark Green', '#006e00'], ['Grey', '#808080'], ['Black', '#000000'],
];

/** "~ Flesh" for a colour near a stage colour, as the app's picker says. */
export function nearestStageColour(rgb)
{
    const c = (hex) => [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16));
    const [r, g, b] = c(rgb);
    let best = null, bd = Infinity;
    for (const [name, hex] of STAGE_COLOURS)
    {
        const [R, G, B] = c(hex);
        const d = (r - R) ** 2 + (g - G) ** 2 + (b - B) ** 2;
        if (d < bd)
        {
            bd = d;
            best = name;
        }
    }
    return bd === 0 ? best : `~ ${best}`;
}

function numberField(label, value, min, max, onset)
{
    const el = h('input', { type: 'number', value: String(value === null ? '' : value), min, max, step: 1, inputmode: 'numeric', 'aria-label': label });
    el.addEventListener('change', () => onset(el.value));
    return formRow(label, el);
}

function lengthField(label, mm, onset)
{
    return formRow(label, textInput(formatLength(mm), (v) => onset(parseLength(v)), { 'aria-label': label, size: 9 }));
}

export function valueSummary(p)
{
    switch (p.type)
    {
        case 'Color': return p.colour ? `${nearestStageColour(p.colour.rgb)}  ${p.colour.rgb}` + (p.colour.extras ? ` + W${p.colour.extras[0]} A${p.colour.extras[1]} UV${p.colour.extras[2]}` : '') : (p.raw || '');
        case 'Dimmer':
        case 'Shutter': return p.percent === null ? '' : `${p.percent} %`;
        case 'PanTilt': return p.pan === null ? '' : `pan ${p.pan}°, tilt ${p.tilt}°`;
        case 'Pan':
        case 'Tilt': return p.degrees === null ? '' : `${p.degrees}°`;
        case 'Aim': return p.target ? `${p.target.name || 'point'}: ${formatLength(p.target.x)}, ${formatLength(p.target.y)}` : 'no stage point';
        default: return p.raw || '';
    }
}

function valueEditor(p, ctx)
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
            const hex = textInput(col.rgb, (v) => {
                const t = String(v).trim().toLowerCase().replace(/^([0-9a-f]{6})$/, '#$1');
                if (!/^#[0-9a-f]{6}$/.test(t))
                    return bad('A colour is #rrggbb, as #ff8800.');
                act('Palette colour', (s) => pal.setPaletteValue(s, p.id, { rgb: t }));
            }, { 'aria-label': 'Colour as #rrggbb', size: 8, class: 'mono' });
            const manual = col.extras !== null;
            const ex = col.extras || [0, 0, 0];
            const setEx = (i) => (v) => {
                const next = ex.slice();
                next[i] = Number(v);
                act('Palette emitters', (s) => pal.setPaletteValue(s, p.id, { extras: next }));
            };
            const grid = h('div', { class: 'stagecolours', role: 'group', 'aria-label': 'Stage colours' },
                STAGE_COLOURS.map(([name, rgb]) => h('button', {
                    type: 'button', class: 'swatchbtn' + (rgb === col.rgb ? ' on' : ''), title: `${name}  ${rgb}`,
                    'aria-label': name, 'aria-pressed': rgb === col.rgb ? 'true' : 'false', style: `--sw:${rgb}`,
                    onclick: () => act('Palette colour', (s) => pal.setPaletteValue(s, p.id, { rgb })),
                })));
            return h('div', { class: 'peditor' },
                h('div', { class: 'colourhead' },
                    h('span', { class: 'bigswatch', style: `background:${col.rgb}`, 'aria-hidden': 'true' }),
                    h('span', { class: 'colourname', text: nearestStageColour(col.rgb) }),
                    picker, hex),
                grid,
                h('label', { class: 'check' },
                    h('input', { type: 'checkbox', checked: manual,
                        onchange: (ev) => act('Palette emitters', (s) => pal.setPaletteValue(s, p.id, { extras: ev.target.checked ? [0, 0, 0] : null })) }),
                    h('span', { text: 'Set White, Amber and UV by hand' })),
                manual ? h('div', { class: 'form' },
                    numberField('White', ex[0], 0, 255, setEx(0)),
                    numberField('Amber', ex[1], 0, 255, setEx(1)),
                    numberField('UV', ex[2], 0, 255, setEx(2))) : h('p', { class: 'muted', text: 'White is taken from the colour for RGBW fixtures.' }));
        }
        case 'Dimmer':
        case 'Shutter':
        {
            const range = h('input', { type: 'range', min: 0, max: 100, step: 1, value: String(p.percent === null ? 0 : p.percent), 'aria-label': 'Level in percent' });
            const out = h('output', { class: 'level', text: `${range.value} %` });
            range.addEventListener('input', () => { out.textContent = `${range.value} %`; });
            range.addEventListener('change', () => act('Palette level', (s) => pal.setPaletteValue(s, p.id, { percent: Number(range.value) })));
            const quick = h('div', { class: 'quick' }, [0, 25, 50, 75, 100].map((v) => h('button', {
                type: 'button', text: `${v} %`, 'aria-pressed': p.percent === v ? 'true' : 'false',
                onclick: () => act('Palette level', (s) => pal.setPaletteValue(s, p.id, { percent: v })) })));
            return h('div', { class: 'peditor form' }, formRow(p.type === 'Shutter' ? 'Open' : 'Level', h('span', { class: 'levelrow' }, range, out)), formRow('', quick));
        }
        case 'PanTilt':
            return h('div', { class: 'peditor form' },
                numberField('Pan (degrees)', p.pan, -1080, 1080, (v) => act('Palette pan', (s) => pal.setPaletteValue(s, p.id, { pan: v }))),
                numberField('Tilt (degrees)', p.tilt, -1080, 1080, (v) => act('Palette tilt', (s) => pal.setPaletteValue(s, p.id, { tilt: v }))));
        case 'Pan':
        case 'Tilt':
            return h('div', { class: 'peditor form' }, numberField(`${p.type} (degrees)`, p.degrees, -1080, 1080,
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
            return h('div', { class: 'peditor form' },
                targets.length ? formRow('Stage point',
                    select(targets.map((x) => [x.id, `${x.name || 'Point ' + x.id}  (${formatLength(x.x)}, ${formatLength(x.y)})`]), p.targetId === null ? '' : p.targetId,
                        (v) => act('Aim point', (s) => pal.setPaletteValue(s, p.id, { targetId: Number(v) })), { 'aria-label': 'Stage point' })) : null,
                t ? lengthField('Across', t.x, set('x')) : null,
                t ? lengthField('Depth', t.y, set('y')) : null,
                t ? lengthField('Height', t.z, set('z')) : null,
                h('p', { class: 'muted', text: 'Changing the point of one that other palettes use gives this palette a point of its own.' }));
        }
        default:
            return h('p', { class: 'muted', text: p.why });
    }
}

/** The cues whose layers play palette `id`: ["1.0 Pose", ...]. */
export function usedBy(show, id)
{
    const out = [];
    for (const p of readTree(show).productions)
        for (const l of p.lists)
            l.cues.forEach((c, i) => {
                if (c.layers.some((y) => y.looks.some((lk) => lk.palettes.includes(id))))
                    out.push(`${c.number || i + 1} ${c.name}`.trim());
            });
    return out;
}

/** The editor for palette `id` (Workbench pane). */
export function paletteEditor(id, ctx)
{
    const p = pal.readPalettes(ctx.show).find((x) => x.id === id);
    if (p === undefined)
        return h('p', { class: 'muted', text: 'That palette is no longer in the show.' });
    const act = (label, fn) => ctx.act(label, fn);
    const locked = !p.editable || p.inline;
    const box = h('div', { class: 'pal' + (locked ? ' locked' : ''), 'data-palette': p.id });
    box.append(h('div', { class: 'wbhead' },
        icon(paletteIcon(p), { width: 32, height: 32, class: 'ic big' }),
        h('div', { class: 'wbtitle' },
            locked ? h('h2', { text: p.name || `Palette ${p.id}` })
                : textInput(p.name, (v) => act('Rename palette', (s) => pal.renamePalette(s, p.id, v)), { 'aria-label': 'Palette name', class: 'titleedit' }),
            h('div', { class: 'muted', text: `${pal.TYPE_LABEL[p.type] || p.type} palette · ${valueSummary(p)}` })),
        h('span', { class: 'kindtag', text: 'PALETTE' })));
    const uses = usedBy(ctx.show, p.id);
    box.append(h('p', { class: 'note', text: 'A shared palette: changing it changes every cue and scene that uses it' }),
               h('p', { class: 'usedby', text: `Used by: ${uses.length === 0 ? 'nothing yet' : uses.slice(0, 12).join(', ') + (uses.length > 12 ? ` and ${uses.length - 12} more` : '')}` }));
    if (locked)
    {
        box.append(h('p', { class: 'muted', text: p.why }));
        return box;
    }
    box.append(valueEditor(p, ctx),
        h('div', { class: 'form' }, formRow('Folder',
            textInput(p.folder, (v) => act('Palette folder', (s) => pal.setPaletteFolder(s, p.id, v)),
                      { list: 'palfolders', placeholder: '(none)', 'aria-label': 'Folder' }))),
        h('datalist', { id: 'palfolders' }, pal.folders(ctx.show).map((f) => h('option', { value: f }))));
    return box;
}

/** "+ Palette ▾": a select of the types the page makes; returns the new id. */
export function newPaletteSelect(ctx, made)
{
    return select([['', '+ Palette'], ...pal.EDITABLE_TYPES.map((t) => [t, pal.TYPE_LABEL[t]])], '', (type) => {
        if (type === '')
            return;
        const names = new Set(pal.readPalettes(ctx.show).map((p) => p.name));
        const base = `New ${pal.TYPE_LABEL[type].toLowerCase()}`;
        let name = base;
        for (let i = 2; names.has(name); i++)
            name = `${base} ${i}`;
        const id = ctx.act('New palette', (s) => pal.createPalette(s, { type, name }));
        if (id !== undefined)
            made(id);
    }, { 'aria-label': 'New palette type', class: 'menubtn' });
}
