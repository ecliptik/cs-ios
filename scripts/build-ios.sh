#!/bin/sh
# Build one "CS Beta" iPhone app that carries every beta: the Xash3D FWGS
# launcher with each beta's client bundled, signed with your team. The
# launcher's first screen picks the beta; Half-Life's own data is shared.
#
#   scripts/build-ios.sh                          # build only
#   INSTALL=1 scripts/build-ios.sh                # and install on the phone
#   INSTALL=1 DATA="61 valve" scripts/build-ios.sh  # and copy this game data
#   SIM=1 scripts/build-ios.sh                    # build and install in the simulator
#   BETAS="61 52"                                 # which betas to include (config/betas/)
#
# DATA (betas, or valve for Half-Life's own) is for a new phone or a new beta. A
# config.cfg already on the phone holds the player's settings and is kept.
#
# local.env (gitignored) sets DEVELOPMENT_TEAM, BUNDLE_ID and DEVICE_UDID, and
# FAVORITE_SERVERS (host:port list) for the menu's favorites and LAN tabs, or
# FAVORITE_SERVERS_52 and so on for one beta, and PLAYER_NAME. They are written
# to favorite_servers.lst and userconfig.d/local.cfg in the beta's folder.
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
BETAS=${BETAS:-61 52}
APP_NAME=${APP_NAME:-CS Beta}
for BETA in $BETAS; do (
    . "$ROOT/scripts/beta.sh"
    [ -d "$HL/$BETA_DIR" ] || { echo "no game data at $HL/$BETA_DIR" >&2; exit 1; }
); done

if [ "${SIM:-0}" = 1 ]; then PLAT=iossim; SDK=iphonesimulator; DD=$ROOT/work/xash/dd-sim
else PLAT=ios; SDK=iphoneos; DD=$ROOT/work/xash/dd-dev; fi

rm -rf "$X/build/ios/libs"
for BETA in $BETAS; do (
    . "$ROOT/scripts/beta.sh"
    LIB=$X/build/ios/libs/$BETA_GAMEDIR
    mkdir -p "$LIB/cl_dlls"
    "$ROOT/scripts/build-client.sh" $PLAT
    cp "$ROOT/build/$PLAT/client_ios_arm64.dylib" "$LIB/cl_dlls/"
    # Our own platform settings (config/, never game data), run after config.cfg.
    cp -R "$ROOT/config/cstrike/." "$LIB/"
    # The picker's label, date and picture (the beta's own menu splash).
    printf '%s\n%s\n' "$BETA_LABEL" "$BETA_DATE" > "$LIB/picker.txt"
    "$ROOT/scripts/make-icon.sh" "$ROOT/build/icon/unused.png" >/dev/null
    cp "$ROOT/build/icon/splash.png" "$LIB/picker.png"
); done

BETA=${BETAS%% *} "$ROOT/scripts/make-icon.sh"

cd "$X/ios"
LOG=$ROOT/build/xcodebuild-$PLAT.log
if [ "$PLAT" = iossim ]; then
    xcodebuild -project Launcher.xcodeproj -scheme Launcher -configuration Release -sdk $SDK \
        -destination 'generic/platform=iOS Simulator' -derivedDataPath "$DD" ARCHS=arm64 \
        INFOPLIST_KEY_CFBundleDisplayName="$APP_NAME" \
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
        INFOPLIST_KEY_CFBundleDisplayName="$APP_NAME" \
        PRODUCT_BUNDLE_IDENTIFIER="$BUNDLE_ID" CODE_SIGN_STYLE=Automatic \
        CODE_SIGN_IDENTITY="Apple Development" build >"$LOG" 2>&1 ||
        { grep -E "error:|BUILD FAILED" "$LOG"; echo "full log: $LOG"; exit 1; }
fi
APP=$DD/Build/Products/Release-$SDK/Launcher.app
echo "built: $APP"

