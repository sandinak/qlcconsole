/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/editpages.js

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

/* The Patch and Groups pages as registered pages (pages.js). Their edits
   run on the Session, the one undo for every page; a refusal still throws
   so the page can say it next to the field that caused it. */

import { registerPage } from './pages.js';
import { renderPatch } from './patchpage.js';
import { renderGroups } from './groupspage.js';

/** The older pages' view of the page context. */
export function legacyContext(ctx)
{
    return {
        show: () => ctx.show,
        run: (label, fn) => ctx.session.run(label, fn),
        say: (text, error) => ctx.message(text, error),
        ask: (text) => window.confirm(text),
        prompt: (text, value) => window.prompt(text, value),
        get library() { return ctx.library; },
    };
}

registerPage({ id: 'patch', title: 'Patch', render: (host, ctx) => renderPatch(host, legacyContext(ctx)) });
registerPage({ id: 'groups', title: 'Groups', render: (host, ctx) => renderGroups(host, legacyContext(ctx)) });
