#!/bin/bash
# build-uvc-module.sh - builds the USB camera driver (uvcvideo.ko, with its
# helpers uvc.ko and videobuf2-vmalloc.ko) for the Handtop / ROCKNIX kernel of the handheld, ON the
# handheld, without rebuilding or replacing the kernel.
#
#   bash tools/device/build-uvc-module.sh            build into ~/kbuild/out/
#   bash tools/device/build-uvc-module.sh install    also install and load them
#
# Why it is needed: ROCKNIX's kernel has the V4L2 core built in but no USB video
# class driver (CONFIG_MEDIA_USB_SUPPORT is not set), so a webcam shows up on USB
# with "Driver=[none]".
#
# How (the recipe of Handtop's build/06b-cedrus.sh and 06e-uhid.sh, see
# https://github.com/junsulee119/handtop docs/kernel.md): the exact ROCKNIX
# kernel tree = linux 7.2 + ROCKNIX's patches at the release tag, ROCKNIX's own
# .config (from the running kernel), Arm's GCC 15.2 like ROCKNIX. Versions and
# checksums below are Handtop's pins for ROCKNIX 20261001.
#
# One difference: Handtop builds the whole kernel once to get Module.symvers
# (the list of symbol versions modules are checked against). That takes hours
# on the handheld, so here the list is read out of the running kernel image
# instead (step 4), and the tree is proven to match the running kernel by
# compiling the objects whose data structures the driver uses and comparing the
# symbol versions they produce with the kernel's own (step 5). Any mismatch
# stops the build: a module built against different structures must not load.
#
# Needs about 3.5 GB in ~/kbuild and 30-60 minutes. Undo an install:
#   sudo rm /lib/modules/7.2.0/extra/{uvcvideo,uvc,videobuf2-vmalloc}.ko; sudo depmod -a
set -euo pipefail

ROCKNIX_VERSION=20261001
LINUX_VERSION=7.2
KVER=7.2.0
LINUX_URL="https://cdn.kernel.org/pub/linux/kernel/v7.x/linux-$LINUX_VERSION.tar.xz"
LINUX_SHA256=f9fef3d14c0df53819026f4be74459835c2a0b0dcbf5b5bbd9ea19f0829402b3
TC_VERSION=15.2.rel1
TC_URL="https://developer.arm.com/-/media/Files/downloads/gnu/$TC_VERSION/binrel/arm-gnu-toolchain-$TC_VERSION-aarch64-aarch64-none-linux-gnu.tar.xz"
TC_SHA256=97e3f600c00413088bb21109475443f9a1c57b4f75336a6e820acd43b065f875
KERNEL_IMAGE=/boot/firmware/KERNEL

K="$HOME/kbuild"
T="$K/linux-$LINUX_VERSION-rocknix-$ROCKNIX_VERSION"
OUT="$K/out"
die() { echo "ERROR: $*" >&2; exit 1; }
step() { echo; echo "=== $(date +%T) $* ==="; }

[ "$(uname -r)" = "$KVER" ] || die "running kernel is $(uname -r), this recipe is for $KVER"
[ "$(uname -m)" = aarch64 ] || die "run this on the handheld"
grep -q "rocknix" /proc/version || die "not a ROCKNIX-built kernel"
mkdir -p "$K" "$OUT"

step "1. build tools"
need=""
for p in flex bison libssl-dev libelf-dev bc kmod; do dpkg -s "$p" >/dev/null 2>&1 || need="$need $p"; done
if [ -n "$need" ]; then sudo apt-get install -y --no-install-recommends $need; fi

step "2. sources and compiler"
fetch() { # url file sha256
    [ -f "$K/$2" ] || { curl -sSfL -o "$K/$2.part" "$1"; mv "$K/$2.part" "$K/$2"; }
    echo "$3  $K/$2" | sha256sum -c --quiet - || die "checksum mismatch: $2"
}
fetch "$LINUX_URL" "linux-$LINUX_VERSION.tar.xz" "$LINUX_SHA256"
fetch "$TC_URL" "gcc-$TC_VERSION.tar.xz" "$TC_SHA256"
if [ ! -x "$K/gcc15/bin/aarch64-none-linux-gnu-gcc" ]; then
    rm -rf "$K/gcc15"; mkdir -p "$K/gcc15"
    tar xf "$K/gcc-$TC_VERSION.tar.xz" -C "$K/gcc15" --strip-components=1
fi
export ARCH=arm64 CROSS_COMPILE="$K/gcc15/bin/aarch64-none-linux-gnu-"
"${CROSS_COMPILE}gcc" --version | head -n1
if [ ! -d "$K/rocknix-src/.git" ]; then
    git clone -q --filter=blob:none --no-checkout https://github.com/ROCKNIX/distribution.git "$K/rocknix-src"
fi
git -C "$K/rocknix-src" sparse-checkout set --no-cone /projects/ROCKNIX/packages/linux /projects/ROCKNIX/devices/H700/patches
git -C "$K/rocknix-src" checkout -q "$ROCKNIX_VERSION"

