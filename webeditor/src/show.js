/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/show.js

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
  A show file (.qlcc / .qxw: Workspace XML) on top of XmlDoc: where the
  page's subset lives, ids the way the app gives them, and the EditedBy mark
  (docs/design/WEB_EDITOR.md, "bake on open").

  Where things are (as engine/src/doc.cpp writes them):
    Workspace > Creator, Embedded, Engine, VirtualConsole, SimpleDesk, ...
    Engine > InputOutputMap, Fixture*, StagedFixtures, FixtureGroup*,
             ChannelsGroup*, Palette*, Function*, ..., ShowTree, ...
    ShowTree > Production > CueList > Cue > Layer > Look
  A <Palette ID=.../> or <FixtureGroup ID=.../> inside a Function is a
  reference, not a definition: definitions are Engine's own children.
*/

import { XmlDoc } from './xmldoc.js';

export const WEB_MARK = 'web';
const INVALID_ID = 4294967295;      // Fixture::invalidId() etc. (UINT_MAX)

function idOf(el, fromChild)
{
    const v = fromChild ? el.childText('ID') : el.attr('ID');
    if (v === null)
        return null;
    const n = Number(v.trim());
    return Number.isInteger(n) && n >= 0 ? n : null;
}

/* The smallest id at or above `from` that is not taken (Doc::create*Id). */
function freeId(taken, from = 0)
{
    let id = from;
    while (taken.has(id) || id === INVALID_ID)
        id++;
    return id;
}

export class Show
{
    /** @param {Uint8Array|ArrayBuffer|string} input  @param {string} fileName */
    constructor(input, fileName = '')
    {
        this.doc = new XmlDoc(input);
        this.fileName = fileName;
        const root = this.doc.root;
        if (root.name !== 'Workspace')
            throw new Error(`Not a show file: its root is <${root.name}>, not <Workspace>`);
        this.workspace = root;
        this._marking = false;
        this._paletteCount = this.palettes().length;
        this.doc.onChange((el, what) => this._noteChange(el, what));
        this.doc.onBeforeChange((el, what, spec) => this._refuse(el, what, spec));
    }

    get engine()
    {
        return this.workspace.child('Engine');
    }

    _engineChildren(name)
    {
        const e = this.engine;
        return e === null ? [] : e.childrenNamed(name);
    }

    /* The subset */

    fixtures()          { return this._engineChildren('Fixture'); }
    fixtureGroups()     { return this._engineChildren('FixtureGroup'); }
    palettes()          { return this._engineChildren('Palette'); }
    functions()         { return this._engineChildren('Function'); }

    showTree()
    {
        const e = this.engine;
        return e === null ? null : e.child('ShowTree');
    }

    /** Elements of the tree by name (Production, CueList, Cue, Layer, Look),
        never the ones inside a generated <Function> kept in the tree. */
    treeElements(name)
    {
        const t = this.showTree();
        if (t === null)
            return [];
        const out = [];
        const walk = (el) => {
            for (const c of el.children)
            {
                if (c.name === 'Function')
                    continue;
                if (c.name === name)
                    out.push(c);
                walk(c);
            }
        };
        walk(t);
        return out;
    }

    productions()       { return this.treeElements('Production'); }
    cueLists()          { return this.treeElements('CueList'); }
    cues()              { return this.treeElements('Cue'); }
    layers()            { return this.treeElements('Layer'); }
    looks()             { return this.treeElements('Look'); }

    fixtureById(id)     { return this.fixtures().find((f) => idOf(f, true) === id) || null; }
    groupById(id)       { return this.fixtureGroups().find((g) => idOf(g, false) === id) || null; }
    paletteById(id)     { return this.palettes().find((p) => idOf(p, false) === id) || null; }

    /** The show's name: its (first) production's, else the file's. */
    name()
    {
        const p = this.productions()[0];
        if (p !== undefined && p.attr('Name'))
            return p.attr('Name');
        return this.fileName.replace(/^.*[\\/]/, '').replace(/\.(qlcc|qxw)$/i, '');
    }

    counts()
    {
        return {
            fixtures: this.fixtures().length,
            groups: this.fixtureGroups().length,
            palettes: this.palettes().length,
            cues: this.cues().length,
            cueLists: this.cueLists().length,
            functions: this.functions().length,
        };
    }

