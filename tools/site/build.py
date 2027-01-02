#!/usr/bin/env python3
#
# Builds the content of qlcconsole.org (a WordPress site) from this repo:
# README.md, SUPPORT.md, docs/features/coming-from-qlc4.md, the pages in
# tools/site/pages/, the gallery in tools/site/gallery.txt and the release
# posts in tools/site/news/ (one short post per GitHub release; the release's
# date and links come from GitHub through `gh`).
#
#   python3 tools/site/build.py OUTDIR
#
# Writes OUTDIR/site.json and an .html preview of each page. Pictures stay
# repo paths ({{IMG:path}}); tools/site/load.py uploads them and fills them in.
# tools/site/publish.sh runs both.
#
# Needs `markdown`, `markdown-it-py`, `mdit-py-plugins` and Pillow (publish.sh
# makes a venv for them).

import html as htmlmod, json, os, posixpath, re, shutil, subprocess, sys
import markdown
from markdown_it import MarkdownIt
from mdit_py_plugins.anchors import anchors_plugin

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import guide  # noqa: E402  (tools/site/guide.py: the user guide's map and drift check)

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = sys.argv[1]
GH = "https://github.com/sandinak/qlcconsole"
BLOB = GH + "/blob/main/"
COURSE = "https://sandinak.github.io/qlcconsole/"

# Repo paths that have a page of their own on the site.
LOCAL = {
    "SUPPORT.md": "/support/",
    "docs/features/coming-from-qlc4.md": "/getting-started/coming-from-qlc-4/",
    "docs/course/README.md": COURSE,
    "docs/course/web/index.html": COURSE + "web/",
    "docs/course/GLOSSARY.md": COURSE + "GLOSSARY.html",
    "docs/course/rig.md": COURSE + "rig.html",
}
# A heading of a repo page that has a page of its own on the site.
LOCAL_ANCHORS = {
    ("docs/features/control-surfaces.md", "which-board-for-which-job"): "/features/which-board/",
}
# Course pages the course site builds (its _config.yml keeps the teacher
# material off it: that is read on GitHub).
COURSE_OFF_SITE = re.compile(r"^docs/course/(COURSE_PLAN|VOLUNTEER)\.md$|/(teacher-guide|slides)\.md$|"
                             r"^docs/course/(_template|tools|shows)/")
README_ANCHORS = {
    "major-features": "/features/", "download-and-install": "/download/",
    "getting-started": "/getting-started/", "for-teachers": "/getting-started/teachers/",
    "documentation": "/getting-started/#documentation", "for-developers": "/about/#for-developers",
    "support": "/support/", "built-on-qlc": "/about/",
}
images = []
PLAY = []     # pages opened in a frame (data-play), not in the media library
link_errors = []

# The user guide (/guide/): which help section is on which page. The build
# stops here if a section of the help is on no page (guide.py --check).
G_CARDS, G_PAGES, G_OMITTED = guide.load_map()
_errs, _ = guide.check(G_PAGES, G_OMITTED)
if _errs:
    raise SystemExit("guide.txt does not place the help:\n  " + "\n  ".join(_errs))
G_ANCHORS, G_FILES = guide.anchor_map(G_PAGES)
G_DOCS = set(G_FILES) | {"docs/features/README.md"}

STYLE = """<style>
.qc-conn{max-width:var(--wp--style--global--content-size,760px)!important;margin-left:auto!important;margin-right:auto!important;display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,220px),1fr));gap:1em;margin-top:1.2em;margin-bottom:1.2em}
.qc-conn section{border:1px solid #dcdcd8;border-top:4px solid #ff9f2e;border-radius:8px;padding:1em 1.1em;background:#fff}
.qc-conn h4{font-size:1.1em;margin:0 0 .3em}
.qc-conn p{margin:.45em 0;font-size:.95em;line-height:1.5}
.qc-conn p:nth-of-type(1){color:#4f545c;font-size:.88em}
.qc-hw{grid-template-columns:repeat(auto-fit,minmax(min(100%,280px),1fr))}
.qc-hw p:nth-of-type(1){color:inherit;font-size:.95em}
.qc-hw h4 a{text-decoration:none}
table:not(.qc-roles){border-collapse:collapse;width:100%;max-width:var(--wp--style--global--content-size,760px)!important;margin:1em auto!important;font-size:.95em}
table:not(.qc-roles) th,table:not(.qc-roles) td{border:1px solid #dcdcd8;padding:.55em .7em;text-align:left;vertical-align:top}
table:not(.qc-roles) thead th{background:#f4f4f2}
.qc-roles-wrap{overflow-x:auto;margin:1.2em 0;background:#fff;color:#16181c}
.qc-roles,.qc-jobs table{border-collapse:collapse;width:100%;font-size:.95em;background:#fff;color:#16181c}
.qc-roles-key{font-size:.95em;color:#16181c;margin:1em 0 .4em}
.qc-roles th,.qc-roles td,.qc-jobs th,.qc-jobs td{border:1px solid #c9c9c4;padding:.55em .6em;vertical-align:top}
.qc-roles thead th{text-align:left;font-weight:800;background:#16181c;color:#fff;min-width:7.5em}
.qc-roles thead th span{display:block;font-weight:400;font-size:.82em;color:#d6d8dc;margin-top:.2em}
.qc-roles tbody th{text-align:left;position:sticky;left:0;background:#fff;color:#16181c;z-index:1;min-width:8em}
.qc-roles thead th:first-child{position:sticky;left:0;z-index:2}
.qc-roles td{text-align:center;background:#fff;color:#16181c}
.qc-roles td b{display:block;font-size:1.25em;line-height:1.2}
.qc-roles td i{display:block;font-style:normal;font-size:.8em;font-weight:600;color:#3d4148}
.qc-roles td.qc-best{background:#ff9f2e;color:#1b1206;box-shadow:inset 0 0 0 3px #1b1206}
.qc-roles td.qc-best i{color:#1b1206;font-weight:800}
.qc-roles td.qc-s5,.qc-roles td.qc-s4{background:#ffe2bd}
.qc-roles td.qc-s3{background:#fff4e6}
.qc-roles td.qc-s2,.qc-roles td.qc-s1,.qc-roles td.qc-s0{background:#fff}
.qc-roles td.qc-na{background:#f4f4f2}
.qc-roles td.qc-na b{font-size:.9em}
.qc-roles td.qc-na i{font-weight:400}
.qc-best-key{background:#ff9f2e;color:#1b1206;padding:0 .35em;border-radius:3px;font-weight:700}
.qc-sr{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0);white-space:nowrap}
@media (max-width:700px){.qc-roles{font-size:.85em}.qc-roles th,.qc-roles td{padding:.45em .45em}.qc-roles thead th{min-width:6.5em}.qc-roles tbody th{min-width:6.5em;max-width:8em}}
.qc-roles-how{font-size:.9em;color:#3d4148}
.qc-jobs{margin:1.5em 0}
.qc-jobs summary{cursor:pointer;font-weight:700}
.qc-jobs td{font-size:.85em;min-width:11em}
.qc-tag{font-size:1.25em;font-style:italic;opacity:.85}
.qc-cta{display:flex;flex-wrap:wrap;gap:.6em;margin:1.2em 0}
.qc-btn{display:inline-block;padding:.55em 1.1em;border:1px solid currentColor;border-radius:6px;text-decoration:none}
.qc-primary{background:#ff9f2e;border-color:#ff9f2e;color:#1b1206!important}
.qc-grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(280px,1fr));gap:1.5em;margin:1.5em 0}
.qc-card{border:1px solid rgba(127,127,127,.3);border-radius:8px;overflow:hidden}
.qc-card img{width:100%;height:170px;object-fit:cover;object-position:top left;display:block}
.qc-card div{padding:.8em 1em}
.qc-card h3{margin:.2em 0 .4em;font-size:1.1em}
.qc-card p{margin:0;font-size:.95em}
.qc-toc{display:grid;grid-template-columns:repeat(auto-fill,minmax(250px,1fr));gap:.8em;margin:1.2em 0 2.5em;padding:0;list-style:none}
.qc-toc li{border:1px solid rgba(127,127,127,.3);border-radius:8px;padding:.7em .9em;margin:0}
.qc-pagetoc{border:1px solid rgba(127,127,127,.3);border-radius:8px;padding:.5em 1em;margin:1em 0 2em}
.qc-pagetoc ul{columns:2;column-gap:2em;margin:.3em 0 .8em}
.qc-pagetoc li,.qc-onpage li{break-inside:avoid}
@media(max-width:600px){.qc-pagetoc ul{columns:1}}
.qc-toc a{font-weight:600}
.qc-toc span{display:block;font-size:.9em;opacity:.8;margin-top:.25em}
.qc-lead{font-size:1.15em;opacity:.9}
.qc-areas{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,330px),1fr));gap:1.4em;margin:1.5em 0 2em}
.qc-area{border:1px solid rgba(127,127,127,.3);border-radius:12px;overflow:hidden;display:flex;flex-direction:column}
.qc-area img{width:100%;height:190px;object-fit:cover;object-position:top left;display:block;background:#16181c}
.qc-area div{padding:1em 1.2em 1.2em}
.qc-area h2{font-size:1.25em;margin:0 0 .4em;line-height:1.2}
.qc-area h2 a{text-decoration:none}
.qc-area p{margin:0 0 .6em;font-size:.95em;opacity:.85}
.qc-area ul{margin:0;padding-left:1.1em;font-size:.95em}
.qc-area li{margin:.2em 0}
.qc-more{font-size:.95em}
.qc-jump{border:1px solid rgba(127,127,127,.3);border-radius:10px;padding:.6em 1em;margin:1em 0 2em}
.qc-jump ul{display:flex;flex-wrap:wrap;gap:.3em 1.4em;list-style:none;margin:0;padding:0}
.qc-jump a{font-weight:600}
.qc-prevnext{display:flex;justify-content:space-between;gap:1em;margin:3em 0 1em;padding-top:1em;border-top:1px solid rgba(127,127,127,.3)}
.qc-prevnext a{text-decoration:none;font-weight:600}
.qc-prevnext span{display:block;font-size:.8em;opacity:.7;font-weight:400}
.qc-prevnext .qc-next{text-align:right;margin-left:auto}
.qc-feature>h2{font-weight:700}
.qc-feature{scroll-margin-top:2em;margin-top:3em;padding-top:1.5em;border-top:1px solid rgba(127,127,127,.25)}
.qc-top{font-size:.85em}
.qc-example img{max-height:420px;width:auto}
.wp-block-post-content img{max-width:100%;height:auto}
.qc-thumb{display:table;margin:.6em auto 1em auto;max-width:320px}
.wp-block-post-content .qc-thumb img{max-width:320px;max-height:240px;width:auto;height:auto;display:block;border:1px solid rgba(127,127,127,.35);border-radius:6px;cursor:zoom-in}
.qc-thumb figcaption{font-size:.8em;opacity:.75;margin-top:.3em;line-height:1.3;text-align:center}
.wp-block-post-content table{border-collapse:collapse}
.wp-block-post-content td,.wp-block-post-content th{border:1px solid rgba(127,127,127,.35);padding:.35em .6em;vertical-align:top}
.wp-block-post-content table{display:block;max-width:100%;overflow-x:auto}
.qc-best li{margin:.3em 0}
.qc-every{width:100%}
.qc-every td:first-child{width:32%;min-width:7em;font-weight:600}
.qc-new{display:inline-block;font-size:.72em;font-weight:700;padding:.05em .5em;border-radius:999px;background:#ff9f2e;color:#1b1206;vertical-align:.1em;margin-left:.3em}
.qc-film{margin:1.2em 0 1.6em}.qc-film video{display:block;width:100%;height:auto;border-radius:10px;background:#000}
.qc-boards{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,210px),1fr));gap:1em;margin:1.2em 0}
.qc-boards .qc-thumb{margin:0;max-width:100%}
.wp-block-post-content .qc-boards .qc-thumb img{max-width:100%;max-height:150px}
.qc-bcard{display:flex;flex-direction:column;gap:.4em;text-decoration:none;color:inherit}
.qc-bcards{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,230px),1fr));gap:1em;margin:1.2em 0}
.qc-bcard{border:1px solid #dcdcd8;border-top:4px solid #ff9f2e;border-radius:8px;overflow:hidden;background:#fff;color:#16181c}
.wp-block-post-content .qc-bcard img{width:100%;height:150px;object-fit:contain;background:#16181c;display:block}
.qc-bcard span{padding:.2em 1em .9em;font-size:.92em;line-height:1.45;color:#4f545c}
.qc-bcard b{display:block;font-size:1.12em;color:#16181c;margin-bottom:.2em}
.qc-bcard i{display:block;width:fit-content;font-style:normal;font-weight:800;font-size:.78em;background:#ff9f2e;color:#1b1206;border-radius:3px;padding:0 .4em;margin-bottom:.35em}
.qc-feat{grid-column:1/-1}
@media (min-width:700px){.qc-feat{flex-direction:row}.wp-block-post-content .qc-feat img{width:58%;height:auto;min-height:240px}.qc-feat span{padding:1.1em 1.2em;font-size:1em}}
.qc-goodfor p{margin:.6em 0 .4em;font-size:.92em;color:#4f545c}
.qc-goodfor ul{display:flex;flex-wrap:wrap;gap:.45em;list-style:none;padding:0;margin:0 0 1.2em}
.qc-goodfor li{border:1px solid #c9c9c4;border-radius:8px;padding:.35em .7em;background:#fff;color:#16181c;font-size:.9em}
.qc-goodfor li span{display:block;font-size:.85em;font-weight:600;color:#3d4148}
.qc-goodfor li.qc-gb{background:#ff9f2e;border-color:#1b1206;color:#1b1206}
.qc-goodfor li.qc-gb span{color:#1b1206;font-weight:800}
.qc-goodfor li.qc-g5,.qc-goodfor li.qc-g4{background:#ffe2bd}
.qc-goodfor li.qc-gu{background:#f1f1ee;color:#5b5f66;border-style:dashed}
.qc-benchnote{font-size:.92em;margin:.4em 0 .8em;color:#3d4148}
.qc-untested-note{border:1px dashed #9a9a94;border-radius:8px;padding:.6em .9em;background:#f4f4f2}
.qc-roles th span.qc-bench,.qc-roles th span.qc-untested{display:block;font-size:.72em;font-weight:700;margin-top:.2em}
.qc-roles th span.qc-bench{color:#1f7a3a}.qc-roles th span.qc-untested{color:#6b6f76;font-weight:600}
.qc-roles td.qc-ut{background:#f4f4f2;color:#7a7e85}.qc-roles td.qc-ut i{color:#7a7e85;font-weight:400}
.qc-untested-key{background:#f4f4f2;border:1px dashed #9a9a94;padding:0 .35em;border-radius:3px}
</style>"""