step "3. kernel tree = linux $LINUX_VERSION + ROCKNIX patches (same order as ROCKNIX)"
if [ ! -f "$T/.patched" ]; then
    rm -rf "$T" "$K/linux-$LINUX_VERSION"
    tar xf "$K/linux-$LINUX_VERSION.tar.xz" -C "$K"
    mv "$K/linux-$LINUX_VERSION" "$T"
    P="$K/rocknix-src/projects/ROCKNIX"
    n=0
    for d in "$P/packages/linux/patches/$LINUX_VERSION" "$P/packages/linux/patches/mainline" \
        "$P/devices/H700/patches/linux" "$P/packages/linux/patches/default"; do
        [ -d "$d" ] || continue
        while IFS= read -r f; do
            patch -d "$T" -p1 -s --forward <"$f" || die "patch failed: $f"
            n=$((n + 1))
        done < <(find "$d" -maxdepth 1 -name '*.patch' | sort)
    done
    echo "$n patches applied"
    touch "$T/.patched"
fi

# ROCKNIX's .config as the running kernel reports it, plus the camera driver as
# a module. Everything else must stay as it is: the list of changed options is
# printed, and anything unexpected in it stops the build. Expected besides the
# driver itself: the version numbers of this compiler, assembler, linker and
# rustc (Arm's GCC 15.2.1 here, ROCKNIX's own GCC 15.2.0 build there), and the
# initramfs and built-in firmware lists, which only matter when linking a kernel.
zcat /proc/config.gz >"$K/rocknix.config"
cp "$K/rocknix.config" "$T/.config"
"$T/scripts/config" --file "$T/.config" --enable MEDIA_USB_SUPPORT --module USB_VIDEO_CLASS \
    --enable USB_VIDEO_CLASS_INPUT_EVDEV --set-str INITRAMFS_SOURCE "" --set-str EXTRA_FIRMWARE ""
make -C "$T" -s olddefconfig
echo "options that differ from the running kernel:"
diff <(grep -E "^CONFIG_|^# CONFIG_" "$K/rocknix.config" | sort) <(grep -E "^CONFIG_|^# CONFIG_" "$T/.config" | sort) |
    grep '^[<>]' | tee "$K/config.diff" || true
bad=$(grep '^>' "$K/config.diff" | grep -v -E "MEDIA_USB_SUPPORT|USB_VIDEO_CLASS|UVC_COMMON|VIDEOBUF2_VMALLOC|INITRAMFS|EXTRA_FIRMWARE|is not set|_VERSION(_TEXT)?=" || true)
[ -z "$bad" ] || die "the configuration changed in an unexpected way:\n$bad"
grep -q '^CONFIG_USB_VIDEO_CLASS=m' "$T/.config" || die "USB_VIDEO_CLASS did not become a module"

step "3b. prepare the tree"
make -C "$T" -s -j"$(nproc)" modules_prepare

step "4. symbol versions of the running kernel -> Module.symvers"
sudo grep -E " (_text|__start___ksymtab|__stop___ksymtab|__start___kcrctab|__stop___kcrctab)$" /proc/kallsyms >"$K/tables.txt"
python3 - "$KERNEL_IMAGE" "$K/tables.txt" "$K/kernel.symvers" <<'PY'
import struct, sys
img = open(sys.argv[1], 'rb').read()
a = {l.split()[2]: int(l.split()[0], 16) for l in open(sys.argv[2])}
text, ks, ke, cs, ce = a['_text'], a['__start___ksymtab'], a['__stop___ksymtab'], a['__start___kcrctab'], a['__stop___kcrctab']
n = (ke - ks) // 12
assert (ke - ks) % 12 == 0 and (ce - cs) == 4 * n, "symbol table layout is not the expected one"
def cstr(addr):
    o = addr - text
    return img[o:img.index(b'\0', o)].decode()
out = []
for i in range(n):
    e = ks + 12 * i
    _, name_off, ns_off = struct.unpack_from('<iii', img, e - text)
    name = cstr(e + 4 + name_off)
    ns = cstr(e + 8 + ns_off) if ns_off else ''
    crc, = struct.unpack_from('<I', img, cs - text + 4 * i)
    out.append("0x%08x\t%s\tvmlinux\tEXPORT_SYMBOL_GPL\t%s\n" % (crc, name, ns))
assert len(set(l.split('\t')[1] for l in out)) == n and all(l.split('\t')[1].isidentifier() for l in out), "garbled symbol names"
open(sys.argv[3], 'w').writelines(out)
print(n, "exported symbols read from the kernel image")
PY
# Proof that the table was read correctly: every version ROCKNIX's own modules
# were built against must be the one found here.
for m in $(find "/lib/modules/$KVER/kernel" -name '*.ko*'); do /sbin/modprobe --dump-modversions "$m" 2>/dev/null; done |
    sort -u -k2 >"$K/rocknix.versions"
