#!/bin/sh
# Build a 1999-era beta's client (its source is not included) with the era1999
# interface layer as one arm64 dylib that Xash3D FWGS can load.
#
#   scripts/build-client.sh macos     # build/macos/client_arm64.dylib
#   scripts/build-client.sh ios       # build/ios/client_ios_arm64.dylib
#   scripts/build-client.sh iossim    # build/iossim/client_ios_arm64.dylib
#
# Inputs (override by environment):
#   BETA        which beta, config/betas/$BETA.sh (default 61); its own glue, if
#               any, is in src/beta$BETA
#   CLIENT_SRC  the beta's client source  (default clients/client$BETA/src; not included)
#   SDK         Valve's public HLSDK, with the client's header changes applied
#               (default work/client61/sdk/hlsdk-upstream)
#
# Each translation unit's full log is in build/<plat>/obj/.
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd)
PLAT=${1:?usage: $0 macos|ios|iossim}
. "$ROOT/scripts/beta.sh"
SDK=${SDK:-$ROOT/work/client61/sdk/hlsdk-upstream}
OUT=$ROOT/build/$PLAT

case $PLAT in
    macos)  TGT="-target arm64-apple-macos14.0"; NAME=client_arm64.dylib ;;
    ios)    TGT="-target arm64-apple-ios15.0 -isysroot $(xcrun --sdk iphoneos --show-sdk-path)"
            NAME=client_ios_arm64.dylib ;;
    iossim) TGT="-target arm64-apple-ios15.0-simulator -isysroot $(xcrun --sdk iphonesimulator --show-sdk-path)"
            NAME=client_ios_arm64.dylib ;;
    *) echo "unknown platform: $PLAT" >&2; exit 2 ;;
esac

[ -d "$CLIENT_SRC" ] || { echo "no $BETA_NAME client source at $CLIENT_SRC" >&2; exit 1; }

# Fixes to the client source (patches/client$BETA, -p4 paths), if any, are
# applied to a copy; the source itself is never changed.
PATCHES=$(ls "$ROOT"/patches/client$BETA/*.patch 2>/dev/null || true)
if [ -n "$PATCHES" ]; then
    rm -rf "$OUT/client-src"; mkdir -p "$OUT"; cp -R "$CLIENT_SRC" "$OUT/client-src"
    for p in $PATCHES; do
        patch -s -p4 -d "$OUT/client-src" < "$p" ||
            { echo "patch failed (already applied?): $p" >&2; exit 1; }
        echo "patched: $(basename "$p")"
    done
    CLIENT_SRC=$OUT/client-src
fi
[ -d "$SDK/common" ] || { echo "no patched HLSDK at $SDK" >&2; exit 1; }

INC="-I$CLIENT_SRC -I$SDK/common -I$SDK/engine -I$SDK/pm_shared -I$SDK/game_shared -I$SDK/public"
# Compatibility defines for building the 1999 client with clang.
DEF="-DCLIENT_DLL -DLINUX -D_LINUX -DPOSIX -Dstricmp=strcasecmp -Dstrnicmp=strncasecmp -D_snprintf=snprintf -D_vsnprintf=vsnprintf -D_alloca=alloca"
CXXFLAGS="$TGT -O2 -fPIC -w -fpermissive -std=gnu++98 -fno-common"

# The client's Initialize, HUD_Init and HUD_UpdateClientData are renamed so
# era1999 can wrap them (only in cdll_int.cpp, where they are defined).
RENAME="-DInitialize=Client_Initialize -DHUD_Init=Client_HUD_Init -DHUD_UpdateClientData=Client_HUD_UpdateClientData"

rm -rf "$OUT/obj"; mkdir -p "$OUT/obj"
ok=0; fail=0; failed=''
build() {   # build <object name> <compiler and flags...>
    o=$1; shift
    if "$@" -o "$OUT/obj/$o.o" 2>"$OUT/obj/$o.log"; then ok=$((ok+1)); else fail=$((fail+1)); failed="$failed $o"; fi
}
for f in "$CLIENT_SRC"/*.cpp; do
    b=$(basename "$f" .cpp); x=''
    [ "$b" = cdll_int ] && x=$RENAME
    build "$b" clang++ $CXXFLAGS $DEF $x $INC -c "$f"
done
# era1999 and the beta's glue (src/beta$BETA, if any): the client's headers, plus the SDK root so
# engtable_sdk.cpp can reach the SDK's own engine/cdll_int.h.
for f in "$ROOT"/src/era1999/*.cpp $(ls "$ROOT"/src/beta$BETA/*.cpp 2>/dev/null); do
    build "$(basename "$(dirname "$f")")_$(basename "$f" .cpp)" \
        clang++ $CXXFLAGS -Wall -Wno-unused-parameter $DEF $INC -I$SDK -c "$f"
done
# The SDK's shared player movement, for prediction.
for f in pm_shared pm_math; do
    build "pm_$f" clang $TGT -O2 -fPIC -w $DEF -Dvec3_origin=pm_vec3_origin $INC -c "$SDK/pm_shared/$f.c"
done
echo "compiled=$ok failed=$fail"
if [ $fail -gt 0 ]; then echo "failing TUs:$failed"; exit 1; fi

clang++ $TGT -dynamiclib -install_name "@rpath/$NAME" -o "$OUT/$NAME" "$OUT"/obj/*.o
echo "linked: $OUT/$NAME"

# Every export Xash3D requires must be present (cdll_exports[] in cl_game.c).
CLGAME=$ROOT/third_party/xash3d-fwgs/engine/client/dll_int/cl_game.c
if [ -f "$CLGAME" ]; then
    sed -n '/^static const dllfunc_t cdll_exports/,/^};/p' "$CLGAME" |
        grep -o '{ "[A-Za-z_]*"' | tr -d '{ "' | sort > "$OUT/required.txt"
    nm -gU "$OUT/$NAME" | awk '{print substr($3,2)}' | sort > "$OUT/exports.txt"
    missing=$(comm -23 "$OUT/required.txt" "$OUT/exports.txt")
    if [ -n "$missing" ]; then echo "missing exports:"; echo "$missing"; exit 1; fi
    echo "exports: all $(wc -l < "$OUT/required.txt" | tr -d ' ') required present"
fi
