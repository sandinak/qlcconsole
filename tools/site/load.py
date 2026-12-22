#!/usr/bin/env python3
#
# Loads what tools/site/build.py made into the qlcconsole.org WordPress with
# WP-CLI. Runs ON THE SERVER, as root (it runs WP-CLI as the web user):
#
#   sudo python3 load.py DIR        # DIR holds site.json and img/<repo paths>
#
# Every step can be re-run: pages and posts are matched by slug and updated,
# pictures by file name. WP_CLI (default ~branson/bin/wp-cli.phar) is copied
# to a temporary file the web user can read, for the run only.

import hashlib, json, os, re, shutil, subprocess, sys, tempfile
from html import escape

# The top bar and the footer are ours (the design is tools/site/DESIGN.md):
# the menus are written here, not the theme's page list, so the bar keeps
# its order and a new page stays off it until it is added below.
# An entry with a third field has pages of its own under it: they show
# indented below it, open with the menu they are in (nothing more to hover).
NAV = [
    ("Features", "/features/", [("All features", "/features/"),
                                 ("Every feature, one line each", "/features/every-feature/"),
                                 ("Cue lists and GO", "/features/cue-lists/"),
                                 ("The rig and focus", "/features/the-rig/"),
                                 ("Running the show", "/features/running-the-show/"),
                                 ("Patch and connect", "/features/patching/"),
                                 ("Everything QLC+ 4 does", "/features/qlc-plus/"),
                                 ("Songs on the Timeline", "/features/songs-on-the-timeline/"),
                                 ("Spotters and hazards", "/features/spotters-and-hazards/"),
                                 ("Power management", "/features/power-management/"),
                                 ("Performance", "/features/performance/"),
                                 ("Gallery", "/features/gallery/"),
                                 ("Example shows", "/features/examples/")]),
    ("Hardware", "/hardware/", [("All hardware", "/hardware/"),
                                 ("Art-Net and sACN nodes", "/features/art-net-nodes/"),
                                 ("USB DMX interfaces", "/features/usb-dmx/"),
                                 ("OLA bridges", "/features/ola/"),
                                 ("WLED", "/features/wled/"),
                                 ("Control surfaces", "/features/control-surfaces/", [
                                     ("Behringer X-Touch", "/features/control-surfaces/x-touch/")]),
                                 ("Which board for which job", "/features/which-board/")]),
    ("Guide", "/guide/", []),
    ("Learn", "/getting-started/", [("Getting started", "/getting-started/"),
                                     ("Coming from QLC+ 4", "/getting-started/coming-from-qlc-4/"),
                                     ("Coming from Eos", "/getting-started/coming-from-eos/"),
                                     ("For teachers", "/getting-started/teachers/"),
                                     ("The course", "/course/", [
                                         ("Typing the show", "https://sandinak.github.io/qlcconsole/class/2-8/")]),
                                     ("Web editor", "/edit/")]),
    ("News", "/about/news/", []),
    ("Support", "/support/", []),
    ("About", "/about/", []),
]


def _items(entries):
    out = ""
    for label, href, *sub in entries:
        out += f'<li><a href="{href}">{label}</a>' + (f"<ul>{_items(sub[0])}</ul>" if sub else "") + "</li>"
    return out


def _nav():
    out = []
    for label, href, sub in NAV:
        if sub:
            out.append(f'<li class="qh-sub"><a href="{href}">{label}<span aria-hidden="true"> ▾</span></a><ul>{_items(sub)}</ul></li>')
        else:
            out.append(f'<li><a href="{href}">{label}</a></li>')
    return "".join(out)


