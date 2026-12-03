// A very small DOM, enough to draw the editing pages under node and press
// their buttons: elements, text, attributes, events, a find helper.
export class El
{
    constructor(tag)
    {
        this.tagName = tag.toUpperCase();
        this.children = [];
        this.attrs = {};
        this.listeners = {};
        this.className = '';
        this.value = '';
        this.checked = false;
        this.disabled = false;
        this.selected = false;
        this.hidden = false;
        this._text = '';
    }

    get textContent()
    {
        return this._text + this.children.map((c) => (typeof c === 'string' ? c : c.textContent)).join('');
    }

    set textContent(v)
    {
        this.children = [];
        this._text = String(v);
    }

    append(...nodes)
    {
        for (const n of nodes)
        {
            // What a real append would turn into "[object ...]" is a bug.
            if (typeof n !== 'string' && !(n instanceof El))
                throw new Error(`append of ${Object.prototype.toString.call(n)}`);
            this.children.push(n);
        }
    }

    replaceChildren(...nodes)
    {
        this.children = [];
        this._text = '';
        this.append(...nodes);
    }

    setAttribute(k, v) { this.attrs[k] = String(v); }
    getAttribute(k) { return this.attrs[k] === undefined ? null : this.attrs[k]; }
    addEventListener(t, f) { (this.listeners[t] = this.listeners[t] || []).push(f); }

    dispatch(type, extra = {})
    {
        const ev = { type, target: this, preventDefault() {}, ...extra };
        for (const f of this.listeners[type] || [])
            f(ev);
    }

    click() { if (!this.disabled) this.dispatch('click'); }

    all(pred, out = [])
    {
        for (const c of this.children)
            if (typeof c !== 'string')
            {
                if (pred(c))
                    out.push(c);
                c.all(pred, out);
            }
        return out;
    }

    find(pred) { return this.all(pred)[0] || null; }
    byLabel(label) { return this.all((e) => e.attrs['aria-label'] === label); }
    byKey(key) { return this.find((e) => e.attrs['data-key'] === key); }
    keys(prefix) { return this.all((e) => e.attrs.role === 'treeitem' && e.attrs['data-key'].startsWith(prefix)).map((e) => e.attrs['data-key']); }
    button(text) { return this.find((e) => e.tagName === 'BUTTON' && e.textContent === text); }
    selRow() { return this.find((e) => e.attrs.role === 'treeitem' && e.attrs['aria-selected'] === 'true'); }
}

export function installDom()
{
    globalThis.document = { createElement: (t) => new El(t) };
    globalThis.window = { confirm: () => true, prompt: () => null };
    return globalThis.window;
}
