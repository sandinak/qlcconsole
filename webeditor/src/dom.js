/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/dom.js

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

/* A few lines of DOM building for the pages: text always goes in as text
   (never as HTML), so a fixture called "<b>" is shown as that. */

/** el('button', { class: 'x', onclick: fn, disabled: true }, 'text', child, ...) */
export function el(tag, props = {}, ...kids)
{
    const e = document.createElement(tag);
    for (const [k, v] of Object.entries(props || {}))
    {
        if (v === undefined || v === null || v === false)
            continue;
        if (k.startsWith('on') && typeof v === 'function')
            e.addEventListener(k.slice(2), v);
        else if (k === 'class')
            e.className = v;
        else if (k === 'value' || k === 'checked' || k === 'disabled' || k === 'hidden')
            e[k] = v;
        else
            e.setAttribute(k, v === true ? '' : String(v));
    }
    for (const kid of kids.flat())
        if (kid !== undefined && kid !== null && kid !== false)
            e.append(kid instanceof Object ? kid : document.createTextNode(String(kid)));
    return e;
}

/** A labelled field: <label>Text <input></label> */
export function field(text, input, hint)
{
    return el('label', { class: 'field' }, el('span', { class: 'lab' }, text), input,
              hint ? el('span', { class: 'hint' }, hint) : null);
}

export function clear(node)
{
    while (node.firstChild)
        node.removeChild(node.firstChild);
}
