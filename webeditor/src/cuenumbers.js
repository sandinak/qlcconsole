/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/cuenumbers.js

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
  Cue numbers, the app's rules (engine/src/showtreemodel.cpp "Numbering",
  showtreenumbering.cpp, showtreesections.cpp), ported place for place so a
  cue the page numbers is one the app would have numbered the same:

    isCueNumber / compareCueNumbers   digits and dots, compared part by part
                                      as numbers: 0.0.4 < 0.0.4.5 < 0.0.5
    numberBetween / numberForInsert   D23: the next whole number in the last
                                      place, else a point cue one level down
    numberForInsertIn                 the show's scheme ({S}.{P}.{II} is
                                      ShowPartIteration): stays in the section

  A "list" here is { cues: [{ id, number }], looks: bool, subOf: id|null,
  name }; a cue with no number answers to its position (index + 1).
  Pure functions: no DOM, no Show.
*/

export function isCueNumber(n)
{
    return /^\d+(?:\.\d+)*$/.test(n);
}

function parts(number)
{
    return number.split('.').map((p) => {
        const d = Number(p);
        return Number.isFinite(d) && p.trim() !== '' ? d : 0;
    });
}

export function compareCueNumbers(a, b)
{
    const pa = parts(a), pb = parts(b);
    for (let i = 0; i < Math.max(pa.length, pb.length); i++)
    {
        const x = i < pa.length ? pa[i] : 0;
        const y = i < pb.length ? pb[i] : 0;
        if (x !== y)
            return x < y ? -1 : 1;
    }
    return 0;
}

/** Cue `index` as the list knows it: its number, else its position. */
export function numberAt(list, index)
{
    const n = list.cues[index].number;
    return n === undefined || n === null || n === '' ? String(index + 1) : n;
}

/** As show control knows it: a sub-cue is 4.1 under its cue 4. */
export function cueNumberAt(list, index, parentNumber = '')
{
    if (index < 0 || index >= list.cues.length)
        return '';
    const n = numberAt(list, index);
    return list.subOf !== null && list.subOf !== undefined && parentNumber !== '' ? `${parentNumber}.${n}` : n;
}

function used(usedList, c)
{
    return usedList.some((u) => compareCueNumbers(u, c) === 0);
}

function numberFits(candidate, prev, next, usedList)
{
    if (prev !== '' && compareCueNumbers(candidate, prev) <= 0)
        return false;
    if (next !== '' && compareCueNumbers(candidate, next) >= 0)
        return false;
    return !used(usedList, candidate);
}

function numberAfter(prev, next, usedList, deeper)
{
    const ps = prev.split('.');
    const last = Number(ps[ps.length - 1]);
    if (Number.isInteger(last))
    {
        ps[ps.length - 1] = String(last + 1);
        const candidate = ps.join('.');
        if (numberFits(candidate, prev, next, usedList))
            return candidate;
    }
    for (const k of [5, 6, 7, 8, 9, 1, 2, 3, 4])
    {
        const candidate = `${prev}.${k}`;
        if (numberFits(candidate, prev, next, usedList))
            return candidate;
    }
    if (deeper < 2)
        return numberAfter(`${prev}.0`, next, usedList, deeper + 1);
    return '';
}

/** D23: a number between prev and next ('' for none) not in `usedList`;
    '' back means nothing fits. */
export function numberBetween(prev, next, usedList)
{
    if (prev !== '')
        return numberAfter(prev, next, usedList, 0);
    if (next === '')
        return '1';
    const places = next.split('.').map((p) => (/^\d+$/.test(p) ? Number(p) : NaN));
    if (places.some((p) => Number.isNaN(p)))
        return '';
    const join = (ps) => ps.join('.');
    if (places[places.length - 1] > 1)
    {
        const one = places.slice();
        one[one.length - 1] -= 1;
        if (numberFits(join(one), '', next, usedList))
            return join(one);
    }
    for (let n = places.length - 1; n > 0; n--)
    {
        const cut = places.slice(0, n);
        if (cut[cut.length - 1] >= 1 && numberFits(join(cut), '', next, usedList))
            return join(cut);
    }
    for (let i = places.length - 1; i >= 0; i--)
    {
        if (places[i] === 0)
            continue;
        const base = places.slice();
        base[i] -= 1;
        return numberAfter(join(base), next, usedList, 0);
    }
    return '';
}

