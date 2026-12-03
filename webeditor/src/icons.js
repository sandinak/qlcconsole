/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/icons.js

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

/* The app's icons. The ones the app paints in code (ui/src/itemicons.cpp:
   a palette's swatch, a level's dial, an aim's bullseye, a group's kind with
   its badge, the Show Tree tab) are drawn here from the same shapes on the
   same 32x32 canvas, as SVG data URLs; the rest are the app's own PNGs from
   resources/icons/png, copied into icons/ by tools/build.mjs. */

const LIGHT = '#ffcc33';      // kLight: the beam, the level, the target
const AMBER = '#966900';      // kAmber: their edge
const BODY = '#7a7f87';       // kBody: a fixture's body

/* The ink (QPalette::Text) and the base (QPalette::Base) of the theme in use;
   app.js sets them from the light / dark scheme. */
const theme = { ink: '#d7e0ea', base: '#1e222a' };

export function setIconTheme(dark)
{
    theme.ink = dark ? '#d7e0ea' : '#1d2430';
    theme.base = dark ? '#1e222a' : '#ffffff';
    cache.clear();
}

const cache = new Map();

function svg(key, body)
{
    const k = `${key}|${theme.ink}`;
    let url = cache.get(k);
    if (url === undefined)
    {
        url = 'data:image/svg+xml,' + encodeURIComponent(
            `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32" width="32" height="32">${body}</svg>`);
        cache.set(k, url);
    }
    return url;
}

const inkA = (a) => `stroke="${theme.ink}" stroke-opacity="${(a / 255).toFixed(2)}"`;

/* The PNGs build.mjs copies (the app's resources/icons/png). */
export const PNG_ICONS = [
    'fixture', 'group', 'folder', 'dimmer', 'effect', 'fan', 'flower', 'hazer', 'laser',
    'ledbar_pixels', 'movinghead', 'other', 'scanner', 'smoke', 'strobe', 'gobo', 'beam',
    'script', 'position', 'pan', 'tilt', 'intensity', 'shutter', 'color', 'target',
    'edit_add', 'edit_remove', 'up', 'down', 'fileopen', 'filesave', 'input_output',
];

export function png(name)
{
    return `icons/${name}.png`;
}

/* A fixture's beam from a lens at (16, lensY). */
function beam(lensY, lensHalf, half)
{
    return `<defs><linearGradient id="b" x1="0" y1="${lensY}" x2="0" y2="0" gradientUnits="userSpaceOnUse">`
        + `<stop offset="0" stop-color="${LIGHT}"/><stop offset="1" stop-color="${LIGHT}" stop-opacity="0.59"/></linearGradient></defs>`
        + `<polygon fill="url(#b)" points="${16 - lensHalf},${lensY} ${16 - half},0 ${16 + half},0 ${16 + lensHalf},${lensY}"/>`;
}

/* drawKind(): the body below, the beam above. */
function kind(k)
{
    const edge = `${inkA(230)} stroke-width="2" stroke-linecap="round" stroke-linejoin="round"`;
    if (k === 'FixedWash')
        return beam(15, 8, 16) + `<polygon ${edge} fill="${BODY}" points="11,31 21,31 25,16 7,16"/>`;
    let out = k === 'MovingWash' ? beam(14, 6, 16) : k === 'MovingHead' ? beam(14, 4, 8) : beam(14, 3, 3);
    out += `<path d="M5 16 L5 27 L27 27 L27 16" fill="none" ${inkA(230)} stroke-width="3.5" stroke-linejoin="miter"/>`;
    out += `<ellipse cx="16" cy="19.5" rx="7.5" ry="6.5" fill="${BODY}" ${edge}/>`;
    out += `<rect x="10" y="28.5" width="12" height="2.5" fill="${BODY}" ${edge}/>`;
    if (k === 'MovingSpot')
        out += `<circle cx="16" cy="6" r="5.5" fill="${LIGHT}" stroke="${AMBER}" stroke-width="2"/><circle cx="16" cy="6" r="1.8" fill="${AMBER}"/>`;
    return out;
}

