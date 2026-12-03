#!/usr/bin/env node
/*
  Q Light Controller Plus - qlcconsole
  webeditor/tools/serve.mjs -- serves webeditor/dist on http://localhost:8080
  to try the page (a service worker needs http(s), not file://).

    node webeditor/tools/serve.mjs [--port 8080] [--dir webeditor/dist]
*/

import { createServer } from 'node:http';
import { readFile, stat } from 'node:fs/promises';
import { join, extname, normalize, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const args = process.argv.slice(2);
const opt = (n, d) => { const i = args.indexOf(n); return i >= 0 ? args[i + 1] : d; };
const root = opt('--dir', join(dirname(fileURLToPath(import.meta.url)), '..', 'dist'));
const port = Number(opt('--port', 8080));
const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css',
                '.json': 'application/json', '.svg': 'image/svg+xml', '.webmanifest': 'application/manifest+json',
                '.gz': 'application/gzip', '.png': 'image/png' };

createServer(async (req, res) => {
    let p = decodeURIComponent(new URL(req.url, 'http://x').pathname);
    if (p.endsWith('/'))
        p += 'index.html';
    const file = normalize(join(root, p));
    if (!file.startsWith(normalize(root)))
    {
        res.writeHead(403).end();
        return;
    }
    try
    {
        if (!(await stat(file)).isFile())
            throw new Error();
        res.writeHead(200, { 'Content-Type': TYPES[extname(file)] || 'application/octet-stream' });
        res.end(await readFile(file));
    }
    catch (e)
    {
        res.writeHead(404).end('not found');
    }
}).listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}/ (serving ${root})`));
