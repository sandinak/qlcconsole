#!/usr/bin/env python3
#
# The pages a change touched, for the visitor's walk (walk.js PAGES_FILE):
# every page or post whose title or content differs between two builds.
#
#   python3 tools/site/changed-pages.py OLD/site.json NEW/site.json > pages.txt
#
# OLD is a build of the commit that is live (the newest record in
# tools/site/walks/ names it), NEW of the commit to publish. A page that is
# new is listed; one that went is printed as a comment.

import json, sys


def urls(site):
    pages = {p.get("key", p["slug"]): p for p in site["pages"]}

    def url(p):
        return (url(pages[p["parent"]]) if p.get("parent") else "/") + p["slug"] + "/"
    out = {("/" if k == "home" else url(p)): (p["title"], p["content"]) for k, p in pages.items()}
    out.update({"/" + p["slug"] + "/": (p["title"], p["content"]) for p in site["posts"]})
    return out


old, new = (urls(json.load(open(f))) for f in sys.argv[1:3])
for u in sorted(new):
    if old.get(u) != new[u]:
        print(u)
for u in sorted(set(old) - set(new)):
    print("# gone:", u)