# Per-device settings (never in git), one folder per beta. The favorites and
# the servers the LAN search queries directly: servers on a VPN can't be
# found by broadcast.
SET=$ROOT/build/device
rm -rf "$SET"
for BETA in $BETAS; do (
    . "$ROOT/scripts/beta.sh"
    eval "SERVERS=\${FAVORITE_SERVERS_$BETA:-\${FAVORITE_SERVERS:-}}"
    mkdir -p "$SET/$BETA_GAMEDIR"
    cd "$SET/$BETA_GAMEDIR"
    for srv in $SERVERS; do echo "$srv gs"; done > favorite_servers.lst
    {
        [ -z "${PLAYER_NAME:-}" ] || printf 'name "%s"\n' "$PLAYER_NAME"
        [ -z "$SERVERS" ] || printf 'cl_lanservers "%s"\n' "$SERVERS"
    } > local.cfg
); done

# Data to copy, as "source:folder" pairs.
COPY=""
for BETA in ${DATA:-}; do
    if [ "$BETA" = valve ]; then COPY="$COPY valve:valve"
    else COPY="$COPY $(. "$ROOT/scripts/beta.sh"; echo "$BETA_DIR:$BETA_GAMEDIR")"; fi
done

if [ "$PLAT" = iossim ]; then
    S=${SIM_UDID:-$(cat "$ROOT/work/xash/sim-udid.txt")}
    xcrun simctl boot "$S" 2>/dev/null || true
    xcrun simctl install "$S" "$APP"
    D=$(xcrun simctl get_app_container "$S" su.xash.engine data)/Documents
    for d in $COPY; do 
        keep=""; [ ! -f "$D/${d##*:}/config.cfg" ] || keep="--exclude=/config.cfg"
        rsync -a $keep "$HL/${d%%:*}/" "$D/${d##*:}/"
    done
    for g in $(ls "$SET"); do
        mkdir -p "$D/$g/userconfig.d"
        [ ! -s "$SET/$g/favorite_servers.lst" ] || cp "$SET/$g/favorite_servers.lst" "$D/$g/"
        [ ! -s "$SET/$g/local.cfg" ] || cp "$SET/$g/local.cfg" "$D/$g/userconfig.d/"
    done
    echo "installed on simulator $S"
    exit 0
fi

[ "${INSTALL:-0}" = 1 ] || { echo "not installed (INSTALL=1 does that)"; exit 0; }

retry() { "$@" || { pkill -f CoreDeviceService || true; "$@"; }; }
put() {   # put <source> <destination in Documents>
    retry xcrun devicectl device copy to --device "$DEVICE_UDID" \
        --domain-type appDataContainer --domain-identifier "$BUNDLE_ID" \
        --source "$1" --destination "Documents/$2"
}
PROCS=$(retry xcrun devicectl device info processes --device "$DEVICE_UDID") || { echo "can't reach the phone" >&2; exit 1; }
case $PROCS in *Launcher.app*) echo "the game is open on the phone: not installing" >&2; exit 1;; esac
retry xcrun devicectl device install app --device "$DEVICE_UDID" "$APP"
if [ -n "$COPY" ]; then
    FILES=$(retry xcrun devicectl device info files --device "$DEVICE_UDID" \
        --domain-type appDataContainer --domain-identifier "$BUNDLE_ID") || { echo "can't list the phone's files" >&2; exit 1; }
fi
for d in $COPY; do
    g=${d##*:}; from=$HL/${d%%:*}
    case $FILES in *"Documents/$g/config.cfg "*)
        rm -rf "$ROOT/build/device-data"; mkdir -p "$ROOT/build/device-data"
        cp -Rc "$from" "$ROOT/build/device-data/$g"; rm -f "$ROOT/build/device-data/$g/config.cfg"
        from=$ROOT/build/device-data/$g; echo "$g: keeping the phone's config.cfg";;
    esac
    put "$from" "$g"
done
for g in $(ls "$SET"); do
    [ ! -s "$SET/$g/favorite_servers.lst" ] || put "$SET/$g/favorite_servers.lst" "$g/favorite_servers.lst"
    [ ! -s "$SET/$g/local.cfg" ] || put "$SET/$g/local.cfg" "$g/userconfig.d/local.cfg"
done
echo "installed on $DEVICE_UDID"
