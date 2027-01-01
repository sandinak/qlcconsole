#!/bin/bash
#
# Builds qlcconsole.org's content from this repo and loads it into the
# WordPress on the web server. See tools/site/README.md.
#
#   tools/site/publish.sh            # build and load
#   tools/site/publish.sh --build    # build only, into a temp dir, and say where
#
# SITE_HOST (default sandsite.org) is the ssh host; it needs sudo there and
# WP-CLI at ~/bin/wp-cli.phar (WP_CLI to change).

set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
HOST="${SITE_HOST:-sandsite.org}"
# A fresh connection each time: a stale shared (ControlMaster) one hangs.
SSH=(ssh -o ControlMaster=no -o ControlPath=none -o ConnectTimeout=20 "$HOST")

VENV="${TMPDIR:-/tmp}/qlcconsole-site-venv"
if [ ! -x "$VENV/bin/python" ] || ! "$VENV/bin/python" -c "import markdown, markdown_it, mdit_py_plugins, PIL" 2>/dev/null; then
    # --clear: a half-built venv (no pip, say) is made again from scratch,
    # not reused and failed on every run.
    python3 -m venv --clear "$VENV"
    # markdown-it: the guide's pages, as CommonMark; Pillow: the pictures' web copies
    "$VENV/bin/pip" -q install markdown markdown-it-py mdit-py-plugins pillow
fi

OUT="$(mktemp -d)"
"$VENV/bin/python" -I "$HERE/build.py" "$OUT"
if [ "${1:-}" = "--build" ]; then
    echo "built into $OUT"
    exit 0
fi

# A visitor's walk first (README, "Before every publish"): a dated record in
# tools/site/walks/ of a walk of the preview at this very commit, read by
# someone who didn't write the change, saying "verdict: pass". Only the
# records themselves may have changed since the commit it walked.
cd "$REPO"
if [ -n "$(git status --porcelain -- . ':!tools/site/walks')" ]; then
    echo "publish.sh: the checkout has uncommitted changes; publish a commit that was walked" >&2
    exit 1
fi
walked=""
for rec in $(ls -r tools/site/walks/*.md 2>/dev/null); do
    c="$(sed -n 's/^commit: *//p' "$rec" | head -1)"
    grep -qi '^verdict: *pass' "$rec" || continue
    [ -n "$c" ] && git cat-file -e "$c^{commit}" 2>/dev/null || continue
    if git diff --quiet "$c" HEAD -- . ':!tools/site/walks'; then walked="$rec"; break; fi
done
if [ -z "$walked" ]; then
    echo "publish.sh: no walk record for $(git rev-parse --short HEAD) (tools/site/walks/, verdict: pass). Walk the preview first: tools/site/README.md, Before every publish" >&2
    exit 1
fi
echo "walked: $walked"
cd - >/dev/null

python3 -c "import json,sys; s=json.load(open(sys.argv[1])); print('\n'.join(s['images'] + s['files']))" "$OUT/site.json" > "$OUT/images.txt"
"${SSH[@]}" 'rm -rf /tmp/qlcsite && mkdir -p /tmp/qlcsite/img'
RSYNC=(rsync -a --partial -e "ssh -o ControlMaster=no -o ControlPath=none -o ConnectTimeout=20")
retry() { # a flaky link drops an upload now and then; rsync picks up where it stopped
    for n in 1 2 3 4 5; do "$@" && return 0; echo "upload interrupted, retry $n" >&2; sleep 5; done
    return 1
}
# The web copies build.py made (OUT/img/<repo path>), not the repo's originals.
(cd "$OUT/img" && retry "${RSYNC[@]}" --files-from="$OUT/images.txt" ./ "$HOST:/tmp/qlcsite/img/")
retry "${RSYNC[@]}" "$OUT/site.json" "$HERE/load.py" "$HERE"/mu-plugins/*.php "$HOST:/tmp/qlcsite/"

# Detached, so a dropped connection can't stop it halfway; then wait for it.
"${SSH[@]}" "chmod -R a+rX /tmp/qlcsite && WP_CLI=\${WP_CLI:-\$HOME/bin/wp-cli.phar} \
    nohup sudo --preserve-env=WP_CLI python3 -u /tmp/qlcsite/load.py /tmp/qlcsite \
    > /tmp/qlcsite/load.log 2>&1 < /dev/null &"
# Up to 45 minutes (a publish that uploads many changed pictures took over
# 10 on 2026-12-18), and never past a loader that is still running: its
# folder is removed only once it has stopped.
running() { "${SSH[@]}" 'pgrep -f "load[.]py /tmp/qlcsite" >/dev/null'; }
for _ in $(seq 1 540); do
    sleep 5
    log="$("${SSH[@]}" 'cat /tmp/qlcsite/load.log')"
    if grep -qE '^DONE$|failed:|Traceback' <<<"$log"; then break; fi
    # The loader can stop between the read above and this check: read its
    # log once more, so a DONE written in that gap isn't missed.
    running || { log="$("${SSH[@]}" 'cat /tmp/qlcsite/load.log')"; break; }
done
echo "$log"
if running; then
    echo "publish.sh: the loader is still running after 45 minutes; /tmp/qlcsite/load.log on $HOST has the rest" >&2
    rm -rf "$OUT"
    exit 1
fi
"${SSH[@]}" 'sudo rm -rf /tmp/qlcsite'
rm -rf "$OUT"
grep -q '^DONE$' <<<"$log"
