#!/usr/bin/env python3
#
# The User guide on qlcconsole.org (/guide/), made from the in-app help
# (docs/features/*.md) so the two never drift. build.py imports it; the map
# of which help section lands on which web page is tools/site/guide.txt.
#
#   python3 tools/site/guide.py --outline [file.md]   # the help's sections and their anchors
#   python3 tools/site/guide.py --check               # the drift check alone
#
# The help is cut at its "##" headings (and, where guide.txt says, at "###")
# into web pages; every section of every guide in the help's topic list
# (kTopics in ui/src/helpbrowser.cpp) must be on exactly one page or named
# as left off, or the build stops. Anchors are made as the app makes them
# (HelpBrowser::headingSlug), so a link that works in the app works here.

import html as htmlmod, json, os, posixpath, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
FEATURES = "docs/features/"
EXTRA_GUIDES = {"EFFECTSCRIPT_API.md": "docs/dev/EFFECTSCRIPT_API.md"}


def read(p):
    with open(os.path.join(REPO, p), encoding="utf-8") as f:
        return f.read()


def help_topics():
    """The guides the app lists (kTopics), as repo paths."""
    src = read("ui/src/helpbrowser.cpp")
    m = re.search(r"kTopics\[\]\s*=\s*\{(.*?)\};", src, re.S)
    if not m:
        raise SystemExit("guide: kTopics not found in ui/src/helpbrowser.cpp")
    return [EXTRA_GUIDES.get(n, FEATURES + n) for n in re.findall(r'"([^"]+\.md)"', m.group(1))]


# --- anchors, as HelpBrowser::headingSlug makes them from the shown text

def plain(md_text):
    t = re.sub(r"!\[[^\]]*\]\([^)]*\)", "", md_text)
    t = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", t)
    t = re.sub(r"<[^>]+>", "", t)
    t = t.replace("`", "")
    t = re.sub(r"(\*\*|__|\*|_)(?=\S)(.+?)(?<=\S)\1", r"\2", t)
    return htmlmod.unescape(t).strip()


def heading_slug(text):
    out = []
    for c in text.strip().lower():
        if c.isalnum() or c in "-_":
            out.append(c)
        elif c == " ":
            out.append("-")
    return "".join(out)


# --- a help page, cut at its headings

class Doc:
    def __init__(self, path):
        self.path = path
        self.name = posixpath.basename(path)
        text = read(path)
        lines = text.split("\n")
        fence = False
        heads = []                      # (line index, level, text)
        for i, line in enumerate(lines):
            if re.match(r"^\s*(```|~~~)", line):
                fence = not fence
                continue
            if fence:
                continue
            m = re.match(r"^(#{1,6})\s+(.*?)\s*#*\s*$", line)
            if m:
                heads.append((i, len(m.group(1)), m.group(2)))
        self.title = next((plain(t) for _, lv, t in heads if lv == 1), self.name)
        title_line = next((i for i, lv, _ in heads if lv == 1), -1)
        h2 = [h for h in heads if h[1] == 2]
        first = h2[0][0] if h2 else len(lines)
        self.intro = "\n".join(lines[title_line + 1:first]).strip()
        self.sections = []
        self.anchor_unit = {}           # every heading's anchor -> the unit that holds it
        for n, (i, _, t) in enumerate(h2):
            end = h2[n + 1][0] if n + 1 < len(h2) else len(lines)
            sec = {"title": plain(t), "slug": heading_slug(plain(t)), "subs": []}
            h3 = [h for h in heads if i < h[0] < end and h[1] == 3]
            sec["head"] = "\n".join(lines[i:h3[0][0] if h3 else end]).strip()
            sec["text"] = "\n".join(lines[i:end]).strip()
            for k, (j, _, t3) in enumerate(h3):
                e3 = h3[k + 1][0] if k + 1 < len(h3) else end
                sec["subs"].append({"title": plain(t3), "slug": heading_slug(plain(t3)),
                                    "text": "\n".join(lines[j:e3]).strip(), "start": j, "end": e3})
            for j, lv, th in heads:
                if i <= j < end and lv >= 2:
                    unit = sec["slug"]
                    for s in sec["subs"]:
                        if s["start"] <= j < s["end"]:
                            unit = sec["slug"] + "/" + s["slug"]
                    self.anchor_unit.setdefault(heading_slug(plain(th)), unit)
            self.sections.append(sec)
        self.by_slug = {s["slug"]: s for s in self.sections}


_docs = {}


def doc(path):
    if path not in _docs:
        _docs[path] = Doc(path)
    return _docs[path]


def guide_path(name):
    """file.md in guide.txt -> its repo path."""
    return EXTRA_GUIDES.get(name, FEATURES + name)


# --- guide.txt

class Page:
    def __init__(self, path, title, units, card, link=None):
        self.path, self.title, self.units, self.card, self.link = path, title, units, card, link
        self.prev = self.next = None

    @property
    def url(self):
        return self.link or "/guide/" + (self.path + "/" if self.path else "")

    @property
    def parent(self):
        return self.path.rpartition("/")[0] if "/" in self.path else ""


