#!/bin/sh
# Builds Bajo Studio for macOS (Apple Silicon) and wraps it in an app bundle:
#   dist/Bajo Studio.app   the app, with its icon and the microphone permission text
#   dist/BajoStudio-mac.zip the bundle, zipped for the release
# Needs Blood (https://github.com/anomalyco/blood) and the Xcode command line tools.
set -eu
cd "$(dirname "$0")/.."

version=$(sed -n 's/^ *version: "\([0-9.]*\)".*/\1/p' package.blood | head -n 1)
app="dist/Bajo Studio.app"

blood build studio.main --release -o dist/bajo-studio

rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
mv dist/bajo-studio "$app/Contents/MacOS/bajo-studio"

# Icon: the 512 px logo scaled to every size macOS asks for.
set_dir=dist/BajoStudio.iconset
rm -rf "$set_dir"
mkdir -p "$set_dir"
for s in 16 32 128 256; do
    sips -z $s $s assets/logo.png --out "$set_dir/icon_${s}x${s}.png" >/dev/null
    d=$((s * 2))
    sips -z $d $d assets/logo.png --out "$set_dir/icon_${s}x${s}@2x.png" >/dev/null
done
cp assets/logo.png "$set_dir/icon_512x512.png"
iconutil -c icns "$set_dir" -o "$app/Contents/Resources/BajoStudio.icns"
rm -rf "$set_dir"

cat > "$app/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Bajo Studio</string>
    <key>CFBundleDisplayName</key><string>Bajo Studio</string>
    <key>CFBundleIdentifier</key><string>io.github.luciopablogutierrez.bajostudio</string>
    <key>CFBundleExecutable</key><string>bajo-studio</string>
    <key>CFBundleIconFile</key><string>BajoStudio</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>${version}</string>
    <key>CFBundleVersion</key><string>${version}</string>
    <key>LSMinimumSystemVersion</key><string>12.0</string>
    <key>NSHighResolutionCapable</key><true/>
    <key>NSMicrophoneUsageDescription</key><string>Bajo Studio listens to your bass for the tuner and the timing check.</string>
</dict>
</plist>
EOF

# Ad-hoc signature: Apple Silicon only runs signed code. It is not a Developer ID,
# so the first time macOS asks to confirm opening it (see the README).
codesign --force --deep --sign - "$app"

rm -f dist/BajoStudio-mac.zip
ditto -c -k --keepParent "$app" dist/BajoStudio-mac.zip
echo "built $app (version $version) and dist/BajoStudio-mac.zip"