def read(p):
    with open(os.path.join(REPO, p), encoding="utf-8") as f:
        return f.read()


def front_matter(text):
    m = re.match(r"\A---\n(.*?)\n---\n", text, re.S)
    if not m:
        return {}, text
    meta = {}
    for line in m.group(1).splitlines():
        k, _, v = line.partition(":")
        meta[k.strip()] = v.strip().strip('"')
    return meta, text[m.end():]


def rewrite(html, src_file):
    base = posixpath.dirname(src_file)

    def resolve(target):
        if re.match(r"^(https?:|mailto:|/|\{\{)", target):
            return target
        path, _, anchor = target.partition("#")
        if not path:
            if src_file == "README.md" and anchor in README_ANCHORS:
                return README_ANCHORS[anchor]
            if src_file not in G_FILES:
                return "#" + anchor
            # A guide cut into pages: the heading may be on another page.
            rp = src_file
        else:
            rp = posixpath.normpath(posixpath.join(base, path))
        if (rp, anchor) in LOCAL_ANCHORS:
            return LOCAL_ANCHORS[(rp, anchor)]
        if rp == "docs/features/README.md" and not anchor:
            return "/guide/"
        if rp in G_FILES or rp == "docs/features/programming-tab.md":
            if rp == "docs/features/programming-tab.md":     # moved, as the app forwards it
                rp = "docs/features/build.md"
            if not anchor:
                return G_FILES[rp]
            if (rp, anchor) in G_ANCHORS:
                url = G_ANCHORS[(rp, anchor)]
                return url + "#" + anchor
            link_errors.append(f"{src_file}: link to {rp}#{anchor}: no such heading")
            return G_FILES[rp]
        if rp in LOCAL:
            url = LOCAL[rp]
            return url + ("#" + anchor if anchor and not url.startswith("http") else "")
        if rp.startswith("docs/course/") and rp.endswith(".md") and not COURSE_OFF_SITE.search(rp):
            return COURSE + rp[len("docs/course/"):-3] + ".html" + ("#" + anchor if anchor else "")
        return BLOB + rp + ("#" + anchor if anchor else "")

    def img(m):
        target = m.group(2)
        if re.match(r"^(https?:|\{\{)", target):
            return m.group(0)
        rp = posixpath.normpath(posixpath.join(base, target))
        if rp not in images:
            images.append(rp)
        return m.group(1) + "{{IMG:" + rp + "}}" + m.group(3)

    html = re.sub(r'(<img[^>]*?src=")([^"]+)(")', img, html)
    # A clip in a page: its poster and its file are uploaded like pictures.
    html = re.sub(r'(<video[^>]*?poster=")([^"]+)(")', img, html)
    html = re.sub(r'(<source[^>]*?src=")([^"]+)(")', img, html)
    # A small page of its own that a button opens in a frame (the playable
    # drawings on the Effects page): copied as it is, load.py serves it.
    def play(m):
        rp = posixpath.normpath(posixpath.join(base, m.group(2)))
        if rp not in PLAY:
            PLAY.append(rp)
        return m.group(1) + "{{FILE:" + rp + "}}" + m.group(3)

    html = re.sub(r'(<button[^>]*?data-play=")([^"]+)(")', play, html)
    return re.sub(r'(<a[^>]*?href=")([^"]+)(")', lambda m: m.group(1) + resolve(m.group(2)) + m.group(3), html)


def md(text, src_file):
    # Heading ids as the app makes them (HelpBrowser::headingSlug, GitHub's
    # rule), so a link that works in the in-app help works on the site.
    h = markdown.markdown(text, extensions=["tables", "fenced_code", "toc", "md_in_html", "sane_lists"],
                          extension_configs={"toc": {"slugify": lambda v, sep: guide.heading_slug(htmlmod.unescape(v))}})
    # GitHub's badges (img.shields.io) stay on GitHub: on the site they would
    # be the only pictures fetched from another server (a visitor's address
    # goes with each request) and they say nothing a visitor needs.
    h = re.sub(r'(<a[^>]*>\s*)?<img[^>]*img\.shields\.io[^>]*>(\s*</a>)?', "", h)
    h = re.sub(r"<p>\s*</p>", "", h)
    return rewrite(keep_flags(h), src_file)


def section(text, heading, level=2):
    """Body of the heading, up to the next heading of the same or a higher level."""
    m = re.search(r"^%s %s\s*$" % ("#" * level, re.escape(heading)), text, re.M)
    if not m:
        raise SystemExit("missing section: " + heading)
    rest = text[m.end():]
    nxt = re.search(r"^#{1,%d} " % level, rest, re.M)
    return rest[: nxt.start()] if nxt else rest


# The help is CommonMark (the app reads it with Qt's md4c, GitHub as GFM):
# lists nested by two spaces, a list right after a paragraph. The guide's
# pages are rendered the same way, not with Python-Markdown's older rules.
MDIT = (MarkdownIt("commonmark", {"html": True}).enable(["table", "strikethrough"])
        .use(anchors_plugin, min_level=1, max_level=6, slug_func=guide.heading_slug))


def keep_flags(h):
    """A command-line flag (--web-bind) stays two hyphens: WordPress turns
    "--" into a dash outside <code>. A spaced "--" is the help's dash and
    is left for WordPress to draw as one."""
    return "".join(t if t.startswith("<") else re.sub(r"(?<![\w-])--(?=[A-Za-z])", "&#45;&#45;", t)
                   for t in re.split(r"(<[^>]+>)", h))


def md_help(text, src_file):
    # A wrapped line that starts "+ " (Shift\n+ Stop, a key chord) would
    # start a list in CommonMark; in the help it never does.
    text = re.sub(r"(?m)(?<=\S\n)([ \t]*)\+ ", r"\1\\+ ", text)
    h = MDIT.render(text)
    # WordPress turns "--" into a dash outside <code>, so --web-bind in
    # bold read "–web-bind"; as entities it stays two hyphens.
    h = keep_flags(h)
    h = re.sub(r"<p>\s*</p>", "", h)
    return rewrite(h, src_file)


def strip_title(text):
    return re.sub(r"\A\s*(---.*?---\s*)?#\s+[^\n]*\n", "", text, flags=re.S)


def slug(t):
    return re.sub(r"[^a-z0-9]+", "-", t.lower()).strip("-")


def first_sentences(text, n):
    para = next((p.strip() for p in re.split(r"\n\s*\n", text)
                 if p.strip() and not p.strip().startswith(("<img", "→", "-"))), "")
    out = " ".join(re.split(r"(?<=[.!?])\s+", para.replace("\n", " "))[:n])
    # A paragraph that leads into a list ends "...:"; a summary ends there.
    return out[:-1] + "." if out.endswith(":") else out


def inline(text):
    return md(text, "README.md").removeprefix("<p>").removesuffix("</p>")


def wrap(html):
    return "<!-- wp:html -->\n" + html + "\n<!-- /wp:html -->"


readme = read("README.md")
features_md = section(readme, "Major features")

# --- the features, each with its title, picture, one-line summary and body
features = []
for m in re.finditer(r"^### (.+)$", features_md, re.M):
    title = m.group(1).strip()
    body = section(features_md, title, 3)
    im = re.search(r'<img src="([^"]+)" alt="([^"]*)"', body)
    features.append({"title": title, "id": slug(title), "img": im.groups() if im else None,
                     "summary": first_sentences(body, 1), "blurb": first_sentences(body, 2), "body": body})

# --- Features page: grouped by value, most first: first the theatre-console
# workflows qlcconsole adds to QLC+ 4 (docs/features/coming-from-qlc4.md,
# "What qlcconsole adds"), then the rest. The site always celebrates QLC+
# (the owner's rule): it says what qlcconsole adds, never "better" or
# what QLC+ lacks. The README keeps its
# own order; every README feature must be in one group here.
FEATURE_GROUPS = [
    # (page slug, title, one line, README feature ids)
    ("cue-lists", "A theatre console's way of working",
     "What qlcconsole adds on top of QLC+ 4: the show as cue lists that track, "
     "a full-screen Standby and GO, and looks built from palettes on groups.",
     ["the-show-tree-the-show-as-cues", "run-and-the-cue-runner", "build-and-the-workbench"]),
    ("the-rig", "See the rig before you hang it",
     "Design the rig in the Lighting Studio and view it in 3D in the Rig Overview, aim at marks on the stage, "
     "focus from the stage itself, "
     "and take the show to the next room with its focus.",
     ["the-lighting-studio", "focus-from-the-stage", "venues-house-rig-and-tour-package"]),
    ("running-the-show", "Run it safely, from anywhere",
     "Hazards that fire only in the show, one stop that always works, and GO from a board, "
     "a game controller or a follow spot op's hands.",
     ["safe-to-run", "control-boards-plug-in-and-run", "run-the-show-from-a-game-controller", "the-follow-spot"]),
    ("patching", "Patch and connect",
     "The rig's wiring as one tree, new Art-Net nodes addressed from the app, a patch list a crew can read, "
     "and WLED devices and candles on the same show.",
     ["connections-devices-and-show-control", "the-patch-list-and-labels", "wled-and-hand-held-candles"]),
    ("qlc-plus", "And everything QLC+ 4 does",
     "Everything QLC+ built is still here: its engine, plugins, fixture library, Virtual Console "
     "and its own tabs, one click away, with the rest of what qlcconsole adds.",
     ["three-views-classic-qlc-qlcconsole-everything", "and-more"]),
]
# The deeper pages of each area: on its card on the hub and at the foot of
# its page (in the menus they are in its submenu).
MORE = {
    "cue-lists": [("See the effects play", "/features/effects/"), ("Songs on the Timeline", "/features/songs-on-the-timeline/")],
    "the-rig": [("Rig Overview", "/features/rig-overview/")],
    "running-the-show": [("Spotters and hazards", "/features/spotters-and-hazards/")],
    "patching": [("Power management", "/features/power-management/")],
    "qlc-plus": [],
}
_by_id = {f["id"]: f for f in features}
_placed = [i for *_, ids in FEATURE_GROUPS for i in ids]
_unknown = [i for i in _placed if i not in _by_id]
_unplaced = [i for i in _by_id if i not in _placed]
if _unknown or _unplaced or len(_placed) != len(set(_placed)):
    raise SystemExit("FEATURE_GROUPS in build.py and README's features differ: "
                     f"unknown {_unknown}, not placed {_unplaced}")
