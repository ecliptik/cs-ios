#!/bin/sh
# Build the Xash3D FWGS launcher with a beta's client bundled, sign it with the
# your team, install it on the phone and copy the game data into its
# Documents.
#
#   scripts/build-ios.sh            # build, install, copy data
#   NODATA=1 scripts/build-ios.sh   # skip the data copy (already on the phone)
#   SIM=1 scripts/build-ios.sh      # simulator instead (unsigned, local data copy)
#
# local.env (gitignored) sets DEVELOPMENT_TEAM, BUNDLE_ID and DEVICE_UDID, and
# FAVORITE_SERVERS (host:port list) for the menu's favorites tab, and
# PLAYER_NAME, written to the device's Documents/cstrike/userconfig.d/local.cfg.
# Game data comes from gamedata/hl-csbeta (gitignored), never from git.
# Signing: with ASC_KEY_FILE, ASC_KEY_ID and ASC_ISSUER_ID set (an App Store
# Connect team API key, Admin role, .p8 file), xcodebuild signs in with the key;
# otherwise Xcode needs the account signed in (Settings > Accounts). Free-team
# profiles last 7 days, paid-team ones a year.
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd)
. "$ROOT/local.env"
X=$ROOT/third_party/xash3d-fwgs
HL=$ROOT/gamedata/hl-csbeta/Half-Life
BETA_DIR=${BETA_DIR:-cstrike-b61}

if [ "${SIM:-0}" = 1 ]; then PLAT=iossim; SDK=iphonesimulator; DD=$ROOT/work/xash/dd-sim
else PLAT=ios; SDK=iphoneos; DD=$ROOT/work/xash/dd-dev; fi

"$ROOT/scripts/build-client.sh" $PLAT
rm -rf "$X/build/ios/libs"; mkdir -p "$X/build/ios/libs/cstrike/cl_dlls"
cp "$ROOT/build/$PLAT/client_ios_arm64.dylib" "$X/build/ios/libs/cstrike/cl_dlls/"
# Our own platform settings (config/, never game data), run after config.cfg.
cp -R "$ROOT/config/cstrike/." "$X/build/ios/libs/cstrike/"

"$ROOT/scripts/make-icon.sh"

cd "$X/ios"
LOG=$ROOT/build/xcodebuild-$PLAT.log
if [ "$PLAT" = iossim ]; then
    xcodebuild -project Launcher.xcodeproj -scheme Launcher -configuration Release -sdk $SDK \
        -destination 'generic/platform=iOS Simulator' -derivedDataPath "$DD" ARCHS=arm64 \
        CODE_SIGNING_ALLOWED=NO CODE_SIGN_IDENTITY="" CODE_SIGN_ENTITLEMENTS="" build >"$LOG" 2>&1 ||
        { tail -30 "$LOG"; exit 1; }
else
    # Sign in to Apple with an App Store Connect API key (local.env), not
    # Xcode's account, which can drop after Xcode updates.
    AUTH=""
    if [ -n "${ASC_KEY_FILE:-}" ]; then
        [ -f "$ASC_KEY_FILE" ] || { echo "no key file at $ASC_KEY_FILE" >&2; exit 1; }
        AUTH="-allowProvisioningDeviceRegistration -authenticationKeyPath $ASC_KEY_FILE -authenticationKeyID $ASC_KEY_ID -authenticationKeyIssuerID $ASC_ISSUER_ID"
    fi
    xcodebuild -project Launcher.xcodeproj -scheme Launcher -configuration Release -sdk $SDK \
        -destination 'generic/platform=iOS' -derivedDataPath "$DD" ARCHS=arm64 \
        -allowProvisioningUpdates $AUTH DEVELOPMENT_TEAM="$DEVELOPMENT_TEAM" \
        PRODUCT_BUNDLE_IDENTIFIER="$BUNDLE_ID" CODE_SIGN_STYLE=Automatic \
        CODE_SIGN_IDENTITY="Apple Development" build >"$LOG" 2>&1 ||
        { grep -E "error:|BUILD FAILED" "$LOG"; echo "full log: $LOG"; exit 1; }
fi
APP=$DD/Build/Products/Release-$SDK/Launcher.app
echo "built: $APP"

# The menu's favorites (Multiplayer > Internet games > Favorites): servers on
# another network (a VPN, say) can't be found by the LAN search.
FAV=$ROOT/build/favorite_servers.lst
: > "$FAV"
for srv in ${FAVORITE_SERVERS:-}; do echo "$srv gs" >> "$FAV"; done
# Per-device settings (never in git): run after config.cfg, like config/.
LOCALCFG=$ROOT/build/local.cfg
: > "$LOCALCFG"
[ -n "${PLAYER_NAME:-}" ] && printf 'name "%s"\n' "$PLAYER_NAME" >> "$LOCALCFG"
# Servers the LAN search queries directly (broadcasts don't cross a VPN).
[ -n "${FAVORITE_SERVERS:-}" ] && printf 'cl_lanservers "%s"\n' "$FAVORITE_SERVERS" >> "$LOCALCFG"

if [ "$PLAT" = iossim ]; then
    S=${SIM_UDID:-$(cat "$ROOT/work/xash/sim-udid.txt")}
    xcrun simctl boot "$S" 2>/dev/null || true
    xcrun simctl install "$S" "$APP"
    D=$(xcrun simctl get_app_container "$S" su.xash.engine data)/Documents
    [ "${NODATA:-0}" = 1 ] || {
        rsync -a --delete "$HL/$BETA_DIR/" "$D/cstrike/"
        rsync -a --delete "$HL/valve/" "$D/valve/"
    }
    [ -s "$FAV" ] && cp "$FAV" "$D/cstrike/favorite_servers.lst"
    [ -s "$LOCALCFG" ] && mkdir -p "$D/cstrike/userconfig.d" && cp "$LOCALCFG" "$D/cstrike/userconfig.d/local.cfg"
    echo "installed on simulator $S"
    exit 0
fi

retry() { "$@" || { pkill -f CoreDeviceService || true; "$@"; }; }
retry xcrun devicectl device install app --device "$DEVICE_UDID" "$APP"
if [ "${NODATA:-0}" != 1 ]; then
    for d in "$BETA_DIR:cstrike" "valve:valve"; do
        retry xcrun devicectl device copy to --device "$DEVICE_UDID" \
            --domain-type appDataContainer --domain-identifier "$BUNDLE_ID" \
            --source "$HL/${d%%:*}" --destination "Documents/${d##*:}"
    done
fi
if [ -s "$FAV" ]; then
    retry xcrun devicectl device copy to --device "$DEVICE_UDID" \
        --domain-type appDataContainer --domain-identifier "$BUNDLE_ID" \
        --source "$FAV" --destination Documents/cstrike/favorite_servers.lst
fi
if [ -s "$LOCALCFG" ]; then
    retry xcrun devicectl device copy to --device "$DEVICE_UDID" \
        --domain-type appDataContainer --domain-identifier "$BUNDLE_ID" \
        --source "$LOCALCFG" --destination Documents/cstrike/userconfig.d/local.cfg
fi
echo "installed on $DEVICE_UDID"
