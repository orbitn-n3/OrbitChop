#!/bin/bash
# Builds OrbitChop for Apple silicon and Intel and packs the installer into dist/.
# usage: installer/build.sh [build folder] [extra cmake options...]
# Optional: SIGN_APP="Developer ID Application: ..." SIGN_PKG="Developer ID Installer: ..." NOTARY_PROFILE=<notarytool profile>
set -euo pipefail
cd "$(dirname "$0")/.."; NAME=OrbitChop; ROOT="$PWD"; B="${1:-$ROOT/build}"; [ $# -gt 0 ] && shift
V=$(sed -nE 's/^project\(OrbitChop VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
cmake -S . -B "$B" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" "$@"
cmake --build "$B" --target OrbitChop_AU -j "$(sysctl -n hw.ncpu)"

W=$(mktemp -d "${TMPDIR:-/tmp}/orbitchop-pkg.XXXXXX"); trap 'rm -rf "$W"' EXIT
mkdir -p dist "$W/au" "$W/pkgs"
ditto --norsrc --noextattr "$B/OrbitChop_artefacts/Release/AU/OrbitChop.component" "$W/au/OrbitChop.component"
mkdir -p "$W/au/OrbitChop.component/Contents/Resources"; cp LICENSE THIRD_PARTY_NOTICES.txt "$W/au/OrbitChop.component/Contents/Resources/"
if [ -n "${SIGN_APP:-}" ]; then codesign --force --options runtime --timestamp -s "$SIGN_APP" "$W/au/OrbitChop.component"
else codesign --force -s - "$W/au/OrbitChop.component"; fi
codesign --verify --strict "$W/au/OrbitChop.component"

# A bundle must always go to the same place, even if a copy of it lies somewhere else on the Mac
cat > "$W/au.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><array><dict>
<key>RootRelativeBundlePath</key><string>OrbitChop.component</string>
<key>BundleIsRelocatable</key><false/>
<key>BundleIsVersionChecked</key><false/>
<key>BundleHasStrictIdentifier</key><true/>
<key>BundleOverwriteAction</key><string>upgrade</string>
</dict></array></plist>
P
chmod +x installer/scripts/*
pkgbuild --root "$W/au" --component-plist "$W/au.plist" --scripts installer/scripts --identifier com.orbitn-n3.orbitchop --version "$V" --install-location "/Library/Audio/Plug-Ins/Components" "$W/pkgs/main.pkg" >/dev/null
cp -R installer/resources "$W/res"; sed "s/@VERSION@/$V/g" installer/distribution.xml > "$W/distribution.xml"
find "$W/res" -name '*.html' -exec sed -i '' "s/@VERSION@/$V/g" {} +
P="dist/$NAME-$V.pkg"
if [ -n "${SIGN_PKG:-}" ]; then productbuild --distribution "$W/distribution.xml" --resources "$W/res" --package-path "$W/pkgs" --sign "$SIGN_PKG" "$P" >/dev/null
else productbuild --distribution "$W/distribution.xml" --resources "$W/res" --package-path "$W/pkgs" "$P" >/dev/null; fi
if [ -n "${NOTARY_PROFILE:-}" ]; then xcrun notarytool submit "$P" --keychain-profile "$NOTARY_PROFILE" --wait; xcrun stapler staple "$P"; fi
(cd dist && shasum -a 256 "$NAME-$V.pkg" | tee "$NAME-$V.pkg.sha256")
