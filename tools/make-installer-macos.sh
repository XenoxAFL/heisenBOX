#!/bin/bash
# Builds the macOS installer (heisenBOX-macOS.pkg) from the finished plugin bundles.
# Runs on macOS (GitHub Actions or locally) after the build and the ad-hoc signing.
#
#   tools/make-installer-macos.sh <Release folder> <version> <output.pkg>
#
# The installer is not signed or notarised by Apple (that needs a paid Apple developer
# account). macOS asks once to allow it (System Settings -> Privacy & Security ->
# "Open Anyway"). Files placed by the installer get no quarantine flag, so the plugins
# load without any Terminal commands.
#
# It installs for all users into the system folders:
#   /Library/Audio/Plug-Ins/Components   (AU)
#   /Library/Audio/Plug-Ins/VST3
#   /Library/Audio/Plug-Ins/CLAP
#   /Applications                        (standalone)
# Each format is its own choice in the installer ("Customize").

set -euo pipefail

REL="$1"
VERSION="$2"
OUT="$3"
ID="de.particularsound.heisenbox"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"

make_component ()   # name, bundle, install folder
{
    local name="$1" bundle="$2" dest="$3"
    local root="$WORK/root-$name"
    mkdir -p "$root"
    ditto "$REL/$bundle" "$root/$(basename "$bundle")"

    # never let the installer "relocate" the bundle to an older copy somewhere else
    pkgbuild --analyze --root "$root" "$WORK/$name.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$name.plist"

    pkgbuild --root "$root" --component-plist "$WORK/$name.plist" \
             --identifier "$ID.$name" --version "$VERSION" \
             --install-location "$dest" "$WORK/$name.pkg"
}

make_component au         AU/heisenBOX.component   /Library/Audio/Plug-Ins/Components
make_component vst3       VST3/heisenBOX.vst3      /Library/Audio/Plug-Ins/VST3
make_component clap       CLAP/heisenBOX.clap      /Library/Audio/Plug-Ins/CLAP
make_component standalone Standalone/heisenBOX.app /Applications

mkdir -p "$WORK/resources"
cp "$HERE/../LICENSE" "$WORK/resources/LICENSE.txt"
cat > "$WORK/resources/welcome.html" <<EOF
<html><body style="font-family: -apple-system, Helvetica; font-size: 13px">
<h2>heisenBOX $VERSION</h2>
<p>Granular buffer effect by Particular-Sound.</p>
<p>This installs heisenBOX as Audio Unit (Logic, GarageBand), VST3, CLAP and as a standalone app,
for all users of this Mac. Under &quot;Customize&quot; you can leave out formats you don't need.</p>
<p>After the installation, restart your DAW. heisenBOX appears under &quot;Particular-Sound&quot;.</p>
<p>If you copied heisenBOX by hand before, delete the old copies in your own
<i>Library/Audio/Plug-Ins</i> folders, so your DAW does not find two versions.</p>
<p>www.particular-sound.de</p>
</body></html>
EOF

cat > "$WORK/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>heisenBOX $VERSION</title>
    <welcome file="welcome.html" mime-type="text/html"/>
    <license file="LICENSE.txt" mime-type="text/plain"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true" enable_anywhere="false" enable_currentUserHome="false"/>
    <volume-check><allowed-os-versions><os-version min="12.0"/></allowed-os-versions></volume-check>
    <choices-outline>
        <line choice="au"/>
        <line choice="vst3"/>
        <line choice="clap"/>
        <line choice="standalone"/>
    </choices-outline>
    <choice id="au" title="Audio Unit (Logic, GarageBand)" description="/Library/Audio/Plug-Ins/Components">
        <pkg-ref id="$ID.au"/>
    </choice>
    <choice id="vst3" title="VST3" description="/Library/Audio/Plug-Ins/VST3">
        <pkg-ref id="$ID.vst3"/>
    </choice>
    <choice id="clap" title="CLAP" description="/Library/Audio/Plug-Ins/CLAP">
        <pkg-ref id="$ID.clap"/>
    </choice>
    <choice id="standalone" title="Standalone app" description="/Applications">
        <pkg-ref id="$ID.standalone"/>
    </choice>
    <pkg-ref id="$ID.au" version="$VERSION">au.pkg</pkg-ref>
    <pkg-ref id="$ID.vst3" version="$VERSION">vst3.pkg</pkg-ref>
    <pkg-ref id="$ID.clap" version="$VERSION">clap.pkg</pkg-ref>
    <pkg-ref id="$ID.standalone" version="$VERSION">standalone.pkg</pkg-ref>
</installer-gui-script>
EOF

productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" \
             --package-path "$WORK" "$OUT"

# quick self check: the four parts are in the package
pkgutil --expand "$OUT" "$WORK/check"
for p in au vst3 clap standalone; do
    test -d "$WORK/check/$p.pkg" || { echo "missing $p.pkg in installer"; exit 1; }
done
echo "installer written: $OUT"
rm -rf "$WORK"
