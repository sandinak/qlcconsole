/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/units.js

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

/* Lengths follow the Units setting, feet and inches by default, as the app's
   Settings > Units (engine/src/measurementunits.*). Storage is millimetres.
   Phase 1 shows no length; this is the one place later phases format them. */

export const UNITS = ['ft-in', 'ft', 'in', 'm', 'cm', 'mm'];
const KEY = 'qlcconsole-web.units';

export function preferredUnit()
{
    try
    {
        const u = localStorage.getItem(KEY);
        if (UNITS.includes(u))
            return u;
    }
    catch (e)
    {
        // no storage: the default
    }
    return 'ft-in';
}

export function setPreferredUnit(u)
{
    if (!UNITS.includes(u))
        return;
    try
    {
        localStorage.setItem(KEY, u);
    }
    catch (e)
    {
        // kept for this page only
    }
}

function trim(n, places)
{
    return String(Number(n.toFixed(places)));
}

/** A length in millimetres as the unit shows it. */
export function formatLength(mm, unit = preferredUnit())
{
    switch (unit)
    {
        case 'mm': return `${Math.round(mm)} mm`;
        case 'cm': return `${trim(mm / 10, 1)} cm`;
        case 'm': return `${trim(mm / 1000, 2)} m`;
        case 'in': return `${trim(mm / 25.4, 1)}"`;
        case 'ft': return `${trim(mm / 304.8, 2)}'`;
        default:
        {
            const neg = mm < 0;
            let inches = Math.round(Math.abs(mm) / 25.4);
            const ft = Math.floor(inches / 12);
            inches -= ft * 12;
            const s = ft > 0 ? (inches > 0 ? `${ft}' ${inches}"` : `${ft}'`) : `${inches}"`;
            return neg ? '-' + s : s;
        }
    }
}

/** Typed text to millimetres (5' 6", 5'6", 66", 1.7 m, 170 cm, 1700 mm);
    a bare number is in the preferred unit. null when it does not read. */
export function parseLength(text, unit = preferredUnit())
{
    const s = String(text).trim().toLowerCase();
    let m = /^(-?\d+(?:\.\d+)?)\s*(?:'|ft)\s*(?:(\d+(?:\.\d+)?)\s*(?:"|in)?)?$/.exec(s);
    if (m !== null)
        return Number(m[1]) * 304.8 + (m[2] !== undefined ? Number(m[2]) * 25.4 : 0) * (m[1].startsWith('-') ? -1 : 1);
    m = /^(-?\d+(?:\.\d+)?)\s*("|in|m|cm|mm)?$/.exec(s);
    if (m === null)
        return null;
    const n = Number(m[1]);
    const u = m[2] === '"' ? 'in' : (m[2] || (unit === 'ft-in' ? 'ft' : unit));
    const f = { mm: 1, cm: 10, m: 1000, in: 25.4, ft: 304.8 }[u];
    return n * f;
}