/** The number for a cue added after cue `afterIndex` (-1: before the first). */
export function numberForInsert(list, afterIndex, taken = [])
{
    if (list.cues.length === 0 && list.subOf !== null && list.subOf !== undefined)
        return '1';
    if (list.cues.length === 0)
    {
        // A new list's first cue, from the list's leading digits (D23):
        // "01-Everybody Scream" -> 1.0.0.
        const m = /^(\d+)/.exec(list.name || '');
        return m !== null ? `${Number(m[1])}.0.0` : '1';
    }
    const usedList = taken.slice();
    for (let i = 0; i < list.cues.length; i++)
        usedList.push(numberAt(list, i));
    if (afterIndex < 0)
        return numberBetween('', numberAt(list, 0), usedList);
    afterIndex = Math.min(afterIndex, list.cues.length - 1);
    const prev = numberAt(list, afterIndex);
    const next = afterIndex + 1 < list.cues.length ? numberAt(list, afterIndex + 1) : '';
    const n = numberBetween(prev, next, usedList);
    // Nothing fits three levels down: a point of a point (out of order, but
    // never a number already taken).
    return n === '' ? `${prev}.5.5` : n;
}

/* The scheme (Production Numbering=). {S}.{P}.{II}: the first level is the
   song; Hundreds (Eos / MA): the hundred. */

export const NUMBERINGS = ['None', 'ShowPartIteration', 'Hundreds', 'Manual'];

export function normalizeNumbering(s)
{
    const t = String(s || '').toLowerCase();
    return NUMBERINGS.find((n) => n.toLowerCase() === t) || 'None';
}

function derived(numbering)
{
    return numbering === 'ShowPartIteration' || numbering === 'Hundreds';
}

export function sectionKey(numbering, number)
{
    if (!derived(numbering) || !isCueNumber(number))
        return '';
    const first = Number(number.split('.')[0]);
    if (!Number.isSafeInteger(first))
        return '';
    return numbering === 'Hundreds' ? String(Math.floor(first / 100) * 100) : String(first);
}

function sectionEnd(numbering, key)
{
    const k = Number(key);
    return String(numbering === 'Hundreds' ? k + 100 : k + 1);
}

/** A number in section `key`, after cue `afterIndex`; '' when none fits. */
export function numberInSection(list, numbering, afterIndex, key, taken = [])
{
    if (!derived(numbering) || key === '')
        return '';
    const usedList = taken.slice();
    for (let i = 0; i < list.cues.length; i++)
        usedList.push(cueNumberAt(list, i));
    const count = list.cues.length;
    const prev = afterIndex >= 0 && afterIndex < count ? cueNumberAt(list, afterIndex) : '';
    const next = afterIndex + 1 >= 0 && afterIndex + 1 < count ? cueNumberAt(list, afterIndex + 1) : '';
    const fits = (c) => {
        if (c === '' || sectionKey(numbering, c) !== key)
            return false;
        if (prev !== '' && compareCueNumbers(c, prev) <= 0)
            return false;
        if (next !== '' && compareCueNumbers(c, next) >= 0)
            return false;
        return !used(usedList, c);
    };
    const hi = sectionEnd(numbering, key);
    const top = prev === '' || sectionKey(numbering, prev) !== key ? '' : prev;
    const bound = next !== '' && sectionKey(numbering, next) === key ? next : hi;

    let candidates;
    if (top !== '')
        candidates = [numberBetween(top, bound, usedList)];
    else if (bound === hi)
        candidates = [numbering === 'ShowPartIteration' ? `${key}.0.1` : key, key, numberBetween(key, hi, usedList)];
    else
        candidates = [numberBetween('', bound, usedList), key, numberBetween(key, bound, usedList)];
    return candidates.find(fits) || '';
}

/** numberForInsert, kept in the section a derived scheme says. */
export function numberForInsertIn(list, numbering, afterIndex, taken = [])
{
    const plain = numberForInsert(list, afterIndex, taken);
    const isSub = list.subOf !== null && list.subOf !== undefined;
    if (!derived(numbering) || list.looks || isSub || list.cues.length === 0)
        return plain;
    const at = Math.max(0, Math.min(afterIndex, list.cues.length - 1));
    const key = sectionKey(numbering, cueNumberAt(list, at));
    if (key === '' || sectionKey(numbering, plain) === key)
        return plain;
    const inSection = numberInSection(list, numbering, Math.min(afterIndex, list.cues.length - 1), key, taken);
    return inSection === '' ? plain : inSection;
}

/** "4 Blackout" / "4: Blackout" -> ['4', 'Blackout'] (splitNumberedName). */
export function splitNumberedName(text)
{
    const m = /^\s*(\d+(?:\.\d+)*)\s*(?:[-–—:]\s*|\s+|$)(.*)$/.exec(text);
    return m === null ? null : [m[1], m[2].trim()];
}