awk 'NR==FNR{k[$2]=$1; next} ($2 in k) && k[$2]!=$1 {print "MISMATCH", $0, k[$2]; bad=1} ($2 in k){n++} END{print n " versions of ROCKNIX modules compared"; exit bad}' \
    "$K/kernel.symvers" "$K/rocknix.versions" || die "the kernel's table does not agree with ROCKNIX's modules"
cp "$K/kernel.symvers" "$T/Module.symvers"

step "5. does this tree produce the running kernel's symbol versions?"
# Compile the built-in objects that define what the driver uses (video devices,
# video buffers, media controller, V4L2 controls and events, USB core, input)
# and compare every symbol version they export with the running kernel's.
OBJS="drivers/media/v4l2-core/v4l2-dev.o drivers/media/v4l2-core/v4l2-ioctl.o drivers/media/v4l2-core/v4l2-fh.o
drivers/media/v4l2-core/v4l2-event.o drivers/media/v4l2-core/v4l2-ctrls-core.o drivers/media/v4l2-core/v4l2-ctrls-api.o
drivers/media/v4l2-core/v4l2-device.o drivers/media/common/videobuf2/videobuf2-core.o
drivers/media/common/videobuf2/videobuf2-v4l2.o drivers/media/common/videobuf2/videobuf2-memops.o
drivers/media/mc/mc-device.o drivers/media/mc/mc-entity.o drivers/usb/core/urb.o drivers/usb/core/message.o
drivers/usb/core/usb.o drivers/usb/core/driver.o drivers/input/input.o"
# shellcheck disable=SC2086
make -C "$T" -s -j"$(nproc)" $OBJS
: >"$K/tree.versions"
for o in $OBJS; do
    # The build appends genksyms' result to the object's command file as
    # "#SYMVER <symbol> 0x<version>" lines (where modpost reads it).
    d=$(dirname "$T/$o"); b=$(basename "$o")
    sed -n 's/^#SYMVER \([A-Za-z0-9_]*\) \(0x[0-9a-f]*\)$/\2 \1/p' "$d/.$b.cmd" >>"$K/tree.versions"
done
[ -s "$K/tree.versions" ] || die "no symbol versions found in the compiled objects (kernel build layout changed?)"
awk -F'\t' 'NR==FNR{k[$2]=$1; next} {split($0, f, " "); if (!(f[2] in k)) next; n++; if (k[f[2]] != f[1]) {print "MISMATCH " f[2] " tree " f[1] " kernel " k[f[2]]; bad=1}} END{print n " symbol versions compared with the running kernel"; if (n < 100) {print "too few"; exit 1}; exit bad}' \
    "$K/kernel.symvers" "$K/tree.versions" || die "this tree does not match the running kernel: not building the module"

step "6. build the modules"
# Three modules: the driver, and the two helpers it needs that the kernel does
# not have built in (format table "uvc", vmalloc video buffers).
make -C "$T" -s -j"$(nproc)" M=drivers/media/common modules
make -C "$T" -s -j"$(nproc)" M=drivers/media/usb/uvc KBUILD_EXTRA_SYMBOLS="$T/drivers/media/common/Module.symvers" modules
VKO="$T/drivers/media/common/videobuf2/videobuf2-vmalloc.ko"
CKO="$T/drivers/media/common/uvc.ko"
UKO="$T/drivers/media/usb/uvc/uvcvideo.ko"
[ -f "$VKO" ] && [ -f "$CKO" ] && [ -f "$UKO" ] || die "modules were not built"
want=$(/sbin/modinfo -F vermagic "$(find "/lib/modules/$KVER/kernel" -name '*.ko*' | head -1)")
for m in "$VKO" "$CKO" "$UKO"; do
    [ "$(/sbin/modinfo -F vermagic "$m")" = "$want" ] || die "vermagic mismatch: $m"
    bad=$(/sbin/modprobe --dump-modversions "$m" | awk -F'\t' 'NR==FNR{k[$2]=$1; next} {split($0, f, " "); if ((f[2] in k) && k[f[2]] != f[1]) print}' "$K/kernel.symvers" -)
    [ -z "$bad" ] || die "symbol version mismatch in $m:\n$bad"
    "${CROSS_COMPILE}strip" --strip-debug -o "$OUT/$(basename "$m")" "$m"
done
ls -la "$OUT"
echo "built: uvcvideo.ko uvc.ko videobuf2-vmalloc.ko in $OUT ($want)"

if [ "${1:-}" = install ]; then
    step "7. install and load"
    sudo install -D -m644 "$OUT/videobuf2-vmalloc.ko" "/lib/modules/$KVER/extra/videobuf2-vmalloc.ko"
    sudo install -D -m644 "$OUT/uvc.ko" "/lib/modules/$KVER/extra/uvc.ko"
    sudo install -D -m644 "$OUT/uvcvideo.ko" "/lib/modules/$KVER/extra/uvcvideo.ko"
    sudo depmod -a "$KVER"
    sudo modprobe uvcvideo
    sleep 2
    ls -la /dev/video* 2>/dev/null || echo "no /dev/video* (is a camera connected?)"
fi
echo "=== $(date +%T) done ==="
