/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/pages.js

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
  The page shell's main tabs, along the bottom as the app's are (Fixtures,
  Show Tree). Each page registers itself here and gets a host element and
  the context:

    ctx.session     the Session (undo); ctx.show is its current Show
    ctx.act(label, fn)   run fn(show) as one undoable step; a refusal is
                    shown as a message and changes nothing
    ctx.message(text, isError)
    ctx.refresh()   draw again

  A page is { id, title, icon(), render(host, ctx), toolbar(ctx) -> [elements],
  onKey(ev, ctx) -> true when it took the key }; render runs on every refresh.
*/

import { h, clear, icon, focus } from './ui.js';

const pages = [];

export function registerPage(page)
{
    if (!pages.some((p) => p.id === page.id))
        pages.push(page);
}

export function registeredPages()
{
    return pages.slice();
}

/** Tabs into `tabs`, the page into `host`, its tools into `opts.toolbar`;
    returns { refresh, select, active, page }. */
export function mountPages(tabs, host, ctx, opts = {})
{
    let active = pages.length > 0 ? (pages.find((p) => p.id === opts.start) || pages[0]).id : '';
    const draw = () => {
        // The focus stays where it was across a redraw: the element with
        // the same id (a tree, a named field) gets it back.
        const doc = typeof document !== 'undefined' && document.getElementById ? document : null;
        const was = doc !== null && doc.activeElement && doc.activeElement.id ? doc.activeElement.id : null;
        clear(tabs);
        clear(host);
        if (opts.toolbar)
            clear(opts.toolbar);
        for (const p of pages)
        {
            tabs.append(h('button', {
                type: 'button', class: 'tab' + (p.id === active ? ' on' : ''), role: 'tab', id: `tab-${p.id}`,
                'aria-selected': p.id === active ? 'true' : 'false',
                onclick: () => { active = p.id; draw(); },
            }, p.icon ? icon(p.icon(), { width: 24, height: 24 }) : null, h('span', { text: p.title })));
        }
        const page = pages.find((p) => p.id === active);
        if (page !== undefined && ctx.show !== null)
        {
            const body = h('section', { class: 'page', id: `page-${page.id}`, role: 'tabpanel', 'aria-label': page.title });
            host.append(body);
            page.render(body, ctx);
            if (opts.toolbar && page.toolbar)
                opts.toolbar.append(...page.toolbar(ctx));
            if (page.after)
                page.after(body, ctx);
        }
        if (was !== null && (doc.activeElement === null || doc.activeElement === doc.body))
        {
            const again = doc.getElementById(was);
            if (again !== null)
            {
                focus(again);
                if ((again.type === 'text' || again.type === 'search') && again.setSelectionRange)
                    again.setSelectionRange(again.value.length, again.value.length);
            }
        }
    };
    // A text field commits when it loses focus, which is when a finger or the
    // mouse goes down on the next button: drawing then would replace that
    // button before the click lands. The change is made; the picture waits
    // for the pointer to come up.
    let down = false, pending = false;
    const refresh = () => {
        if (down)
            pending = true;
        else
            draw();
    };
    if (typeof window !== 'undefined' && window.addEventListener)
    {
        const up = () => {
            down = false;
            if (pending)
            {
                pending = false;
                setTimeout(draw, 0);
            }
        };
        window.addEventListener('pointerdown', () => { down = true; }, true);
        window.addEventListener('pointerup', up, true);
        window.addEventListener('pointercancel', up, true);
    }
    draw();
    return {
        refresh,
        select: (id) => { active = id; draw(); },
        active: () => active,
        page: () => pages.find((p) => p.id === active) || null,
    };
}
