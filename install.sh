#!/bin/sh
# install.sh - installs TurVJ on a handheld that already runs Handtop
# (https://github.com/junsulee119/handtop). Run it ON the handheld, from this
# folder, as the normal user (it asks for sudo where it needs it):
#
#   sh install.sh             build and install TurVJ
#   sh install.sh --camera    also build the USB camera driver (about 3 GB of
#                             downloads into ~/kbuild, several minutes)
#   sh install.sh --name      also publish http://turvj.local/ (avahi + nginx)
#
# It adds files only: /opt/turvj, /usr/local/bin/turvj, two small helpers in
# /usr/local/bin if they are not there yet (gamepad-direct, gamepad-volume) and
# a desktop icon. Nothing of Handtop is replaced. To remove TurVJ again:
#   sudo rm -rf /opt/turvj /usr/local/bin/turvj ~/Desktop/TurVJ.desktop
set -e
cd "$(dirname "$0")"
camera=0; name=0
for a in "$@"; do
    case "$a" in
        --camera) camera=1 ;;
        --name) name=1 ;;
        *) echo "usage: sh install.sh [--camera] [--name]" >&2; exit 2 ;;
    esac
done
if [ "$(uname -m)" != "aarch64" ]; then
    echo "This installs on the handheld itself (arm64). On a PC use 'make' to build for development." >&2
    exit 1
fi
if pgrep -x turvj >/dev/null; then
    echo "TurVJ is running: quit it first (Menu + Start)." >&2
    exit 1
fi
echo "== packages"
sudo apt-get update
sudo apt-get install -y --no-install-recommends build-essential pkg-config \
    libsdl2-dev libgles-dev libegl-dev libavformat-dev libavcodec-dev libavdevice-dev \
    libavutil-dev libswscale-dev libfreetype-dev libasound2-dev fonts-dejavu-core \
    python3-evdev iw wlr-randr
echo "== build"
make -j3 all
make test
echo "== install"
make install
if [ "$name" = 1 ]; then
    sudo apt-get install -y --no-install-recommends avahi-utils nginx
    sh tools/device/install-name.sh
fi
if [ "$camera" = 1 ]; then
    bash tools/device/build-uvc-module.sh install
fi
echo
echo "Done. Tap the TurVJ icon on the desktop, or run: turvj"
echo "Clips go to ~/TurVJ/clips (or /mnt/games/TurVJ/clips if a second card is in)."
