#!/bin/sh
# Measures every shader on the device and takes a picture of each.
# Run ON THE DEVICE from the source tree (needs a Wayland session):
#   tools/shader-bench.sh <clip-file-name> [output-dir]
# The clip is the input for the effects. It is looked up in /mnt/games/TurVJ/clips
# if that directory exists, else in ~/TurVJ/clips (this script passes no --clips).
# Prints one line per shader: frame time in ms with vsync off (the whole frame:
# composition + panel UI), so compare against the "baseline" lines.
# Pictures: <output-dir>/<type>-<name>-show.ppm
set -u
clip="${1:?usage: $0 <clip-file-name> [output-dir]}"
out="${2:-$HOME/turvj-bench/shaders}"
bin=./build/turvj
mkdir -p "$out"
export SDL_VIDEODRIVER=wayland

run() { # name comp-file
    fps=$(timeout -k 5 60 "$bin" --comp "$2" --trigger 1,1 --frames 240 --novsync --profile \
        --dump "$out/$1" 2>&1 | grep ' fps ' | tail -1 | sed 's/.*turvj: \([0-9.]*\) fps.*/\1/')
    if [ -n "$fps" ]; then
        awk -v n="$1" -v f="$fps" 'BEGIN { printf "%-28s %6.2f ms  (%5.1f fps)\n", n, 1000 / f, f }'
    else
        echo "$1 FAILED"
    fi
    rm -f "$out/$1-ui.ppm"
}

tmp="$out/comp.txt"
printf 'turvj 1\nslot 0 0 clip -1 %s\n' "$clip" >"$tmp"
run baseline-clip "$tmp"
printf 'turvj 1\nslot 0 0 source -1 solid.frag\n' >"$tmp"
run baseline-solid "$tmp"

for f in shaders/sources/*.frag; do
    n=$(basename "$f")
    printf 'turvj 1\nslot 0 0 source -1 %s\n' "$n" >"$tmp"
    run "source-${n%.frag}" "$tmp"
done
for f in shaders/effects/*.frag; do
    n=$(basename "$f")
    printf 'turvj 1\nslot 0 0 clip -1 %s\nfx 0 0 1 -1 %s\n' "$clip" "$n" >"$tmp"
    run "effect-${n%.frag}" "$tmp"
done
rm -f "$tmp"
