#!/bin/bash
#
# make_cogg_pkg.sh - build a macOS installer (.pkg) for COGG (VST3 + AU).
#
# Run this on a Mac, after building the plugin in Release mode:
#
#     chmod +x make_cogg_pkg.sh
#     ./make_cogg_pkg.sh [build-dir]
#
# build-dir   Folder to search for the built plugin bundles (default: ./build).
#             It looks for *.vst3 and *.component, preferring paths containing "Release".
#
# Optional environment variables:
#     VERSION            Version shown in the installer          (default 1.5.0)
#     ID_PREFIX          Reverse-DNS prefix for the package ids  (default com.plasmatic.cogg)
#     OUT_DIR            Where the finished .pkg is written      (default ./dist)
#     VST3_SRC, AU_SRC   Exact paths to the bundles instead of searching
#     APP_SIGN_ID        "Developer ID Application: ..." identity. If set, the bundles are code-signed.
#     INSTALLER_SIGN_ID  "Developer ID Installer: ..." identity. If set, the .pkg is signed.
#     NOTARY_PROFILE     notarytool keychain profile. If set (with INSTALLER_SIGN_ID),
#                        the .pkg is notarized and stapled.
#
# With none of the signing variables set you still get a working installer. macOS just
# shows an "unidentified developer" warning the first time it is opened.

set -euo pipefail

if [ "$(uname)" != "Darwin" ]; then
    echo "This script needs macOS: pkgbuild and productbuild only exist there." >&2
    exit 1
fi

VERSION="${VERSION:-1.5.0}"
ID_PREFIX="${ID_PREFIX:-com.plasmatic.cogg}"
BUILD_DIR="${1:-build}"
OUT_DIR="${OUT_DIR:-dist}"
PKG_NAME="COGG-${VERSION}-macOS.pkg"

# ---------------------------------------------------------------------------
# Find the built plugin bundles
# ---------------------------------------------------------------------------
find_bundle()
{
    local pattern="$1" hit
    hit="$(find "$BUILD_DIR" -type d -name "$pattern" -path '*Release*' 2>/dev/null | head -n 1 || true)"
    if [ -z "$hit" ]; then
        hit="$(find "$BUILD_DIR" -type d -name "$pattern" 2>/dev/null | head -n 1 || true)"
    fi
    echo "$hit"
}

VST3_SRC="${VST3_SRC:-$(find_bundle '*.vst3')}"
AU_SRC="${AU_SRC:-$(find_bundle '*.component')}"

if [ -z "$VST3_SRC" ] && [ -z "$AU_SRC" ]; then
    echo "Could not find a .vst3 or .component under '$BUILD_DIR'." >&2
    echo "Build the plugin first, or set VST3_SRC / AU_SRC to the bundle paths." >&2
    exit 1
fi

if [ -n "$VST3_SRC" ]; then echo "VST3 bundle: $VST3_SRC"; fi
if [ -n "$AU_SRC" ];   then echo "AU bundle:   $AU_SRC";   fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/cogg_pkg.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT_DIR" "$WORK/res"

# ---------------------------------------------------------------------------
# One component package per format.
# The component plist marks the bundle as NOT relocatable. Without it, macOS
# may "update" a copy of COGG it finds elsewhere (for example in your build
# folder) instead of installing into /Library/Audio/Plug-Ins.
# ---------------------------------------------------------------------------
build_component()
{
    local src="$1" install_dir="$2" id_suffix="$3"
    local bundle root plist
    bundle="$(basename "$src")"
    root="$WORK/root-$id_suffix"
    plist="$WORK/$id_suffix.plist"

    mkdir -p "$root"
    ditto --noextattr --noqtn "$src" "$root/$bundle"

    if [ -n "${APP_SIGN_ID:-}" ]; then
        codesign --force --deep --options runtime --timestamp \
                 --sign "$APP_SIGN_ID" "$root/$bundle"
    fi

    cat > "$plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<array>
    <dict>
        <key>BundleHasStrictIdentifier</key>
        <true/>
        <key>BundleIsRelocatable</key>
        <false/>
        <key>BundleIsVersionChecked</key>
        <false/>
        <key>BundleOverwriteAction</key>
        <string>upgrade</string>
        <key>RootRelativeBundlePath</key>
        <string>$bundle</string>
    </dict>
</array>
</plist>
EOF

    pkgbuild --root "$root" \
             --component-plist "$plist" \
             --install-location "$install_dir" \
             --identifier "$ID_PREFIX.$id_suffix" \
             --version "$VERSION" \
             "$WORK/cogg-$id_suffix.pkg"
}