    /* Ids, as the app gives them */

    /** Doc::createFixtureId(): the first free id at or above the last one
        loaded (the file's last fixture). Every <Fixture><ID> in the file is
        taken -- staged fixtures and a venue's house fixtures too. */
    newFixtureId()
    {
        const taken = new Set();
        for (const f of this.workspace.descendants('Fixture'))
        {
            const id = idOf(f, true);
            if (id !== null)
                taken.add(id);
        }
        const list = this.fixtures();
        const last = list.length > 0 ? idOf(list[list.length - 1], true) : null;
        return freeId(taken, last === null ? 0 : last);
    }

    /** Doc::createFixtureGroupId() / createPaletteId() / createFunctionId():
        the first free id from 0 (nothing raises the counter on load). */
    newGroupId()        { return freeId(new Set(this.fixtureGroups().map((g) => idOf(g, false)))); }
    newPaletteId()      { return freeId(new Set(this.palettes().map((p) => idOf(p, false)))); }
    newFunctionId()     { return freeId(new Set(this.functions().map((f) => idOf(f, false)))); }

    /** ShowTreeController's next id: NextId, raised above every id in the
        tree (as the app does on load), then NextId moves on by one. */
    newTreeId()
    {
        const t = this.showTree();
        if (t === null)
            throw new Error('The show has no Show Tree');
        let next = Math.max(1, Number(t.attr('NextId') || 0) || 0);
        const walk = (el) => {
            for (const c of el.children)
            {
                if (c.name === 'Function' || c.name === 'Generated' || c.name === 'Inline')
                    continue;
                const id = idOf(c, false);
                if (id !== null)
                    next = Math.max(next, id + 1);
                walk(c);
            }
        };
        walk(t);
        t.setAttr('NextId', String(next + 1));
        return next;
    }

    /** A new node of the tree (Production, CueList, Cue, Layer, ...) under
        parent: it gets the next tree id (>= NextId, which moves on). Ids it
        must not carry are the app's: a cue's Collection and a list's Chaser
        (the bake on open makes those functions). Children of the spec that
        are tree nodes get their own ids too. */
    insertTreeNode(parent, spec, where = {})
    {
        const t = this.showTree();
        if (t === null)
            throw new Error('The show has no Show Tree');
        if (parent !== t && !parent.ancestors().includes(t))
            throw new Error('insertTreeNode: the parent is not in the Show Tree');
        const NODES = new Set(['Production', 'CueList', 'Cue', 'Layer', 'GroupSet', 'ReusableLayer', 'ReusableCue', 'Note']);
        const stamp = (sp) => {
            if (typeof sp !== 'object' || sp === null)
                throw new Error('insertTreeNode takes a spec, not XML text');
            const attrs = (Array.isArray(sp.attrs) ? sp.attrs : Object.entries(sp.attrs || {}))
                .filter(([k]) => k !== 'ID');
            for (const [k] of attrs)
                if ((sp.name === 'Cue' && k === 'Collection') || (sp.name === 'CueList' && k === 'Chaser'))
                    throw new Error(`A new ${sp.name} takes no ${k}: the app makes that function`);
            const out = { ...sp, attrs: NODES.has(sp.name) ? [['ID', String(this.newTreeId())], ...attrs] : attrs };
            if (sp.children)
                out.children = sp.children.map(stamp);
            return out;
        };
        return this.doc.insert(parent, stamp(spec), where);
    }

    /* Inserting in the app's order */

    /** Put a new child of Engine after the last of its kind, else after the
        last of the kinds that come before it (Doc::saveXML's order). */
    insertInEngine(spec, afterKinds)
    {
        const e = this.engine;
        if (e === null)
            throw new Error('The show has no <Engine>');
        for (const kind of [spec.name, ...afterKinds])
        {
            const same = e.childrenNamed(kind);
            if (same.length > 0)
                return this.doc.insert(e, spec, { after: same[same.length - 1] });
        }
        const first = e.children[0];
        return first !== undefined && first.name !== 'InputOutputMap'
            ? this.doc.insert(e, spec, { before: first })
            : this.doc.insert(e, spec, first !== undefined ? { after: first } : {});
    }

