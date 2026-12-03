/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/ui.js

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

/* A few DOM helpers for the pages: no framework, no innerHTML (a show's
   names are text, never markup). */

/** h('button', { class: 'x', text: 'Go', onclick: fn }, child, ...) */
export function h(tag, props = {}, ...kids)
{
    const el = document.createElement(tag);
    for (const [k, v] of Object.entries(props))
    {
        if (v === undefined || v === null || v === false)
            continue;
        if (k === 'class')
            el.className = v;
        else if (k === 'text')
            el.textContent = String(v);
        else if (k.startsWith('on') && typeof v === 'function')
            el.addEventListener(k.slice(2), v);
        else if (k === 'value' || k === 'checked' || k === 'disabled' || k === 'selected' || k === 'hidden')
            el[k] = v;
        else
            el.setAttribute(k, v === true ? '' : String(v));
    }
    for (const kid of kids.flat())
        if (kid !== undefined && kid !== null && kid !== false)
            el.append(kid);
    return el;
}

export function clear(el)
{
    el.replaceChildren();
}

/** <select> with [value, label] options. */
export function select(options, value, onchange, props = {})
{
    const el = h('select', props, options.map(([v, label]) => h('option', { value: String(v), text: label, selected: String(v) === String(value) })));
    el.value = String(value);
    if (onchange)
        el.addEventListener('change', () => onchange(el.value));
    return el;
}

/** A text input that commits on change (blur / Enter), not on every key. */
export function textInput(value, onchange, props = {})
{
    const el = h('input', { type: 'text', value, autocomplete: 'off', ...props });
    el.addEventListener('change', () => onchange(el.value));
    return el;
}

/** An icon: one of the app's (icons.js), 16 px unless said. */
export function icon(src, props = {})
{
    return h('img', { class: 'ic', src, alt: '', 'aria-hidden': 'true', width: 16, height: 16, ...props });
}

/** A labelled field, as a QFormLayout row: the label, then the control. */
export function formRow(label, control, hint)
{
    return h('label', { class: 'frow' }, h('span', { class: 'flab', text: label }),
             h('span', { class: 'fctl' }, control, hint ? h('span', { class: 'hint' + (hint.length > 24 ? ' long' : ''), text: hint }) : null));
}

/** A button with the app's look; props as h(). */
export function button(text, onclick, props = {})
{
    return h('button', { type: 'button', text, onclick, ...props });
}

/** Focus an element when the DOM can (the tests' DOM can not). */
export function focus(el)
{
    if (el && typeof el.focus === 'function')
        el.focus({ preventScroll: true });
}
