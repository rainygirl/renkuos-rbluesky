#!/bin/sh
#
# Builds R Bluesky and installs it into the Deskbar's Applications menu, with
# the Inter font the Bluesky web client uses.
# Run this on the Haiku machine itself.
#
# Usage:
#   ./install.sh              build and install
#   ./install.sh --uninstall  remove it again (keeps your sign-in)
#   ./install.sh --build-only build in place, install nothing

set -e

APP="R Bluesky"
APPS_DIR="$HOME/config/non-packaged/apps"
MENU_DIR="$HOME/config/non-packaged/data/deskbar/menu/Applications"
DESKTOP_DIR="$HOME/Desktop"
FONT_DIR="$HOME/config/non-packaged/data/fonts/ttfonts"

cd "$(dirname "$0")"

if [ "$(uname -s)" != "Haiku" ]; then
	echo "This builds a Haiku application; run it on Haiku." >&2
	exit 1
fi

if [ "$1" = "--uninstall" ]; then
	quit application/x-vnd.rainygirl-RBluesky >/dev/null 2>&1 || true
	rm -f "$APPS_DIR/$APP" "$MENU_DIR/$APP" "$DESKTOP_DIR/$APP"
	echo "Removed $APP. Inter fonts in $FONT_DIR were left in place."
	exit 0
fi

echo "Compiling..."
make -j2

if [ "$1" = "--build-only" ]; then
	echo "Built build/RBluesky (not installed)."
	exit 0
fi

echo "Installing fonts..."
mkdir -p "$FONT_DIR"
# One file at a time with a pause: app_server's font folder watcher missed
# files when all four arrived at once, registering only one Inter style.
for font in fonts/Inter-*.ttf; do
	name=$(basename "$font")
	if ! cmp -s "$font" "$FONT_DIR/$name"; then
		cp "$font" "$FONT_DIR/$name"
		sleep 2
	fi
done

echo "Installing..."
mkdir -p "$APPS_DIR" "$MENU_DIR" "$DESKTOP_DIR"
quit application/x-vnd.rainygirl-RBluesky >/dev/null 2>&1 || true
cp -f build/RBluesky "$APPS_DIR/$APP"

# Tracker draws a blank document icon unless two attributes are right, and cp
# sets neither: recent Haiku no longer sniffs ELF files, so the copy inherits
# BEOS:TYPE "application/octet-stream" and carries no BEOS:ICON at all. resattr
# copies the icon out of the binary's own resources, and BEOS:TYPE has to say
# this is an executable.
resattr -O -o "$APPS_DIR/$APP" "$APPS_DIR/$APP" 2>/dev/null \
	|| echo "install.sh: resattr failed; the icon may show as a blank document" >&2
addattr -t mime BEOS:TYPE application/x-vnd.be-elfexecutable "$APPS_DIR/$APP" 2>/dev/null || true
mimeset -f "$APPS_DIR/$APP"
ln -sf "$APPS_DIR/$APP" "$MENU_DIR/$APP"
# Remove and recreate rather than ln -sf: Tracker keeps showing the icon it
# cached for a link that is replaced in place.
rm -f "$DESKTOP_DIR/$APP"
sleep 1
ln -s "$APPS_DIR/$APP" "$DESKTOP_DIR/$APP"

echo "Installed to $APPS_DIR/$APP"
echo "Find it in Deskbar -> Applications -> $APP"