HEADER = ("""<style>
.wp-site-blocks>*{margin-block-start:0}
.qh{background:#16181c;color:#f1efe9;font-size:16px;line-height:1.4;position:relative;z-index:50}
.qh *{box-sizing:border-box}
.qh .in{max-width:1240px;margin:0 auto;padding:12px max(5vw,16px);display:flex;align-items:center;gap:16px;flex-wrap:wrap}
.qh a{color:#f1efe9;text-decoration:none}
.qh a:focus-visible,.qh button:focus-visible{outline:3px solid #ff9f2e;outline-offset:2px;border-radius:6px}
.qh .brand{display:flex;align-items:center;gap:10px;font-weight:800;font-size:19px;margin-right:auto}
.qh .brand img{width:36px;height:36px;border-radius:8px}
.qh nav>ul{list-style:none;margin:0;padding:0;display:flex;align-items:center;gap:2px;flex-wrap:wrap}
.qh li{position:relative;margin:0}
.qh nav a{display:block;padding:10px 12px;border-radius:8px;font-weight:500}
.qh nav a:hover{background:#2a2d33}
.qh .qh-sub>ul{display:none;position:absolute;left:0;top:100%;min-width:230px;list-style:none;margin:0;padding:6px;background:#202328;border:1px solid #33373e;border-radius:10px;box-shadow:0 18px 40px -12px rgba(0,0,0,.6)}
.qh .qh-sub:hover>ul,.qh .qh-sub:focus-within>ul{display:block}
.qh .qh-sub ul ul{list-style:none;margin:0 0 4px 12px;padding:0 0 0 6px;border-left:1px solid #33373e}
.qh .qh-sub ul ul a{padding:6px 10px;font-size:15px}
.qh .dl{background:#ff9f2e;color:#1b1206!important;font-weight:800!important;margin-left:8px}
.qh .dl:hover{background:#ffb257!important}
.qh .menu{display:none;background:none;border:1px solid #3a3e45;color:#f1efe9;border-radius:8px;padding:8px 14px;font:inherit;cursor:pointer}
@media(max-width:900px){
 .qh.js .menu{display:block}
 .qh nav{width:100%}
 .qh.js nav{display:none}.qh.js.open nav{display:block}
 .qh nav>ul{flex-direction:column;align-items:stretch}
 .qh .qh-sub>ul{display:block;position:static;border:0;box-shadow:none;background:none;padding:0 0 0 14px}
 .qh .qh-sub>a span{display:none}
 .qh .dl{margin:8px 0 0;text-align:center}
}
</style>
<header class="qh" id="qh"><div class="in">
<a class="brand" href="/"><img src="{{LOGO}}" alt="" width="36" height="36">qlcconsole</a>
<button class="menu" type="button" aria-expanded="false" aria-controls="qh-nav">Menu</button>
<nav id="qh-nav" aria-label="Main"><ul>""" + _nav() + """<li><a class="dl" href="/download/">Download</a></li></ul></nav>
</div></header>
<script>(function(){var h=document.getElementById("qh");h.classList.add("js");var b=h.querySelector(".menu");
b.addEventListener("click",function(){var o=h.classList.toggle("open");b.setAttribute("aria-expanded",o)});})();</script>""")

