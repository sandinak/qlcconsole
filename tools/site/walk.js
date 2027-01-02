// A visitor's walk of the site, before it is published (tools/site/README.md,
// "Before every publish"). It opens every menu and submenu, then every page
// it is given, at desktop and phone width, and saves a picture of each with a
// contact sheet (index.html) for someone who didn't write the change to read.
//
//   node tools/site/walk.js URL OUTDIR [PAGES_FILE]
//
// URL is the preview (tools/site/preview.sh), never the live site. PAGES_FILE
// lists one path per line (/features/rig-overview/), the pages the change
// touched (changed-pages.py makes it); "all" walks every page the preview
// has; without it, only the menus and the home page. Needs Playwright.
//
// It also notes, without judging, what a reviewer should look at first: a
// menu label shown twice, text cut off (wider than its box), a page wider
// than the phone, a page with no title or two. Those go at the top of the
// sheet as "Look here first".

const { chromium } = require('playwright');
const fs = require('fs');
const path = require('path');

const [, , BASE, OUT, PAGES] = process.argv;
if (!BASE || !OUT) {
    console.error('usage: node walk.js URL OUTDIR [PAGES_FILE|all]');
    process.exit(2);
}
fs.mkdirSync(OUT, { recursive: true });
const SIZES = [['desktop', 1280, 900], ['phone', 390, 844]];
const shots = [], notes = [];
const name = s => s.replace(/^\/|\/$/g, '').replace(/[^a-z0-9]+/gi, '_') || 'home';

async function pageNotes(pg, where) {
    const r = await pg.evaluate(() => {
        const out = [];
        if (document.documentElement.scrollWidth > innerWidth + 1) out.push('page is wider than the window');
        const h1 = [...document.querySelectorAll('h1')].filter(e => e.offsetParent);
        if (h1.length !== 1) out.push(h1.length + ' titles (h1) on the page');
        for (const e of document.querySelectorAll('.qh a, .qband h1, .qband .crumbs, h2, th, figcaption, .qc-btn')) {
            if (e.offsetParent && e.scrollWidth > e.clientWidth + 2 && getComputedStyle(e).overflow !== 'visible')
                out.push('cut off: "' + e.textContent.trim().slice(0, 60) + '"');
        }
        return out;
    });
    for (const n of r) notes.push(where + ': ' + n);
}

async function shot(pg, file, label, full) {
    await pg.screenshot({ path: path.join(OUT, file), fullPage: !!full });
    shots.push([file, label]);
}

