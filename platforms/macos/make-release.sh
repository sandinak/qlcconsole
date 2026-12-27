#!/bin/bash
# `make dmg` (and the build step of `make beta` / `make release`): the
# signed, notarized, stapled universal DMG of HEAD.
#
#   package-local.sh   universal Release build -> ~/qlcconsole.app (the old
#                      one kept in ~/qlcconsole-prev.noindex/) + an ad-hoc DMG
#   sign-notarize.sh   Developer ID sign, notarize (qlc-notary), staple the
#                      app; rebuild, sign, notarize and staple the DMG
#   then               dist/SHA256SUMS for that DMG, and a Gatekeeper check
#   release-check.sh   the pre-release check of that DMG (docs/dev/RELEASE.md): any
#                      failure fails the build. RELEASE_CHECK=0 skips it;
#                      RELEASE_CHECK_WAIVE=id,id lets known failures through
#                      (reported as TODO), RELEASE_CHECK_HOST=<ssh-host> runs
#                      it on another Mac as well.
#
# It builds the checkout it's in, which has to be committed: the DMG is named
# after HEAD's rev, so local edits would ship under a rev that doesn't hold
# them. (test-workspaces/ isn't part of the app and is ignored here.)
# ALLOW_DIRTY=1 builds anyway, for a DMG that is not for release.
#
# It tags and publishes nothing; publish.sh does that (make beta / make
# release, docs/dev/RELEASE.md). PREFLIGHT_ONLY=1 runs only the checks below and
# stops: publish.sh uses it before the long test gate.
set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$REPO"
VERSION="$(cat VERSION)"
REV="$(git rev-parse --short HEAD)"
SIGN_ID="${SIGN_ID:-Developer ID Application: Branson Matheson (B4N7HJ7VZ6)}"
NOTARY_PROFILE="${NOTARY_PROFILE:-qlc-notary}"
APP="$HOME/qlcconsole.app"
# `make dmg ARCH=native`: an arm64-only DMG for our own Apple silicon Macs (named
# ...-arm64-native-...; publish.sh refuses it). The default is universal.
case "${QLC_ARCH:-}" in
  "") DMGKIND=universal ;;
  native) DMGKIND=arm64-native
          echo "NOTE: ARCH=native -- arm64 only, not a release; the pre-release check (universal) is skipped." ;;
  *) echo "ERROR: ARCH must be empty (universal) or native"; exit 1 ;;
esac
export QLC_ARCH="${QLC_ARCH:-}"

step() { echo; echo "######## $* ########"; }

step "Pre-flight: $(git rev-parse --abbrev-ref HEAD) @ $REV, qlcconsole $VERSION"
if ! git diff --quiet HEAD -- . ':(exclude)test-workspaces'; then
  if [ "${ALLOW_DIRTY:-0}" = 1 ]; then
    echo "WARNING: building uncommitted changes (ALLOW_DIRTY=1) -- not a release."
  else
    echo "ERROR: uncommitted changes to tracked files:"
    git status --short --untracked-files=no -- . ':(exclude)test-workspaces'
    echo "Commit them (or ALLOW_DIRTY=1 for a throwaway DMG)."
    exit 1
  fi
fi
untracked="$(git ls-files --others --exclude-standard -- . ':(exclude)test-workspaces' | head -5)"
[ -z "$untracked" ] || { echo "Note: untracked files (not in the build unless a glob picks them up):"; echo "$untracked"; }
security find-identity -v -p codesigning | grep -qF "$SIGN_ID" ||
  { echo "ERROR: no '$SIGN_ID' signing identity in the keychain (docs/dev/RELEASE.md, prerequisites)."; exit 1; }
# While the screen is locked, notarytool cannot read its profile and says
# "No Keychain password item found", as if the profile were gone (ender,
# 2026-12-23: a release build failed on a locked screen; unlocking fixed it).
if ! nz_out="$(xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" 2>&1)"; then
    if ioreg -n Root -d1 -a 2>/dev/null | grep -A1 CGSSessionScreenIsLocked | grep -q '<true/>'; then
        echo "ERROR: this Mac's screen is locked, so notarytool can't read its profile '$NOTARY_PROFILE'."
        echo "  Unlock the Mac's screen first (and keep it unlocked until notarizing ends), then run this again."
        exit 1
    fi
    echo "ERROR: notarytool profile '$NOTARY_PROFILE' missing or not working:"
    printf '%s\n' "$nz_out" | tail -n 3 | sed 's/^/  /'
    echo "  xcrun notarytool store-credentials $NOTARY_PROFILE --apple-id <Apple ID> --team-id B4N7HJ7VZ6"; exit 1