# Where each feature now lives: /features/<area>/#<feature>. Every link to
# /features/#<feature> on the site is pointed there at the end of the build,
# and the hub forwards an old bookmark (/features/#<feature>) the same way.
FEATURE_URL = {i: f"/features/{g}/#{i}" for g, _, _, ids in FEATURE_GROUPS for i in ids}

# The hub: a card per area (its first picture, its line, what's in it).
cards = ['<div class="qc-areas">']
for g, gtitle, gintro, ids in FEATURE_GROUPS:
    pic = next((_by_id[i]["img"] for i in ids if _by_id[i]["img"]), None)
    items = "".join(f'<li><a href="/features/{g}/#{i}">{_by_id[i]["title"]}</a></li>' for i in ids)
    items += "".join(f'<li><a href="{u}">{t}</a></li>' for t, u in MORE[g])
    cards.append('<section class="qc-area">'
                 + (f'<a href="/features/{g}/" tabindex="-1" aria-hidden="true"><img src="{pic[0]}" alt="" loading="lazy" /></a>' if pic else "")
                 + f'<div><h2><a href="/features/{g}/">{gtitle}</a></h2><p>{gintro}</p><ul>{items}</ul></div></section>')
cards.append("</div>")
features_page = (STYLE + '<p class="qc-lead">qlcconsole keeps everything QLC+ 4 does, and adds a theatre console\'s '
                 "way of working on top. Pick an area; each has its own page. Or see "
                 '<a href="/features/every-feature/">every feature, one line each</a>.</p>'
                 + rewrite("".join(cards), "README.md")
                 + '<p class="qc-more"><strong>See it:</strong> <a href="/features/gallery/">Gallery</a> · '
                   '<a href="/features/examples/">Example shows</a> · '
                   '<a href="/features/made-for/">Made for your kind of show</a> · '
                   '<a href="/features/performance/">Performance</a></p>'
                 + "<script>(function(){var m=" + json.dumps({i: u for i, u in FEATURE_URL.items()})
                 + ";var h=location.hash.slice(1);if(m[h])location.replace(m[h]);})();</script>")

# A page per area: a jump list, the features, then the next area.
group_pages = []
for n, (g, gtitle, gintro, ids) in enumerate(FEATURE_GROUPS):
    jump = "".join(f'<li><a href="#{i}">{_by_id[i]["title"]}</a></li>' for i in ids)
    body = [f'<p class="qc-lead">{gintro}</p><nav class="qc-jump" aria-label="On this page"><ul>{jump}</ul></nav>']
    for i in ids:
        f = _by_id[i]
        body.append(f'<section class="qc-feature" id="{i}"><h2>{f["title"]}</h2>' + md(f["body"], "README.md") + "</section>")
    if MORE[g]:
        body.append('<p class="qc-more"><strong>More:</strong> '
                    + " · ".join(f'<a href="{u}">{t}</a>' for t, u in MORE[g]) + "</p>")
    prev = FEATURE_GROUPS[n - 1] if n else None
    nxt = FEATURE_GROUPS[n + 1] if n + 1 < len(FEATURE_GROUPS) else None
    body.append('<nav class="qc-prevnext" aria-label="Areas">'
                + (f'<a href="/features/{prev[0]}/"><span>Previous</span>{prev[1]}</a>' if prev else '<a href="/features/"><span>Back to</span>All features</a>')
                + (f'<a class="qc-next" href="/features/{nxt[0]}/"><span>Next</span>{nxt[1]}</a>' if nxt else "")
                + "</nav>")
    group_pages.append({"slug": g, "title": gtitle, "menu_order": 10 + n, "parent": "features",
                        "content": wrap(STYLE + "".join(body))})

# --- Every feature (/features/every-feature/): one line per feature, by area,
# from tools/site/features.txt. Each links to its section of the guide; a
# heading or help file that doesn't exist stops the build (link_errors), so
# the list can't point at a section that moved.
EVERY_SRC = "tools/site/features.txt"
every_groups, _eg = [], None
for ln, line in enumerate(read(EVERY_SRC).splitlines(), 1):
    if not line.strip() or line.startswith("# "):
        continue
    if line.startswith("## "):
        _eg = (line[3:].strip(), [])
        every_groups.append(_eg)
        continue
    parts = [p.strip() for p in line.split("|")]
    if _eg is None or len(parts) not in (3, 4) or (len(parts) == 4 and parts[3] != "0.6"):
        raise SystemExit(f"{EVERY_SRC}:{ln}: want 'Name | file.md#heading | one line [| 0.6]' under a '## Group'")
    target = parts[1]
    if not target.startswith("/"):
        if not os.path.exists(os.path.join(REPO, "docs/features", target.partition("#")[0])):
            raise SystemExit(f"{EVERY_SRC}:{ln}: no help file docs/features/{target.partition('#')[0]}")
        target = "../../docs/features/" + target
    _eg[1].append((parts[0], target, parts[2], len(parts) == 4))
_every_n = sum(len(f) for _, f in every_groups)
_every = [f'<p class="qc-lead">Every feature qlcconsole adds to QLC+ 4, {_every_n} of them, one line each. '
          'Each name opens its page in the <a href="/guide/">user guide</a>. '
          'For the tour, start at <a href="/features/">Features</a>.</p>',
          '<nav class="qc-jump" aria-label="On this page"><ul>'
          + "".join(f'<li><a href="#{slug(g)}">{htmlmod.escape(g)}</a></li>' for g, _ in every_groups) + "</ul></nav>"]
for g, feats in every_groups:
    rows = "".join(f'<tr><td><a href="{htmlmod.escape(t)}">{htmlmod.escape(n)}</a>'
                   + (' <span class="qc-new">New in 0.6</span>' if new else "") + f"</td><td>{htmlmod.escape(d)}</td></tr>"
                   for n, t, d, new in feats)
    _every.append(f'<h2 id="{slug(g)}">{htmlmod.escape(g)}</h2>'
                  f'<table class="qc-every"><thead><tr><th>Feature</th><th>What it does</th></tr></thead><tbody>{rows}</tbody></table>')
every_page = {"slug": "every-feature", "title": "Every feature", "menu_order": 9, "parent": "features",
              "content": wrap(STYLE + rewrite("".join(_every), EVERY_SRC))}


# --- Home page: tools/site/home.html (its own design, DESIGN.md), with the
# newest release post as a line ({{NEWS}}, filled in once the posts are read).
home = read("tools/site/home.html")
home = re.sub(r"\A<!--.*?-->\s*", "", home, flags=re.S).replace("{{COURSE}}", COURSE)
for rp in re.findall(r"\{\{IMG:([^}]+)\}\}", home):
    if rp not in images:
        images.append(rp)
_fids = {f["id"] for f in features}
for fid in re.findall(r'href="/features/#([^"]+)"', home):
    if fid not in _fids:
        link_errors.append(f"tools/site/home.html: /features/#{fid}: no such feature in README.md")


# --- Download page, with the latest release's files from GitHub
def gh_json(*args):
    return json.loads(subprocess.check_output(["gh", *args, "-R", "sandinak/qlcconsole"]))

rel = gh_json("release", "view", "--json", "tagName,name,publishedAt,assets,url")
rows = []
for label, suf in [("Mac (Apple silicon or Intel, macOS 12+)", ".dmg"), ("Windows (64-bit)", "-setup.exe"),
                   ("Linux (x86_64)", ".AppImage"), ("Checksums", "SHA256SUMS")]:
    a = next((a for a in rel["assets"] if a["name"].endswith(suf)), None)
    if a:
        rows.append(f'<li><strong>{label}:</strong> <a href="{a["url"]}">{a["name"]}</a></li>')
download = (STYLE + f'<h2>Latest release: {rel["name"]}</h2><p>Published {rel["publishedAt"][:10]}. '
            f'<a href="{rel["url"]}">Release notes on GitHub</a></p><ul>' + "".join(rows) + "</ul>"
            + md(re.sub(r"\A\s*Releases are on.*?\n\n(?:\|[^\n]*\n)+", "",
                        section(readme, "Download and install"), flags=re.S), "README.md")
            + f'<p>Older builds and pre-releases: <a href="{GH}/releases">all releases</a>. '
              'Want something to open first? Try an <a href="/features/examples/">example show</a>, '
              'then <a href="/getting-started/">get started</a>.</p>'
              '<h2 id="source-code">Source code</h2>'
              f'<p>qlcconsole is free software under the Apache 2.0 licence. The source code is on GitHub: '
              f'<a href="{GH}">github.com/sandinak/qlcconsole</a>. '
              '<a href="/about/#for-developers">For developers</a> says how to build it and run the tests.</p>')

# --- Gallery: groups of pictures; load.py turns them into gallery blocks
alts = {}
for root, _, files in os.walk(os.path.join(REPO, "docs")):
    for fn in files:
        if fn.endswith(".md"):
            src = os.path.relpath(os.path.join(root, fn), REPO)
            t = read(src)
            for m in re.finditer(r"!\[([^\]]*)\]\(([^)\s]+)", t):
                alts.setdefault(posixpath.normpath(posixpath.join(posixpath.dirname(src), m.group(2))), m.group(1))
            for m in re.finditer(r'<img src="([^"]+)" alt="([^"]*)"', t):
                alts.setdefault(posixpath.normpath(posixpath.join(posixpath.dirname(src), m.group(1))), m.group(2))
for m in re.finditer(r'<img src="([^"]+)" alt="([^"]*)"', readme):
    alts.setdefault(m.group(1), m.group(2))

gallery = []
for line in read("tools/site/gallery.txt").splitlines():
    line = line.strip()
    if not line or line.startswith("#") and not line.startswith("## "):
        continue
    if line.startswith("## "):
        gallery.append({"title": line[3:], "items": []})
        continue
    path, _, cap = (s.strip() for s in line.partition("|"))
    if not os.path.exists(os.path.join(REPO, path)):
        raise SystemExit("gallery.txt: no such picture: " + path)
    cap = cap or alts.get(path) or ""
    if not cap:
        raise SystemExit("gallery.txt: no caption for " + path + " (add one after a |)")
    if path not in images:
        images.append(path)
    gallery[-1]["items"].append({"path": path, "caption": cap})

# --- Which board for which job: made at build time from the ratings in each
# board's layout file, as the help's table is (engine/src/surfaceratings.cpp),
# so the page can't go stale. A page asks for it with {{RATINGS}}.
RATING_JOBS = [("go", "GO / Back"), ("stop", "E-stop"), ("gm", "GM"), ("groups", "Group levels"),
               ("cues", "Cue list"), ("timeline", "Timeline"), ("build", "Programming")]


# The page is read by role, not by key: each role is the jobs it leans on,
# the first one (the role's main job) counted twice, so it follows the
# boards' own ratings. The best pick is the highest exact score; the cell
# shows it rounded half up. A role with "only" counts just those boards (you can't carry a
# desk board onto the stage); the rest show a dash with the reason.
RATING_ROLES = [
    ("Show caller", "Calls GO from the book in a theatre show", ("go", "stop", "cues"), None, ""),
    ("Busking operator", "Rides levels live: concerts, bands, dance", ("groups", "gm", "stop"), None, ""),
    ("Programmer", "Writes the looks and cues before the show", ("build", "groups", "cues"), None, ""),
    ("Playback to music", "Runs a show laid out on the timeline", ("timeline", "go", "stop"), None, ""),
    ("On the stage", "Focus calls, rehearsals, a tech working alone", ("go", "stop"),
     ("DualSense / DS4",), "a desk board: it stays at the desk"),
]