(async () => {
    const browser = await chromium.launch();
    for (const [size, w, h] of SIZES) {
        const pg = await browser.newPage({ viewport: { width: w, height: h } });
        // The preview's PHP server is slow on its first page: ask up to three times.
        for (let n = 0, ok = null; n < 3 && !ok; n++)
            ok = await pg.goto(BASE + '/', { waitUntil: 'load', timeout: 60000 }).catch(e => { if (n === 2) throw e; return null; });
        // The menus: every top menu open, then every submenu flown out.
        if (size === 'phone') {
            await pg.click('.qh .menu');
            await pg.waitForTimeout(200);
            await shot(pg, `menu-${size}.png`, 'Phone: the menu, open', true);
            for (const b of await pg.$$('.qh .qh-more')) {
                await b.click();
            }
            await pg.waitForTimeout(200);
            await shot(pg, `menu-${size}-all.png`, 'Phone: the menu with every submenu unfolded', true);
        } else {
            const tops = await pg.$$('.qh nav > ul > li.qh-sub');
            for (let i = 0; i < tops.length; i++) {
                await pg.mouse.move(5, h - 5);
                await pg.waitForTimeout(400);
                const top = (await pg.$$('.qh nav > ul > li.qh-sub'))[i];
                const label = (await top.$eval(':scope > a', a => a.textContent)).replace('▾', '').trim();
                await top.hover();
                await pg.waitForTimeout(150);
                await shot(pg, `menu-${size}-${name(label)}.png`, `Desktop: ${label} ▾`);
                const flys = await top.$$(':scope > ul > li.qh-fly');
                for (const f of flys) {
                    const fl = (await f.$eval(':scope > a', a => a.textContent)).trim();
                    await top.hover();
                    await (await f.$('.qh-more')).click();
                    await pg.waitForTimeout(150);
                    await shot(pg, `menu-${size}-${name(label)}-${name(fl)}.png`, `Desktop: ${label} ▸ ${fl}`);
                    await (await f.$('.qh-more')).click();
                }
                await pg.mouse.move(5, h - 5);
                await pg.waitForTimeout(400);   // let the menu close before the next one opens
            }
        }
        // Labels a visitor sees twice in one menu.
        const dup = await pg.evaluate(() => {
            const out = [];
            for (const ul of document.querySelectorAll('.qh ul')) {
                const seen = {};
                for (const li of ul.children) {
                    const a = li.querySelector(':scope > a');
                    if (!a) continue;
                    const t = a.textContent.replace('▾', '').trim().toLowerCase();
                    if (seen[t]) out.push('menu shows "' + t + '" twice');
                    seen[t] = 1;
                }
            }
            return out;
        });
        if (size === 'desktop') notes.push(...dup);
        await pg.close();
    }

    let pages = [];
    if (PAGES === 'all') {
        // Every published page and post, from WordPress's own list (the REST
        // API, which any server answers; the sitemap needs pretty file URLs).
        const pg = await browser.newPage();
        for (const type of ['pages', 'posts']) {
            for (let n = 1; n < 20; n++) {
                const r = await pg.goto(`${BASE}/?rest_route=/wp/v2/${type}&per_page=100&page=${n}&_fields=link`);
                if (!r || r.status() !== 200) break;
                const list = JSON.parse(await r.text());
                if (!list.length) break;
                pages.push(...list.map(x => new URL(x.link).pathname));
            }
        }
        await pg.close();
    } else if (PAGES) {
        pages = fs.readFileSync(PAGES, 'utf8').split('\n').map(s => s.trim()).filter(s => s && !s.startsWith('#'));
    }
    pages = [...new Set(['/', ...pages])];
    for (const [size, w, h] of SIZES) {
        const pg = await browser.newPage({ viewport: { width: w, height: h } });
        for (const p of pages) {
            let res = null;
            for (let n = 0; n < 3 && !res; n++)   // the preview's PHP server is slow now and then
                res = await pg.goto(BASE + p, { waitUntil: 'load', timeout: 60000 }).catch(e => null);
            if (!res || res.status() >= 400) { notes.push(`${p}: answers ${res ? res.status() : 'nothing'}`); continue; }
            if (!pg.url().startsWith(BASE)) { notes.push(`${p}: sends the visitor on to ${pg.url()}`); continue; }
            // Bring lazy pictures in before the whole-page picture (a lazy
            // picture not yet asked for counts as complete, so ask for all).
            await pg.evaluate(async () => {
                for (const i of document.images) i.loading = 'eager';
                for (let y = 0; y < document.body.scrollHeight; y += innerHeight) { scrollTo(0, y); await new Promise(r => setTimeout(r, 120)); }
                scrollTo(0, 0);
            });
            await pg.waitForLoadState('networkidle').catch(() => {});
            await pg.waitForFunction(() => [...document.images].every(i => i.complete), null, { timeout: 15000 }).catch(() => {});
            await pg.waitForTimeout(150);
            await pageNotes(pg, `${p} (${size})`);
            await shot(pg, `page-${size}-${name(p)}.png`, `${size === 'phone' ? 'Phone' : 'Desktop'}: ${p}`, true);
        }
        await pg.close();
    }
    await browser.close();

    const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;');
    fs.writeFileSync(path.join(OUT, 'index.html'),
        '<!DOCTYPE html><meta charset="utf-8"><title>Site walk</title>' +
        '<style>body{font:15px system-ui;margin:20px}figure{display:inline-block;vertical-align:top;margin:0 12px 18px 0;max-width:46%}' +
        'img{max-width:100%;border:1px solid #ccc}figcaption{font-weight:600}</style>' +
        `<h1>Site walk of ${esc(BASE)}</h1><p>${shots.length} pictures, ${pages.length} pages, ${new Date().toISOString()}</p>` +
        '<h2>Look here first</h2><ul>' + (notes.length ? notes.map(n => `<li>${esc(n)}</li>`).join('') : '<li>nothing flagged</li>') + '</ul>' +
        shots.map(([f, l]) => `<figure><figcaption>${esc(l)}</figcaption><a href="${f}"><img loading="lazy" src="${f}"></a></figure>`).join(''));
    fs.writeFileSync(path.join(OUT, 'notes.txt'), notes.join('\n') + '\n');
    console.log(`${shots.length} pictures in ${OUT}; ${notes.length} to look at first`);
})();