    addFixture({ manufacturer, model, mode, name, universe, address, channels, id })
    {
        if (id === undefined)
            id = this.newFixtureId();
        const el = this.insertInEngine({
            name: 'Fixture',
            children: [
                { name: 'Manufacturer', text: manufacturer },
                { name: 'Model', text: model },
                { name: 'Mode', text: mode },
                { name: 'ID', text: String(id) },
                { name: 'Name', text: name },
                { name: 'Universe', text: String(universe) },
                { name: 'Address', text: String(address) },
                { name: 'Channels', text: String(channels) },
            ],
        }, ['InputOutputMap', 'Teaching']);
        return el;
    }

    addFixtureGroup({ name, id, width = 1, height = 1 })
    {
        if (id === undefined)
            id = this.newGroupId();
        return this.insertInEngine({
            name: 'FixtureGroup', attrs: [['ID', String(id)]],
            children: [{ name: 'Name', text: name }, { name: 'Size', attrs: [['X', String(width)], ['Y', String(height)]] }],
        }, ['StagedFixtures', 'Fixture', 'InputOutputMap']);
    }

    addPalette({ type, name, value, id, extra = [] })
    {
        if (id === undefined)
            id = this.newPaletteId();
        return this.insertInEngine({
            name: 'Palette',
            attrs: [['ID', String(id)], ['Type', type], ['Name', name], ['Value', value], ...extra],
        }, ['ChannelsGroup', 'FixtureGroup', 'StagedFixtures', 'Fixture', 'InputOutputMap']);
    }

    /* What the page never writes (phase 0's rules, feat/web-bake-on-open):
       the functions the Show Tree generates, and its <Generated> and
       <InlinePalettes> lists. The app's bake on open makes them. */

    /** The ids of the functions the Show Tree generates. */
    generatedFunctionIds()
    {
        const out = new Set();
        const t = this.showTree();
        const g = t === null ? null : t.child('Generated');
        if (g !== null)
            for (const a of ['Scenes', 'Collections', 'Chasers'])
                for (const v of (g.attr(a) || '').split(/[,\s]+/))
                    if (v !== '' && Number.isInteger(Number(v)))
                        out.add(Number(v));
        return out;
    }

    _refuse(el, what, spec)
    {
        const t = this.showTree();
        const engine = this.engine;
        if (what === 'insert' && spec && typeof spec === 'object' && spec.name === 'Function'
            && (el === engine || el === t))
            throw new Error('The page does not write functions: the app makes them');
        if (what === 'insert' && typeof spec === 'string' && /^\s*<Function[\s>/]/.test(spec)
            && (el === engine || el === t))
            throw new Error('The page does not write functions: the app makes them');
        if (what === 'insert' && el === t && spec && (spec.name === 'Generated' || spec.name === 'InlinePalettes'))
            throw new Error(`<${spec.name}> is the app's to write`);
        let generated = null;
        for (let e = el; e !== null && e.name !== '#document'; e = e.parent)
        {
            if (e.parent === t && t !== null && (e.name === 'Generated' || e.name === 'InlinePalettes'))
                throw new Error(`<${e.name}> is the app's to write`);
            if (e.name === 'Function' && t !== null && e.ancestors().includes(t))
                throw new Error('A function the Show Tree generates is the app\'s to write');
            if (e.name === 'Function' && e.parent === engine)
            {
                if (generated === null)
                    generated = this.generatedFunctionIds();
                if (generated.has(Number(e.attr('ID'))))
                    throw new Error(`Function ${e.attr('ID')} is generated by the Show Tree: the app writes it`);
            }
        }
    }

    /* The mark: ShowTree EditedBy="web" once the tree or a palette changed,
       so the app bakes the tree when it opens the file. */

    _noteChange(el, what)
    {
        if (this._marking)
            return;
        const engine = this.engine;
        let touches = false;
        for (let e = el; e !== null && e.name !== '#document'; e = e.parent)
        {
            if (e.name === 'ShowTree' && e.parent === engine)
                touches = true;
            if (e.name === 'Palette' && e.parent === engine)
                touches = true;
        }
        // A palette added to or taken from Engine.
        if (el === engine && (what === 'insert' || what === 'remove'))
            touches = touches || this._paletteCount !== this.palettes().length;
        this._paletteCount = this.palettes().length;
        if (touches)
            this.markWebEdited();
    }