/* drawGroupBadge(): three heads, bottom right. */
function badge()
{
    return `<rect x="17" y="19" width="15" height="13" rx="3" fill="${theme.base}" ${inkA(230)} stroke-width="1.5"/>`
        + [21, 24.5, 28].map((x) => `<circle cx="${x}" cy="25.5" r="1.6" fill="${theme.ink}" fill-opacity="0.9"/>`).join('');
}

/** ItemIcons::kindIcon(kind, group). kind: FixedWash, MovingWash,
    MovingHead, MovingSpot; anything else is the app's group.png. */
export function kindIcon(k, group = false)
{
    if (!['FixedWash', 'MovingWash', 'MovingHead', 'MovingSpot'].includes(k))
        return png(group ? 'group' : 'fixture');
    if (!group)
        return svg(`kind:${k}`, kind(k));
    return svg(`kind:${k}:g`, `<g transform="scale(0.85)">${kind(k)}</g>${badge()}`);
}

/* The library's type for a fixture: its kind (the app also reads the
   channels; the page has only the type), else its type's own icon. */
const TYPE_PNG = {
    'Dimmer': 'dimmer', 'Effect': 'effect', 'Fan': 'fan', 'Flower': 'flower', 'Hazer': 'hazer',
    'Laser': 'laser', 'LED Bar (Pixels)': 'ledbar_pixels', 'LED Bar (Beams)': 'ledbar_pixels',
    'Scanner': 'scanner', 'Smoke': 'smoke', 'Strobe': 'strobe', 'Other': 'other',
};

export function kindOfType(type)
{
    if (type === 'Color Changer')
        return 'FixedWash';
    if (type === 'Moving Head')
        return 'MovingWash';
    return null;
}

/** A fixture's icon from its library type ('' when unknown). */
export function fixtureIcon(type)
{
    const k = kindOfType(type);
    if (k !== null)
        return kindIcon(k);
    return png(TYPE_PNG[type] || 'fixture');
}

/** A group's: all one kind, that kind with the badge; else group.png. */
export function groupIcon(types)
{
    if (types.length === 0)
        return png('group');
    const kinds = new Set(types.map(kindOfType));
    if (kinds.size !== 1)
        return png('group');
    return kindIcon([...kinds][0], true);
}

/** swatchIcon(): a rounded square in the colour. */
export function swatchIcon(rgb)
{
    return svg(`sw:${rgb}`, `<rect x="3.5" y="3.5" width="25" height="25" rx="4" fill="${rgb}" ${inkA(150)} stroke-width="1.5"/>`);
}

/** intensityIcon(): a dial lit from 12 o'clock to the level. */
export function intensityIcon(percent)
{
    const p = Math.max(0, Math.min(100, Math.round(percent)));
    let lit = '';
    if (p >= 100)
        lit = `<circle cx="16" cy="16" r="13" fill="${LIGHT}"/>`;
    else if (p > 0)
    {
        const a = (p * 3.6 - 90) * Math.PI / 180;
        const x = 16 + 13 * Math.cos(a), y = 16 + 13 * Math.sin(a);
        lit = `<path d="M16 16 L16 3 A13 13 0 ${p > 50 ? 1 : 0} 1 ${x.toFixed(2)} ${y.toFixed(2)} Z" fill="${LIGHT}"/>`;
    }
    return svg(`pie:${p}`, `<circle cx="16" cy="16" r="13" fill="${theme.ink}" fill-opacity="0.18"/>${lit}`
        + `<circle cx="16" cy="16" r="13" fill="none" ${inkA(210)} stroke-width="2"/>`
        + (p > 0 && p < 100 ? `<line x1="16" y1="16" x2="16" y2="4" stroke="${AMBER}" stroke-width="1.2"/>` : ''));
}

