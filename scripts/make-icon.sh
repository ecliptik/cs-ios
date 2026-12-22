#!/bin/sh
# Make the app icon from your own game data at build time: a square crop
# of the beta's menu splash (gfx/shell/splash.bmp in its pak0.pak). The image is
# written into the launcher's asset catalog in third_party (gitignored) and
# never into git.
#
#   scripts/make-icon.sh            # into the iOS launcher's asset catalog
#   scripts/make-icon.sh out.png    # a 1024x1024 PNG only (the Mac app)
#   BETA picks the beta (config/betas/), default 61
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd)
. "$ROOT/scripts/beta.sh"
PAK=$ROOT/gamedata/hl-csbeta/Half-Life/$BETA_DIR/pak0.pak
SET=$ROOT/third_party/xash3d-fwgs/ios/Launcher/Assets.xcassets/AppIcon.appiconset
TMP=$ROOT/build/icon
# Crop of the 640x480 splash: y, x, size (the masked figure and the gun).
CROP_Y=${CROP_Y:-90} CROP_X=${CROP_X:-230} CROP_SIZE=${CROP_SIZE:-280}

[ -f "$PAK" ] || { echo "no $PAK" >&2; exit 1; }
OUTPNG=${1:-}
[ -n "$OUTPNG" ] || [ -d "$SET" ] || { echo "no asset catalog at $SET" >&2; exit 1; }
mkdir -p "$TMP"

python3 -I - "$PAK" gfx/shell/splash.bmp "$TMP/splash.bmp" <<'EOF'
import struct, sys
pak, name, out = sys.argv[1:4]
with open(pak, "rb") as f:
    magic, off, ln = struct.unpack("<4sii", f.read(12))
    assert magic == b"PACK", "not a pak file"
    f.seek(off); d = f.read(ln)
    for i in range(0, ln, 64):
        n = d[i:i + 56].split(b"\0")[0].decode("latin1")
        fo, fl = struct.unpack("<ii", d[i + 56:i + 64])
        if n == name:
            f.seek(fo); open(out, "wb").write(f.read(fl)); sys.exit(0)
sys.exit("%s not in %s" % (name, pak))
EOF

sips -s format png "$TMP/splash.bmp" --out "$TMP/splash.png" >/dev/null
sips -c "$CROP_SIZE" "$CROP_SIZE" --cropOffset "$CROP_Y" "$CROP_X" "$TMP/splash.png" --out "$TMP/crop.png" >/dev/null
if [ -n "$OUTPNG" ]; then
    sips -z 1024 1024 "$TMP/crop.png" --out "$OUTPNG" >/dev/null
    echo "icon: $OUTPNG"; exit 0
fi
sips -z 1024 1024 "$TMP/crop.png" --out "$SET/icon-1024.png" >/dev/null

cat > "$SET/Contents.json" <<'EOF'
{
  "images" : [
    { "filename" : "icon-1024.png", "idiom" : "universal", "platform" : "ios", "size" : "1024x1024" }
  ],
  "info" : { "author" : "xcode", "version" : 1 }
}
EOF
echo "icon: $SET/icon-1024.png"
