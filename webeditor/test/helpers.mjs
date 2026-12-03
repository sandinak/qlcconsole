// Shared by the webeditor node tests.
import { readdirSync, readFileSync, existsSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { XmlDoc } from '../src/xmldoc.js';

export const REPO = join(dirname(fileURLToPath(import.meta.url)), '..', '..');

/** Every show file the I/O layer must round-trip: test-workspaces/*.qlcc
    and *.qxw, resources/samples/*.qxw. */
export function sampleShows()
{
    const out = [];
    for (const [dir, exts] of [['test-workspaces', ['.qlcc', '.qxw']], ['resources/samples', ['.qxw', '.qlcc']]])
    {
        const d = join(REPO, dir);
        if (!existsSync(d))
            continue;
        for (const f of readdirSync(d).sort())
            if (exts.some((e) => f.endsWith(e)))
                out.push(join(d, f));
    }
    return out;
}

export function readBytes(path)
{
    return new Uint8Array(readFileSync(path));
}

/** The offsets an edited document keeps must be the ones a fresh parse of
    its text finds. Returns the first difference, or null. */
export function offsetsDiffer(doc)
{
    const fresh = new XmlDoc(doc.text);
    const cmp = (a, b, path) => {
        if (a.name !== b.name)
            return `${path}: name ${a.name} vs ${b.name}`;
        for (const f of ['start', 'nameEnd', 'openEnd', 'closeStart', 'end', 'selfClosing'])
            if (a[f] !== b[f])
                return `${path}/${a.name}: ${f} ${a[f]} vs ${b[f]}`;
        if (a.attrs.length !== b.attrs.length)
            return `${path}/${a.name}: ${a.attrs.length} attributes vs ${b.attrs.length}`;
        for (let i = 0; i < a.attrs.length; i++)
            for (const f of ['name', 'start', 'valueStart', 'valueEnd', 'end'])
                if (a.attrs[i][f] !== b.attrs[i][f])
                    return `${path}/${a.name}@${a.attrs[i].name}: ${f} ${a.attrs[i][f]} vs ${b.attrs[i][f]}`;
        if (a.children.length !== b.children.length)
            return `${path}/${a.name}: ${a.children.length} children vs ${b.children.length}`;
        for (let i = 0; i < a.children.length; i++)
        {
            if (a.children[i].parent !== a)
                return `${path}/${a.name}: child ${i} has the wrong parent`;
            const d = cmp(a.children[i], b.children[i], `${path}/${a.name}`);
            if (d !== null)
                return d;
        }
        return null;
    };
    return cmp(doc.root, fresh.root, '');
}
