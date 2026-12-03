/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/sw.js -- the offline cache. tools/build.mjs fills in the
  page's version, the library's version and the list of the page's files.

  A new page version installs beside the old one and waits: the open page
  keeps its own files (no mix of versions) until the person takes the new
  one (app.js asks, then reloads). Fetched definitions stay cached across
  page versions; only a new library starts them afresh.
*/
const VERSION = '__VERSION__';
const LIBRARY = '__LIBRARY__';
const SHELL = __PRECACHE__;
const CACHE = `qlcconsole-web-${VERSION}`;
const DEFS = `qlcconsole-web-defs-${LIBRARY}`;

self.addEventListener('install', (ev) => {
    // From the network, never the browser's HTTP cache: an old file under
    // a new version's name would be kept for good.
    ev.waitUntil(caches.open(CACHE).then((c) => c.addAll(SHELL.map((u) => new Request(u, { cache: 'reload' })))));
});

self.addEventListener('activate', (ev) => {
    ev.waitUntil(caches.keys().then((keys) => Promise.all(
        keys.filter((k) => k.startsWith('qlcconsole-web-') && k !== CACHE && k !== DEFS)
            .map((k) => caches.delete(k)))));
});

// The page asks for the new version (app.js) once the person agrees.
self.addEventListener('message', (ev) => {
    if (ev.data === 'take-new-version')
        self.skipWaiting();
});

// The shell from this version's cache; a definition, once fetched, kept.
self.addEventListener('fetch', (ev) => {
    const req = ev.request;
    if (req.method !== 'GET' || new URL(req.url).origin !== location.origin)
        return;
    const isDef = new URL(req.url).pathname.includes('/fixtures/defs/');
    ev.respondWith((async () => {
        const cache = await caches.open(isDef ? DEFS : CACHE);
        const hit = await cache.match(req, { ignoreSearch: true });
        if (hit)
            return hit;
        const res = await fetch(req);
        if (res.ok && isDef)
            cache.put(req, res.clone());
        return res;
    })());
});