OUTLINE=""
CHOICES=""
REFS=""

add_choice()
{
    local id="$1" title="$2" description="$3"
    OUTLINE="${OUTLINE}        <line choice=\"$id\"/>
"
    CHOICES="${CHOICES}    <choice id=\"$id\" title=\"$title\" description=\"$description\" start_selected=\"true\">
        <pkg-ref id=\"$ID_PREFIX.$id\"/>
    </choice>
"
    REFS="${REFS}    <pkg-ref id=\"$ID_PREFIX.$id\" version=\"$VERSION\" onConclusion=\"none\">cogg-$id.pkg</pkg-ref>
"
}

if [ -n "$VST3_SRC" ]; then
    build_component "$VST3_SRC" "/Library/Audio/Plug-Ins/VST3" "vst3"
    add_choice "vst3" "COGG (VST3)" "Installs to /Library/Audio/Plug-Ins/VST3"
fi

if [ -n "$AU_SRC" ]; then
    build_component "$AU_SRC" "/Library/Audio/Plug-Ins/Components" "au"
    add_choice "au" "COGG (Audio Unit)" "Installs to /Library/Audio/Plug-Ins/Components"
fi

# ---------------------------------------------------------------------------
# Installer screens
# ---------------------------------------------------------------------------
cat > "$WORK/res/welcome.html" <<EOF
<html>
<body style="font-family: -apple-system, Helvetica, sans-serif;">
<h2>COGG $VERSION</h2>
<p>A free industrial metal effects plugin by Plasmatic.</p>
<p>This installs COGG for all users on this Mac. You can choose which plugin
formats to install on the next screens.</p>
</body>
</html>
EOF

UNINSTALL_ITEMS=""
if [ -n "$VST3_SRC" ]; then UNINSTALL_ITEMS="$UNINSTALL_ITEMS<li>VST3/$(basename "$VST3_SRC")</li>"; fi
if [ -n "$AU_SRC" ];   then UNINSTALL_ITEMS="$UNINSTALL_ITEMS<li>Components/$(basename "$AU_SRC")</li>"; fi

cat > "$WORK/res/conclusion.html" <<EOF
<html>
<body style="font-family: -apple-system, Helvetica, sans-serif;">
<h2>Thank you for installing COGG!</h2>
<p>Restart your DAW and rescan your plugins. Logic Pro checks Audio Units
the first time it starts, which can take a minute.</p>
<p>If you enjoy COGG, please leave a rating or review on itch.io, or send
feedback and bug reports there. It helps a lot.<br>
<a href="https://plasma-hype.itch.io/cogg">plasma-hype.itch.io/cogg</a></p>
<p>To uninstall, delete these from /Library/Audio/Plug-Ins:</p>
<ul>$UNINSTALL_ITEMS</ul>
</body>
</html>
EOF

cat > "$WORK/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>COGG</title>
    <welcome file="welcome.html" mime-type="text/html"/>
    <conclusion file="conclusion.html" mime-type="text/html"/>
    <options customize="allow" require-scripts="false"/>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <choices-outline>
$OUTLINE    </choices-outline>
$CHOICES$REFS</installer-gui-script>
EOF

# ---------------------------------------------------------------------------
# Assemble, sign and notarize
# ---------------------------------------------------------------------------
SIGN_ARGS=()
if [ -n "${INSTALLER_SIGN_ID:-}" ]; then
    SIGN_ARGS=(--sign "$INSTALLER_SIGN_ID" --timestamp)
fi

productbuild --distribution "$WORK/distribution.xml" \
             --resources "$WORK/res" \
             --package-path "$WORK" \
             ${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"} \
             "$OUT_DIR/$PKG_NAME"

if [ -n "${INSTALLER_SIGN_ID:-}" ] && [ -n "${NOTARY_PROFILE:-}" ]; then
    xcrun notarytool submit "$OUT_DIR/$PKG_NAME" --keychain-profile "$NOTARY_PROFILE" --wait
    xcrun stapler staple "$OUT_DIR/$PKG_NAME"
fi

echo
echo "Built: $OUT_DIR/$PKG_NAME"
echo "Install locations inside the package:"
pkgutil --payload-files "$WORK/cogg-vst3.pkg" 2>/dev/null | head -n 2 || true
pkgutil --payload-files "$WORK/cogg-au.pkg"   2>/dev/null | head -n 2 || true
if [ -n "${INSTALLER_SIGN_ID:-}" ]; then
    pkgutil --check-signature "$OUT_DIR/$PKG_NAME"
fi
