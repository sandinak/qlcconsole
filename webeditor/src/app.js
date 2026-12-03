/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/app.js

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

/* The page shell: open a show, show what is in it, the Patch and Groups
   pages, undo, save it back in place (File System Access) or as a
   download. */

import { Show } from './show.js';
import { History } from './history.js';
import { Library } from './library.js';
import { renderPatch } from './patchpage.js';
import { renderGroups } from './groupspage.js';
import { preferredUnit, setPreferredUnit } from './units.js';

const $ = (id) => document.getElementById(id);
const state = { history: null, handle: null, fileName: '', tab: 'overview' };
const current = () => (state.history === null ? null : state.history.show);

/* What the pages get: the show, an undoable action, messages. */
const ctx = {
    show: current,
    run(label, fn)
    {
        const r = state.history.run(label, fn);
        render(false);
        return r;
    },
    say: (text, error) => message(text, error),
    ask: (text) => window.confirm(text),
    prompt: (text, value) => window.prompt(text, value),
    get library() { return library; },
};
export const library = new Library('fixtures/');

function message(text, error = false)
{
    $('message').textContent = text;
    $('message').className = error ? 'error' : '';
}

const TABS = ['overview', 'patch', 'groups'];

function render(pages = true)
{
    const s = current();
    $('empty').hidden = s !== null;
    $('tabs').hidden = s === null;
    for (const t of TABS)
    {
        $('tab-' + t).setAttribute('aria-selected', String(state.tab === t));
        $('pane-' + t).hidden = s === null || state.tab !== t;
    }
    $('save').disabled = s === null;
    const h = state.history;
    $('undo').disabled = h === null || !h.canUndo;
    $('redo').disabled = h === null || !h.canRedo;
    $('undo').title = h !== null && h.canUndo ? `Undo: ${h.undoLabel}` : 'Nothing to undo';
    $('redo').title = h !== null && h.canRedo ? `Redo: ${h.redoLabel}` : 'Nothing to redo';
    if (s === null)
        return;
    if (state.tab === 'patch')
        renderPatch($('pane-patch'), ctx);
    else if (state.tab === 'groups')
        renderGroups($('pane-groups'), ctx);
    const c = s.counts();
    $('show-name').textContent = s.name() || state.fileName;
    $('file-name').textContent = state.fileName;
    $('state').textContent = h.isModified() ? '(changed)' : '';
    $('n-fixtures').textContent = c.fixtures;
    $('n-groups').textContent = c.groups;
    $('n-palettes').textContent = c.palettes;
    $('n-cuelists').textContent = c.cueLists;
    $('n-cues').textContent = c.cues;
    document.title = `${s.name() || state.fileName} – qlcconsole Web Editor`;
}

function load(bytes, fileName, handle)
{
    try
    {
        state.history = new History(new Show(bytes, fileName));
        state.fileName = fileName;
        state.handle = handle;
        message('');
    }
    catch (e)
    {
        message(`${fileName} could not be opened: ${e.message}`, true);
    }
    render();
}

async function openFile()
{
    if ('showOpenFilePicker' in window)
    {
        let handle;
        try
        {
            [handle] = await window.showOpenFilePicker({
                types: [{ description: 'qlcconsole show', accept: { 'application/xml': ['.qlcc', '.qxw'] } }],
            });
        }
        catch (e)
        {
            if (e.name !== 'AbortError')
                $('file').click();     // blocked by policy: the plain picker
            return;
        }
        const file = await handle.getFile();
        load(new Uint8Array(await file.arrayBuffer()), file.name, handle);
        return;
    }
    $('file').click();
}

