#!/bin/bash
# Which release line a commit belongs to: main (production) or next.
#
#   tools/release-line.sh [REV]        prints "main" or "next" (REV: HEAD)
#   tools/release-line.sh --self-test  on a scratch repo
#
# docs/dev/RELEASE.md "Release lines" (decided 2026-12-13): main is
# production, next is the coming release, and main is merged into next, never
# the other way. So REV is on next when it holds a commit of origin/next that
# origin/main lacks -- its merge base with origin/next is not on main. A
# branch cut from main, or no origin/next at all, is main. Used for the
# default QUICK_BASE (check-all.sh, gate-pool.sh) and by make-rc.sh, so a
# branch off next is compared against next, not against every next commit.
# GITSYNC_REMOTE names the remote, as in tools/gitsync.sh.
set -u
REMOTE="${GITSYNC_REMOTE:-origin}"
SELF="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/$(basename "${BASH_SOURCE[0]}")"

line_of() { # <rev>
    local rev mb
    rev=$(git rev-parse --verify --quiet "${1}^{commit}") || { echo main; return; }
    git rev-parse --verify --quiet "$REMOTE/next" >/dev/null || { echo main; return; }
    git rev-parse --verify --quiet "$REMOTE/main" >/dev/null || { echo main; return; }
    mb=$(git merge-base "$REMOTE/next" "$rev" 2>/dev/null) || { echo main; return; }
    if git merge-base --is-ancestor "$mb" "$REMOTE/main"; then echo main; else echo next; fi
}

selftest() {
    local tmp fails=0
    tmp=$(mktemp -d "${TMPDIR:-/tmp}/release-line-test.XXXXXX") || return 1
    (
        ok() { echo "ok - $1"; }
        no() { echo "not ok - $1"; fails=$((fails + 1)); }
        export GIT_CONFIG_NOSYSTEM=1 HOME="$tmp" GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t
        git init -q --bare -b main "$tmp/gh.git"
        git clone -q "$tmp/gh.git" "$tmp/a" 2>/dev/null
        cd "$tmp/a" && echo 1 > f && git add f && git commit -qm one && git push -q origin HEAD:main
        git checkout -q -b fix && echo 2 > g && git add g && git commit -qm two
        [ "$("$SELF" HEAD)" = main ] && ok "no next: main" || no "no next: main"
        git push -q origin main:refs/heads/next && git fetch -q origin
        [ "$("$SELF" HEAD)" = main ] && ok "next at main: a fix is main" || no "next at main: a fix is main"
        git checkout -q -b nx origin/next && echo 3 > h && git add h && git commit -qm three && git push -q origin HEAD:next
        git fetch -q origin
        git checkout -q -b feat origin/next && echo 4 > k && git add k && git commit -qm four
        [ "$("$SELF" HEAD)" = next ] && ok "a branch off next is next" || no "a branch off next is next"
        [ "$("$SELF" fix)" = main ] && ok "a branch off main is main" || no "a branch off main is main"
        git checkout -q fix && git merge -q --no-edit origin/next >/dev/null 2>&1
        [ "$("$SELF" HEAD)" = next ] && ok "main work with next merged in is next" || no "main work with next merged in is next"
        [ "$("$SELF" no-such-rev)" = main ] && ok "an unknown rev is main" || no "an unknown rev is main"
        exit "$fails"
    ) 2>&1 | grep -E '^(not )?ok'; fails=${PIPESTATUS[0]}
    rm -rf "$tmp"
    if [ "$fails" -eq 0 ]; then echo "release-line.sh self-test: ok"; return 0; fi
    echo "release-line.sh self-test: $fails failed"; return 1
}

case "${1:-}" in
    --self-test) selftest ;;
    -h|--help) sed -n '2,14p' "$0" ;;
    *) line_of "${1:-HEAD}" ;;
esac