fi
echo "  signing identity and notary profile OK"
if pgrep -f "^$APP/Contents/MacOS/" >/dev/null; then
  echo "ERROR: $APP is running -- quit it first (the build replaces it)."
  exit 1
fi
[ "${PREFLIGHT_ONLY:-0}" = 1 ] && exit 0
echo "  ~/qlcconsole.app will be replaced (backup: in ~/qlcconsole-prev.noindex/)"

step "Build + bundle (package-local.sh)"
REPO="$REPO" "$REPO/platforms/macos/package-local.sh"

step "Bundle check (bundle-check.py): every library a binary names is in the app"
python3 "$REPO/platforms/macos/bundle-check.py" "$APP" || { echo "ERROR: the bundle references libraries outside it; not signing."; exit 1; }
for l in libsndfile libmpg123 libmp3lame; do
  ls "$APP"/Contents/Frameworks/$l.*dylib >/dev/null 2>&1 || { echo "ERROR: no $l in the app (MP3 would not play); not signing."; exit 1; }
done
if command -v lame >/dev/null; then
  "$REPO/platforms/macos/audio-decode-check.sh" "$APP" || { echo "ERROR: the app's audio library does not decode; not signing."; exit 1; }
else
  echo "WARNING: no lame on this Mac: the WAV/MP3 decode check was skipped (brew install lame)"
fi

step "Sign + notarize + staple (sign-notarize.sh)"
REPO="$REPO" APP="$APP" SIGN_ID="$SIGN_ID" NOTARY_PROFILE="$NOTARY_PROFILE" \
  "$REPO/platforms/macos/sign-notarize.sh"

DMG="$(ls -t "$REPO"/dist/qlcconsole-"$VERSION"-"$DMGKIND"-*-"$REV".dmg 2>/dev/null | head -1)"
[ -n "$DMG" ] || { echo "ERROR: no dist/qlcconsole-$VERSION-$DMGKIND-*-$REV.dmg after signing."; exit 1; }

step "Checksums + verification"
# The format publish.sh uploads, and the in-app updater checks against.
( cd "$REPO/dist" && shasum -a 256 "$(basename "$DMG")" ) > "$REPO/dist/SHA256SUMS"
cat "$REPO/dist/SHA256SUMS"
xcrun stapler validate "$DMG"
spctl -a -t open --context context:primary-signature -v "$DMG"
spctl -a -t exec -v "$APP"

if [ "${RELEASE_CHECK:-1}" = 1 ] && [ "$DMGKIND" = universal ]; then
  step "Pre-release check (release-check.sh; RELEASE_CHECK=0 skips)"
  # It runs the app headless itself (an offscreen copy with the bundle's own
  # offscreen platform plugin); a bare --version would open a window.
  "$REPO/platforms/macos/release-check.sh" "$DMG" ||
    { echo "ERROR: the release check failed (above; results in build-release-check/)."
      echo "Fix it (RELEASE_CHECK_WAIVE=<id,...> lets a known failure through, reported, never silently) -- the DMG is in dist/ but is not fit to publish."
      exit 1; }
  if [ -n "${RELEASE_CHECK_HOST:-}" ]; then
    "$REPO/platforms/macos/release-check.sh" "$DMG" --host "$RELEASE_CHECK_HOST" ||
      { echo "ERROR: the release check failed on $RELEASE_CHECK_HOST."; exit 1; }
  fi
elif [ "$DMGKIND" != universal ]; then
  echo; echo "NOTE: arm64-native DMG -- release-check.sh (universal Mach-O) not run."
else
  echo; echo "WARNING: RELEASE_CHECK=0 -- the pre-release check was skipped."
fi

echo
echo "DMG:        $DMG"
echo "SHA256SUMS: $REPO/dist/SHA256SUMS"
echo "Installed:  $APP  (previous: in ${APP%.app}-prev.noindex/)"
echo "/Applications/qlcconsole.app is untouched. To update it: quit qlcconsole, then"
echo "  open \"$DMG\"   and drag qlcconsole onto Applications (Replace), or"
echo "  rm -rf /Applications/qlcconsole.app && ditto \"$APP\" /Applications/qlcconsole.app"
echo "Nothing was published. To publish: make beta / make release (docs/dev/RELEASE.md)."