    /** Same as markWebEdited(): edits made through this API set it by
        themselves; call it after anything done to the text some other way. */
    markTreeEdited()
    {
        this.markWebEdited();
    }

    markWebEdited()
    {
        const t = this.showTree();
        if (t === null || t.attr('EditedBy') === WEB_MARK)
            return;
        this._marking = true;
        try
        {
            t.setAttr('EditedBy', WEB_MARK);
        }
        finally
        {
            this._marking = false;
        }
    }

    /* Embedded fixture definitions (engine/src/showembedding.cpp) */

    embeddedDefinitions()
    {
        const em = this.workspace.child('Embedded');
        return em === null ? [] : em.childrenNamed('FixtureDefinition');
    }

    hasEmbeddedDefinition(manufacturer, model)
    {
        return this.embeddedDefinitions().some((d) => d.attr('Manufacturer') === manufacturer
                                                       && d.attr('Model') === model);
    }

    /** Carry a definition in the show, as ShowEmbedding::saveXML writes it:
        the .qxf's exact bytes in CDATA (base64 when CDATA can not hold them)
        and their SHA-256. A definition the show already has stays as it is.
        @param {{manufacturer: string, model: string, file: string, bytes: Uint8Array, sha256: string, embedded?: Date}} def */
    embedDefinition(def)
    {
        if (this.hasEmbeddedDefinition(def.manufacturer, def.model))
            return null;
        const when = (def.embedded || new Date()).toISOString().replace(/\.\d{3}Z$/, 'Z');
        const attrs = [['Manufacturer', def.manufacturer], ['Model', def.model], ['File', def.file],
                       ['SHA256', def.sha256], ['From', 'web'], ['Embedded', when]];
        let spec;
        const text = fitsCDATA(def.bytes);
        if (text !== null)
            spec = { name: 'FixtureDefinition', attrs, cdata: text };
        else
            spec = { name: 'FixtureDefinition', attrs: [...attrs, ['Encoding', 'base64']], text: toBase64(def.bytes) };
        let em = this.workspace.child('Embedded');
        if (em === null)
        {
            // Written before <Engine> (App::saveXML), after <Creator>.
            const creator = this.workspace.child('Creator');
            const engine = this.engine;
            const embSpec = { name: 'Embedded', children: [spec] };
            if (creator !== null)
                em = this.doc.insert(this.workspace, embSpec, { after: creator });
            else if (engine !== null)
                em = this.doc.insert(this.workspace, embSpec, { before: engine });
            else
                em = this.doc.insert(this.workspace, embSpec);
            return em.children[0];
        }
        const defs = em.childrenNamed('FixtureDefinition');
        if (defs.length > 0)
            return this.doc.insert(em, spec, { after: defs[defs.length - 1] });
        return em.children.length > 0 ? this.doc.insert(em, spec, { before: em.children[0] })
                                      : this.doc.insert(em, spec);
    }

    /* Saving */

    isModified()
    {
        return this.doc.isModified();
    }

    toBytes()
    {
        return this.doc.toBytes();
    }
}

/* showembedding.cpp fitsCDATA(): UTF-8 text with no "]]>", no CR and no
   control character but tab and LF. The text when it fits, else null. */
export function fitsCDATA(bytes)
{
    let s;
    try
    {
        s = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true }).decode(bytes);
    }
    catch (e)
    {
        return null;
    }
    if (s.includes(']]>') || s.includes('\r'))
        return null;
    for (let i = 0; i < s.length; i++)
    {
        const c = s.charCodeAt(i);
        if (c < 0x20 && c !== 10 && c !== 9)
            return null;
    }
    return s;
}

export function toBase64(bytes)
{
    let bin = '';
    for (let i = 0; i < bytes.length; i += 0x8000)
        bin += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
    return btoa(bin);
}

export async function sha256Hex(bytes)
{
    const d = await crypto.subtle.digest('SHA-256', bytes);
    return Array.from(new Uint8Array(d), (b) => b.toString(16).padStart(2, '0')).join('');
}