def _board_ratings():
    d = os.path.join(REPO, "resources", "inputprofiles", "layouts")
    boards = []
    for fn in sorted(os.listdir(d)):
        if fn.endswith(".json"):
            with open(os.path.join(d, fn), encoding="utf-8") as f:
                j = json.load(f)
            if j.get("ratings"):
                boards.append((j["ratings"].get("order", 0), j["name"], j["ratings"]["cells"]))
    if not boards:
        raise SystemExit("no board ratings in resources/inputprofiles/layouts")
    boards.sort(key=lambda b: (not benched(b[1]), -sum(b[1] in p for p in OUR_PICKS.values()), b[0]))
    names = {n for _, n, _ in boards}
    for role, _, jobs, only, _ in RATING_ROLES:
        if only and not set(only) <= names:
            raise SystemExit("RATING_ROLES: no board named " + ", ".join(set(only) - names))
        for k in jobs:
            if k not in dict(RATING_JOBS):
                raise SystemExit("RATING_ROLES: unknown job " + k)
    return boards


RATING_WORDS = ["Can't", "Poor", "Weak", "OK", "Good", "Great"]


def role_score(cells, jobs):
    vals = [cells.get(k, [0, ""])[0] for k in jobs]
    return (2 * vals[0] + sum(vals[1:])) / (len(vals) + 1)


# Which boards have been used on a real unit (the owner's bench or a show),
# and how. A rating says what the board's controls can do on paper (its
# profile, played through the simulator in the tests); only a board listed
# here has been held to it in use. The others are shown as "Not yet
# benched": their numbers greyed, never a best pick. Add a board here only
# when it has been used, with when and how.
BENCHED = {n: "Tried on our own unit, December 2026" for n in (
    "Behringer X-Touch", "APC40 mkII", "APC64", "APC mini mk2", "Akai LPD8 mk2", "MaizeDMX Playback Controller",
    "PMJ Black 1", "PreSonus FaderPort 2", "DualSense / DS4")}
# Not yet: the iCON P1-M (the owner, 2026-12-18: "p1m we need to test").

# The board we recommend for each role, from using them (the owner,
# 2026-12-18 and 2026-12-24: the X-Touch, "the best one so far", for running
# the show, programming and playback to music; a pad on the stage. For busking, the APC64 since 2026-12-24: Akai no longer makes the APC40 mkII). A role with none names no pick: the
# ratings above only say what a board's controls can do, not how it holds
# up in use, so they never pick a board by themselves.
OUR_PICKS = {
    "Programmer": ("Behringer X-Touch",),
    "Playback to music": ("Behringer X-Touch",),
    "Show caller": ("Behringer X-Touch",),
    "Busking operator": ("APC64",),
    "On the stage": ("DualSense / DS4",),
}


# Boards on the site under their maker's name, where the app's differs.
SITE_NAMES = {"PMJ Black 1": "PMJ Blackout X1"}


def our_pick(role, name):
    return name in OUR_PICKS.get(role, ())


def benched(name):
    return BENCHED.get(name, "")


def role_scores():
    """Each board's score for each role, and the best score per role (99
    when no board is good enough to be called the best pick)."""
    boards = _board_ratings()
    scores = {}
    for role, _, jobs, only, _ in RATING_ROLES:
        for _, name, cells in boards:
            scores[role, name] = None if only and name not in only else role_score(cells, jobs)
    best = {}
    for role, *_ in RATING_ROLES:
        used = [v for (r, n), v in scores.items() if r == role and v is not None and benched(n)]
        # A best pick needs at least two benched boards to be better than.
        best[role] = max(used) if len(used) >= 2 and max(used) >= 3.5 else 99
    return boards, scores, best


def ratings_html():
    E = htmlmod.escape
    boards, scores, best = role_scores()
    out = ['<p class="qc-roles-key">Each board for each role: 5 Great, 4 Good, 3 OK, 2 Weak, 1 Poor, 0 Can\'t. '
           '<span class="qc-best-key">Our pick</span> = the board we recommend for that role, from using them ourselves. '
           'The numbers say what a board\'s controls can do, not how it holds up in use.'
           + (' <span class="qc-untested-key">Grey</span> = not yet benched: tested in the simulator only.'
              if any(not benched(n) for _, n, _ in boards) else '') + '</p>',
           '<div class="qc-roles-wrap"><table class="qc-roles">',
           '<thead><tr><th scope="col">Board</th>']
    for role, what, *_ in RATING_ROLES:
        out.append(f'<th scope="col">{E(role)}<span>{E(what)}</span></th>')
    out.append('</tr></thead><tbody>')
    for _, name, cells in boards:
        used = benched(name)
        tag = '' if used else '<span class="qc-untested">Not yet benched</span>'
        if name in LEGACY:
            tag += '<span class="qc-untested">Legacy</span>'
        out.append(f'<tr><th scope="row">{E(SITE_NAMES.get(name, name))}{tag}</th>')
        for role, _, jobs, only, why in RATING_ROLES:
            exact = scores[role, name]
            if exact is None:
                out.append(f'<td class="qc-na" title="{E(why)}"><b>Desk only</b><span class="qc-sr">: {E(why)}</span></td>')
                continue
            detail = "; ".join(f"{dict(RATING_JOBS)[k]} {cells.get(k, [0])[0]}" for k in jobs)
            v = int(exact + 0.5)
            cls = "qc-best" if our_pick(role, name) else (f"qc-s{v}" if used else "qc-ut")
            star = cls == "qc-best"
            word = "Our pick" if star else (RATING_WORDS[v] if used else "On paper")
            out.append(f'<td class="{cls}" title="{E(detail)}"><b>{v}'
                       + (' <span aria-hidden="true">&#9733;</span>' if star else '')
                       + f'</b><i>{word}</i></td>')
        out.append('</tr>')
    out.append('</tbody></table></div>')
    out.append('<p class="qc-roles-how">A role\'s number is the average of the jobs it leans on, '
               'its main job (the first) counted twice; hover a number to see them: '
               + "; ".join(f"<b>{E(r)}</b>: " + ", ".join(dict(RATING_JOBS)[k] for k in j)
                           for r, _, j, _, _ in RATING_ROLES) + '.</p>')
    # The per-job detail, with each reason, folded away under the matrix.
    out.append('<details class="qc-jobs"><summary>Every board, every job, with the reason for each number</summary>'
               '<div class="qc-roles-wrap"><table><thead><tr><th scope="col">Board</th>'
               + "".join(f'<th scope="col">{E(l)}</th>' for _, l in RATING_JOBS) + '</tr></thead><tbody>')
    for _, name, cells in boards:
        out.append(f'<tr><th scope="row">{E(SITE_NAMES.get(name, name))}</th>' + "".join(
            f'<td><b>{cells.get(k, [0, ""])[0]}</b> {E(cells.get(k, [0, ""])[1])}</td>' for k, _ in RATING_JOBS) + '</tr>')
    out.append('</tbody></table></div></details>')
    return "".join(out)


# A picture as a thumbnail: small, captioned with its alt text, and a click
# opens the full screenshot (news posts, and pages with "thumbs: yes").
def thumbify(html):
    def thumb(m):
        tag = m.group(1)
        if "data-nothumb" in tag:
            return m.group(0)
        src = re.search(r'src="(\{\{IMG:[^}]+\}\})"', tag)
        if src is None:
            return m.group(0)
        alt = re.search(r'alt="([^"]*)"', tag)
        cap = f'<figcaption>{alt.group(1)}</figcaption>' if alt else ''
        return (f'<figure class="qc-thumb"><a href="{src.group(1)}" target="_blank" rel="noopener">'
                f'{tag}</a>{cap}</figure>')
    html = re.sub(r'<p>\s*(<img[^>]*>)\s*</p>', thumb, html)
    html = re.sub(r'(?<!rel="noopener">)(<img[^>]*>)', lambda m: thumb(m) if 'qc-thumb' not in m.string[max(0, m.start() - 120):m.start()] else m.group(0), html)
    return html


# --- A page per board (tools/site/pages/boards/*.md). Its front matter names
# the board's layout (resources/inputprofiles/layouts/NAME.layout.json) and
# its four show keys; the rest of the page's facts are read from the repo at
# build time: the drawing the app makes of it (docs/images/), the controls
# in its profile (each one played in the tests), its size, and its scores by
# role from the same ratings as Which board for which job. Its own words are
# only what it is for. {{BOARD}} in the page puts those facts there;
# {{BOARDTABLE}} (Control surfaces) lists them all; {{BOARDCARDS}} (Hardware) shows the featured one.
BOARD_DIR = "tools/site/pages/boards/"
BOARD_KEYS = [("go", "GO"), ("back", "Back"), ("stop", "STOP"), ("gm", "Grand Master")]


def _rel(src_file, repo_path):
    if not os.path.exists(os.path.join(REPO, repo_path)):
        raise SystemExit(f"{src_file}: no such file: {repo_path}")
    return posixpath.relpath(repo_path, posixpath.dirname(src_file))


def _load_boards():
    out = []
    d = os.path.join(REPO, BOARD_DIR)
    for fn in sorted(os.listdir(d)) if os.path.isdir(d) else []:
        if not fn.endswith(".md"):
            continue
        meta, body = front_matter(read(BOARD_DIR + fn))
        meta["file"] = BOARD_DIR + fn
        meta["body"] = body
        for k in ("slug", "title", "layout", "drawing", "card", "buy") + tuple(k for k, _ in BOARD_KEYS):
            if not meta.get(k):
                raise SystemExit(f"{BOARD_DIR}{fn}: front matter needs {k}:")
        lay = f"resources/inputprofiles/layouts/{meta['layout']}.layout.json"
        with open(os.path.join(REPO, lay), encoding="utf-8") as f:
            j = json.load(f)
        qxi = f"resources/inputprofiles/{meta['layout']}.qxi"
        meta["controls"] = len(re.findall(r"<Channel\s", read(qxi)))
        meta["name"] = j["name"]
        meta["cells"] = j.get("ratings", {}).get("cells", {})
        meta["size"] = (j.get("published", {}).get("widthMm"), j.get("published", {}).get("heightMm"))
        meta["url"] = f"/features/control-surfaces/{meta['slug']}/"
        if meta.get("size_mm"):  # the maker's own figure, over the drawing's
            meta["size"] = tuple(float(x) for x in meta["size_mm"].split("x"))
        _rel(meta["file"], meta["drawing"])
        if meta.get("photo"):
            _rel(meta["file"], meta["photo"])
        out.append(meta)
    out.sort(key=lambda b: (int(b.get("menu_order", 50)), b["title"]))
    return out


BOARDS = _load_boards()
LEGACY = {b["name"] for b in BOARDS if b.get("legacy") == "yes"}  # no longer made


def _inches(mm):
    return f"{mm / 25.4:.1f}".rstrip("0").rstrip(".")


def board_facts(b):
    """The facts block of a board's page, as Markdown (with HTML)."""
    E = htmlmod.escape
    src = b["file"]
    _, scores, best = role_scores()
    out = []
    if b.get("photo"):
        out += [f"![{b.get('photo_alt') or b['title']}]({_rel(src, b['photo'])})", ""]
    out += [f"![{b.get('drawing_alt') or b['title'] + ' as the app draws it, each control labelled with its job'}]"
            f"({_rel(src, b['drawing'])})", ""]
    # Good for: every role, best first, its word and number as on Which board.
    used = benched(b["name"])
    if not used:
        out += ['<p class="qc-benchnote qc-untested-note"><b>Not yet benched.</b> These ratings say what its '
                'controls can do on paper. Every control is played in the simulator, but we have not yet run a '
                'show on a real one. <a href="https://github.com/sandinak/qlcconsole/issues/new">Tell us</a> '
                'how yours does.</p>', ""]
    roles = []
    for role, what, *_ in RATING_ROLES:
        v = scores.get((role, b["name"]))
        if v is not None:
            roles.append((v, role, what, our_pick(role, b["name"])))
    roles.sort(key=lambda r: (not r[3], -r[0]))
    chips = []
    for v, role, what, star in roles:
        n = int(v + 0.5)
        word = "Our pick" if star else (RATING_WORDS[n] if used else "On paper")
        chips.append(f'<li class="qc-g{"b" if star else (n if used else "u")}" title="{E(what)}"><b>{E(role)}</b>'
                     f'<span>{n}{" &#9733;" if star else ""} {word}</span></li>')
    out += ['<div class="qc-goodfor" markdown="0"><p>' + ("Good for" if used else "On paper, good for") + ', by role '
            '(<a href="/features/which-board/">how these are scored</a>):</p>'
            f'<ul>{"".join(chips)}</ul></div>', ""]
    rows = ["| Job | On this board |", "|---|---|"]
    rows += [f"| {label} | {b[k]} |" for k, label in BOARD_KEYS]
    rows.append(f"| Controls tested | {b['controls']}, every key, fader and knob in its profile |")
    w, h = b["size"]
    if w and h:
        rows.append(f"| Size | {_inches(w)} × {_inches(h)} in ({w:g} × {h:g} mm) |")
    rows.append("| Set-up | " + (b.get("setup") or "Sets itself up when you plug it in, with **Undo**") + " |")
    rows.append(f"| Where to buy | {b['buy']} |")
    out += rows + [""]
    return "\n".join(out)


