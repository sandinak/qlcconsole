# qlcconsole.org

The project site is a WordPress site on the web server (sandsite.org's EC2
host, DNS in Route 53). Its content is built from this repo, so it stays in
step with the README and the docs:

| Site page | Comes from |
|---|---|
| Home, Features, Download, Getting started, About | `README.md` (Features: the "Major features" section, a contents list at the top) |
| Coming from QLC+ 4 | `docs/features/coming-from-qlc4.md` |
| Support | `SUPPORT.md` |
| Examples, Which board for which job, Privacy, Course feedback (and any other page) | `tools/site/pages/*.md` (front matter: slug, title, menu_order, parent) |
| The ratings table on Which board for which job | `{{RATINGS}}` in a page, made at build time from the `"ratings"` in `resources/inputprofiles/layouts/*.json` (as the help's table is), so it can't go stale |
| Gallery | `tools/site/gallery.txt` (groups of pictures; captions are the docs' alt text) |
| News | `tools/site/news/<tag>.md`, one short post per GitHub release, dated from GitHub |

The top bar keeps seven tabs (Course, a page that sends a visitor to the
course site, is one); the rest are dropdowns under them (a page's
`parent` in build.py, or `parent:` in a page's front matter). The course
feedback form keeps its own address, `/course-feedback/` (the course links
to it), so it has no parent; the header's style keeps it off the top bar.

The footer (links and the not-affiliated line) and the News page's
template (headed *News*, not the theme's *Blog*) are ours too, rewritten
on every publish by load.py like the header.

The logo (`tools/site/assets/qlcconsole-logo.png`, rendered from
`resources/icons/svg/qlcconsole.svg`; the command is in build.py) is the
header's site logo, beside the title, and the browser-tab icon. The header
is our own template part (the theme's, with the logo added), rewritten on
every publish.

Links to other docs go to the file on GitHub; pictures are uploaded to the
site's media library.

## Publishing

```sh
tools/site/publish.sh            # build and load
tools/site/publish.sh --build    # build only, to look at the HTML first
```

It needs `gh` (signed in), ssh with sudo on the server (`SITE_HOST`, default
`sandsite.org`) and WP-CLI there at `~/bin/wp-cli.phar`. Run it again
whenever the README or a page changes; it updates pages and posts in place.

## After a release

Add `tools/site/news/vX.Y.Z.md`: a few sentences and three to five
highlights, written for someone deciding whether to update, not the
changelog, with a picture per highlight where there is one (in
`tools/site/news/images/`, named `vX.Y.Z-…png`, 1440 wide or less). The
full notes are one link away. A post is skipped until its GitHub release
is published. Then publish.
