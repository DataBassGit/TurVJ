#!/bin/sh
# Copies the working tree to the handheld and builds it there.
#   tools/deploy.sh <ip-or-host> [make target ...]
# Needs the SSH key ~/.ssh/anbernic_handtop (user rg). The device builds natively:
# there is no cross-compiler in this project (see docs/DESIGN.md, "Build").
set -e
host="$1"; shift || { echo "usage: $0 <ip-or-host> [make target ...]" >&2; exit 2; }
cd "$(dirname "$0")/.."
# The synced source directories are emptied first, so a file deleted or renamed
# here does not stay on the device and get built. build/ is kept for make.
tar -cf - --exclude=build --exclude=.git . |
  ssh -o BatchMode=yes -i ~/.ssh/anbernic_handtop "rg@$host" \
    'mkdir -p ~/src/TurVJ && cd ~/src/TurVJ &&
     rm -rf ./src ./tests ./shaders ./web ./tools && tar -xf - && make -j3 '"$*"
