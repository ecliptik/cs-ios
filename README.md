# cs-ios

The 1999 Counter-Strike betas, as they shipped, on an iPhone and a Mac. They
run on [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) through a small
interface layer. Beta 6.1 works today; 3.1, 4 and 5.2 are meant to follow as
configurations of the same port.

This is published as a reference. It is not a download: **no game data, no
Valve binaries and no client source are included**, and **the 6.1 client is
not provided**. To use any of it you need your own legal copy of Half-Life and
of the betas, and the beta's client source, which this repo does not supply.

It was built with AI agents (Claude, by Anthropic), working under the author's
direction and review.

## What's here

| Path | What it is |
|---|---|
| `src/era1999/` | The client-interface layer. A 1999 `client.dll` exports six functions and expects the 1999 engine to do input, the view, movement prediction, player state, studio events and temporary entities itself. Xash3D expects a later client that does those. era1999 does that work the way the 1999 engine did (defaults are the WON engine's, 1.0.1.6) and translates the 1999 engine-function table and `client_data_t` to Xash3D's layout. |
| `patches/xash/` | Two patches to Xash3D FWGS: a UIScene launcher for current iOS SDKs, and a server browser that finds 1999 servers (their details query and reply) and queries listed servers directly when broadcasts can't reach them. |
| `config/` | Touch layout, platform settings, English strings for Xash3D's menu (our own wording), and the Mac entitlements. |
| `scripts/` | Build, sign and package: the client dylib, the iOS app, the Mac app, the app icon and a notarized DMG. |

The rule throughout: only platform glue changes (engine port, interface layer,
touch input, packaging). The game's look, HUD, menus and rules stay as shipped.

## Building

You need macOS with Xcode, your own game data, and the beta's client source.

1. **Engine.** Clone Xash3D FWGS (tested at `5d406526`) into
   `third_party/xash3d-fwgs` with its submodules, and SDL3 3.4.18 built as an
   xcframework into `third_party/xash3d-fwgs/SDL3.xcframework`. Apply
   `patches/xash/*.patch` with `git apply`.
2. **Mac engine.** From `third_party/xash3d-fwgs`, with
   `F=SDL3.xcframework/macos-arm64_x86_64/SDL3.framework`:
   ```sh
   MACOSX_DEPLOYMENT_TARGET=14.0 WAFLOCK=.lock-waf_macos ./waf configure -o ../../work/xash/build-macos -8 \
     --use-sdl3 --sdl2="$PWD/$F" --enable-dedicated --enable-bundled-deps -T release
   WAFLOCK=.lock-waf_macos ./waf build install --destdir=../../work/xash/build-macos/bin
   cp -R "$F" ../../work/xash/build-macos/bin/
   ```
   Keep the iOS and macOS builds apart: an iOS install into that folder puts
   iOS libraries in the Mac app, and Gatekeeper then rejects it. The scripts
   check for this.
3. **Client.** Point `CLIENT_SRC` at the beta's client source and `SDK` at
   Valve's [HLSDK](https://github.com/ValveSoftware/halflife) with the client's
   header changes, then `scripts/build-client.sh macos|ios|iossim`.
4. **Game data.** Put your own Half-Life install with the beta in
   `gamedata/hl-csbeta/Half-Life` (gitignored). The scripts copy it into the
   app at build time; it never goes into git.
5. **Apps.** Settings go in a gitignored `local.env`:
   ```sh
   DEVELOPMENT_TEAM=XXXXXXXXXX        # your Apple team
   BUNDLE_ID=com.example.csbeta
   DEVICE_UDID=...                    # the iPhone to install on
   ASC_KEY_FILE=/path/to/AuthKey.p8   # optional: App Store Connect API key
   ASC_KEY_ID=...
   ASC_ISSUER_ID=...
   SIGN_IDENTITY=...                  # SHA-1 of your Developer ID Application identity
   NOTARY_PROFILE=...                 # xcrun notarytool store-credentials profile
   FAVORITE_SERVERS="host.example:27015"
   PLAYER_NAME=player
   ```
   Then `scripts/build-ios.sh` (iPhone, or `SIM=1` for the simulator),
   `scripts/build-mac.sh` (Mac app), and `DEVELOPER_ID=1 scripts/make-dmg.sh`
   (signed, notarized DMG).

## License

The code in this repo is MIT licensed (see `LICENSE`). The patches in
`patches/xash/` modify Xash3D FWGS and are licensed under the GNU GPL, version
3 or later, as Xash3D FWGS is. Half-Life, Counter-Strike and their data belong
to Valve; none of it is here.