def board_footer(b):
    cells = b["cells"]
    out = ["## How it rates", "",
           "Each job from **5** (the best way to do it on any board) to **0** (it can't).", "",
           "| Job | Rating | Why |", "|---|---|---|"]
    out += [f"| {label} | **{cells.get(k, [0, ''])[0]}** | {cells.get(k, [0, ''])[1]} |" for k, label in RATING_JOBS]
    out += ["", "## Every key, in full", "",
            f"The guide's page for the {b['title']} has every key, lamp and setting, and the checklist "
            f"to run on your own unit: [{b['title']} in the guide]({_rel(b['file'], 'docs/features/control-surfaces.md')}#{b['guide']}).",
            "", "Other boards: [Control surfaces](/features/control-surfaces/) · "
            "[Which board for which job](/features/which-board/)", ""]
    return "\n".join(out)


def boards_table(src_file):
    """Control surfaces: a card per board, linked to its page, then each one's four keys."""
    rows = ["| Board | GO | Back | STOP | Grand Master | Controls tested |", "|---|---|---|---|---|---|"]
    rows += [f"| [{b['title']}]({b['url']}) | {b['go']} | {b['back']} | {b['stop']} | {b['gm']} | {b['controls']} |"
             for b in BOARDS]
    return _cards(src_file, [b for b in BOARDS if b["name"] not in LEGACY]) + "\n" + "\n".join(rows) + "\n"


def board_cards(src_file):
    """Hardware: the featured board only; the rest are on Control surfaces."""
    return _cards(src_file, [b for b in BOARDS if b.get("featured") == "yes"])


def _cards(src_file, boards):
    """A card per board, a featured one large."""
    E = htmlmod.escape
    out = ['<div class="qc-bcards">']
    for b in boards:
        pic = b.get("photo") or b["drawing"]
        feat = " qc-feat" if b.get("featured") == "yes" else ""
        out.append(f'<a class="qc-bcard{feat}" href="{b["url"]}"><img data-nothumb="1" src="{_rel(src_file, pic)}" '
                   f'alt="{E(b["title"])}"><span><b>{E(b["title"])}</b>'
                   + ('<i>Featured</i>' if feat else '') + f'{E(b["card"])}</span></a>')
    out.append("</div>")
    return "\n".join(out) + "\n"


# On every "Coming from" page of a system with no importer: how a show is
# made again, and where to read on. One text, so the pages can't drift apart.
REBUILD = """Then make it again here:

1. **Patch the lights.** Add each model with how many you have, and give them
   the addresses they already have. The rig's cabling stays as it is.
2. **Make the groups,** with the names you're used to.
3. **Make the palettes:** colours, positions and beams.
4. **Write the cues** in the **Show Tree**. Set **Numbering** to **Free
   numbers** and keep the numbers your stage manager calls.
5. **Watch it through** in the Rig Overview, then on the rig."""
MOREHELP = ("In full, in the user guide: [Getting started](../../../docs/features/getting-started.md) · "
            "[Fixtures](../../../docs/features/fixture-manager.md) · "
            "[Show Tree](../../../docs/features/show-tree.md). "
            "Know another desk too? [Coming from another system](/getting-started/coming-from/).")


def page_html(meta, body, src):
    body = body.replace("{{REBUILD}}", REBUILD).replace("{{MOREHELP}}", MOREHELP)
    board = meta.get("layout") and next((b for b in BOARDS if b["file"] == src), None)
    if board:
        body = body.replace("{{BOARD}}", board_facts(board)) + "\n" + board_footer(board)
    body = body.replace("{{BOARDTABLE}}", boards_table(src) if "{{BOARDTABLE}}" in body else "")
    body = body.replace("{{LEGACYCARDS}}", _cards(src, [b for b in BOARDS if b["name"] in LEGACY])
                        if "{{LEGACYCARDS}}" in body else "")
    body = body.replace("{{BOARDCARDS}}", board_cards(src) if "{{BOARDCARDS}}" in body else "")
    return md(body, src)


# --- pages from tools/site/pages/*.md (and the board pages)
extra_pages = []
for fn in sorted(os.listdir(os.path.join(HERE, "pages"))) + [b["file"][len("tools/site/pages/"):] for b in BOARDS]:
    if fn.endswith(".md"):
        meta, body = front_matter(read("tools/site/pages/" + fn))
        if meta.get("layout"):
            meta.setdefault("parent", "control-surfaces")
        html = page_html(meta, body, "tools/site/pages/" + fn)
        if "{{RATINGS}}" in html:
            html = re.sub(r"(<p>)?\{\{RATINGS\}\}(</p>)?", lambda _: ratings_html(), html)
        if meta.get("toc") == "yes":
            # A contents list from the page's ## headings, then the ### items
            # under the first section that has them (the boards).
            heads = [(int(m.group(1)), m.group(2), m.group(3))
                     for m in re.finditer(r'<h([23]) id="([^"]+)">(.*?)</h\1>', html)]
            secs = [(i, t) for lv, i, t in heads if lv == 2]
            subs = []
            for lv, i, t in heads:
                if lv == 2 and subs:
                    break
                if lv == 3:
                    subs.append((i, t))
            def lst(items): return "<ul>" + "".join(f'<li><a href="#{i}">{t}</a></li>' for i, t in items) + "</ul>"
            html = ('<div class="qc-pagetoc"><p><strong>On this page</strong></p>' + lst(secs)
                    + ("<p><strong>The boards</strong></p>" + lst(subs) if subs else "") + "</div>" + html)
        html = thumbify(html) if meta.get("thumbs") == "yes" else html.replace("<p><img", '<p class="qc-example"><img')
        extra_pages.append({"slug": meta["slug"], "title": meta["title"],
                            "menu_order": int(meta.get("menu_order", 50)), "parent": meta.get("parent", ""),
                            "content": wrap(STYLE + html),
                            # A board page shares its name with the guide's page for that
                            # board (guide/boards/x-touch): it is found under its own parent.
                            **({"key": "board/" + meta["slug"], "match_parent": True} if meta.get("layout") else
                               # match_parent: yes = a page whose slug a guide page also has (coming-from-eos)
                               {"key": meta.get("parent", "") + "/" + meta["slug"], "match_parent": True}
                               if meta.get("match_parent") == "yes" else {})})

# --- The user guide (/guide/): the in-app help, page by page (guide.txt)
GUIDE_STYLE = """<style>
.qc-guide .qc-crumbs{font-size:.85em;opacity:.8;margin:0 0 .8em}
.qc-guide .qc-crumbs a{text-decoration:none}
.qc-guide .qc-gbar{display:flex;flex-wrap:wrap;gap:.6em 1.2em;align-items:center;margin:0 0 1.2em}
.qc-search{display:flex;gap:.4em;margin:0}
.qc-search input{padding:.35em .6em;border:1px solid rgba(127,127,127,.5);border-radius:6px;min-width:12em;font:inherit;background:transparent;color:inherit}
.qc-search button,.qc-keys button{padding:.35em .8em;border:1px solid rgba(127,127,127,.5);border-radius:6px;background:transparent;color:inherit;font:inherit;cursor:pointer}
.qc-keys{font-size:.85em;display:none;gap:.3em;align-items:center}
.qc-guide.qc-js .qc-keys{display:flex}
.qc-keys button[aria-pressed=true]{background:#1f6feb;border-color:#1f6feb;color:#fff}
.qc-onpage{border:1px solid rgba(127,127,127,.3);border-radius:8px;padding:.6em 1em;margin:0 0 1.8em;font-size:.95em}
.qc-onpage strong{display:block;margin-bottom:.3em}
.qc-onpage ul{margin:0;padding-left:1.2em;columns:2 16em}
.qc-onpage li{margin:.15em 0;break-inside:avoid}
.qc-guide h2{scroll-margin-top:1.5em;margin-top:2.2em}
.qc-guide h3,.qc-guide h4{scroll-margin-top:1.5em}
.qc-fig{margin:1.2em 0}
.qc-fig img{max-width:100%;height:auto;border:1px solid rgba(127,127,127,.35);border-radius:6px;cursor:zoom-in}
.qc-fig figcaption{font-size:.8em;opacity:.75;margin-top:.3em}
.qc-prevnext{display:flex;justify-content:space-between;gap:1em;margin:3em 0 1em;padding-top:1em;border-top:1px solid rgba(127,127,127,.3)}
.qc-prevnext a{text-decoration:none;max-width:48%}
.qc-prevnext span{display:block;font-size:.8em;opacity:.7}
.qc-prevnext .qc-next{text-align:right;margin-left:auto}
.qc-gfoot{font-size:.85em;opacity:.8}
.qc-parts{font-size:.92em;margin:0 0 1em}
.qc-parts ol{display:flex;flex-wrap:wrap;gap:.3em .4em;list-style:none;padding:0;margin:.3em 0 0}
.qc-parts li{border:1px solid rgba(127,127,127,.3);border-radius:999px;padding:.15em .7em}
.qc-parts li[aria-current]{background:rgba(31,111,235,.12);border-color:#1f6feb}
.qc-parts a{text-decoration:none}
.qk-mac+.qk-pc::before{content:" / "}
.qc-guide[data-keys=mac] .qk-pc,.qc-guide[data-keys=pc] .qk-mac{display:none}
.qc-guide[data-keys=pc] .qk-pc::before{content:none}
.qc-cards{display:grid;grid-template-columns:repeat(auto-fill,minmax(260px,1fr));gap:1.2em;margin:1.5em 0 2.5em}
.qc-cards section{border:1px solid rgba(127,127,127,.3);border-radius:8px;padding:.9em 1.1em}
.qc-cards h2{font-size:1.15em;margin:0 0 .3em}
.qc-cards p{margin:0 0 .6em;font-size:.92em;opacity:.85}
.qc-cards .qc-start{font-weight:600}
.qc-cards ul{margin:.3em 0 0;padding-left:1.1em;font-size:.95em}
.qc-cards li{margin:.2em 0}
.qc-find{margin:1em 0 .5em}
.qc-find input{width:100%;max-width:30em;padding:.45em .7em;border:1px solid rgba(127,127,127,.5);border-radius:6px;font:inherit;background:transparent;color:inherit}
.qc-find ol{list-style:none;padding:0;margin:.5em 0}
.qc-find li{margin:.25em 0}
.qc-find li span{font-size:.85em;opacity:.7}
.qc-all summary{cursor:pointer;font-weight:600}
.qc-all ol{columns:2 18em}
</style>"""

# Keys: the help writes a Mac's (⌘⇧Z); the guide shows the visitor's own, as
# the app does off a Mac (HelpBrowser::keysForPlatform, ported).
KEY_GLYPHS = "⌃⌥⇧⌘"
KEY_RUN = re.compile(r"(Ctrl/)?([⌃⌥⇧⌘]+)([^\W_]+|[^\s\-+)|/<&])?")
KEY_NOTE = "⌘ is Ctrl on Windows and Linux; ⌥ is Alt."


def pc_keys(mods, key):
    ctrl = any(c in "⌃⌘" for c in mods)
    alt, shift = "⌥" in mods, "⇧" in mods
    out = "+".join([m for m, on in (("Ctrl", ctrl), ("Alt", alt), ("Shift", shift)) if on])
    if key:
        out += "+" + {"↩": "Enter", "⎋": "Esc", "⌫": "Backspace"}.get(key, key)
    return out


def dual_keys(html):
    """Each Mac key in the text as both: the page shows the visitor's."""
    found = [False]

    def both(mac, pc):
        found[0] = True
        return f'<span class="qk"><span class="qk-mac">{mac}</span><span class="qk-pc">{pc}</span></span>'

    def text(t):
        if KEY_NOTE in t:
            t = t.replace(KEY_NOTE, "\0")
        t = KEY_RUN.sub(lambda m: both(m.group(0), pc_keys(m.group(2), m.group(3) or "")), t)
        return t.replace("\0", both(KEY_NOTE, "On a Mac, Ctrl is ⌘ and Alt is ⌥."))

    parts = re.split(r"(<[^>]+>)", html)
    html = "".join(p if p.startswith("<") else text(p) for p in parts)
    return html, found[0]


