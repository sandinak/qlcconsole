# qlcconsole.org

The project site is a WordPress site on the web server (sandsite.org's EC2
host, DNS in Route 53). Its content is built from this repo, so it stays in
step with the README and the docs:

| Site page | Comes from |
|---|---|
| Home | `tools/site/home.html`, its own design ([DESIGN.md](DESIGN.md)); facts from `README.md`, the news line from the newest post |
| Features (a hub) and a page per area (`/features/cue-lists/`, `/the-rig/`, `/running-the-show/`, `/patching/`, `/qlc-plus/`) | `README.md`'s "Major features", grouped by value (most first) by `FEATURE_GROUPS` in build.py; a new feature must be placed there or the build stops. Links to `/features/#feature` are pointed at its area's page, and the hub forwards old bookmarks |
| Download, Getting started, About | `README.md` |
| Coming from another system (the chooser) and a page per system | `tools/site/pages/coming-from*.md`, all in one order: words, *Bring your show across*, *Use them together* (if it applies), *What's new to you*. `{{REBUILD}}` is the shared how-to for a system with no importer |
| Support | `SUPPORT.md` |
| Examples, Which board for which job, Privacy, Course feedback (and any other page) | `tools/site/pages/*.md` (front matter: slug, title, menu_order, parent; `match_parent: yes` when a guide page has the same slug, as Coming from Eos does: the build stops on a slug two pages share otherwise, since the site finds such a page by its slug alone) |
| The role matrix on Which board for which job | `{{RATINGS}}` in a page: boards against roles (show caller, busking operator, programmer, playback to music, on the stage; `RATING_ROLES` in build.py, each the jobs it leans on with the main one counted twice), the best per role highlighted, and the per-job table with reasons folded under it. Made at build time from the `"ratings"` in `resources/inputprofiles/layouts/*.json` (as the help's table is), so it can't go stale |
| A page per board (`/features/control-surfaces/<board>/`), the board cards and table on Control surfaces (`{{BOARDTABLE}}`) and the featured board on Hardware (`{{BOARDCARDS}}`) | `tools/site/pages/boards/*.md`: front matter names the board's layout, its drawing (`docs/images/board-*.png`, saved by `SurfaceMap_Test::shots`) and its GO, Back, STOP and Grand Master, and where to buy it (`buy:`, the maker first; plain links, no affiliate codes); `legacy: yes` files a board no longer made under *Legacy boards*; its controls tested (the profile's channels), size, role scores and ratings are read from the repo at build time. Its own words are only what it is for. Optional `photo:` puts a photo on top (the owner's own; never a maker's product shot unless its licence allows) |
| User guide (`/guide/` and its ~90 pages) | the in-app help, `docs/features/*.md`, cut into pages as `tools/site/guide.txt` says (`tools/site/guide.py`); see *The user guide* below |
| Every feature (`/features/every-feature/`) | `tools/site/features.txt`: one line per feature under a `## Group`, linked to its help section; the build stops on a heading or help file that doesn't exist. A last field `0.6` marks it new in that release |
| Gallery | `tools/site/gallery.txt` (groups of pictures; captions are the docs' alt text) |
| Search titles, descriptions and link previews | `tools/site/search.txt`, one line per page of the site (the build stops on a page without one); guide pages and posts use their own first words. `mu-plugins/qlcconsole-search.php` prints them |
| News | `tools/site/news/<tag>.md`, one short post per GitHub release, dated from GitHub |

The top bar is ours, not the theme's page list: `NAV` in load.py
(Features ▾, Hardware ▾, Learn ▾, Guide, Support, About ▾, and a Download
button), so a new page stays off it until it is added there. **Simple at
the top, detail deeper:** a menu lists a few groups, and a group's third
field is its submenu, which flies out beside it (on a phone it unfolds
under it). One product or topic (a board, the Timeline, power) goes in a
submenu and on its area's page (`MORE` in build.py, or the hub page's own
text); the build stops on a page nothing links to. A page's
`parent` (in build.py, or `parent:` in a page's front matter) still sets
its address. The course feedback form, `/course-feedback/`, is on no menu
(students reach it from a lesson's link).

The footer (`FOOTER` in load.py: four columns of links and the not-affiliated line), the front page's template (full width, no title) and the News page's
template (headed *News*, not the theme's *Blog*) are ours too, rewritten
on every publish by load.py like the header.

The logo (`tools/site/assets/qlcconsole-logo.png`, rendered from
`resources/icons/svg/qlcconsole.svg`; the command is in build.py) is the
header's site logo, beside the title, and the browser-tab icon. The header
is our own template part (the theme's, with the logo added), rewritten on
every publish.

Links to other docs go to the file on GitHub; pictures are uploaded to the
site's media library. A picture is reused only if the site's copy is the same file;
a changed one (a redrawn board) goes up beside it as `NAME-<sha1 prefix>`.

## The user guide

`/guide/` is the in-app help, page for page, so the two never drift. Write
new detail into `docs/features/` (the app gets it too); the guide's
scaffolding (which section is on which page, the cards of the landing
page, the reading order) is `tools/site/guide.txt`.

- The build stops if any `##` section of a guide in the app's Help
  (`kTopics` in `ui/src/helpbrowser.cpp`) is on no page or on two:
  `python3 tools/site/guide.py --check` says which. A new section goes on
  a page in guide.txt (or is named there as left off, with the reason).
  `python3 tools/site/guide.py --outline [file.md]` lists the sections and
  their anchors.
- Pages are rendered as CommonMark (markdown-it), as the app and GitHub
  read the help, with the app's anchors (`HelpBrowser::headingSlug`).
  A link between help pages goes to the page that now holds that heading;
  a link to a heading that doesn't exist stops the build.
- Keys are written as on a Mac (⌘⇧Z); each page shows both and a
  *Mac | Windows & Linux* switch picks one (`keysForPlatform`, ported).
- Every page has breadcrumbs, the pages of its topic, *On this page*,
  Previous / Next in guide.txt's order, and a search box. The box sends
  `qlc_guide=1`; the must-use plugin `tools/site/wp/qlc-guide-search.php`
  limits such a search to the guide (without it, it searches the site).
  It is not loaded by publish.sh; put it in place once, by hand:
  `scp tools/site/wp/qlc-guide-search.php sandsite.org:/tmp/ && ssh sandsite.org
  'sudo install -m 644 /tmp/qlc-guide-search.php /var/www/sites/qlcconsole.org/wp-content/mu-plugins/'`
- Pictures go up as web copies (at most 1440 wide, 256 colours) that
  build.py makes in `OUT/img`; the repo keeps the help's originals.
- `publish.sh --build` also writes a clickable preview of the guide:
  `python3 -m http.server -d OUT/preview`, then open
  `http://localhost:8000/guide/`.

## The hero montage

The front page's hero is a silent loop (`assets/hero-montage-N.mp4`,
poster `-N-poster.jpg`, about 38 s) made by `tools/site/montage.py`:
stills of the app, each pulling back to show all of it, take turns with
clips recorded from the app by `tools/site-reel.sh` (1280x800, silent,
no captions), with a caption strip beneath. Re-record the clips after a
UI change, then `QC_REEL=<their folder> python3 tools/site/montage.py`.
A new cut needs a new N (load.py finds uploads by name), in montage.py
and home.html. It pauses, with controls, for a visitor who asks for
reduced motion.

## The menus, checked by the build

On 2026-12-24 the live menu offered *Lighting Studio and Rig Overview*
beside *The Rig Overview*, and every link and title check had passed. So
build.py now reads `NAV` (and `MENU_SHORT`) from load.py and stops on:

- two items in one top menu going to the same page or the same `#section`
  (a top menu may share its page with its first group: Learn and Getting
  started). One page may sit under two top menus: Performance is under
  Features and Hardware;
- an item whose name holds a neighbour's or its group's name;
- an item starting with *The* (none does, so the menus read alike);
- a whole-page item whose name isn't its page's title, unless the title
  starts with it (*Akai LPD8* for *Akai LPD8 and LPD8 mk2*, a trailing
  *(legacy)* aside) or `MENU_SHORT` lists it as a group's short name;
- two site pages, or two guide pages, with the same title. A guide page may
  share its title with a site page (each one's band says which it is).

## Before every publish: a visitor's walk

Checks catch what they were written for. A person (or a fresh agent that
didn't write the change) looks at the site the way a visitor does, every
time, and `publish.sh` refuses to run without a record of it:

1. `tools/site/preview.sh` makes a private copy of the site on this
   machine from the checkout: WordPress with the same theme, loaded by the
   same load.py, at `http://127.0.0.1:8099/` (first run about 10 minutes).
2. List the pages the change touched: build the live commit too
   (`publish.sh --build` in a checkout of it) and run
   `tools/site/changed-pages.py OLD/site.json NEW/site.json > pages.txt`
   (or pass `all` for every page).
3. `node tools/site/walk.js http://127.0.0.1:8099 WALKDIR pages.txt` opens
   every menu and submenu and every listed page at desktop and phone width
   and saves the pictures with a contact sheet, `WALKDIR/index.html`, and a
   short *Look here first* list (a label shown twice, text cut off, a page
   wider than a phone, no title or two).
4. Someone who didn't write the change reads the sheet: names that repeat
   or overlap, a menu name that isn't the page's, wrong or stale words,
   cut-off text, pictures that don't fit, anything that reads oddly. Fix
   and walk again until nothing is left.
5. Commit the record as `tools/site/walks/YYYY-MM-DD-<sha12>.md`:

   ```
   commit: <the full sha that was walked>
   date: 2026-12-25
   walked: menus + 24 pages, desktop and phone (WALKDIR or a link to the sheet)
   reviewer: who read it (not the change's author)
   verdict: pass
   ```

   with what was found and fixed below it. `publish.sh` takes the newest
   record whose commit differs from the one being published only in
   `tools/site/walks/`, and stops on a dirty checkout. A change after the
   walk, even one word, needs a new walk.

## Publishing

```sh
tools/site/publish.sh            # build and load
tools/site/publish.sh --build    # build only, to look at the HTML first
```

It needs `gh` (signed in), ssh with sudo on the server (`SITE_HOST`, default
`sandsite.org`) and WP-CLI there at `~/bin/wp-cli.phar`. Run it again
whenever the README or a page changes; it updates pages and posts in place.

## The web editor at /edit/

```sh
tools/site/publish-webeditor.sh --dry-run   # build; list what would change
tools/site/publish-webeditor.sh             # build and upload
```

Builds `webeditor/` (needs node 20+) and syncs it into `<docroot>/edit/`
only (`/var/www/sites/qlcconsole.org/edit/`, apache-owned) with
`rsync --delete` limited to that directory. Apache serves a real directory
before WordPress's rewrite, so no server config is involved, and WordPress
(its pages, `.htaccess`, `publish.sh`) is not touched. It needs ssh with
passwordless sudo (`SITE_HOST`, `SITE_DOCROOT`). The script adds an
`edit/.htaccess` (the `.webmanifest` type, no-cache for `sw.js`; the server's
MIME table lacks `.webmanifest`). The page uses relative URLs, so its service
worker scope is `/edit/`. Students open <https://qlcconsole.org/edit/>.

## After a release

Add `tools/site/news/vX.Y.Z.md`: a few sentences and three to five
highlights, written for someone deciding whether to update, not the
changelog, with a picture per highlight where there is one (in
`tools/site/news/images/`, named `vX.Y.Z-…png`, 1440 wide or less). The
full notes are one link away. A post is skipped until its GitHub release
is published. Then publish.

To look at a post before its GitHub release exists (the build skips it
otherwise), build with `QC_SITE_PREVIEW=vX.Y.Z tools/site/publish.sh --build`.

## Course feedback (must-use plugin)

`tools/site/wp/qlc-course-feedback.php` is the course's end-of-section
feedback: 0-5 stars and an optional comment, with the lesson filled in from
the link (`/course-feedback/?lesson=1-1&stars=4`). It stores no IP address,
browser or name; entries are private posts under **Course feedback** in the
WordPress admin, with **Download all as CSV** there. The page
`course-feedback` holds the shortcode `[qlc_course_feedback]` and is kept
out of search engines and off the sitemap. Spam: a trap field, a signed time stamp (a person
takes 3 s or more) and a site-wide cap of 200 an hour.

Deploy (after `php -l` on the server):

```sh
scp tools/site/wp/qlc-course-feedback.php sandsite.org:/tmp/ &&
ssh sandsite.org 'sudo install -o root -g root -m 0644 /tmp/qlc-course-feedback.php \
  /var/www/sites/qlcconsole.org/wp-content/mu-plugins/ && rm /tmp/qlc-course-feedback.php'
```

The course turns it on with `feedback_url:` in `docs/course/_config.yml`.

## The Dashboard's downloads box

`mu-plugins/qlcconsole-downloads.php` is a must-use plugin that `publish.sh`
uploads and `load.py` copies into `wp-content/mu-plugins/` (a
`qlcconsole-*.php` there that the repo no longer has is removed). It adds a
**qlcconsole downloads** box to the WordPress Dashboard, for administrators
only: all downloads of the app from GitHub releases, by platform and by
release, and the last 7 and 30 days from a daily snapshot of the totals.
The server asks GitHub at most once an hour; visitors' browsers never do.
Page visits are Koko Analytics' (Dashboard ▸ Analytics).