FOOTER = """<style>
.qf{background:#16181c;color:#b4b7bd;font-size:15px;line-height:1.5;margin-top:0}
.qf *{box-sizing:border-box}
.qf .in{max-width:1240px;margin:0 auto;padding:clamp(40px,5vw,72px) max(5vw,16px);display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:28px}
.qf h2{color:#f1efe9;font-size:15px;margin:0 0 10px;font-weight:800}
.qf ul{list-style:none;margin:0;padding:0}
.qf li{margin:6px 0}
.qf a{color:#b4b7bd;text-decoration:none}
.qf a:hover{color:#f1efe9;text-decoration:underline}
.qf a:focus-visible{outline:3px solid #ff9f2e;outline-offset:2px}
.qf .legal{grid-column:1/-1;border-top:1px solid #2e3238;padding-top:20px;margin:0}
@media(max-width:700px){.qf .in{grid-template-columns:minmax(0,1fr) minmax(0,1fr)}}
</style>
<footer class="qf"><div class="in">
<div><h2>Product</h2><ul><li><a href="/features/">Features</a></li><li><a href="/features/every-feature/">Every feature</a></li><li><a href="/features/gallery/">Gallery</a></li><li><a href="/hardware/">Hardware</a></li><li><a href="/download/">Download</a></li></ul></div>
<div><h2>Learn</h2><ul><li><a href="/getting-started/">Getting started</a></li><li><a href="/guide/">User guide</a></li><li><a href="/features/examples/">Example shows</a></li><li><a href="/getting-started/coming-from-qlc-4/">Coming from QLC+ 4</a></li><li><a href="/getting-started/coming-from-eos/">Coming from Eos</a></li></ul></div>
<div><h2>Teach</h2><ul><li><a href="/getting-started/teachers/">For teachers</a></li><li><a href="/course/">The course</a></li><li><a href="/edit/">Web editor</a></li><li><a href="/about/privacy-policy/">Privacy</a></li></ul></div>
<div><h2>Project</h2><ul><li><a href="/about/news/">News</a></li><li><a href="/support/">Support</a></li><li><a href="/about/">About</a></li><li><a href="https://github.com/sandinak/qlcconsole">GitHub</a></li></ul></div>
<p class="legal">qlcconsole is a fork of <a href="https://www.qlcplus.org/">QLC+</a>, maintained by one person, and is not affiliated with the QLC+ project. Free software under the Apache 2.0 licence.</p>
</div></footer>
<style>
.qz-on{cursor:zoom-in}
.qz{position:fixed;inset:0;z-index:100001;background:rgba(10,11,13,.92);display:flex;flex-direction:column;align-items:center;justify-content:center;padding:clamp(12px,3vw,40px);cursor:zoom-out}
.qz img{max-width:100%;max-height:calc(100% - 3em);width:auto;height:auto;object-fit:contain;border-radius:6px;box-shadow:0 10px 40px rgba(0,0,0,.5);background:#16181c}
.qz p{color:#f1efe9;font:15px/1.4 Manrope,system-ui,sans-serif;margin:.8em 0 0;max-width:70ch;text-align:center}
.qz button{position:absolute;top:12px;right:12px;font:700 15px Manrope,system-ui,sans-serif;background:#ff9f2e;color:#1b1206;border:0;border-radius:6px;padding:.5em .9em;cursor:pointer}
.qz button:focus-visible{outline:3px solid #fff;outline-offset:2px}
</style>
<script>
/* Every picture in a page opens larger on a click (or Enter), as the
   gallery's do: content pictures that aren't already a link, and links
   straight to a picture file (news thumbnails). Cmd/Ctrl-click on such a
   link still opens it in a tab. Header, footer and the gallery's own
   lightbox are left alone. */
(function(){
  var last=null;
  function open(src,alt){
    var o=document.createElement('div');o.className='qz';o.setAttribute('role','dialog');o.setAttribute('aria-modal','true');
    o.setAttribute('aria-label',alt||'Picture');
    var b=document.createElement('button');b.type='button';b.textContent='Close';
    var i=document.createElement('img');i.src=src;i.alt=alt||'';
    o.appendChild(b);o.appendChild(i);
    if(alt){var c=document.createElement('p');c.textContent=alt;o.appendChild(c);}
    function close(){o.remove();document.removeEventListener('keydown',key);if(last)last.focus();}
    function key(e){if(e.key==='Escape')close();if(e.key==='Tab'){e.preventDefault();b.focus();}}
    o.addEventListener('click',close);document.addEventListener('keydown',key);
    document.body.appendChild(o);b.focus();
  }
  function skip(el){return el.closest('.qh,.qf,.wp-lightbox-container,.wp-lightbox-overlay,.qz');}
  function ready(){
    document.querySelectorAll('.wp-site-blocks img').forEach(function(im){
      if(skip(im)||im.closest('a'))return;
      im.classList.add('qz-on');im.tabIndex=0;im.setAttribute('role','button');
      var alt=im.getAttribute('alt')||'';
      im.setAttribute('aria-label',(alt?alt+'. ':'')+'Open larger');
      function go(){last=im;open(im.currentSrc||im.src,alt);}
      im.addEventListener('click',go);
      im.addEventListener('keydown',function(e){if(e.key==='Enter'||e.key===' '){e.preventDefault();go();}});
    });
    document.querySelectorAll('.wp-site-blocks a[href]').forEach(function(a){
      if(skip(a)||!/\\.(png|jpe?g|webp|gif)(\\?|$)/i.test(a.getAttribute('href')))return;
      var im=a.querySelector('img');
      a.addEventListener('click',function(e){
        if(e.metaKey||e.ctrlKey||e.shiftKey||e.button!==0)return;
        e.preventDefault();last=a;open(a.href,im?im.getAttribute('alt'):'');
      });
    });
  }
  if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',ready);else ready();
})();
</script>"""