def figures(html):
    """A help picture: as wide as the page, a click opens it full size."""
    def fig(m):
        tag = m.group(1)
        src = re.search(r'src="([^"]+)"', tag).group(1)
        alt = re.search(r'alt="([^"]*)"', tag)
        cap = f"<figcaption>{alt.group(1)}</figcaption>" if alt and alt.group(1) else ""
        tag = tag.replace("<img ", '<img loading="lazy" ', 1)
        return f'<figure class="qc-fig"><a href="{src}" target="_blank" rel="noopener">{tag}</a>{cap}</figure>'
    return re.sub(r"<p>\s*(<img[^>]*>)\s*</p>", fig, html)


def board_ratings(fn):
    with open(os.path.join(REPO, "resources", "inputprofiles", "layouts", fn), encoding="utf-8") as f:
        j = json.load(f)
    cells = j["ratings"]["cells"]
    rows = ["## How it rates", "",
            f"Each job from **5** (the best way to do it on any board) to **0** (it can't). "
            f"Every board side by side: [Which board for which job](/features/which-board/).", "",
            *([] if benched(j.get("name", "")) or "Gamepads" in fn else
              ["*Not yet benched: these say what its controls can do on paper, tested in the simulator only.*", ""]),
            "| Job | Rating | Why |", "|---|---|---|"]
    rows += [f"| {label} | **{cells.get(k, [0, ''])[0]}** | {cells.get(k, [0, ''])[1]} |" for k, label in RATING_JOBS]
    return "\n".join(rows) + "\n"


def trouble_index(page_units):
    """Symptom -> page: the bold symptom lines and the ### questions of
    troubleshooting.md, then the trouble sections elsewhere (@see:)."""
    d = guide.doc("docs/features/troubleshooting.md")
    out = ["Find what you see, then follow the link. "
           "Everything here is in [Troubleshooting](troubleshooting.md) too.", ""]
    for s in d.sections:
        url = G_ANCHORS[(d.path, s["slug"])]
        items, anchor = [], s["slug"]
        fence = False
        for line in s["text"].splitlines()[1:]:
            if line.startswith("```"):
                fence = not fence
            if fence:
                continue
            h = re.match(r"^#{3,4}\s+(.*)", line)
            if h:
                anchor = guide.heading_slug(guide.plain(h.group(1)))
                items.append((guide.plain(h.group(1)), anchor))
                continue
            b = re.match(r"^\*\*(.+?)\*\*", line)
            if b and re.search(r"[.?!]$", b.group(1).strip()):
                items.append((guide.plain(b.group(1)).rstrip("."), anchor))
        if items:
            out.append(f"### {s['title']}")
            out.append("")
            out += [f"- [{t}]({url}#{a})" for t, a in items]
            out.append("")
    see = [u[5:] for u in page_units if u.startswith("@see:")]
    if see:
        out += ["### Elsewhere in the guide", ""]
        for u in see:
            name, _, slug = u.partition("#")
            path = guide.guide_path(name)
            sec = guide.doc(path).anchor_unit
            if (path, slug) not in G_ANCHORS:
                link_errors.append(f"guide.txt: @see:{u}: no such heading")
                continue
            title = next((x["title"] for s in guide.doc(path).sections for x in [s] + s["subs"] if x["slug"] == slug), slug)
            out.append(f"- [{title}]({G_ANCHORS[(path, slug)]}#{slug})")
    return "\n".join(out) + "\n"


def guide_body(p):
    """A guide page's HTML: each unit rendered from its own file, so its
    links resolve as the help's do."""
    chunks = []
    for u in p.units:
        if u == "@trouble-index":
            chunks.append(md_help(trouble_index(p.units), "docs/features/troubleshooting.md"))
        elif u.startswith("@h2:"):        # a heading of the site's own (guide.txt: @h2:Checking_it)
            t = u[4:].replace("_", " ")
            chunks.append(f'<h2 id="{guide.heading_slug(t)}">{htmlmod.escape(t)}</h2>')
        elif u.startswith("@ratings:"):
            chunks.append(md_help(board_ratings(u[9:]), "docs/features/control-surfaces.md"))
        elif u.startswith("@"):
            continue
        else:
            for path, key, text in guide.expand(u):
                if text.strip():
                    chunks.append(md_help(text, path))
    h = "\n".join(chunks)
    # The site's Keys switch shows each key the visitor's way, so the help's
    # note that keys are written the Mac way would only contradict it.
    h = re.sub(r"<blockquote>\s*<p>Shortcuts are written the Mac way\..*?</p>\s*</blockquote>\s*", "", h, flags=re.S)
    # The page's own title is WordPress's heading: a first heading that
    # says the same goes, its anchor stays.
    m = re.match(r'\s*<h([23]) id="([^"]+)">(.*?)</h\1>', h, re.S)
    same = lambda t: re.sub(r"^the\s+", "", t.strip().lower())
    if m and same(htmlmod.unescape(re.sub(r"<[^>]+>", "", m.group(3)))) == same(p.title):
        h = f'<span id="{m.group(2)}"></span>' + h[m.end():]
    return figures(h)


def on_this_page(h):
    heads = re.findall(r'<h2 id="([^"]+)">(.*?)</h2>', h, re.S)
    if len(heads) < 3:
        heads += re.findall(r'<h3 id="([^"]+)">(.*?)</h3>', h, re.S)
        heads.sort(key=lambda x: h.index(f'id="{x[0]}"'))
    if len(heads) < 4:
        return ""
    items = "".join(f'<li><a href="#{a}">{re.sub(r"<[^>]+>", "", t)}</a></li>' for a, t in heads)
    return f'<nav class="qc-onpage" aria-label="On this page"><strong>On this page</strong><ul>{items}</ul></nav>'


SEARCH = ('<form class="qc-search" role="search" action="/" method="get">'
          '<input type="search" name="s" placeholder="Search the guide" aria-label="Search the guide">'
          '<input type="hidden" name="qlc_guide" value="1"><button type="submit">Search</button></form>')
KEYS_JS = """<script>(function(){var g=document.currentScript.parentNode;g.classList.add('qc-js');
var k;try{k=localStorage.getItem('qc-keys')}catch(e){}
if(!k){var p=(navigator.userAgentData&&navigator.userAgentData.platform)||navigator.platform||'';k=/mac|iphone|ipad/i.test(p)?'mac':'pc'}
function set(v){g.setAttribute('data-keys',v);g.querySelectorAll('.qc-keys button').forEach(function(b){b.setAttribute('aria-pressed',b.dataset.k===v)});try{localStorage.setItem('qc-keys',v)}catch(e){}}
g.querySelectorAll('.qc-keys button').forEach(function(b){b.onclick=function(){set(b.dataset.k)}});set(k)})();</script>"""
KEYS_BAR = ('<span class="qc-keys" aria-label="Keys for">Keys: <button type="button" data-k="mac">Mac</button>'
            '<button type="button" data-k="pc">Windows &amp; Linux</button></span>')


def guide_help_name(p):
    """The in-app guide this page comes from, for the 'in the app' line."""
    for u in p.units:
        if not u.startswith("@"):
            path = guide.guide_path(u.split("#")[0].split("@")[0])
            return guide.doc(path).title
    return None


g_order = [p for p in G_PAGES if not p.link]
g_by_path = {p.path: p for p in g_order}
for i, p in enumerate(g_order):
    p.prev = g_order[i - 1] if i else None
    p.next = g_order[i + 1] if i + 1 < len(g_order) else None
    if p.parent and p.parent not in g_by_path:
        raise SystemExit(f"guide.txt: {p.path}: its parent {p.parent} is not a page before it")
# Previous and Next walk a topic's own pages in order (the How do I… pages
# sit in several sections of guide.txt, and Next used to leave the set after
# one); past its last page they go on to what follows the topic.
for t in g_order:
    kids = [q for q in g_order if q.parent == t.path]
    if not kids:
        continue
    run = [t] + kids
    after = next((q for q in g_order[g_order.index(kids[-1]) + 1:] if q.parent != t.path), None)
    for j, q in enumerate(run):
        if j:
            q.prev = run[j - 1]
        q.next = run[j + 1] if j + 1 < len(run) else after

guide_pages, find_list = [], []
for i, p in enumerate(g_order):
    body = guide_body(p)
    body, has_keys = dual_keys(body)
    # A topic's pages sit in its section (How do I… is under Get started on
    # every one of them), and a name never shows twice in a row.
    top = g_by_path[p.parent] if p.parent else p
    crumbs = ['<a href="/guide/">Guide</a>', top.card["title"]]
    if p.parent and top.title != top.card["title"]:
        crumbs.append(f'<a href="{top.url}">{top.title}</a>')
    pn = '<nav class="qc-prevnext" aria-label="Previous and next">'
    if p.prev:
        pn += f'<a class="qc-prev" href="{p.prev.url}"><span>← Previous</span>{p.prev.title}</a>'
    if p.next:
        pn += f'<a class="qc-next" href="{p.next.url}"><span>Next →</span>{p.next.title}</a>'
    pn += "</nav>"
    # The pages of this topic (Show Tree: Overview, Quick start, ...), on
    # each of them, so the parts of a long guide are one click apart.
    topic = g_by_path[p.parent] if p.parent else p
    parts = [topic] + [q for q in g_order if q.parent == topic.path]
    parts_html = ""
    if len(parts) > 1:
        lis = "".join(f'<li aria-current="page"><strong>{q.title if q is not topic else "Overview"}</strong></li>' if q is p
                      else f'<li><a href="{q.url}">{q.title if q is not topic else "Overview"}</a></li>' for q in parts)
        parts_html = (f'<nav class="qc-parts" aria-label="{topic.title}: its pages">'
                      f'<strong>{topic.title}, in {len(parts)} pages</strong><ol>{lis}</ol></nav>')
    src = guide_help_name(p)
    foot = ('<p class="qc-gfoot">' + (f"In the app this is in the <em>{src}</em>{'' if src.lower().endswith('guide') else ' guide'}: press F1 where you are, "
                                       "or open Help ▸ All Guides. " if src else "")
            + 'Something wrong or missing here? Tell us through <a href="/support/">Support</a>.</p>')
    content = (GUIDE_STYLE + f'<div class="qc-guide">'
               + f'<p class="qc-crumbs">{" › ".join(crumbs)}</p>'
               + f'<div class="qc-gbar">{SEARCH}{KEYS_BAR if has_keys else ""}</div>'
               + parts_html + on_this_page(body) + body + pn + foot
               + (KEYS_JS if has_keys else "") + "</div>")
    guide_pages.append({"slug": p.path.rpartition("/")[2], "key": "guide/" + p.path, "title": p.title,
                        "menu_order": i + 1, "parent": "guide/" + p.parent if p.parent else "guide",
                        "match_parent": True, "content": wrap(content)})
    find_list.append([p.title, p.url, p.card["title"]])
    for a, t in re.findall(r'<h[23] id="([^"]+)">(.*?)</h[23]>', body, re.S):
        find_list.append([htmlmod.unescape(re.sub(r"<[^>]+>", "", t)).strip(), p.url + "#" + a, p.title])

# The landing page: the cards, a box that finds any heading, and every page.
cards_html = ['<div class="qc-cards">']
for c in G_CARDS:
    start = g_by_path[c["start"]]
    links = []
    for kind, x in c["pages"]:
        q = g_by_path[x] if kind == "ref" else x
        if q is start or (kind == "page" and q.parent and q.parent in [y.path for k2, y in c["pages"] if k2 == "page"]):
            continue
        links.append(f'<li><a href="{q.url}">{q.title}</a></li>')
    cards_html.append(f'<section><h2>{c["title"]}</h2><p>{c["blurb"]}</p>'
                      f'<a class="qc-start" href="{start.url}">Start here: {start.title} →</a>'
                      f'<ul>{"".join(links)}</ul></section>')
cards_html.append("</div>")
all_html = ['<details class="qc-all"><summary>Every page of the guide, in order</summary><ol>']
for p in G_PAGES:
    all_html.append(f'<li><a href="{p.url}">{p.title}</a></li>')
