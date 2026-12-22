# cs-ios

The 1999 Counter-Strike betas, as they shipped, on an iPhone and a Mac. They
run on [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) through a small
interface layer. Betas 6.1 and 5.2 work today, in one iPhone app with a picker
and as separate Mac apps. The others are meant to follow as configurations of
the same port.

This is published as a reference. You need your own legal copy of Half-Life and
of the betas. This repo has only the platform layer and can't be built from it
alone.

It was built with AI agents (Claude, by Anthropic), working under the author's
direction and review.

## What's here

| Path | What it is |
|---|---|
| `src/era1999/` | The client-interface layer. A 1999 `client.dll` exports six functions and expects the 1999 engine to do input, the view, movement prediction, player state, studio events and temporary entities itself. Xash3D expects a later client that does those. era1999 does that work the way the 1999 engine did (defaults are the WON engine's, 1.0.1.6) and translates the 1999 engine-function table and `client_data_t` to Xash3D's layout. |
| `patches/xash/` | Patches to Xash3D FWGS and its menu: a UIScene launcher for current iOS SDKs, one app for several betas, a server browser that finds 1999 servers, touch and gyro aiming, a floating stick and round buttons, a larger crosshair on phones, and safe behavior when the app goes to the background. |
| `config/` | One small file per beta (`betas/`), touch layouts, platform settings, English strings for Xash3D's menu (our own wording), and the Mac entitlements. |
| `scripts/` | Build, sign and package: the client dylib, the iOS app, the Mac app, the app icon and a notarized DMG. |

The rule throughout: only platform glue changes (engine port, interface layer,
touch input, packaging). The game's look, HUD, menus and rules stay as shipped.

## Building

These are the steps for the platform layer, on macOS with Xcode.

1. **Engine.** Clone Xash3D FWGS (tested at `5d406526`) into
   `third_party/xash3d-fwgs` with its submodules, and SDL3 3.4.18 built as an
   xcframework into `third_party/xash3d-fwgs/SDL3.xcframework`. Apply the
   patches with `git apply`, in this order (P is this repo's `patches/xash`):
   ```sh
   for p in launcher-uiscene one-app-many-betas server-browser-1999-and-lan no-console-on-the-phone \
            touch-aim-and-gyro crosshair-size round-touch-controls \
            picker-list-shared-controls; do git apply "$P/$p.patch"; done
   cd 3rdparty/mainui
   for p in mainui-csbeta-folders mainui-connection-lost mainui-touch-presets mainui-vibrate-on-fire; do
     git apply "$P/$p.patch"; done
   ```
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
3. **Interface layer.** `scripts/build-client.sh macos|ios|iossim` builds
   `src/era1999` into a beta's client library, against Valve's
   [HLSDK](https://github.com/ValveSoftware/halflife). See the script's header
   for its settings.
4. **Game data.** Put your own Half-Life install with the beta in
   `gamedata/hl-csbeta/Half-Life` (gitignored). The scripts copy it to the
   phone or into the Mac app; it never goes into git.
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
   Then `scripts/build-ios.sh` (iPhone; `INSTALL=1` installs it, `DATA="61 52
   valve"` copies the game data the first time, `SIM=1` uses the simulator),
   `scripts/build-mac.sh` (Mac app), and `DEVELOPER_ID=1 scripts/make-dmg.sh`
   (signed, notarized DMG).

## License

- Scripts, configs and everything not named below: MIT (see `LICENSE`).
- `src/era1999/`: the Half Life 1 SDK license (see `src/era1999/LICENSE`). Parts
  of it are adapted from Valve's SDK, some of which comes from id Software's
  QuakeWorld. It may be distributed only for free.
- `patches/xash/`: the GNU GPL, version 3 or later, as Xash3D FWGS is, except
  the files in them marked version 3 only.

Half-Life, Counter-Strike and their data belong to Valve; no game files are
here.
