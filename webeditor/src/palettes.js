/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/palettes.js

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
  Phase 5: palettes (board Q396). A palette is an abstract value, never a
  channel; the formats are the app's (engine/src/qlcpalette.cpp):

    Color     Value="#rrggbb" (white extracted from RGB for RGBW heads) or
              "#rrggbbWWAAUV" (the extra emitters: White, Amber, UV bytes,
              as QLCPalette::colorToString writes it: the app's picker
              always writes the 13-character form)
    Dimmer    Value="0..255"            Shutter  Value="0..255"
    PanTilt   Value="pan,tilt" degrees  Pan / Tilt  Value="degrees"
    Aim       StageTarget="id" -- a <StageTarget X Y Z> of Engine > Monitor,
              written in metres with three decimals (a millimetre exactly)
    Path      "Palettes/<folder>" with Folders="1"

  The page shows a level as 0-100 % and stores 0-255; an aim's point is
  millimetres in the page and in the Units setting for a person (units.js).
  Effect, gobo, zoom, beam, strobe and formation palettes are view-only.
*/

export const EDITABLE_TYPES = ['Color', 'Dimmer', 'Shutter', 'PanTilt', 'Pan', 'Tilt', 'Aim'];
export const TYPE_LABEL = {
    Color: 'Colour', Dimmer: 'Dimmer', Shutter: 'Shutter', PanTilt: 'Pan / tilt', Pan: 'Pan', Tilt: 'Tilt',
    Aim: 'Aim at a stage point', Effect: 'Effect', Gobo: 'Gobo', Zoom: 'Zoom', Beam: 'Beam', Strobe: 'Strobe',
    Formation: 'Formation',
};
export const INLINE_FOLDER = 'Show Tree';

/* Values */

export function percentToByte(p)
{
    return Math.round(Number(p) * 255 / 100);
}

export function byteToPercent(b)
{
    return Math.round(Number(b) * 100 / 255);
}

const HEX = /^#[0-9a-fA-F]{6}$/;
const hex2 = (n) => n.toString(16).padStart(2, '0');

/** "#rrggbb" or "#rrggbbwwaauv" -> { rgb, extras: null | [w, a, u] } (null: auto white). */
export function parseColour(value)
{
    const v = String(value || '');
    if ((v.length !== 7 && v.length !== 13) || !HEX.test(v.slice(0, 7)))
        return null;
    if (v.length === 7)
        return { rgb: v.toLowerCase(), extras: null };
    const e = v.slice(7);
    if (!/^[0-9a-fA-F]{6}$/.test(e))
        return null;
    return { rgb: v.slice(0, 7).toLowerCase(), extras: [0, 2, 4].map((i) => parseInt(e.slice(i, i + 2), 16)) };
}

/** What colorToString writes: rgb, then White, Amber, UV (extras null keeps
    the 7-character "auto white" form). */
export function formatColour(rgb, extras = null)
{
    if (!HEX.test(String(rgb)))
        throw new Error('A colour is #rrggbb.');
    const base = rgb.toLowerCase();
    if (extras === null || extras === undefined)
        return base;
    if (!Array.isArray(extras) || extras.length !== 3
        || extras.some((n) => !Number.isInteger(n) || n < 0 || n > 255))
        throw new Error('White, Amber and UV are 0 to 255.');
    return base + extras.map(hex2).join('');
}

function intIn(v, lo, hi, what)
{
    const n = typeof v === 'string' ? (/^-?\d+$/.test(v.trim()) ? Number(v) : NaN) : v;
    if (!Number.isInteger(n) || n < lo || n > hi)
        throw new Error(`${what} is a whole number from ${lo} to ${hi}.`);
    return n;
}

/* Reading */

function stageTargetEls(show)
{
    const m = show.engine === null ? null : show.engine.child('Monitor');
    return m === null ? [] : m.childrenNamed('StageTarget');
}