all_html.append("</ol></details>")
FIND_JS = ("<script>(function(){var L=" + json.dumps(find_list, ensure_ascii=False).replace("</", "<\\/") + ";"
           "var i=document.getElementById('qc-find-in'),o=document.getElementById('qc-find-out');"
           "i.parentNode.hidden=false;"
           "i.oninput=function(){var q=i.value.trim().toLowerCase();o.innerHTML='';if(q.length<2)return;"
           "var w=q.split(/\\s+/),n=0;for(var k=0;k<L.length&&n<15;k++){var t=L[k][0].toLowerCase();"
           "if(w.every(function(x){return t.indexOf(x)>=0})){var li=document.createElement('li'),a=document.createElement('a');"
           "a.href=L[k][1];a.textContent=L[k][0];li.appendChild(a);var s=document.createElement('span');"
           "s.textContent=' — '+L[k][2];li.appendChild(s);o.appendChild(li);n++}}"
           "if(!n)o.innerHTML='<li>No heading has that. Try the search above, it reads every word.</li>'}})();</script>")
guide_landing = (GUIDE_STYLE + STYLE + '<div class="qc-guide">'
                 + "<p>Find the job you're doing. Every page here is also in the app: press <strong>F1</strong> "
                   "where you are, or open <strong>Help ▸ All Guides</strong>.</p>"
                 + f'<div class="qc-gbar">{SEARCH}</div>'
                 + '<div class="qc-find" hidden><label for="qc-find-in"><strong>Find a heading</strong></label><br>'
                   '<input id="qc-find-in" type="search" placeholder="e.g. tracking, emergency stop, WLED" autocomplete="off">'
                   '<ol id="qc-find-out" aria-live="polite"></ol></div>'
                 + "".join(cards_html) + "".join(all_html) + FIND_JS + "</div>")


# The top bar is NAV in load.py. A "parent" (a slug that comes before the
# page below) sets a page's address only.
pages = [
    {"slug": "home", "title": "qlcconsole", "menu_order": 0, "content": wrap(home)},
    {"slug": "features", "title": "Features", "menu_order": 1, "content": wrap(features_page)},
] + group_pages + [every_page,
    {"slug": "gallery", "title": "Gallery", "menu_order": 2, "parent": "features", "gallery": gallery,
     "content": wrap(STYLE + "<p>qlcconsole running, every picture taken from the app itself. "
                     "Click a picture to see it full size.</p>")},
    {"slug": "download", "title": "Download", "menu_order": 4, "content": wrap(download)},
    # The guide's tab sits after Download (the owner's call, Q385); its
    # pages hang under it and stay off the top bar (load.py's header).
    {"slug": "guide", "title": "Guide", "menu_order": 5, "content": wrap(guide_landing)},
    # match_parent: the guide has a page getting-started too (guide/getting-started);
    # this one is found among the top-level pages only.
    {"slug": "getting-started", "title": "Getting started", "menu_order": 6, "match_parent": True,
     "content": wrap(STYLE + '<p class="qc-cta"><a class="qc-btn qc-primary" href="/download/">Download qlcconsole</a> '
                     '<a class="qc-btn" href="/guide/">Read the user guide</a> '
                     '<a class="qc-btn" href="/features/examples/">Open an example show</a></p>'
                     + md(section(readme, "Getting started"), "README.md")
                     + '<h2 id="documentation">Where to go next</h2><ul>'
                       '<li><a href="/getting-started/first-rig/">Your first rig</a>: four lights and a USB interface, from the shopping list to GO.</li>'
                       '<li><a href="/guide/">User guide</a>: every feature, the same pages as the in-app help.</li>'
                       f'<li><a href="{COURSE}">The course</a>: lessons from the first cue to a real show.</li>'
                       '<li><a href="/getting-started/coming-from/">Coming from another system</a>: QLC+ 4, Eos, QLab, '
                       'grandMA3, MagicQ, Titan, ONYX or Lightkey, each on one page.</li></ul>')},
    # Coming from QLC+ 4 is tools/site/pages/coming-from-qlc-4.md: the site's
    # short version (tables, one picture); the help's full one is on GitHub.
    {"slug": "teachers", "title": "For teachers", "menu_order": 7, "parent": "getting-started",
     "content": wrap(STYLE + f'<p class="qc-cta"><a class="qc-btn qc-primary" href="{COURSE}">Open the course site</a></p>'
                     + md(section(readme, "For teachers"), "README.md"))},
    # /course/ is a real page (a tab of the top bar) so the address works and
    # the course is findable; it sends a visitor on to the course site (GitHub
    # Pages, built from docs/course) and says where it went if scripts are off.
    {"slug": "course", "title": "Course", "menu_order": 7,
     "content": wrap(STYLE + f'<script>location.replace("{COURSE}");</script>'
                     '<p>The qlcconsole course teaches the Show Tree, from the rig to calling the show, one lesson '
                     'at a time. It is a site of its own.</p>'
                     f'<p class="qc-cta"><a class="qc-btn qc-primary" href="{COURSE}">Open the course</a></p>'
                     '<p>Teaching it? <a href="/getting-started/teachers/">For teachers</a> says where to start.</p>')},
    {"slug": "support", "title": "Support", "menu_order": 8, "content": wrap(STYLE + md(strip_title(read("SUPPORT.md")), "SUPPORT.md"))},
    {"slug": "about", "title": "About", "menu_order": 9,
     # The credits' list is Markdown inside <details>: rendered, still folded.
     "content": wrap(STYLE + md(section(readme, "Built on QLC+").replace("<details>", '<details markdown="1">'), "README.md")
                     + '<h2 id="for-developers">For developers</h2>'
                       f'<p>The source code is on GitHub: <a href="{GH}">github.com/sandinak/qlcconsole</a>.</p>'
                       "<details><summary>Building it, the tests, and the project's own documents</summary>"
                     + md(section(readme, "For developers"), "README.md")
                     + md(section(readme, "Documentation"), "README.md") + "</details>"
                     + "<h2>Licence</h2>" + md(section(readme, "License"), "README.md"))},
    {"slug": "news", "title": "News", "menu_order": 10, "parent": "about", "content": ""},
] + extra_pages + guide_pages
# load.py finds a page with no match_parent by its slug alone, anywhere on the
# site: one that shares a slug with another page would overwrite it.
_slugs = {}
for _p in pages:
    _slugs.setdefault(_p["slug"], []).append(_p)
_clash = sorted(sl for sl, ps in _slugs.items() if len(ps) > 1 and any(not q.get("match_parent") for q in ps))
if _clash:
    raise SystemExit("pages that share a slug (give the site page another, or match_parent: yes): " + ", ".join(_clash))

# --- News: one short post per release in tools/site/news/
releases = {r["tagName"]: r for r in gh_json("release", "list", "-L", "100", "--json", "tagName,publishedAt,isPrerelease,isDraft")}
posts = []
for fn in sorted(os.listdir(os.path.join(HERE, "news"))):
    if not fn.endswith(".md"):
        continue
    meta, body = front_matter(read("tools/site/news/" + fn))
    r = releases.get(meta["tag"])
    if not r and os.environ.get("QC_SITE_PREVIEW") == meta["tag"]:   # look at a post before its release exists
        r = {"tagName": meta["tag"], "publishedAt": "2026-12-18T00:00:00Z", "isPrerelease": False, "isDraft": False}
    if not r or r["isDraft"]:
        print("skipping", fn, "(no published GitHub release", meta["tag"] + ")")
        continue
    url = f"{GH}/releases/tag/{meta['tag']}"
    html = md(body, "tools/site/news/" + fn) + (f'<p><a href="{url}">Full release notes and downloads →</a></p>')
    html = thumbify(html)
    posts.append({"slug": "release-" + meta["tag"].replace(".", "-"), "title": meta["title"],
                  "date_gmt": r["publishedAt"].rstrip("Z").replace("T", " "), "content": wrap(STYLE + html),
                  "category": "Pre-releases" if r["isPrerelease"] else "Releases"})
missing = sorted(set(releases) - {m for m in (front_matter(read("tools/site/news/" + f))[0].get("tag")
                                              for f in os.listdir(os.path.join(HERE, "news")) if f.endswith(".md"))}
                 - {t for t, r in releases.items() if r["isDraft"]})
if missing:
    print("note: releases with no post in tools/site/news/:", ", ".join(missing))

# The front page's news line: the newest post, its title and first sentence.
news_line = ""
if posts:
    newest = max(posts, key=lambda p: p["date_gmt"])
    meta, body = front_matter(read("tools/site/news/" + newest["slug"].replace("release-", "").replace("-", ".") + ".md"))
    lead = inline(first_sentences(body, 1))
    news_line = (f'<p class="news"><b>New: {htmlmod.escape(newest["title"])}</b> {re.sub(r"<[^>]+>", "", lead)} '
                 f'<a href="/{newest["slug"]}/">What\'s new</a></p>')
for p in pages:
    if p["slug"] == "home":
        p["content"] = p["content"].replace("{{NEWS}}", news_line)

# The logo: the header's site logo and the browser-tab icon (site icon).
# Rendered from resources/icons/svg/qlcconsole.svg at 512 px (WordPress
# asks for a square of at least 512 for the site icon):
#   rsvg-convert -w 512 -h 512 resources/icons/svg/qlcconsole.svg -o tools/site/assets/qlcconsole-logo.png
LOGO = "tools/site/assets/qlcconsole-logo.png"
if LOGO not in images:
    images.append(LOGO)

try:
    from PIL import Image
except ImportError:
    Image = None
    print("note: no Pillow; pictures are copied at full size")

# What a search engine and a link preview show for each page: search.txt for
# the site's own pages; a guide page's or a post's from its own first words.
SEARCH_IMG = "docs/course/images/lesson-1-1/rig-chorus.png"   # a page with no picture of its own
if SEARCH_IMG not in images:
    images.append(SEARCH_IMG)
_key_page = {p.get("key", p["slug"]): p for p in pages}
def _where(p):
    return "/" if p["slug"] == "home" else (_where(_key_page[p["parent"]]) if p.get("parent") else "/") + p["slug"] + "/"
def _text(html):
    return re.sub(r"\s+", " ", htmlmod.unescape(re.sub(r"<[^>]+>", "", html))).strip()
def _own_words(p):
    """The first real paragraph, whole sentences while they fit."""
    body = re.sub(r"<(style|script|nav|table|details)\b.*?</\1>", "", p["content"], flags=re.S)
    body = re.sub(r'<span class="qk-pc">.*?</span>', "", body)   # keys as on a Mac, once
    paras = [_text(t) for t in re.findall(r'<(?:p|p class="qc-lead")>(.*?)</p>', body, re.S)]
    paras = [t for t in paras if len(t) >= 40 and not t.startswith(("Shortcuts are written", "Lengths in this guide"))]
    text = " ".join(paras[:2]) or p["title"] + (": what changed in this qlcconsole release, in a few lines." if p in posts
                                                else ", in the qlcconsole user guide.")
    text = re.sub(r":$", ".", text)
    if len(text) <= 160:
        return text
    cut = [m.end() for m in re.finditer(r"[.!?](?= )", text[:161])]
    return text[:cut[-1]] if cut and cut[-1] >= 70 else text[:157].rsplit(" ", 1)[0].rstrip(",;:. ") + "…"
def _picture(p):
    for rp in re.findall(r"\{\{IMG:([^}]+\.(?:png|jpg))\}\}", p["content"]):
        if Image is None or Image.open(os.path.join(REPO, rp)).width >= 600:
            return rp
    return SEARCH_IMG
def _branded(t):
    return t if "qlcconsole" in t or len(t) + 13 > 65 else t + " – qlcconsole"
_lines, _bad = {}, []
for _l in read("tools/site/search.txt").splitlines():
    if _l.strip() and not _l.startswith("#"):
        _a, _t, _de = (x.strip() for x in _l.split("|"))
        if _a in _lines:
            _bad.append(f"{_a}: two lines")
        if len(_t) > 65:
            _bad.append(f"{_a}: the search title is {len(_t)} characters (65 at most)")
        if not 70 <= len(_de) <= 165:
            _bad.append(f"{_a}: the description is {len(_de)} characters (70 to 165)")
        _lines[_a] = (_branded(_t), _de)
_names = [p["title"] for p in guide_pages]
for _p in pages:
    _a = _where(_p)
    if _a.startswith("/guide/") and _a != "/guide/":
        _t = _p["title"]
        if _names.count(_t) > 1:   # two guide pages of one name: say whose
            _t += f' ({_key_page[_p["parent"]]["title"]})'
        # A line in search.txt wins: for a page that opens mid-thought.
        _p["search"] = (dict(zip(("title", "description"), _lines.pop(_a))) if _a in _lines
                        else {"title": _t + " – qlcconsole guide", "description": _own_words(_p)})
    elif _a in _lines:
        _p["search"] = dict(zip(("title", "description"), _lines.pop(_a)))
    else:
        _bad.append(f"{_a}: no line")
        continue
    _p["search"]["image"] = _picture(_p)
