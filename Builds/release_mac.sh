#!/bin/bash
# One command for a macOS release: universal Release build -> check -> .pkg
# Run from the Builds folder (next to MacOSX and make_cogg_pkg.sh):
#     ./release_mac.sh            (uses version 1.5.0)
#     ./release_mac.sh 1.6.0
set -euo pipefail
cd "$(dirname "$0")"

VERSION="${1:-1.5.0}"

echo "== Building Release (arm64 + x86_64) =="
( cd MacOSX
  rm -rf build
  xcodebuild -alltargets -configuration Release \
      ARCHS="arm64 x86_64" ONLY_ACTIVE_ARCH=NO > ../build_log.txt 2>&1 \
    || { echo "Build failed. Last lines of build_log.txt:"; tail -25 ../build_log.txt; exit 1; }
)

echo "== Checking architectures =="
for f in MacOSX/build/Release/*.vst3/Contents/MacOS/* MacOSX/build/Release/*.component/Contents/MacOS/*; do
    [ -f "$f" ] || continue
    archs="$(lipo -archs "$f")"
    echo "$f: $archs"
    case "$archs" in
        *x86_64*arm64*|*arm64*x86_64*) ;;
        *) echo "Not universal. Stopping."; exit 1;;
    esac
done

echo "== Making the installer =="
VERSION="$VERSION" ./make_cogg_pkg.sh MacOSX/build

echo
echo "Done: dist/COGG-$VERSION-macOS.pkg"
