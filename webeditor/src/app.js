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

/* The page shell (phase 1): open a show, show what is in it, save it back
   in place (File System Access) or as a download. */

import { Show } from './show.js';
import { Session } from './session.js';
import { mountPages } from './pages.js';
import './editpages.js';
import './cuespage.js';
import './palettespage.js';
import { Library } from './library.js';
import { preferredUnit, setPreferredUnit } from './units.js';

const $ = (id) => document.getElementById(id);
const state = {
    session: null, handle: null, fileName: '',
    get show() { return this.session === null ? null : this.session.show; },
};
let pages = null;

export const library = new Library('fixtures/');

function message(text, error = false)
{
    $('message').textContent = text;
    $('message').className = error ? 'error' : '';
}

function render()
{
    const s = state.show;
    $('empty').hidden = s !== null;
    $('summary').hidden = s === null;
    $('save').disabled = s === null;
    $('undo').disabled = s === null || !state.session.canUndo();
    $('redo').disabled = s === null || !state.session.canRedo();
    if (s !== null)
    {
        $('undo').title = state.session.canUndo() ? `Undo: ${state.session.undoLabel()}` : 'Nothing to undo';
        $('redo').title = state.session.canRedo() ? `Redo: ${state.session.redoLabel()}` : 'Nothing to redo';
    }
    $('tabs').hidden = s === null;
    if (pages !== null)
        pages.refresh();
    if (s === null)
        return;
    const c = s.counts();
    $('show-name').textContent = s.name() || state.fileName;
    $('file-name').textContent = state.fileName;
    $('state').textContent = state.session.isDirty() ? '(changed)' : '';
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
        state.session = new Session(new Show(bytes, fileName));
        state.session.onChange(() => render());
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
    const s = state.show;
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
            state.session.markSaved();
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
            if (state.session !== null && state.session.isDirty()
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

/* What the editing pages (Cues, Palettes, ...) get: see pages.js. */
const pageContext = {
    get show() { return state.show; },
    get session() { return state.session; },
    message,
    get library() { return library; },
    refresh: () => render(),
    /** One undoable step; a refusal is said in words and changes nothing. */
    act(label, fn)
    {
        try
        {
            const r = state.session.run(label, fn);
            message('');
            return r;
        }
        catch (e)
        {
            message(e.message, true);
            render();
            return undefined;
        }
    },
};

function init()
{
    pages = mountPages($('tabs'), $('pages'), pageContext);
    $('undo').addEventListener('click', () => { if (state.session && state.session.undo()) message(''); });
    $('redo').addEventListener('click', () => { if (state.session && state.session.redo()) message(''); });
    window.addEventListener('keydown', (ev) => {
        if ((ev.ctrlKey || ev.metaKey) && ev.key.toLowerCase() === 's' && state.session !== null)
        {
            ev.preventDefault();
            saveFile();
            return;
        }
        const t = ev.target && ev.target.tagName;
        if (t === 'INPUT' || t === 'TEXTAREA' || t === 'SELECT' || !(ev.ctrlKey || ev.metaKey) || ev.key.toLowerCase() !== 'z' || state.session === null)
            return;
        ev.preventDefault();
        if (ev.shiftKey)
            state.session.redo();
        else
            state.session.undo();
    });
    $('open').addEventListener('click', openFile);
    $('save').addEventListener('click', saveFile);
    $('file').addEventListener('change', async (ev) => {
        const f = ev.target.files[0];
        if (f !== undefined)
            load(new Uint8Array(await f.arrayBuffer()), f.name, null);
        ev.target.value = '';
    });
    $('units').value = preferredUnit();
    $('units').addEventListener('change', (ev) => { setPreferredUnit(ev.target.value); render(); });
    window.addEventListener('beforeunload', (ev) => {
        if (state.session !== null && state.session.isDirty())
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
