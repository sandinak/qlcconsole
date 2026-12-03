#!/bin/bash
#
# Builds the web editor (webeditor/) and puts it at https://qlcconsole.org/edit/
# on the web server. Writes ONLY <docroot>/edit/ (rsync --delete is limited to
# that directory); never touches WordPress, its pages or the server config.
# See tools/site/README.md.
#
#   tools/site/publish-webeditor.sh             # build and upload
#   tools/site/publish-webeditor.sh --dry-run   # build, say what would change, change nothing
#
# SITE_HOST (default sandsite.org) needs ssh with passwordless sudo (for
# rsync into the apache-owned docroot). SITE_DOCROOT to change the docroot.

set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
HOST="${SITE_HOST:-sandsite.org}"
DOCROOT="${SITE_DOCROOT:-/var/www/sites/qlcconsole.org}"
DEST="$DOCROOT/edit"
SSHCMD="ssh -o ControlMaster=no -o ControlPath=none -o ConnectTimeout=20"

DRY=()
case "${1:-}" in
    "") ;;
    --dry-run) DRY=(-n) ;;
    *) echo "usage: $0 [--dry-run]" >&2; exit 2 ;;
esac

OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
node "$REPO/webeditor/tools/build.mjs" --out "$OUT/edit"
[ -f "$OUT/edit/index.html" ] && [ -f "$OUT/edit/sw.js" ] || { echo "build is missing index.html or sw.js" >&2; exit 1; }

# The server's MIME table has no .webmanifest; this file is read only inside /edit/.
cat > "$OUT/edit/.htaccess" <<'HT'
AddType application/manifest+json .webmanifest
AddType text/javascript .js
<Files "sw.js">
  Header set Cache-Control "no-cache"
</Files>
HT

if [ ${#DRY[@]} -eq 0 ]; then
    $SSHCMD "$HOST" "sudo mkdir -p '$DEST' && sudo chown apache:apache '$DEST'"
fi
rsync -a --delete --partial ${DRY[@]+"${DRY[@]}"} -v --no-perms --no-owner --no-group \
    -e "$SSHCMD" --rsync-path="sudo rsync" "$OUT/edit/" "$HOST:$DEST/" | tail -15
if [ ${#DRY[@]} -eq 0 ]; then
    $SSHCMD "$HOST" "sudo chown -R apache:apache '$DEST' && sudo find '$DEST' -type d -exec chmod 755 {} + && sudo find '$DEST' -type f -exec chmod 644 {} +"
fi
echo "web editor ${DRY[*]:+(dry run) }-> https://qlcconsole.org/edit/"