export function readStageTargets(show)
{
    return stageTargetEls(show).map((el) => ({
        el, id: Number(el.attr('ID')), name: el.attr('Name') || '',
        x: Math.round(Number(el.attr('X') || 0) * 1000),
        y: Math.round(Number(el.attr('Y') || 0) * 1000),
        z: Math.round(Number(el.attr('Z') || 0) * 1000),
        kind: el.attr('Kind') || '',
    }));
}

/** Every palette the show defines, decoded. `editable`: the page edits its
    value; `why`: what stops it. */
export function readPalettes(show)
{
    const inline = show.inlinePaletteIds();
    const targets = readStageTargets(show);
    return show.palettes().map((el) => {
        const type = el.attr('Type') || '';
        const id = Number(el.attr('ID'));
        const path = el.attr('Path') || '';
        const p = {
            el, id, type, name: el.attr('Name') || '', path,
            folder: path.replace(/^Palettes\/?/, '').replace(/\/+$/, ''),
            raw: el.attr('Value'), editable: EDITABLE_TYPES.includes(type), why: '', inline: inline.has(id),
        };
        if (!p.editable)
            p.why = `${TYPE_LABEL[type] || type} palettes are view-only here.`;
        else if (p.inline)
            p.why = 'A cue keeps this one itself; the app writes it.';
        if (type === 'Color')
            p.colour = parseColour(p.raw);
        else if (type === 'Dimmer' || type === 'Shutter')
            p.percent = p.raw === null || isNaN(Number(p.raw)) ? null : byteToPercent(Number(p.raw));
        else if (type === 'PanTilt')
        {
            const m = /^\s*(-?\d+)\s*,\s*(-?\d+)\s*$/.exec(p.raw || '');
            p.pan = m ? Number(m[1]) : null;
            p.tilt = m ? Number(m[2]) : null;
        }
        else if (type === 'Pan' || type === 'Tilt')
            p.degrees = /^\s*-?\d+\s*$/.test(p.raw || '') ? Number(p.raw) : null;
        else if (type === 'Aim')
        {
            p.targetId = el.hasAttr('StageTarget') ? Number(el.attr('StageTarget')) : null;
            p.target = targets.find((t) => t.id === p.targetId) || null;
        }
        return p;
    });
}

function mustPalette(show, id)
{
    const p = readPalettes(show).find((x) => x.id === id);
    if (p === undefined)
        throw new Error('That palette is not in the show.');
    return p;
}

function mustEdit(show, id)
{
    const p = mustPalette(show, id);
    if (!p.editable || p.inline)
        throw new Error(p.why);
    return p;
}

/* Folders */

/** "Reds/Warm" -> "Palettes/Reds/Warm" ('' for no folder). */
export function folderPath(folder)
{
    const segs = String(folder || '').replace(/^Palettes\/?/, '').split('/').map((s) => s.trim()).filter((s) => s !== '');
    if (segs.length === 0)
        return '';
    if (segs[0] === INLINE_FOLDER)
        throw new Error(`“${INLINE_FOLDER}” is the folder the app keeps a cue's own palettes in.`);
    if (segs.some((s) => /[\r\n]/.test(s)))
        throw new Error('A folder name is one line.');
    return 'Palettes/' + segs.join('/');
}

function folderAttrs(folder)
{
    const path = folderPath(folder);
    return path === '' ? [] : [['Path', path], ['Folders', '1']];
}

/** The folders in use, for a picker. */
export function folders(show)
{
    return [...new Set(readPalettes(show).map((p) => p.folder).filter((f) => f !== '' && f !== INLINE_FOLDER))].sort();
}

/* Stage targets (Aim) */

function targetSpec(id, name, x, y, z)
{
    return {
        name: 'StageTarget',
        attrs: [['ID', String(id)], ['Name', name], ['X', (x / 1000).toFixed(3)], ['Y', (y / 1000).toFixed(3)],
                ['Z', (z / 1000).toFixed(3)]],
    };
}

