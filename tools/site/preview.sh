#!/bin/bash
#
# A private copy of qlcconsole.org on this machine, to look at a change as a
# visitor will before it is published: the same WordPress theme
# (twentytwentyfive), the same load.py, on SQLite, served on 127.0.0.1.
#
#   tools/site/preview.sh [DIR]     # default /tmp/qlcsite-preview; port PORT (8099)
#
# Builds the site from this checkout (build.py), loads it with load.py, and
# leaves a PHP server running at http://127.0.0.1:$PORT/ (the first load takes
# about 8 minutes, as on the server). tools/site/walk.js then walks it.
# Needs php (with pdo_sqlite), python3 and curl; downloads WordPress, its
# SQLite plugin and WP-CLI from GitHub on first use. Never touches the real
# site.

set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
DIR="${1:-/tmp/qlcsite-preview}"
PORT="${PORT:-8099}"
WEBUSER="${WEBUSER:-$(id -un)}"
mkdir -p "$DIR"
cd "$DIR"

if [ ! -f wp-cli.phar ]; then
    curl -fsSL -o wp-cli.phar https://raw.githubusercontent.com/wp-cli/builds/gh-pages/phar/wp-cli.phar
fi
if [ ! -d site ]; then
    curl -fsSL https://codeload.github.com/WordPress/WordPress/tar.gz/refs/heads/master | tar xz
    curl -fsSL https://codeload.github.com/WordPress/sqlite-database-integration/tar.gz/refs/heads/main | tar xz
    mv WordPress-master site
    P=site/wp-content/plugins/sqlite-database-integration
    mv sqlite-database-integration-main "$P"
    sed -e "s#{SQLITE_IMPLEMENTATION_FOLDER_PATH}#$DIR/$P#" -e "s#{SQLITE_PLUGIN}#sqlite-database-integration/load.php#" \
        "$P/db.copy" > site/wp-content/db.php
    W=(php "$DIR/wp-cli.phar" --path="$DIR/site")
    [ "$(id -u)" = 0 ] && W+=(--allow-root)
    "${W[@]}" config create --dbname=wp --dbuser=x --dbpass=x --skip-check --quiet
    "${W[@]}" core install --url="http://127.0.0.1:$PORT" --title=qlcconsole --admin_user=preview \
        --admin_password="$(head -c 12 /dev/urandom | base64)" --admin_email=preview@example.invalid --skip-email
    "${W[@]}" theme activate twentytwentyfive
    # core install can take the folder into the address (…/site): say it plainly
    "${W[@]}" option update home "http://127.0.0.1:$PORT"
    "${W[@]}" option update siteurl "http://127.0.0.1:$PORT"
    "${W[@]}" rewrite structure '/%postname%/'
    # WordPress's own sample Privacy page would take our page's address: rename it aside
    for id in $("${W[@]}" post list --post_type=page --post_status=any --name=privacy-policy --field=ID); do
        "${W[@]}" post update "$id" --post_name=wp-sample-privacy --post_status=draft
    done
    [ "$WEBUSER" != "$(id -un)" ] && chown -R "$WEBUSER" site
fi

OUT="$DIR/build"
rm -rf "$OUT"
python3 -I "$HERE/build.py" "$OUT"
cp "$HERE"/mu-plugins/*.php "$OUT"/    # as publish.sh sends them
# the course feedback form is installed by hand on the server (README)
mkdir -p site/wp-content/mu-plugins && cp "$HERE"/wp/qlc-course-feedback.php site/wp-content/mu-plugins/
# load.py runs WP-CLI as WP_USER through sudo, as on the server.
WP_PATH="$DIR/site" WP_USER="$WEBUSER" WP_CLI="$DIR/wp-cli.phar" python3 "$HERE/load.py" "$OUT"
[ "$WEBUSER" != "$(id -un)" ] && chown -R "$WEBUSER" site

if ! curl -fs -o /dev/null "http://127.0.0.1:$PORT/"; then
    nohup php -S "127.0.0.1:$PORT" -t "$DIR/site" > "$DIR/server.log" 2>&1 < /dev/null &
    sleep 1
fi
echo "preview: http://127.0.0.1:$PORT/  (build in $OUT)"