_bad += [f"{a}: no such page" for a in _lines]
for _p in posts:
    _p["search"] = {"title": _branded(_p["title"]), "description": _own_words(_p), "image": _picture(_p)}
_seen = {}
for _p in pages + posts:
    if "search" in _p:
        _seen.setdefault(_p["search"]["title"], []).append(_p["slug"])
_bad += [f"{t}: the search title of {', '.join(sl)}" for t, sl in _seen.items() if len(sl) > 1]
if _bad:
    raise SystemExit("tools/site/search.txt:\n  " + "\n  ".join(_bad))

missing_imgs = [i for i in images + PLAY if not os.path.exists(os.path.join(REPO, i))]
if missing_imgs:
    raise SystemExit("missing pictures: " + ", ".join(missing_imgs))
if link_errors:
    raise SystemExit("links to headings that don't exist:\n  " + "\n  ".join(sorted(set(link_errors))))

# Web copies of the pictures, in OUT/img/<repo path>: the help's are 2x
# screenshots (400-600 KB); on the site a picture is at most 1440 wide and
# 256 colours, as small as the site's others. The repo keeps one picture.
WEB_W, WEB_BYTES = 1440, 200_000
for rp in images:
    src, dst = os.path.join(REPO, rp), os.path.join(OUT, "img", rp)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if Image is None or not rp.endswith(".png") or (os.path.getsize(src) <= WEB_BYTES and Image.open(src).width <= WEB_W):
        shutil.copyfile(src, dst)
        continue
    im = Image.open(src)
    if im.width > WEB_W:
        im = im.resize((WEB_W, round(im.height * WEB_W / im.width)), Image.LANCZOS)
    im = im.convert("RGBA").quantize(256, method=Image.Quantize.FASTOCTREE)
    im.save(dst, optimize=True)
for rp in PLAY:
    os.makedirs(os.path.dirname(os.path.join(OUT, "img", rp)), exist_ok=True)
    # {{SCRIPT:path}}: an effect script from the repo, so what plays on the
    # page is what the app plays.
    html = re.sub(r"\{\{SCRIPT:([^}]+)\}\}", lambda m: read(m.group(1)).rstrip().rstrip(";"), read(rp))
    with open(os.path.join(OUT, "img", rp), "w", encoding="utf-8") as f:
        f.write(html)

# Links to a feature go to its area's page (see FEATURE_URL).
def _feature_links(html):
    return re.sub(r'href="/features/#([^"]+)"', lambda m: 'href="%s"' % FEATURE_URL.get(m.group(1), "/features/#" + m.group(1)), html)
for _p in pages + posts:
    if _p["slug"] != "features":
        _p["content"] = _feature_links(_p["content"])

# Every page but the front page opens with the front page's dark band: the
# trail to it, its title and its opening line (owner's OK on the mock-up,
# 2026-12-24). The page templates (load.py) leave the theme's title out, so
# the band is the title. The reading area below stays light.
_by_key = {p.get("key", p["slug"]): p for p in pages}
def _url(p):
    return (_url(_by_key[p["parent"]]) if p.get("parent") else "/") + p["slug"] + "/"
_LEDE = re.compile(r'(?:<div class="qc-pagetoc">.*?</div>\s*)?(<p(?: class="qc-lead")?>((?:(?!</p>).)*)</p>)', re.S)
def _band(p, trail, take_lede=True):
    c = p["content"]
    head, _, rest = c.partition("<!-- wp:html -->\n")
    if not _:
        return
    styles = re.match(r'(\s*(?:<style>.*?</style>|<script>.*?</script>)\s*)*', rest, re.S).end()
    lede = ""
    m = _LEDE.match(rest, styles) if take_lede else None
    if m and not re.search(r"<(img|video|a class=\"qc-btn)", m.group(2)) and len(re.sub("<[^>]+>", "", m.group(2))) < 420:
        lede = f'<p class="lede">{m.group(2)}</p>'
        rest = rest[:m.start(1)] + rest[m.end(1):]
    crumbs = ' <span aria-hidden="true">›</span> '.join(trail)
    band = ('<header class="qband"><div class="qband-in">'
            + (f'<nav class="crumbs" aria-label="Breadcrumb">{crumbs}</nav>' if trail else "")
            + f'<h1>{htmlmod.escape(p["title"], quote=False)}</h1>{lede}</div></header>\n')
    p["content"] = head + "<!-- wp:html -->\n" + rest[:styles] + band + rest[styles:]
# A table scrolls sideways in its own box on a narrow screen, never the
# page, and its columns keep a readable width (they broke letter by letter).
def _tables(c):
    return re.sub(r'(?<!<div class="qc-roles-wrap">)(<table\b.*?</table>)', r'<div class="qc-tscroll">\1</div>', c, flags=re.S)
for _p in pages + posts:
    if _p.get("key", _p["slug"]) != "home":
        _p["content"] = _tables(_p["content"])
for _p in pages:
    key = _p.get("key", _p["slug"])
    if key in ("home", "news"):
        continue
    if key.startswith("guide/"):
        # The guide's own trail (Guide › its section) moves up into the band.
        m = re.search(r'<p class="qc-crumbs">(.*?)</p>', _p["content"])
        if m:
            _p["content"] = _p["content"].replace(m.group(0), "", 1)
        _band(_p, m.group(1).split(" › ") if m else ['<a href="/guide/">Guide</a>'], take_lede=False)
        continue
    trail, q = [], _p
    while q.get("parent"):
        q = _by_key[q["parent"]]
        trail.insert(0, f'<a href="{_url(q)}">{htmlmod.escape(q["title"], quote=False)}</a>')
    _band(_p, trail, take_lede=key != "guide")
_MONTHS = ["January", "February", "March", "April", "May", "June", "July",
           "August", "September", "October", "November", "December"]
for _p in posts:
    _y, _m, _dd = (int(x) for x in _p["date_gmt"][:10].split("-"))
    _band(_p, ['<a href="/about/news/">News</a>', f"{_dd} {_MONTHS[_m - 1]} {_y}"])

# A page kept off the menus must still be found from another page: stop on
# one that nothing links to (the menus don't count, nor does the page itself).
_parent = {}
for _p in pages:
    _parent[_p.get("key", _p["slug"])] = _p
def _address(p):
    return (_address(_parent[p["parent"]]) if p.get("parent") else "/") + p["slug"] + "/"
_linked = {_p.get("key", _p["slug"]): set(re.findall(r'href="(/[^"#?]*)', _p["content"])) for _p in pages}
_OFF_ON_PURPOSE = {"home", "course-feedback",      # the front page; reached from a lesson's link
                   "course", "news", "about", "privacy-policy"}   # the menus and the footer
_lost = [_address(p) for k, p in _parent.items() if p["slug"] not in _OFF_ON_PURPOSE
         and not any(_address(p) in urls for k2, urls in _linked.items() if k2 != k)]
if _lost:
    raise SystemExit("pages no other page links to: " + ", ".join(_lost))

# --- The menus, read as a visitor reads them (load.py's NAV). A menu once
# offered "Lighting Studio and Rig Overview" beside "The Rig Overview"
# (2026-12-24) and every link check passed. So the build stops on:
#  - two menu items going to the same page (a group's own name may share
#    its top menu's page: Learn and Getting started);
#  - an item whose name holds a neighbour's, or its group's, name;
#  - an item starting with "The" (none do, so none may);
#  - a whole-page item whose name isn't its page's title, unless it is the
#    title's start (Akai LPD8 for "Akai LPD8 and LPD8 mk2") or a short name
#    in MENU_SHORT on purpose;
#  - two pages with the same title, unless one is the in-app guide's and the
#    other the site's own (each says which it is in its band's trail).
def _nav_from_load():
    import ast
    tree = ast.parse(read("tools/site/load.py"))
    env = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and \
                node.targets[0].id in ("_COURSE", "_BOARD", "NAV", "MENU_SHORT"):
            env[node.targets[0].id] = eval(compile(ast.Expression(node.value), "load.py", "eval"), {}, env)
    return env["NAV"], env.get("MENU_SHORT", {})
def _menu_problems():
    nav, short = _nav_from_load()
    titles = {_url(p): p["title"] for p in pages}
    seen, out = {}, []
    words = lambda s: " " + re.sub(r"[^a-z0-9+]+", " ", s.lower()).strip() + " "
    def walk(items, trail, top):
        names = [i[0] for i in items]
        for label, href, *sub in items:
            where = " ▸ ".join(trail + [label])
            page = href.split("#")[0]
            if top:
                seen.setdefault(href, where)
            # One page under two top menus is fine (Performance under Features
            # and Hardware, owner 12-25); twice in one top menu is the fault.
            elif (href in seen and seen[href].split(" ▸ ")[0] == trail[0]
                  and not (len(trail) == 1 and seen[href] == trail[0])):
                out.append(f"{where} and {seen[href]} both go to {href}")
            else:
                seen.setdefault(href, where)
            if label.startswith("The "):
                out.append(f'{where}: no menu item starts with "The"')
            for other in names + trail[-1:]:
                if other != label and words(other) in words(label):
                    out.append(f'{where}: its name holds "{other}", beside it')
            if "#" not in href and page in titles:
                t, bare = titles[page], re.sub(r"\s*\([^)]*\)$", "", label)
                if t != label and not t.startswith(bare) and short.get(page) != label:
                    out.append(f'{where}: the page is called "{t}" (rename one, or list it in MENU_SHORT in load.py)')
            if sub and sub[0]:
                walk(sub[0], trail + [label], False)
    walk(nav, [], True)
    by_title = {}
    for p in pages:
        by_title.setdefault(p["title"], []).append(_url(p))
    for t, urls in by_title.items():
        site = [u for u in urls if not u.startswith("/guide/")]
        if len(site) > 1 or len(urls) - len(site) > 1:
            out.append(f'two pages are called "{t}": ' + ", ".join(urls))
    return out
_menu = _menu_problems()
if _menu:
    raise SystemExit("the menus:\n  " + "\n  ".join(_menu))

os.makedirs(OUT, exist_ok=True)
with open(os.path.join(OUT, "site.json"), "w") as f:
    json.dump({"images": images, "files": PLAY, "logo": LOGO, "pages": pages, "posts": posts}, f, indent=1)
for p in pages:
    with open(os.path.join(OUT, p.get("key", p["slug"]).replace("/", "__") + ".html"), "w") as f:
        f.write(p["content"])

# A preview of the guide to click through before anything is published:
#   python3 -m http.server -d OUT/preview   then open http://localhost:8000/guide/
PREVIEW = os.path.join(OUT, "preview")
for p in pages:
    key = p.get("key", p["slug"])
    if key != "guide" and not key.startswith("guide/"):
        continue
    d = os.path.join(PREVIEW, key)
    os.makedirs(d, exist_ok=True)
    body = re.sub(r"\{\{IMG:([^}]+)\}\}", lambda m: "/img/" + m.group(1), p["content"])
    with open(os.path.join(d, "index.html"), "w") as f:
        f.write('<!doctype html><html lang="en"><head><meta charset="utf-8">'
                '<meta name="viewport" content="width=device-width,initial-scale=1">'
                f'<title>{p["title"]} - qlcconsole (preview)</title><style>'
                'body{font:17px/1.55 system-ui,sans-serif;max-width:52em;margin:0 auto;padding:1em 16px;'
                'background:#fff;color:#1d1d1f}a{color:#0b57d0}code{font-size:.92em}'
                'pre{overflow-x:auto}@media (prefers-color-scheme:dark){body{background:#151515;color:#e6e6e6}a{color:#8ab4f8}}'
                '</style></head><body><p style="font-size:.8em;opacity:.6">Preview: not published. '
                'Links outside the guide go to pages this preview does not have.</p>'
                f'<h1>{p["title"]}</h1>{body}</body></html>')
if os.path.isdir(os.path.join(OUT, "img")):
    shutil.copytree(os.path.join(OUT, "img"), os.path.join(PREVIEW, "img"), dirs_exist_ok=True)
print(f"{len(pages)} pages, {len(posts)} posts, {len(images)} pictures; guide preview in {PREVIEW}")
