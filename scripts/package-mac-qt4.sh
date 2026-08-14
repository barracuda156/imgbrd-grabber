#!/usr/bin/env bash
# Package everything into a "Grabber.app" (and optionally a "Grabber.dmg")
# at the root of the git repository, for the Qt4/MacPorts build (10.6-10.15,
# including PowerPC). Sibling to package-mac.sh, which targets a modern
# Qt6/macdeployqt build - that script is left untouched.
#
# Differences from package-mac.sh:
#  - No macdeployqt, no codesign: a MacPorts-installed app links Qt and every
#    dependency from /opt/local, so nothing needs to be copied into the
#    bundle, and 10.6-era targets don't need signing.
#  - DMG creation is optional (pass --no-dmg to skip it): the primary
#    deliverable is the assembled Grabber.app, which MacPorts may instead
#    assemble port-side in destroot.
#  - The DMG itself is HFS+/UDBZ, not APFS/ULMO - APFS-formatted and
#    ULMO-compressed images require 10.13+/10.15+ to mount.
#
# Usage: ./scripts/package-mac-qt4.sh [--no-dmg]

set -e

DMG=1
for arg in "$@"; do
	case "$arg" in
		--no-dmg) DMG=0 ;;
		*) echo "Unknown argument: $arg" >&2; exit 1 ;;
	esac
done

# Create the application directory
APP_ROOT="Grabber.app"
APP_DIR="$APP_ROOT/Contents/MacOS"
APP_RESOURCES="$APP_ROOT/Contents/Resources"
mkdir -p "$APP_DIR" "$APP_RESOURCES"

# Package data as resources, keeping only executables in Contents/MacOS
./scripts/package.sh "$APP_RESOURCES"
mv "$APP_RESOURCES/Grabber" "$APP_RESOURCES/Grabber-cli" "$APP_DIR/"
rm "$APP_RESOURCES/settings.ini"
cp -r src/dist/macos/* "$APP_ROOT/Contents"

if [ "$DMG" -eq 1 ]; then
	hdiutil create \
	  -volname "Grabber" \
	  -srcfolder "$APP_ROOT" \
	  -fs HFS+ \
	  -format UDBZ \
	  -ov \
	  "Grabber.dmg"
fi