function pointMm(v, what)
{
    if (!Number.isFinite(v))
        throw new Error(`${what} is not a length.`);
    if (Math.abs(v) > 1e6)
        throw new Error(`${what} is out of the stage.`);
    return Math.round(v);
}

function newTargetId(show)
{
    const taken = new Set(readStageTargets(show).map((t) => t.id));
    let id = 0;
    while (taken.has(id))
        id++;
    return id;
}

function addTarget(show, name, x, y, z)
{
    const monitor = show.engine === null ? null : show.engine.child('Monitor');
    if (monitor === null)
        throw new Error('This show has no stage plan to put a point on: add one in the app first.');
    const id = newTargetId(show);
    const spec = targetSpec(id, name, pointMm(x, 'Across'), pointMm(y, 'Depth'), pointMm(z, 'Height'));
    const same = monitor.childrenNamed('StageTarget');
    if (same.length > 0)
        show.doc.insert(monitor, spec, { after: same[same.length - 1] });
    else
    {
        const next = monitor.children.find((c) => c.name === 'HeadLayout' || c.name === 'FixtureRig');
        show.doc.insert(monitor, spec, next ? { before: next } : {});
    }
    // A point the layers aim at: the app bakes the tree when it opens.
    show.markTreeEdited();
    return id;
}

/** How many things point at stage target `id`: palettes (StageTarget=) and
    follow-spot bindings (EffectTargetBinding target=). */
function targetRefs(show, id)
{
    let n = 0;
    for (const p of show.palettes())
    {
        if (p.attr('StageTarget') === String(id))
            n++;
        for (const b of p.childrenNamed('EffectTargetBinding'))
            if (b.attr('target') === String(id))
                n++;
    }
    return n;
}

/* Creating and editing */

/**
 * A new palette. spec: { type, name, folder?, rgb?, extras?, percent?, pan?,
 * tilt?, degrees?, x?, y?, z? (mm), targetId? }. Returns the new id.
 */
export function createPalette(show, spec)
{
    const type = spec.type;
    if (!EDITABLE_TYPES.includes(type))
        throw new Error(`The page makes ${EDITABLE_TYPES.map((t) => TYPE_LABEL[t]).join(', ')} palettes.`);
    const name = String(spec.name === undefined ? '' : spec.name).replace(/[\r\n]+/g, ' ').trim();
    if (name === '')
        throw new Error('A palette needs a name.');
    const path = folderAttrs(spec.folder);
    let attrs;
    switch (type)
    {
        case 'Color':
            attrs = [['Value', formatColour(spec.rgb || '#ffffff', spec.extras === undefined ? [0, 0, 0] : spec.extras)]];
            break;
        case 'Dimmer':
        case 'Shutter':
            attrs = [['Value', String(percentToByte(intIn(spec.percent === undefined ? 100 : spec.percent, 0, 100, 'A level')))]];
            break;
        case 'PanTilt':
            attrs = [['Value', `${intIn(spec.pan === undefined ? 270 : spec.pan, -1080, 1080, 'Pan')},${intIn(spec.tilt === undefined ? 135 : spec.tilt, -1080, 1080, 'Tilt')}`]];
            break;
        case 'Pan':
        case 'Tilt':
            attrs = [['Value', String(intIn(spec.degrees === undefined ? 0 : spec.degrees, -1080, 1080, 'Degrees'))]];
            break;
        default:
            attrs = [];
    }
    let targetId = null;
    if (type === 'Aim')
    {
        if (spec.targetId !== undefined && spec.targetId !== null)
        {
            if (!readStageTargets(show).some((t) => t.id === spec.targetId))
                throw new Error('That stage point is not in the show.');
            targetId = spec.targetId;
        }
        else
            targetId = addTarget(show, name, spec.x === undefined ? 0 : spec.x, spec.y === undefined ? 0 : spec.y,
                                 spec.z === undefined ? 0 : spec.z);
    }
    const id = show.newPaletteId();
    const out = [['ID', String(id)], ['Type', type], ['Name', name], ...path, ...attrs];
    if (targetId !== null)
        out.push(['StageTarget', String(targetId)]);
    show.insertInEngine({ name: 'Palette', attrs: out },
                        ['ChannelsGroup', 'FixtureGroup', 'StagedFixtures', 'Fixture', 'InputOutputMap']);
    return id;
}

