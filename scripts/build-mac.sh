#!/bin/sh
# Build a native macOS app for a 1999 beta: Xash3D FWGS for macOS (arm64)
# with the beta's own client and the era1999 layer, and your own game data
# copied in at build time (never from git).
#
#   scripts/build-mac.sh           # build/mac/CS Beta 6.1.app
#   BETA=52 scripts/build-mac.sh   # another beta (config/betas/)
#
# Needs the macOS engine build in work/xash/build-macos/bin (README.md)
# and the data in gamedata/hl-csbeta/Half-Life. Player settings, logs and
# saved configs live in ~/Library/Application Support/<app name>/.
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd)
. "$ROOT/scripts/beta.sh"
ENGINE=$ROOT/work/xash/build-macos/bin
HL=$ROOT/gamedata/hl-csbeta/Half-Life
APP=$ROOT/build/mac/$NAME.app
[ -f "$ROOT/local.env" ] && . "$ROOT/local.env"

[ -x "$ENGINE/xash3d" ] || { echo "no macOS engine build at $ENGINE" >&2; exit 1; }
# An iOS `waf install` into this directory once replaced the engine libraries:
# they don't load on macOS, and they make Gatekeeper reject the notarized app.
for f in "$ENGINE/xash3d" "$ENGINE"/*.dylib; do
    xcrun vtool -show-build "$f" | grep -q 'platform MACOS' ||
        { echo "$f is not a macOS build: rebuild the engine (README.md)" >&2; exit 1; }
done
[ -d "$HL/$BETA_DIR" ] || { echo "no game data at $HL/$BETA_DIR" >&2; exit 1; }

"$ROOT/scripts/build-client.sh" macos

rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/cstrike/cl_dlls"

# Engine: everything loads from @loader_path, so it all sits in MacOS/.
cp "$ENGINE/xash3d" "$ENGINE"/*.dylib "$APP/Contents/MacOS/"
cp -R "$ENGINE/SDL3.framework" "$APP/Contents/MacOS/"
cp "$ENGINE/valve/extras.pk3" "$APP/Contents/Resources/"

# The beta's client with era1999, our platform settings, favorites.
cp "$ROOT/build/macos/client_arm64.dylib" "$APP/Contents/Resources/cstrike/cl_dlls/"
cp -R "$ROOT/config/cstrike/." "$APP/Contents/Resources/cstrike/"
rm -rf "$APP/Contents/Resources/cstrike/touch.cfg" "$APP/Contents/Resources/cstrike/touch_presets"   # phones only
: > "$APP/Contents/Resources/favorite_servers.lst"
for srv in ${FAVORITE_SERVERS:-}; do echo "$srv gs" >> "$APP/Contents/Resources/favorite_servers.lst"; done
L=$APP/Contents/Resources/local.cfg; : > "$L"
[ -n "${PLAYER_NAME:-}" ] && printf 'name "%s"\n' "$PLAYER_NAME" >> "$L"
[ -n "${FAVORITE_SERVERS:-}" ] && printf 'cl_lanservers "%s"\n' "$FAVORITE_SERVERS" >> "$L"

# Game data, read-only, under the names the engine expects.
mkdir -p "$APP/Contents/Resources/ro"
rsync -a "$HL/$BETA_DIR/" "$APP/Contents/Resources/ro/cstrike/"
rsync -a "$HL/valve/" "$APP/Contents/Resources/ro/valve/"

# Launcher: a writable base dir per user, the data as -rodir.
cat > "$APP/Contents/MacOS/launch" <<'EOF'
#!/bin/sh
HERE=$(cd "$(dirname "$0")" && pwd)
RES=$HERE/../Resources
NAME=$(basename "$(cd "$HERE/../.." && pwd)" .app)
BASE="$HOME/Library/Application Support/$NAME"
mkdir -p "$BASE/cstrike/cl_dlls" "$BASE/cstrike/userconfig.d"
# Ours, refreshed every launch; the player's own files are left alone.
cp -R "$RES/cstrike/." "$BASE/cstrike/"   # client, configs, strings
[ -s "$RES/local.cfg" ] && cp "$RES/local.cfg" "$BASE/cstrike/userconfig.d/local.cfg"
[ -s "$RES/favorite_servers.lst" ] && [ ! -f "$BASE/cstrike/favorite_servers.lst" ] &&
    cp "$RES/favorite_servers.lst" "$BASE/cstrike/favorite_servers.lst"
export XASH3D_BASEDIR="$BASE"
export XASH3D_EXTRAS_PAK1="$RES/extras.pk3"
cd "$BASE"
exec "$HERE/xash3d" -game cstrike -rodir "$RES/ro" -log "$@"
EOF
chmod +x "$APP/Contents/MacOS/launch"

# Icon from your game data (make-icon.sh), as .icns.
ICONSET=$ROOT/build/mac/AppIcon.iconset
rm -rf "$ICONSET"; mkdir -p "$ICONSET"
"$ROOT/scripts/make-icon.sh" "$ROOT/build/mac/icon-1024.png" >/dev/null
for s in 16 32 128 256 512; do
    sips -z $s $s "$ROOT/build/mac/icon-1024.png" --out "$ICONSET/icon_${s}x${s}.png" >/dev/null
    d=$((s * 2))
    sips -z $d $d "$ROOT/build/mac/icon-1024.png" --out "$ICONSET/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/AppIcon.icns"

cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleName</key><string>$NAME</string>
	<key>CFBundleDisplayName</key><string>$NAME</string>
	<key>CFBundleIdentifier</key><string>${BUNDLE_ID:-local.cs-ios}$BETA_ID_SUFFIX.mac</string>
	<key>CFBundleExecutable</key><string>launch</string>
	<key>CFBundleIconFile</key><string>AppIcon</string>
	<key>CFBundlePackageType</key><string>APPL</string>
	<key>CFBundleShortVersionString</key><string>0.1</string>
	<key>CFBundleVersion</key><string>1</string>
	<key>LSMinimumSystemVersion</key><string>14.0</string>
	<key>NSHighResolutionCapable</key><true/>
	<key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
</dict>
</plist>
EOF

# Ad-hoc signature, for local use on this Mac.
codesign --force --deep --sign - "$APP" 2>/dev/null
echo "built: $APP"