D = sys.argv[1]
SITE = os.environ.get("WP_PATH", "/var/www/sites/qlcconsole.org")
WEBUSER = os.environ.get("WP_USER", "apache")
phar = tempfile.NamedTemporaryFile(suffix=".phar", delete=False)
shutil.copyfile(os.path.expanduser(os.environ.get("WP_CLI", "~branson/bin/wp-cli.phar")), phar.name)
os.chmod(phar.name, 0o755)
WP = ["sudo", "-u", WEBUSER, "php", phar.name, "--path=" + SITE, "--skip-plugins", "--skip-themes"]


def wp(*args):
    # cwd: the web user must be able to enter it, or WP-CLI's own
    # subprocesses (wp rewrite) fail to start.
    r = subprocess.run(WP + list(args), capture_output=True, text=True, cwd=SITE)
    if r.returncode:
        raise SystemExit(f"wp {' '.join(args)} failed:\n{r.stderr}")
    return r.stdout.strip()


try:
    site = json.load(open(os.path.join(D, "site.json")))

    # Our own must-use plugins (tools/site/mu-plugins: the Dashboard's
    # downloads box): copied in as the web user's, so they load with no
    # activating; one we no longer ship is taken out.
    mu = os.path.join(SITE, "wp-content", "mu-plugins")
    os.makedirs(mu, exist_ok=True)
    ours = sorted(f for f in os.listdir(D) if f.startswith("qlcconsole-") and f.endswith(".php"))
    for f in ours:
        shutil.copyfile(os.path.join(D, f), os.path.join(mu, f))
        shutil.chown(os.path.join(mu, f), WEBUSER)
        os.chmod(os.path.join(mu, f), 0o644)
    for f in os.listdir(mu):
        if f.startswith("qlcconsole-") and f.endswith(".php") and f not in ours:
            os.remove(os.path.join(mu, f))
    print("mu-plugins:", ", ".join(ours) or "none")

    wp("option", "update", "timezone_string", "America/New_York")
    wp("option", "update", "blogdescription", "A free lighting console that takes any show from an empty room to GO")
    wp("rewrite", "structure", "/%postname%/", "--hard")

    for name, ptype in (("hello-world", "post"), ("sample-page", "page")):
        for i in wp("post", "list", f"--post_type={ptype}", f"--name={name}", "--field=ID", "--post_status=any").split():
            wp("post", "delete", i, "--force")

    # --- pictures
    att = {}
    # A picture is found by its name, and used only if the file the site
    # holds is the same as ours (sha1): a picture changed under the same
    # name (a redrawn board) goes up as NAME-<sha1 prefix>, so an old copy
    # is never shown in its place. The old one stays in the media library.
    for rp in site["images"]:
        name = os.path.splitext(os.path.basename(rp))[0]
        local = os.path.join(D, "img", rp)
        with open(local, "rb") as f:
            sha = hashlib.sha1(f.read()).hexdigest()
        aid = None
        for cand in (name, f"{name}-{sha[:8]}"):
            # By title too: WordPress gives an attachment a slug of its own when
            # the name is taken by another kind of post (the footer template part).
            ids = (wp("post", "list", "--post_type=attachment", f"--name={cand}", "--field=ID").split()
                   + wp("post", "list", "--post_type=attachment", f"--title={cand}", "--field=ID").split())
            for i in dict.fromkeys(ids):
                if wp("eval", f"echo sha1_file(wp_get_original_image_path({int(i)}) ?: get_attached_file({int(i)}));") == sha:
                    aid = i
                    break
            if aid:
                break
        if aid is None:
            taken = (wp("post", "list", "--post_type=attachment", f"--name={name}", "--field=ID").split()
                     + wp("post", "list", "--post_type=attachment", f"--title={name}", "--field=ID").split())
            title = f"{name}-{sha[:8]}" if taken else name
            tmp = os.path.join(tempfile.mkdtemp(), title + os.path.splitext(rp)[1])
            shutil.copyfile(local, tmp)
            os.chmod(os.path.dirname(tmp), 0o755)
            os.chmod(tmp, 0o644)
            aid = wp("media", "import", tmp, "--porcelain", f"--title={title}")
            shutil.rmtree(os.path.dirname(tmp))
            print("picture", title, "(new)" if not taken else "(changed: uploaded under a new name)")
        urls = json.loads(wp("eval", f"echo json_encode([wp_get_attachment_url({int(aid)}), "
                                     f"wp_get_attachment_image_url({int(aid)}, 'large')]);"))
        att[rp] = {"id": int(aid), "url": urls[0], "large": urls[1] or urls[0]}
    print(len(att), "pictures")

    def fill(html):
        return re.sub(r"\{\{IMG:([^}]+)\}\}", lambda m: att[m.group(1)]["url"], html)

    def gallery_blocks(groups):
        out = []
        for g in groups:
            out.append(f'<!-- wp:heading -->\n<h2 class="wp-block-heading">{escape(g["title"])}</h2>\n<!-- /wp:heading -->')
            out.append('<!-- wp:gallery {"columns":2,"linkTo":"none","sizeSlug":"large"} -->\n'
                       '<figure class="wp-block-gallery has-nested-images columns-2 is-cropped">')
            for it in g["items"]:
                a = att[it["path"]]
                cap = escape(it["caption"])
                out.append(f'<!-- wp:image {{"lightbox":{{"enabled":true}},"id":{a["id"]},"sizeSlug":"large","linkDestination":"none"}} -->\n'
                           f'<figure class="wp-block-image size-large"><img src="{a["large"]}" alt="{cap}" class="wp-image-{a["id"]}"/>'
                           f'<figcaption class="wp-element-caption">{cap}</figcaption></figure>\n<!-- /wp:image -->')
            out.append("</figure>\n<!-- /wp:gallery -->")
        return "\n\n".join(out)

    def upsert(ptype, slug, title, content, extra, parent_id=None):
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as f:
            f.write(content)
        os.chmod(f.name, 0o644)
        # A guide page is found by its name under its parent: the guide has
        # several pages of one name (show-tree/tracking, ...) in different places.
        where = [f"--post_parent={parent_id}"] if parent_id is not None else []
        ids = wp("post", "list", f"--post_type={ptype}", f"--name={slug}", "--field=ID", "--post_status=any", *where).split()
        common = [f"--post_title={title}", "--post_status=publish", "--comment_status=closed", "--ping_status=closed"] + extra
        if ids:
            wp("post", "update", ids[0], f.name, *common)
        else:
            ids = [wp("post", "create", f.name, f"--post_type={ptype}", f"--post_name={slug}", "--porcelain", *common)]
        os.remove(f.name)
        return ids[0]

    def put_template(ptype, name, title, content, area=None):
        """Our own template or template part for the active theme, made or
        updated in place: it overrides the theme's file of that name."""
        terms = "'tax_input'=>['wp_theme'=>[get_stylesheet()]" + (",'wp_template_part_area'=>[%s]" % json.dumps(area) if area else "") + "],"
        php = ("$c = " + json.dumps(content, ensure_ascii=False) + ";"
               "$q = get_posts(['post_type'=>%s,'name'=>%s,'post_status'=>'any','numberposts'=>1," % (json.dumps(ptype), json.dumps(name)) +
               "'tax_query'=>[['taxonomy'=>'wp_theme','field'=>'name','terms'=>get_stylesheet()]]]);"
               "$a = ['post_type'=>%s,'post_name'=>%s,'post_title'=>%s," % (json.dumps(ptype), json.dumps(name), json.dumps(title)) +
               "'post_status'=>'publish','post_content'=>$c," + terms + "];"
               "if ($q) { $a['ID'] = $q[0]->ID; }"
               "$id = wp_insert_post(wp_slash($a), true);"
               "if (is_wp_error($id)) { fwrite(STDERR, $id->get_error_message()); exit(1); }"
               "wp_set_object_terms($id, get_stylesheet(), 'wp_theme');"
               + ("wp_set_object_terms($id, %s, 'wp_template_part_area');" % json.dumps(area) if area else "") +
               "echo $id;")
        return wp("eval", php)

    page_ids = {}
    # Parents first, so a child's parent has an ID; no parent puts it back on
    # the top bar.
    # A page is known by its key (its slug, or a guide page's whole path,
    # guide/show-tree/tracking); parents are made before their children.
    keyed = {p.get("key", p["slug"]): p for p in site["pages"]}

    def depth(p):
        return 0 if not p.get("parent") else 1 + depth(keyed[p["parent"]])

    for p in sorted(site["pages"], key=depth):
        content = fill(p["content"])
        if p.get("gallery"):
            content += "\n\n" + gallery_blocks(p["gallery"])
        parent = page_ids[p["parent"]] if p.get("parent") else 0
        key = p.get("key", p["slug"])
        page_ids[key] = upsert("page", p["slug"], p["title"], content,
                               [f"--menu_order={p['menu_order']}", f"--post_parent={parent}"],
                               parent if p.get("match_parent") else None)
        print("page", key)

    cats = {}
    for p in site["posts"]:
        c = p["category"]
        if c not in cats:
            found = wp("term", "list", "category", f"--name={c}", "--field=term_id").split()
            cats[c] = found[0] if found else wp("term", "create", "category", c, "--porcelain")
        upsert("post", p["slug"], p["title"], fill(p["content"]),
               [f"--post_date_gmt={p['date_gmt']}", f"--post_category={cats[c]}"])
        print("post", p["slug"])

    # --- the site title: lower-case, as the product writes its name.
    wp("option", "update", "blogname", "qlcconsole")

    # --- the logo: header (site logo beside the title) and browser-tab icon.
    # The header part overrides the theme's (twentytwentyfive's header
    # pattern with a site-logo block in front of the title); it is ours, so
    # it is rewritten on every publish.
    if site.get("logo"):
        logo = att[site["logo"]]["id"]
        wp("option", "update", "site_logo", str(logo))
        wp("option", "update", "site_icon", str(logo))
        header = "<!-- wp:html -->\n" + HEADER.replace("{{LOGO}}", escape(att[site["logo"]]["url"])) + "\n<!-- /wp:html -->"
        print("logo", logo, "header part", put_template("wp_template_part", "header", "Header", header, "header"))

    # --- the footer: ours, not the theme's (whose footer is placeholder
    # links: Blog, FAQs, Shop... all to "#").
    footer = "<!-- wp:html -->\n" + FOOTER + "\n<!-- /wp:html -->"
    print("footer part", put_template("wp_template_part", "footer", "Footer", footer, "footer"))

    # --- the News page (the posts page): the theme's template heads it
    # "Blog"; ours says News.
    home_tpl = (
        '<!-- wp:template-part {"slug":"header"} /-->\n'
        '<!-- wp:group {"tagName":"main","style":{"spacing":{"margin":{"top":"var:preset|spacing|60"}}},"layout":{"type":"constrained"}} -->\n'
        '<main class="wp-block-group" style="margin-top:var(--wp--preset--spacing--60)">'
        '<!-- wp:heading {"level":1} -->\n<h1 class="wp-block-heading">News</h1>\n<!-- /wp:heading -->\n'
        '<!-- wp:paragraph -->\n<p>One short post for each release: what changed, and whether to update.</p>\n<!-- /wp:paragraph -->\n'
        '<!-- wp:pattern {"slug":"twentytwentyfive/template-query-loop"} /-->'
        '</main>\n<!-- /wp:group -->\n'
        '<!-- wp:template-part {"slug":"footer"} /-->')
    print("news template", put_template("wp_template", "home", "Blog Home", home_tpl))

    # --- the front page: full-width bands (home.html), no page title.
    front_tpl = ('<!-- wp:template-part {"slug":"header"} /-->\n'
                 '<!-- wp:group {"tagName":"main","align":"full","layout":{"type":"default"}} -->\n'
                 '<main class="wp-block-group alignfull"><!-- wp:post-content {"align":"full","layout":{"type":"default"}} /--></main>\n'
                 '<!-- /wp:group -->\n'
                 '<!-- wp:template-part {"slug":"footer"} /-->')
    print("front page template", put_template("wp_template", "front-page", "Front Page", front_tpl))

    wp("option", "update", "show_on_front", "page")
    wp("option", "update", "page_on_front", page_ids["home"])
    wp("option", "update", "page_for_posts", page_ids["news"])
    wp("option", "update", "default_comment_status", "closed")
    wp("cache", "flush")
    print("DONE")
finally:
    os.remove(phar.name)