export function renamePalette(show, id, name)
{
    const p = mustEdit(show, id);
    const n = String(name).replace(/[\r\n]+/g, ' ').trim();
    if (n === '')
        throw new Error('A palette needs a name.');
    p.el.setAttr('Name', n);
}

export function setPaletteFolder(show, id, folder)
{
    const p = mustEdit(show, id);
    const attrs = folderAttrs(folder);
    if (attrs.length === 0)
    {
        p.el.removeAttr('Path');
        p.el.removeAttr('Folders');
    }
    else
    {
        p.el.setAttr('Path', attrs[0][1]);
        p.el.setAttr('Folders', '1');
    }
}

/** Change a palette's value: the same fields createPalette takes. Aim:
    x, y, z (mm) move its stage point (a point other palettes aim at stays
    where it was: this palette gets a point of its own), or targetId picks one. */
export function setPaletteValue(show, id, spec)
{
    const p = mustEdit(show, id);
    switch (p.type)
    {
        case 'Color':
        {
            if (p.el.hasAttr('ColourMacro'))
                throw new Error('This colour picks a wheel slot by name: change it in the app.');
            const rgb = spec.rgb !== undefined ? spec.rgb : p.colour ? p.colour.rgb : '#ffffff';
            const extras = spec.extras !== undefined ? spec.extras : p.colour ? p.colour.extras : null;
            p.el.setAttr('Value', formatColour(rgb, extras));
            break;
        }
        case 'Dimmer':
        case 'Shutter':
            p.el.setAttr('Value', String(percentToByte(intIn(spec.percent, 0, 100, 'A level'))));
            break;
        case 'PanTilt':
            p.el.setAttr('Value', `${intIn(spec.pan === undefined ? p.pan : spec.pan, -1080, 1080, 'Pan')},`
                                  + `${intIn(spec.tilt === undefined ? p.tilt : spec.tilt, -1080, 1080, 'Tilt')}`);
            break;
        case 'Pan':
        case 'Tilt':
            p.el.setAttr('Value', String(intIn(spec.degrees, -1080, 1080, 'Degrees')));
            break;
        case 'Aim':
        {
            if (spec.targetId !== undefined && spec.targetId !== null)
            {
                if (!readStageTargets(show).some((t) => t.id === spec.targetId))
                    throw new Error('That stage point is not in the show.');
                p.el.setAttr('StageTarget', String(spec.targetId));
                break;
            }
            const t = p.target;
            const x = spec.x === undefined ? (t ? t.x : 0) : spec.x;
            const y = spec.y === undefined ? (t ? t.y : 0) : spec.y;
            const z = spec.z === undefined ? (t ? t.z : 0) : spec.z;
            // A point only this palette aims at moves where it is; one
            // anything else uses (another palette, a follow spot binding)
            // stays, and this palette gets a point of its own.
            if (t !== null && targetRefs(show, t.id) === 1)
            {
                t.el.setAttr('X', (pointMm(x, 'Across') / 1000).toFixed(3));
                t.el.setAttr('Y', (pointMm(y, 'Depth') / 1000).toFixed(3));
                t.el.setAttr('Z', (pointMm(z, 'Height') / 1000).toFixed(3));
                show.markTreeEdited();
            }
            else
                p.el.setAttr('StageTarget', String(addTarget(show, p.name, x, y, z)));
            break;
        }
        default:
            throw new Error('Nothing to change.');
    }
}
