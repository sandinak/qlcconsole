/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/xmldoc.js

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
  An XML document that edits in place (docs/design/WEB_EDITOR.md).

  The file's text is kept as it came. A light tokenizer finds every element
  and remembers where its pieces are in that text (the start tag, each
  attribute's value, the content, the end tag). An edit replaces only the
  characters it means to change -- one attribute value, one element's
  content, one element's whole range -- and shifts the remembered offsets
  after it. Nothing is ever re-serialized from a model, so whatever the page
  does not edit (whitespace, attribute order, entities, CDATA, comments,
  elements it has never heard of) is written back byte for byte.

  Bytes: the file is decoded as UTF-8 (fatal on a bad sequence, the BOM
  kept) and, unless something changed, save() hands back the very bytes
  that were opened. After an edit the text is encoded again: for valid
  UTF-8 that gives the same bytes for every untouched character.
*/

const START_LIKE = ['start', 'closeStart'];
const END_LIKE = ['end', 'openEnd', 'nameEnd'];

export class XmlError extends Error
{
    constructor(message, text, offset)
    {
        let line = 1;
        if (text !== undefined && offset !== undefined)
            for (let i = 0; i < offset && i < text.length; i++)
                if (text.charCodeAt(i) === 10)
                    line++;
        super(offset !== undefined ? `${message} (line ${line})` : message);
        this.name = 'XmlError';
        this.line = line;
    }
}

/* Entities */

export function decodeEntities(s)
{
    if (s.indexOf('&') < 0)
        return s;
    return s.replace(/&(#x[0-9a-fA-F]+|#[0-9]+|lt|gt|amp|quot|apos);/g, (m, e) => {
        switch (e)
        {
            case 'lt': return '<';
            case 'gt': return '>';
            case 'amp': return '&';
            case 'quot': return '"';
            case 'apos': return "'";
        }
        const cp = e[1] === 'x' ? parseInt(e.slice(2), 16) : parseInt(e.slice(1), 10);
        if (!isXmlChar(cp))
            throw new XmlError(`${m} is not a character XML can hold`);
        return String.fromCodePoint(cp);
    });
}

/* XML 1.0 Char: tab, LF, CR, U+0020-D7FF, E000-FFFD, 10000-10FFFF. */
function isXmlChar(cp)
{
    return cp === 0x9 || cp === 0xA || cp === 0xD || (cp >= 0x20 && cp <= 0xD7FF)
        || (cp >= 0xE000 && cp <= 0xFFFD) || (cp >= 0x10000 && cp <= 0x10FFFF);
}

/** What a page writes into the file: the characters XML 1.0 can not hold
    (control characters but tab, LF and CR; U+FFFE, U+FFFF) are dropped, a
    lone surrogate becomes U+FFFD -- QXmlStreamReader would refuse the show. */
export function cleanText(s)
{
    return String(s)
        .replace(/[\uD800-\uDBFF](?![\uDC00-\uDFFF])|(?<![\uD800-\uDBFF])[\uDC00-\uDFFF]/g, '\uFFFD')
        .replace(/[\u0000-\u0008\u000B\u000C\u000E-\u001F\uFFFE\uFFFF]/g, '');
}

/* As QXmlStreamWriter writes them. */
export function escapeAttr(s)
{
    return cleanText(s).replace(/[&<>"\n\r\t]/g, (c) => {
        switch (c)
        {
            case '&': return '&amp;';
            case '<': return '&lt;';
            case '>': return '&gt;';
            case '"': return '&quot;';
            case '\n': return '&#10;';
            case '\r': return '&#13;';
            default: return '&#9;';
        }
    });
}

export function escapeText(s)
{
    return cleanText(s).replace(/[&<>\r]/g, (c) => {
        switch (c)
        {
            case '&': return '&amp;';
            case '<': return '&lt;';
            case '>': return '&gt;';
            default: return '&#13;';
        }
    });
}

function isNameChar(c)
{
    // Anything that ends a name: whitespace, '/', '>', '='.
    return !(c === ' ' || c === '\n' || c === '\t' || c === '\r' || c === '/' || c === '>' || c === '=');
}

function isSpace(c)
{
    return c === ' ' || c === '\n' || c === '\t' || c === '\r';
}

/* One element. Offsets are into XmlDoc.text:
     start       '<' of the start tag
     nameEnd     just after the tag name
     openEnd     just after the start tag's '>'
     closeStart  '<' of the end tag (== openEnd .. for a self-closing one: end)
     end         just after the element
   attrs: { name, start, valueStart, valueEnd, end } -- valueStart/valueEnd
   bound the raw value inside its quotes, end is just after the quote. */
export class XElement
{
    constructor(doc, name)
    {
        this.doc = doc;
        this.name = name;
        this.parent = null;
        this.children = [];
        this.attrs = [];
        this.selfClosing = false;
        this.start = this.nameEnd = this.openEnd = this.closeStart = this.end = 0;
    }

    /* Reading */

    /** The element's whole text as it is in the file. */
    raw()
    {
        return this.doc.text.slice(this.start, this.end);
    }

    attr(name)
    {
        const a = this.attrs.find((x) => x.name === name);
        return a === undefined ? null : this.doc._attrValue(a);
    }

    hasAttr(name)
    {
        return this.attrs.some((x) => x.name === name);
    }

    attrNames()
    {
        return this.attrs.map((a) => a.name);
    }

    child(name)
    {
        return this.children.find((c) => c.name === name) || null;
    }

    childrenNamed(name)
    {
        return this.children.filter((c) => c.name === name);
    }

    /** Every element under this one, depth first, in file order. */
    *descendants(name)
    {
        for (const c of this.children)
        {
            if (name === undefined || c.name === name)
                yield c;
            yield* c.descendants(name);
        }
    }

    /** The decoded text content (CDATA included, comments and child
        elements' markup left out). */
    text()
    {
        if (this.selfClosing)
            return '';
        return this.doc._decodeContent(this.openEnd, this.closeStart);
    }

    /** A child's text, or null when there is no such child. */
    childText(name)
    {
        const c = this.child(name);
        return c === null ? null : c.text();
    }

    ancestors()
    {
        const out = [];
        for (let p = this.parent; p !== null && p.name !== '#document'; p = p.parent)
            out.push(p);
        return out;
    }

    /* Editing (all through the document, which keeps the offsets) */

    setAttr(name, value)
    {
        this.doc.setAttr(this, name, value);
        return this;
    }

    removeAttr(name)
    {
        this.doc.removeAttr(this, name);
        return this;
    }

    setText(value)
    {
        this.doc.setText(this, value);
        return this;
    }

    setChildText(name, value)
    {
        const c = this.child(name);
        if (c !== null)
            c.setText(value);
        else
            this.doc.insert(this, { name, text: value });
        return this;
    }

    remove()
    {
        this.doc.remove(this);
    }
}

/* The tokenizer: every element in text[from, to), attached under parent.
   Throws XmlError on anything that is not well-formed. */
function parseRange(doc, from, to, parent)
{
    const text = doc.text;
    const stack = [parent];
    const top = () => stack[stack.length - 1];
    let i = from;
    const made = [];
    while (i < to)
    {
        const lt = text.indexOf('<', i);
        if (lt < 0 || lt >= to)
            break;
        if (text.startsWith('<!--', lt))
        {
            const e = text.indexOf('-->', lt + 4);
            if (e < 0)
                throw new XmlError('A comment is not closed', text, lt);
            i = e + 3;
            continue;
        }
        if (text.startsWith('<![CDATA[', lt))
        {
            const e = text.indexOf(']]>', lt + 9);
            if (e < 0)
                throw new XmlError('A CDATA section is not closed', text, lt);
            i = e + 3;
            continue;
        }
        if (text.startsWith('<?', lt))
        {
            const e = text.indexOf('?>', lt + 2);
            if (e < 0)
                throw new XmlError('A processing instruction is not closed', text, lt);
            i = e + 2;
            continue;
        }
        if (text.startsWith('<!', lt))
        {
            // <!DOCTYPE ...> with an optional [internal subset] and quoted strings
            let j = lt + 2, depth = 0, q = null;
            for (; j < to; j++)
            {
                const c = text[j];
                if (q !== null)
                {
                    if (c === q)
                        q = null;
                }
                else if (depth > 0 && text.startsWith('<!--', j))
                {
                    const ce = text.indexOf('-->', j + 4);
                    if (ce < 0 || ce >= to)
                        throw new XmlError('A comment is not closed', text, j);
                    j = ce + 2;
                }
                else if (c === '"' || c === "'")
                    q = c;
                else if (c === '[')
                    depth++;
                else if (c === ']')
                    depth--;
                else if (c === '>' && depth <= 0)
                    break;
            }
            if (j >= to)
                throw new XmlError('A declaration is not closed', text, lt);
            i = j + 1;
            continue;
        }
        if (text[lt + 1] === '/')
        {
            let j = lt + 2;
            while (j < to && isNameChar(text[j]))
                j++;
            const name = text.slice(lt + 2, j);
            const gt = text.indexOf('>', j);
            if (gt < 0 || gt >= to)
                throw new XmlError(`The end tag </${name}> is not closed`, text, lt);
            const el = top();
            if (el === parent || el.name !== name)
                throw new XmlError(`</${name}> does not match <${el === parent ? '' : el.name}>`, text, lt);
            el.closeStart = lt;
            el.end = gt + 1;
            stack.pop();
            i = gt + 1;
            continue;
        }

        // A start tag
        let j = lt + 1;
        while (j < to && isNameChar(text[j]))
            j++;
        const el = new XElement(doc, text.slice(lt + 1, j));
        if (el.name.length === 0)
            throw new XmlError('A tag without a name', text, lt);
        el.start = lt;
        el.nameEnd = j;
        for (;;)
        {
            while (j < to && isSpace(text[j]))
                j++;
            if (j >= to)
                throw new XmlError(`<${el.name}> is not closed`, text, lt);
            if (text[j] === '/')
            {
                if (text[j + 1] !== '>')
                    throw new XmlError(`A stray '/' in <${el.name}>`, text, j);
                el.selfClosing = true;
                el.openEnd = el.closeStart = el.end = j + 2;
                break;
            }
            if (text[j] === '>')
            {
                el.openEnd = j + 1;
                break;
            }
            const aStart = j;
            while (j < to && isNameChar(text[j]))
                j++;
            const aName = text.slice(aStart, j);
            while (j < to && isSpace(text[j]))
                j++;
            if (text[j] !== '=' || aName.length === 0)
                throw new XmlError(`A broken attribute in <${el.name}>`, text, aStart);
            j++;
            while (j < to && isSpace(text[j]))
                j++;
            const q = text[j];
            if (q !== '"' && q !== "'")
                throw new XmlError(`The attribute ${aName} of <${el.name}> is not quoted`, text, j);
            const ve = text.indexOf(q, j + 1);
            if (ve < 0 || ve >= to)
                throw new XmlError(`The attribute ${aName} of <${el.name}> is not closed`, text, j);
            el.attrs.push({ name: aName, start: aStart, valueStart: j + 1, valueEnd: ve, end: ve + 1 });
            j = ve + 1;
        }
        const p = top();
        el.parent = p;
        p.children.push(el);
        if (p === parent)
            made.push(el);
        if (!el.selfClosing)
            stack.push(el);
        i = el.openEnd;
    }
    if (stack.length > 1)
        throw new XmlError(`<${top().name}> is not closed`, text, top().start);
    return made;
}

/* Serializing new elements (only what the page adds is ever serialized).
   spec: { name, attrs: [[k, v], ...] or { k: v }, text, children: [spec] } */
function attrList(attrs)
{
    if (attrs === undefined || attrs === null)
        return [];
    if (Array.isArray(attrs))
        return attrs;
    return Object.entries(attrs);
}

const NAME = /^[A-Za-z_][A-Za-z0-9_.-]*$/;

export function checkName(n, what = 'name')
{
    if (typeof n !== 'string' || !NAME.test(n))
        throw new XmlError(`${JSON.stringify(n)} is not a valid ${what}`);
    return n;
}

export function serialize(spec, indent, unit, nl)
{
    if (typeof spec === 'string')
        return spec;
    let s = '<' + checkName(spec.name, 'element name');
    for (const [k, v] of attrList(spec.attrs))
        if (v !== undefined && v !== null)
            s += ` ${checkName(k, 'attribute name')}="${escapeAttr(v)}"`;
    const kids = spec.children || [];
    if (kids.length > 0)
    {
        s += '>';
        for (const k of kids)
            s += nl + indent + unit + serialize(k, indent + unit, unit, nl);
        return s + nl + indent + `</${spec.name}>`;
    }
    if (spec.cdata !== undefined)
    {
        if (String(spec.cdata).includes(']]>'))
            throw new XmlError('CDATA can not hold "]]>"');
        return s + `><![CDATA[${spec.cdata}]]></${spec.name}>`;
    }
    if (spec.text !== undefined && spec.text !== null && String(spec.text).length > 0)
        return s + '>' + escapeText(spec.text) + `</${spec.name}>`;
    return s + '/>';
}

export class XmlDoc
{
    /** @param {Uint8Array|ArrayBuffer|string} input */
    constructor(input)
    {
        if (typeof input === 'string')
        {
            this.bytes = null;
            this.text = input;
        }
        else
        {
            this.bytes = input instanceof Uint8Array ? input : new Uint8Array(input);
            try
            {
                this.text = new TextDecoder('utf-8', { fatal: true, ignoreBOM: true }).decode(this.bytes);
            }
            catch (e)
            {
                throw new XmlError('The file is not UTF-8 text');
            }
        }
        this.original = this.text;
        this.modified = false;
        this.listeners = [];
        this.guards = [];
        this.changes = [];      // { o0, o1, c0, c1 }: original [o0,o1) is now [c0,c1)
        this.document = new XElement(this, '#document');
        this.document.end = this.text.length;
        parseRange(this, 0, this.text.length, this.document);
        const roots = this.document.children;
        if (roots.length !== 1)
            throw new XmlError(roots.length === 0 ? 'No root element' : 'More than one root element');
        this.root = roots[0];
        this.newline = this.text.indexOf('\r\n') >= 0 ? '\r\n' : '\n';
        this.unit = this._detectUnit();
    }

    /** Called with (element, what) after each change: what is 'attr',
        'text', 'insert' (element = the parent) or 'remove' (the parent). */
    onChange(fn)
    {
        this.listeners.push(fn);
    }

    /** Called with (element, what, spec) before each change; a guard that
        throws stops it (nothing is changed). what: 'attr' (spec = { attr,
        value }, value null when it is removed), 'text',
        'insert' (element = the parent, spec = the new element) or 'remove'
        (element = the one going). */
    onBeforeChange(fn)
    {
        this.guards.push(fn);
    }

    _guard(el, what, spec)
    {
        for (const fn of this.guards)
            fn(el, what, spec);
    }

    /** The file's text now. */
    serialize()
    {
        return this.text;
    }

    /** The file's bytes now: the opened bytes themselves when nothing
        changed. */
    toBytes()
    {
        if (this.text === this.original && this.bytes !== null)
            return this.bytes;
        return new TextEncoder().encode(this.text);
    }

    isModified()
    {
        return this.text !== this.original;
    }

    /* Indentation: the whitespace in front of an element on its line, and
       the file's step (the root's first child's indent less the root's). */
    indentOf(el)
    {
        let i = el.start;
        while (i > 0 && (this.text[i - 1] === ' ' || this.text[i - 1] === '\t'))
            i--;
        if (i === 0 || this.text[i - 1] === '\n')
            return this.text.slice(i, el.start);
        return null;     // not first on its line
    }

    _detectUnit()
    {
        for (const el of this.root.descendants())
        {
            const p = el.parent;
            const a = this.indentOf(el), b = p === this.root ? (this.indentOf(p) || '') : this.indentOf(p);
            if (a !== null && b !== null && a.length > b.length && a.startsWith(b))
                return a.slice(b.length);
        }
        return ' ';
    }

    childIndent(parent)
    {
        for (const c of parent.children)
        {
            const ind = this.indentOf(c);
            if (ind !== null)
                return ind;
        }
        return (this.indentOf(parent) || '') + this.unit;
    }

    /* Raw reading helpers */

    _attrValue(a)
    {
        // Attribute value normalization: a literal tab, CR or LF reads as a space.
        const raw = this.text.slice(a.valueStart, a.valueEnd).replace(/\r\n|[\t\n\r]/g, ' ');
        return decodeEntities(raw);
    }

    _decodeContent(from, to)
    {
        const t = this.text;
        let out = '';
        let i = from;
        while (i < to)
        {
            const lt = t.indexOf('<', i);
            const stop = lt < 0 || lt >= to ? to : lt;
            out += decodeEntities(t.slice(i, stop).replace(/\r\n?/g, '\n'));
            if (stop >= to)
                break;
            if (t.startsWith('<![CDATA[', stop))
            {
                const e = t.indexOf(']]>', stop + 9);
                out += t.slice(stop + 9, e).replace(/\r\n?/g, '\n');
                i = e + 3;
            }
            else if (t.startsWith('<!--', stop))
                i = t.indexOf('-->', stop + 4) + 3;
            else if (t.startsWith('<?', stop))
                i = t.indexOf('?>', stop + 2) + 2;
            else
            {
                // a child element: skip it whole
                const c = this._elementAt(stop);
                i = c !== null ? c.end : t.indexOf('>', stop) + 1;
            }
        }
        return out;
    }

    _elementAt(offset)
    {
        const find = (el) => {
            for (const c of el.children)
            {
                if (c.start === offset)
                    return c;
                if (c.start < offset && offset < c.end)
                    return find(c);
            }
            return null;
        };
        return find(this.document);
    }

    /* The one way the text changes: replace [s, e) with str, then move every
       remembered offset after it. A start-like offset at e moves (what
       follows the change), an end-like one at e stays (what precedes it). */
    _splice(s, e, str)
    {
        this._track(s, e, str.length);
        this.text = this.text.slice(0, s) + str + this.text.slice(e);
        const delta = str.length - (e - s);
        if (delta === 0)
            return;
        const shift = (el) => {
            for (const f of START_LIKE)
                if (el[f] >= e)
                    el[f] += delta;
            for (const f of END_LIKE)
                if (el[f] > e)
                    el[f] += delta;
            if (el.selfClosing)
                el.closeStart = el.end;     // it has no end tag: never apart from end
            for (const a of el.attrs)
            {
                if (a.start >= e)
                    a.start += delta;
                if (a.valueStart >= e)
                    a.valueStart += delta;
                if (a.valueEnd > e)
                    a.valueEnd += delta;
                if (a.end > e)
                    a.end += delta;
            }
            for (const c of el.children)
                if (c.end >= s)
                    shift(c);
        };
        shift(this.document);
    }

    /* Which ranges of the original text changed, kept merged: a splice of
       current [s, e) widens to every change it touches. */
    _track(s, e, len)
    {
        const toOrig = (x) => {
            let d = 0;
            for (const c of this.changes)
            {
                if (c.c1 <= x)
                    d = c.o1 - c.c1;
                else
                    break;
            }
            return x + d;
        };
        let c0 = s, c1 = e;
        const merging = [];
        const keep = [];
        for (const c of this.changes)
        {
            if (c.c1 < s || c.c0 > e)
                keep.push(c);
            else
                merging.push(c);     // overlapping or touching: one change
        }
        // The splice's own ends map to the original text only when they are
        // outside every change they join; inside one, that change's ends rule.
        let o0 = Infinity, o1 = -Infinity;
        const first = merging.length > 0 ? Math.min(...merging.map((c) => c.c0)) : Infinity;
        const last = merging.length > 0 ? Math.max(...merging.map((c) => c.c1)) : -Infinity;
        for (const c of merging)
        {
            o0 = Math.min(o0, c.o0);
            o1 = Math.max(o1, c.o1);
            c0 = Math.min(c0, c.c0);
            c1 = Math.max(c1, c.c1);
        }
        if (merging.length === 0 || s < first)
            o0 = Math.min(o0, toOrig(s));
        if (merging.length === 0 || e > last)
            o1 = Math.max(o1, toOrig(e));
        const delta = len - (e - s);
        const merged = { o0, o1, c0, c1: c1 + delta };
        const out = [];
        for (const c of keep)
            out.push(c.c0 > e ? { o0: c.o0, o1: c.o1, c0: c.c0 + delta, c1: c.c1 + delta } : c);
        out.push(merged);
        out.sort((a, b) => a.c0 - b.c0);
        this.changes = out;
    }

    /** The changes as UTF-8 byte ranges: [{ in: [a, b], out: [c, d] }], the
        original file's [a, b) replaced by the saved file's [c, d), in order;
        every other byte is the same. */
    changedByteRanges()
    {
        const enc = new TextEncoder();
        const b = (t, i) => enc.encode(t.slice(0, i)).length;
        return this.changes.map((c) => ({ in: [b(this.original, c.o0), b(this.original, c.o1)],
                                          out: [b(this.text, c.c0), b(this.text, c.c1)] }));
    }

    _attached(el)
    {
        let e = el;
        while (e !== null && e !== this.document)
            e = e.parent;
        if (e !== this.document)
            throw new Error(`<${el.name}> is no longer in the file (it was removed)`);
    }

    _changed(el, what)
    {
        for (const fn of this.listeners)
            fn(el, what);
    }

    /* Editing */

    setAttr(el, name, value)
    {
        this._attached(el);
        checkName(name, 'attribute name');
        value = cleanText(value);
        const a = el.attrs.find((x) => x.name === name);
        if (a !== undefined && this._attrValue(a) === value)
            return;
        this._guard(el, 'attr', { attr: name, value });
        if (a !== undefined)
        {
            // Keep the file's quote character.
            const q = this.text[a.valueEnd];
            let v = escapeAttr(value);
            if (q === "'")
                v = v.replace(/&quot;/g, '"').replace(/'/g, '&apos;');
            const vs = a.valueStart, ve = a.valueEnd;
            this._splice(vs, ve, v);
            // An empty value (vs == ve) is a point _splice moves past: put it back.
            a.valueStart = vs;
            a.valueEnd = vs + v.length;
            a.end = a.valueEnd + 1;
        }
        else
        {
            const at = el.attrs.length > 0 ? el.attrs[el.attrs.length - 1].end : el.nameEnd;
            const ins = ` ${name}="${escapeAttr(value)}"`;
            this._splice(at, at, ins);
            el.attrs.push({ name, start: at + 1, valueStart: at + name.length + 3,
                            valueEnd: at + ins.length - 1, end: at + ins.length });
        }
        this._changed(el, 'attr');
    }

    removeAttr(el, name)
    {
        this._attached(el);
        const idx = el.attrs.findIndex((x) => x.name === name);
        if (idx < 0)
            return;
        this._guard(el, 'attr', { attr: name, value: null });
        const a = el.attrs[idx];
        let s = a.start;
        while (s > el.nameEnd && isSpace(this.text[s - 1]))
            s--;
        el.attrs.splice(idx, 1);
        this._splice(s, a.end, '');
        this._changed(el, 'attr');
    }

    /* Open a self-closing element so it can hold content: <X a="1"/> becomes
       <X a="1"></X> (the whitespace before the '/' kept). */
    _open(el)
    {
        if (!el.selfClosing)
            return;
        const slash = el.openEnd - 2;
        const ins = `></${el.name}>`;
        this._splice(slash, el.openEnd, ins);
        el.selfClosing = false;
        el.openEnd = slash + 1;
        el.closeStart = el.openEnd;
        el.end = slash + ins.length;
    }

    setText(el, value)
    {
        this._attached(el);
        if (el.children.length > 0)
            throw new Error(`<${el.name}> holds elements: its text can not be set`);
        if (!el.selfClosing && this.text.slice(el.openEnd, el.closeStart).includes('<'))
            throw new Error(`<${el.name}> holds a comment, CDATA or an instruction: its text is not set over it`);
        value = cleanText(value);
        if (el.text() === value)
            return;
        this._guard(el, 'text');
        this._open(el);
        const v = escapeText(value);
        const s = el.openEnd, e = el.closeStart;
        this._splice(s, e, v);      // closeStart and end move with it
        this._changed(el, 'text');
    }

    /** Insert a new element (a spec or raw XML text) into parent, in the
        file's own indentation: after `after`, before `before`, or last.
        Returns the new element. */
    insert(parent, spec, where = {})
    {
        this._attached(parent);
        for (const w of [where.before, where.after])
            if (w !== undefined && w !== null && w.parent !== parent)
                throw new Error('insert: "before"/"after" is not a child of the parent');
        const indent = this.childIndent(parent);
        const nl = this.newline;
        const xml = serialize(spec, indent, this.unit, nl);
        // The new XML on its own first: one well-formed element and nothing
        // else, or nothing is changed.
        let alone;
        try
        {
            alone = new XmlDoc(xml);
        }
        catch (e)
        {
            throw new Error(`insert: the new XML is not one well-formed element (${e.message})`);
        }
        if (alone.root.start !== 0 || alone.root.end !== xml.length)
            throw new Error('insert: the new XML must be exactly one element, nothing around it');
        this._guard(parent, 'insert', typeof spec === 'string' ? alone.root : spec);
        if (!parent.selfClosing && parent.children.length === 0
            && this.text.slice(parent.openEnd, parent.closeStart).trim().length > 0)
            throw new Error(`<${parent.name}> holds text: an element can not go in it`);
        const kids = parent.children;
        let at, str, offsetInStr, index;
        if (where.before)
        {
            index = kids.indexOf(where.before);
            if (index < 0)
                throw new Error('insert: "before" is not a child of the parent');
            at = where.before.start;
            const own = this.indentOf(where.before);
            str = xml + (own !== null ? nl + own : '');
            offsetInStr = 0;
        }
        else
        {
            const prev = where.after || (kids.length > 0 ? kids[kids.length - 1] : null);
            if (prev !== null && prev !== undefined)
            {
                index = kids.indexOf(prev);
                if (index < 0)
                    throw new Error('insert: "after" is not a child of the parent');
                index++;
                at = prev.end;
                const own = this.indentOf(prev);
                const ind = own !== null ? own : indent;
                str = nl + ind + serialize(spec, ind, this.unit, nl);
                offsetInStr = nl.length + ind.length;
            }
            else
            {
                // No children yet: the content becomes newline, indent, the
                // element, newline, the parent's indent.
                this._open(parent);
                index = 0;
                const pIndent = this.indentOf(parent) || '';
                at = parent.openEnd;
                str = nl + indent + xml + nl + pIndent;
                offsetInStr = nl.length + indent.length;
                this._splice(at, parent.closeStart, str);   // closeStart and end move with it
                const made = this._parseInserted(parent, at + offsetInStr, at + offsetInStr + xml.length, index);
                this._changed(parent, 'insert');
                return made;
            }
        }
        this._splice(at, at, str);
        const from = at + offsetInStr;
        const len = where.before ? xml.length : str.length - offsetInStr;
        const made = this._parseInserted(parent, from, from + len, index);
        this._changed(parent, 'insert');
        return made;
    }

    _parseInserted(parent, from, to, index)
    {
        const tmp = new XElement(this, '#fragment');
        const made = parseRange(this, from, to, tmp);
        if (made.length !== 1)
            throw new Error('insert: the new XML must be exactly one element');
        const el = made[0];
        el.parent = parent;
        parent.children.splice(index, 0, el);
        return el;
    }

    /** Remove an element and the line it stood on (its indentation and the
        line break before it), nothing else. */
    remove(el)
    {
        this._attached(el);
        const parent = el.parent;
        if (parent === null || parent === this.document)
            throw new Error('The root element can not be removed');
        this._guard(el, 'remove');
        let s = el.start;
        while (s > parent.openEnd && (this.text[s - 1] === ' ' || this.text[s - 1] === '\t'))
            s--;
        if (s > parent.openEnd && this.text[s - 1] === '\n')
        {
            s--;
            if (s > parent.openEnd && this.text[s - 1] === '\r')
                s--;
        }
        else
            s = el.start;    // not alone on its line: only the element goes
        parent.children.splice(parent.children.indexOf(el), 1);
        el.parent = null;
        this._splice(s, el.end, '');
        this._changed(parent, 'remove');
    }
}
