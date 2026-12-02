/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/sw.js -- the offline cache. tools/build.mjs fills in the
  version and the list of the page's own files.
*/
const VERSION = '__VERSION__';
const SHELL = __PRECACHE__;
const CACHE = `qlcconsole-web-${VERSION}`;
const DEFS = `qlcconsole-web-defs-${VERSION}`;   // a new library, a new cache

self.addEventListener('install', (ev) => {
    ev.waitUntil(caches.open(CACHE).then((c) => c.addAll(SHELL)).then(() => self.skipWaiting()));
});

self.addEventListener('activate', (ev) => {
    ev.waitUntil(caches.keys().then((keys) => Promise.all(
        keys.filter((k) => k !== CACHE && k !== DEFS).map((k) => caches.delete(k))))
        .then(() => self.clients.claim()));
});

// The shell from its cache; a definition, once fetched, kept for offline.
self.addEventListener('fetch', (ev) => {
    const req = ev.request;
    if (req.method !== 'GET' || new URL(req.url).origin !== location.origin)
        return;
    const isDef = req.url.includes('/fixtures/defs/');
    ev.respondWith((async () => {
        const hit = await caches.match(req, { ignoreSearch: true });
        if (hit)
            return hit;
        const res = await fetch(req);
        if (res.ok && isDef)
            (await caches.open(DEFS)).put(req, res.clone());
        return res;
    })());
});