/** shutterIcon(): open (light through the blades) or closed. */
export function shutterIcon(open)
{
    const blades = [];
    for (let i = 0; i < 6; i++)
    {
        const a = i * 60 * Math.PI / 180, b = (i * 60 + (open ? 35 : 70)) * Math.PI / 180;
        const r0 = open ? 8 : 2.5;
        blades.push(`<line x1="${(16 + r0 * Math.cos(a)).toFixed(2)}" y1="${(16 + r0 * Math.sin(a)).toFixed(2)}" `
            + `x2="${(16 + 12.5 * Math.cos(b)).toFixed(2)}" y2="${(16 + 12.5 * Math.sin(b)).toFixed(2)}"/>`);
    }
    if (open)
        return svg('shutter:open', `<circle cx="16" cy="16" r="10" fill="${LIGHT}"/><g ${inkA(200)} stroke-width="1.6">${blades.join('')}</g>`
            + `<circle cx="16" cy="16" r="12.5" fill="none" ${inkA(210)} stroke-width="2.5"/>`);
    return svg('shutter:closed', `<circle cx="16" cy="16" r="13" fill="${theme.ink}" fill-opacity="0.47"/><g ${inkA(230)} stroke-width="1.4">${blades.join('')}</g>`
        + `<circle cx="16" cy="16" r="13" fill="none" ${inkA(210)} stroke-width="2"/>`);
}

/** pointTargetIcon(): a yellow bullseye with a crosshair. */
export function targetIcon()
{
    return svg('target', `<g stroke="${AMBER}" stroke-width="1.6"><circle cx="16" cy="16" r="11" fill="${LIGHT}"/>`
        + `<circle cx="16" cy="16" r="6.5" fill="none"/><circle cx="16" cy="16" r="2.2" fill="${AMBER}"/></g>`
        + `<g stroke="${AMBER}" stroke-width="2.2"><line x1="16" y1="0.5" x2="16" y2="8"/><line x1="16" y1="24" x2="16" y2="31.5"/>`
        + `<line x1="0.5" y1="16" x2="8" y2="16"/><line x1="24" y1="16" x2="31.5" y2="16"/></g>`);
}

/** showTreeIcon(): a show branching into its cues, the live one lit. */
export function showTreeIcon()
{
    return svg('tab:showtree', `<g stroke="${theme.ink}" stroke-width="1.8" stroke-linecap="round" fill="${theme.ink}" fill-opacity="0.24">`
        + `<line x1="8" y1="9.5" x2="8" y2="25"/><line x1="8" y1="17" x2="15" y2="17"/><line x1="8" y1="25" x2="15" y2="25"/>`
        + `<rect x="3" y="4" width="11" height="8" rx="2"/><rect x="15.5" y="21" width="14" height="8" rx="2"/></g>`
        + `<rect x="15.5" y="13" width="14" height="8" rx="2" fill="${LIGHT}" stroke="${AMBER}" stroke-width="1.6"/>`);
}

/** hitIcon(): a lightning bolt. */
export function hitIcon()
{
    return svg('hit', `<polygon points="19.5,2 7,18 14,18 11.5,30 25,12.5 17.5,12.5" fill="${LIGHT}" stroke="${AMBER}" stroke-width="1.6" stroke-linejoin="round"/>`);
}

/** ItemIcons::paletteIcon(): by type, from readPalettes()' palette. */
export function paletteIcon(p)
{
    switch (p.type)
    {
        case 'Color': return swatchIcon(p.colour ? p.colour.rgb : '#ffffff');
        case 'Dimmer': return intensityIcon(p.percent === null || p.percent === undefined ? 0 : p.percent);
        case 'Shutter': return shutterIcon(p.percent !== null && p.percent !== undefined && p.percent > 0);
        case 'Aim': return targetIcon();
        case 'Pan': return png('pan');
        case 'Tilt': return png('tilt');
        case 'PanTilt': return png('position');
        case 'Gobo': return png('gobo');
        case 'Zoom': case 'Beam': return png('beam');
        case 'Effect': return png('script');
        case 'Formation': return png('target');
        default: return png('intensity');
    }
}
