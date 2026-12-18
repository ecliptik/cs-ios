#!/bin/sh
# Package build/mac/<app> (scripts/build-mac.sh) as a DMG.
#
#   scripts/make-dmg.sh              # ad-hoc signed (this Mac, or "Open Anyway")
#   DEVELOPER_ID=1 scripts/make-dmg.sh   # Developer ID signed, notarized, stapled
#
# Developer ID needs, from the gitignored local.env:
#   SIGN_IDENTITY       SHA-1 of the Developer ID Application identity (login keychain)
#   NOTARY_PROFILE      notarytool keychain profile (xcrun notarytool store-credentials)
# The certificate comes from developer.apple.com (only the Account Holder can make
# one) with its key in the login keychain. Pinning the SHA-1 means a retired
# certificate is never picked.
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd)
[ -f "$ROOT/local.env" ] && . "$ROOT/local.env"
NAME=${APP_NAME:-CS Beta 6.1}
APP=$ROOT/build/mac/$NAME.app
DMG=$ROOT/build/mac/$NAME.dmg
ENT=$ROOT/config/mac/entitlements.plist

[ -d "$APP" ] || { echo "no $APP: run scripts/build-mac.sh" >&2; exit 1; }

T=$(mktemp -d "${TMPDIR:-/tmp}/cs-ios-sign.XXXXXX"); chmod 700 "$T"
trap 'rm -rf "$T"' EXIT

# Every Mach-O in the bundle must be a macOS build. The notary service leaves
# other platforms (an iOS engine library, say) out of the ticket without
# reporting an issue, and Gatekeeper then rejects the whole app as
# "Unnotarized Developer ID".
find "$APP" -type f -exec file -h {} + | LC_ALL=C grep -v ' (for architecture ' |
    LC_ALL=C sed -n 's/: *Mach-O.*//p' | while IFS= read -r f; do
    p=$(xcrun vtool -show-build "$f" | awk '$1 == "platform" { print $2 }
        $2 ~ /^LC_VERSION_MIN_/ { sub(/^LC_VERSION_MIN_/, "", $2); print $2 }' |
        sed 's/^MACOSX$/MACOS/' | sort -u | tr '\n' ' ')
    [ "$p" = "MACOS " ] || echo "${f#"$ROOT"/}: ${p:-no build version}"
done > "$T/foreign"
[ -s "$T/foreign" ] && { echo "not macOS builds (rebuild the engine, README.md):" >&2
    cat "$T/foreign" >&2; exit 1; }

if [ "${DEVELOPER_ID:-0}" = 1 ]; then
    ID=${SIGN_IDENTITY:?set SIGN_IDENTITY in local.env}
    security find-identity -v -p codesigning | grep -q "$ID" ||
        { echo "no valid identity $ID in the keychain search list" >&2; exit 1; }

    S() { codesign --force --timestamp --options runtime --sign "$ID" "$@"; }
    # Inside out: libraries, the framework, the engine, then the bundle.
    find "$APP/Contents" -name '*.dylib' | while IFS= read -r f; do S "$f"; done
    S "$APP/Contents/MacOS/SDL3.framework"
    S --entitlements "$ENT" "$APP/Contents/MacOS/xash3d"
    S --entitlements "$ENT" "$APP"
else
    codesign --force --deep --sign - "$APP"
fi
codesign --verify --strict --deep "$APP"

STAGE=$T/stage
mkdir -p "$STAGE"
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
rm -f "$DMG"
hdiutil create -volname "$NAME" -srcfolder "$STAGE" -fs APFS -format UDZO -ov "$DMG" >/dev/null 2>&1

if [ "${DEVELOPER_ID:-0}" = 1 ]; then
    codesign --force --timestamp --sign "$ID" "$DMG"
    xcrun notarytool submit "$DMG" --keychain-profile "${NOTARY_PROFILE:?set NOTARY_PROFILE in local.env}" --wait
    xcrun stapler staple "$DMG"
    spctl --assess --type open --context context:primary-signature -v "$DMG"
    # The app as it is inside the DMG (same code, ticket looked up online).
    spctl --assess --type exec -vv "$APP"
fi
ls -la "$DMG"
