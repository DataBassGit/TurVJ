#!/bin/sh
# Gives the TurVJ web interface the address http://turvj.local/ (no port):
# an mDNS name published through avahi, and an nginx redirect from port 80 to
# 8090. Run ON THE DEVICE from the source tree, needs sudo, avahi-utils, nginx:
#   sh tools/device/install-name.sh
# Adds its own files only; other names and sites on the device stay as they are.
# Undo: sudo systemctl disable --now turvj-mdns; sudo rm /usr/local/bin/turvj-mdns
#   /etc/systemd/system/turvj-mdns.service /etc/nginx/sites-enabled/turvj
#   /etc/nginx/sites-available/turvj; sudo systemctl reload nginx
set -e
cd "$(dirname "$0")"
command -v avahi-publish >/dev/null || { echo "avahi-publish not found (apt install avahi-utils)" >&2; exit 1; }
sudo install -m755 turvj-mdns /usr/local/bin/turvj-mdns
sudo install -m644 turvj-mdns.service /etc/systemd/system/turvj-mdns.service
sudo systemctl daemon-reload
sudo systemctl enable --now turvj-mdns.service
if [ -d /etc/nginx/sites-available ]; then
    sudo install -m644 nginx-turvj /etc/nginx/sites-available/turvj
    sudo ln -sf /etc/nginx/sites-available/turvj /etc/nginx/sites-enabled/turvj
    if sudo nginx -t; then
        sudo systemctl reload nginx
    else # never leave nginx with a configuration it rejects
        sudo rm -f /etc/nginx/sites-enabled/turvj
        echo "nginx rejected the configuration; redirect not installed" >&2
        exit 1
    fi
else
    echo "nginx not installed: use http://turvj.local:8090/"
fi
echo "http://turvj.local/ -> port 8090"