def load_map():
    cards, pages, omitted, refs = [], [], [], []
    card = None
    for n, raw in enumerate(read("tools/site/guide.txt").splitlines(), 1):
        line = raw.split("  #", 1)[0].rstrip()
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        f = [s.strip() for s in line.split("|")]
        if line.startswith("= "):
            card = {"title": f[0][2:].strip(), "blurb": f[1], "start": f[2] if len(f) > 2 else "", "pages": []}
            cards.append(card)
        elif line.startswith("- "):
            omitted.extend((u, n) for u in f[0][2:].split())
        elif line.startswith("~ "):
            card["pages"].append(("ref", f[0][2:].strip()))
        elif line.startswith("link "):
            p = Page(None, f[1], f[2].split() if len(f) > 2 else [], card, link=f[0][5:].strip())
            p.path = "link:" + p.link
            pages.append(p)
            card["pages"].append(("page", p))
        else:
            if len(f) < 3:
                raise SystemExit(f"guide.txt:{n}: want 'path | Title | units'")
            p = Page(f[0], f[1], f[2].split(), card)
            pages.append(p)
            if card is not None:
                card["pages"].append(("page", p))
    return cards, pages, omitted


def expand(unit):
    """A unit of guide.txt -> [(repo path, key, markdown)]; key is what the
    drift check counts: 'intro', a section's slug, 'slug@head' or 'slug/sub'."""
    if unit.startswith("@"):
        return []
    name, _, sel = unit.partition("#")
    if "@" in name:
        name, _, at = name.partition("@")
        if at != "intro":
            raise SystemExit("guide.txt: unknown unit " + unit)
        d = doc(guide_path(name))
        return [(d.path, "intro", d.intro)]
    d = doc(guide_path(name))
    if not sel:
        return [(d.path, "intro", d.intro)] + [(d.path, s["slug"], s["text"]) for s in d.sections]
    m = re.match(r"^\[(\d*):(\d*)\]$", sel)
    if m:
        a = int(m.group(1)) if m.group(1) else None
        b = int(m.group(2)) if m.group(2) else None
        return [(d.path, s["slug"], s["text"]) for s in d.sections[a:b]]
    slug, _, rest = sel.partition("/")
    slug, _, at = slug.partition("@")
    s = d.by_slug.get(slug)
    if s is None:
        raise SystemExit(f"guide.txt: {name} has no section #{slug}")
    if at == "head":
        return [(d.path, slug + "@head", s["head"])]
    if rest:
        sub = next((x for x in s["subs"] if x["slug"] == rest), None)
        if sub is None:
            raise SystemExit(f"guide.txt: {name}#{slug} has no ### #{rest}")
        return [(d.path, slug + "/" + rest, sub["text"])]
    return [(d.path, slug, s["text"])]


def check(pages, omitted):
    """Every intro and section of every guide the app lists is on exactly
    one page (or left off on purpose)."""
    placed = {}
    errors = []

    def put(path, key, where):
        if (path, key) in placed:
            errors.append(f"{path} {key}: on two pages ({placed[(path, key)]} and {where})")
        placed[(path, key)] = where

    for p in pages:
        for u in p.units:
            for path, key, _ in expand(u):
                put(path, key, p.url)
    for u, n in omitted:
        for path, key, _ in expand(u):
            put(path, key, f"left off (guide.txt:{n})")
    for path in help_topics():
        d = doc(path)
        if d.intro and (path, "intro") not in placed:
            errors.append(f"{path}: its opening text is on no page")
        for s in d.sections:
            whole = (path, s["slug"]) in placed
            parts = [(path, s["slug"] + "@head")] + [(path, s["slug"] + "/" + x["slug"]) for x in s["subs"]]
            some = [k for k in parts if k in placed]
            if whole and some:
                errors.append(f"{path}#{s['slug']}: placed whole and in parts")
            elif not whole and not some:
                errors.append(f"{path}#{s['slug']} ({s['title']}): on no page")
            elif not whole and len(some) != len(parts):
                missing = [k[1] for k in parts if k not in placed]
                errors.append(f"{path}#{s['slug']}: cut at its ### but these are on no page: {', '.join(missing)}")
    return errors, placed


def anchor_map(pages):
    """(repo path, anchor) -> URL of the page that shows it, and
    repo path -> the page with its opening (a link to the file alone)."""
    amap, file_url = {}, {}
    for p in pages:
        for u in p.units:
            for path, key, _ in expand(u):
                if key == "intro":
                    file_url[path] = p.url
                    amap[(path, heading_slug(doc(path).title))] = p.url   # the page's own title
                    continue
                file_url.setdefault("first:" + path, p.url)
                for a, unit in doc(path).anchor_unit.items():
                    if (key.endswith("@head") and unit == key[:-5]) or unit == key \
                            or ("/" not in key and "@" not in key and unit.split("/")[0] == key):
                        amap[(path, a)] = p.url
    for k in [k for k in file_url if k.startswith("first:")]:
        file_url.setdefault(k[6:], file_url.pop(k))
    return amap, file_url


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--outline":
        files = [guide_path(a) for a in sys.argv[2:]] or help_topics()
        for path in files:
            d = doc(path)
            print(f"== {d.name} ({d.title}) intro={len(d.intro.splitlines())}")
            for s in d.sections:
                print(f"   #{s['slug']}  {len(s['text'].splitlines())}" + (f"  [{len(s['subs'])} ###]" if s["subs"] else ""))
                if len(sys.argv) > 2:
                    for x in s["subs"]:
                        print(f"      /{x['slug']}  {len(x['text'].splitlines())}")
    elif len(sys.argv) > 1 and sys.argv[1] == "--check":
        cards, pages, omitted = load_map()
        errs, _ = check(pages, omitted)
        print("\n".join(errs) or f"guide: {len(pages)} pages, every help section placed")
        sys.exit(1 if errs else 0)
