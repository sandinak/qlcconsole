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
  The page shell's tabs: each editing page (Patch, Groups, Cues, Palettes)
  registers itself here and gets a host element and the context:

    ctx.session     the Session (undo); ctx.show is its current Show
    ctx.act(label, fn)   run fn(show) as one undoable step; a refusal is
                    shown as a message and changes nothing
    ctx.message(text, isError)
    ctx.refresh()   draw every page again

  A page is { id, title, render(host, ctx) }; render runs on every refresh.
*/

import { h, clear } from './ui.js';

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

/** Tabs into `tabs`, the pages into `host`; returns { refresh, show }. */
export function mountPages(tabs, host, ctx)
{
    let active = pages.length > 0 ? pages[0].id : '';
    const draw = () => {
        clear(tabs);
        clear(host);
        for (const p of pages)
        {
            tabs.append(h('button', {
                type: 'button', class: 'tab' + (p.id === active ? ' on' : ''), role: 'tab',
                'aria-selected': p.id === active ? 'true' : 'false', text: p.title,
                onclick: () => { active = p.id; draw(); },
            }));
        }
        const page = pages.find((p) => p.id === active);
        if (page !== undefined && ctx.show !== null)
        {
            const body = h('section', { class: 'page', id: `page-${page.id}`, role: 'tabpanel' });
            host.append(body);
            page.render(body, ctx);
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
    return { refresh, select: (id) => { active = id; draw(); } };
}
