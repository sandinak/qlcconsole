/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/tree.js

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

/* A tree as the app's QTreeWidget shows one: a header with its columns,
   rows with a disclosure triangle, an icon, the name and the columns; the
   selected row in the highlight colour. Keys as in the app: up / down move,
   right opens (or goes to the first child), left closes (or goes to the
   parent), Home / End, Return activates. One focus stop for the whole tree
   (aria-activedescendant), so Tab goes past it in one step. */

import { h, icon } from './ui.js';

/**
  treeView({
    label,                 // aria-label
    columns: [['Show', '1fr'], ['Mode', '7em']],   // header labels and widths
    rows: [{ key, depth, text, icon, cols: [], expandable, expanded, selected, muted, bold, title }],
    onSelect(key), onToggle(key), onActivate(key), onKey(ev, key) -> true when handled
  })
*/
export function treeView(opts)
{
    const { rows, columns = [], label = 'Tree' } = opts;
    const widths = columns.length > 0 ? columns.map((c) => c[1]).join(' ') : '1fr';
    const style = `grid-template-columns:${widths}`;
    const visible = rows;
    const sel = visible.findIndex((r) => r.selected);
    const tree = h('div', {
        class: 'tree', role: 'tree', tabindex: 0, 'aria-label': label, id: `${opts.idPrefix || 't'}-tree`,
        'aria-activedescendant': sel >= 0 ? rowId(opts, visible[sel].key) : null,
    });
    if (columns.length > 0)
        tree.append(h('div', { class: 'thead', style, 'aria-hidden': 'true' },
            columns.map((c) => h('span', { text: c[0] }))));
    const body = h('div', { class: 'tbody' });
    tree.append(body);
    for (const r of visible)
    {
        const twist = r.expandable
            ? h('span', { class: 'twist' + (r.expanded ? ' open' : ''), 'aria-hidden': 'true',
                          onclick: (ev) => { ev.stopPropagation && ev.stopPropagation(); opts.onToggle && opts.onToggle(r.key); } })
            : h('span', { class: 'twist none', 'aria-hidden': 'true' });
        const first = h('span', { class: 'tcell tname', style: `padding-left:${4 + r.depth * 18}px` },
            twist, r.icon ? icon(r.icon) : null, h('span', { class: 'ttext', text: r.text }));
        const row = h('div', {
            class: 'trow' + (r.selected ? ' sel' : '') + (r.muted ? ' muted' : '') + (r.bold ? ' bold' : '') + (r.cls ? ' ' + r.cls : ''),
            role: 'treeitem', id: rowId(opts, r.key), style, title: r.title || null,
            'aria-level': r.depth + 1, 'aria-selected': r.selected ? 'true' : 'false',
            'aria-expanded': r.expandable ? (r.expanded ? 'true' : 'false') : null,
            'data-key': r.key,
            onclick: () => { opts.onSelect && opts.onSelect(r.key); },
            ondblclick: () => { opts.onActivate ? opts.onActivate(r.key) : r.expandable && opts.onToggle && opts.onToggle(r.key); },
        }, first, (r.cols || []).map((c) => h('span', { class: 'tcell tcol', text: c === null || c === undefined ? '' : c })));
        body.append(row);
    }
    if (visible.length === 0 && opts.empty)
        body.append(h('p', { class: 'tempty', text: opts.empty }));
    tree.addEventListener('keydown', (ev) => {
        const i = visible.findIndex((r) => r.selected);
        const cur = i >= 0 ? visible[i] : null;
        if (opts.onKey && opts.onKey(ev, cur === null ? null : cur.key))
        {
            ev.preventDefault();
            return;
        }
        const go = (j) => {
            if (j >= 0 && j < visible.length && opts.onSelect)
                opts.onSelect(visible[j].key);
        };
        let done = true;
        switch (ev.key)
        {
            case 'ArrowDown': go(i < 0 ? 0 : i + 1); break;
            case 'ArrowUp': go(i < 0 ? 0 : i - 1); break;
            case 'Home': go(0); break;
            case 'End': go(visible.length - 1); break;
            case 'ArrowRight':
                if (cur === null)
                    break;
                if (cur.expandable && !cur.expanded)
                    opts.onToggle && opts.onToggle(cur.key);
                else if (cur.expandable && i + 1 < visible.length && visible[i + 1].depth > cur.depth)
                    go(i + 1);
                break;
            case 'ArrowLeft':
                if (cur === null)
                    break;
                if (cur.expandable && cur.expanded)
                    opts.onToggle && opts.onToggle(cur.key);
                else
                    for (let j = i - 1; j >= 0; j--)
                        if (visible[j].depth < cur.depth)
                        {
                            go(j);
                            break;
                        }
                break;
            case 'Enter':
                if (cur !== null && opts.onActivate)
                    opts.onActivate(cur.key);
                else if (cur !== null && cur.expandable)
                    opts.onToggle && opts.onToggle(cur.key);
                break;
            default: done = false;
        }
        if (done)
            ev.preventDefault();
    });
    return tree;
}

function rowId(opts, key)
{
    return `${opts.idPrefix || 't'}-${String(key).replace(/[^A-Za-z0-9_-]/g, '_')}`;
}

/** Scroll the selected row into view, after the tree is in the page. */
export function revealSelected(tree)
{
    if (tree === null || typeof tree.querySelector !== 'function')
        return;
    const r = tree.querySelector('.trow.sel');
    if (r !== null && typeof r.scrollIntoView === 'function')
        r.scrollIntoView({ block: 'nearest' });
}