async function saveFile()
{
    const s = current();
    if (s === null)
        return;
    const bytes = s.toBytes();
    if (state.handle !== null && typeof state.handle.createWritable === 'function')
    {
        try
        {
            if (state.handle.requestPermission
                && (await state.handle.requestPermission({ mode: 'readwrite' })) !== 'granted')
                throw new Error('no permission to write the file');
            const w = await state.handle.createWritable();
            await w.write(bytes);
            await w.close();
            // What was saved is now what is open (the undo steps stay).
            state.history.markSaved();
            render(false);
            message(`Saved ${state.fileName}.`);
            return;
        }
        catch (e)
        {
            message(`Could not save in place (${e.message}): downloading it instead.`, true);
        }
    }
    const url = URL.createObjectURL(new Blob([bytes], { type: 'application/xml' }));
    const a = document.createElement('a');
    a.href = url;
    a.download = state.fileName || 'show.qlcc';
    document.body.append(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 10000);
    state.history.markSaved();
    render(false);
}

/* A new version of the page waits until the person takes it: the open page
   never mixes its files with a newer version's mid-session. */
async function registerWorker()
{
    let reg;
    try
    {
        reg = await navigator.serviceWorker.register('sw.js');
    }
    catch (e)
    {
        return;     // no offline copy; the page still works online
    }
    const offer = (worker) => {
        if (worker === null || worker === undefined || !navigator.serviceWorker.controller)
            return;
        const b = $('update');
        b.hidden = false;
        b.onclick = () => {
            if (state.history !== null && state.history.isModified()
                && !window.confirm('Your changes are not saved. Load the new version anyway?'))
                return;
            worker.postMessage('take-new-version');
        };
    };
    offer(reg.waiting);
    reg.addEventListener('updatefound', () => {
        const w = reg.installing;
        if (w !== null)
            w.addEventListener('statechange', () => { if (w.state === 'installed') offer(w); });
    });
    let reloading = false;
    navigator.serviceWorker.addEventListener('controllerchange', () => {
        if (!reloading)
        {
            reloading = true;
            window.location.reload();
        }
    });
}

function init()
{
    $('open').addEventListener('click', openFile);
    $('save').addEventListener('click', saveFile);
    $('file').addEventListener('change', async (ev) => {
        const f = ev.target.files[0];
        if (f !== undefined)
            load(new Uint8Array(await f.arrayBuffer()), f.name, null);
        ev.target.value = '';
    });
    for (const t of TABS)
        $('tab-' + t).addEventListener('click', () => { state.tab = t; render(); });
    $('undo').addEventListener('click', () => {
        const what = state.history.undo();
        if (what !== null)
            message(`Undid: ${what}.`);
        render();
    });
    $('redo').addEventListener('click', () => {
        const what = state.history.redo();
        if (what !== null)
            message(`Redid: ${what}.`);
        render();
    });
    window.addEventListener('keydown', (ev) => {
        const mod = ev.ctrlKey || ev.metaKey;
        const typing = /^(INPUT|TEXTAREA|SELECT)$/.test(ev.target.tagName);
        if (mod && ev.key.toLowerCase() === 'z' && !typing && state.history !== null)
        {
            ev.preventDefault();
            $(ev.shiftKey ? 'redo' : 'undo').click();
        }
        else if (mod && ev.key.toLowerCase() === 's' && state.history !== null)
        {
            ev.preventDefault();
            saveFile();
        }
    });
    $('units').value = preferredUnit();
    $('units').addEventListener('change', (ev) => setPreferredUnit(ev.target.value));
    window.addEventListener('beforeunload', (ev) => {
        if (state.history !== null && state.history.isModified())
            ev.preventDefault();
    });
    // Opened from the file manager (installed app, manifest file_handlers).
    if ('launchQueue' in window)
        window.launchQueue.setConsumer(async (params) => {
            const handle = params.files && params.files[0];
            if (handle)
            {
                const file = await handle.getFile();
                load(new Uint8Array(await file.arrayBuffer()), file.name, handle);
            }
        });
    library.load().then(
        () => { $('library').textContent = `Fixture library: ${library.count.toLocaleString()} types`; },
        (e) => { $('library').textContent = `Fixture library: not available (${e.message})`; });
    const net = () => { $('offline').textContent = navigator.onLine ? '' : 'Offline'; };
    window.addEventListener('online', net);
    window.addEventListener('offline', net);
    net();
    if ('serviceWorker' in navigator && location.protocol !== 'file:')
        registerWorker();
    render();
}

init();
