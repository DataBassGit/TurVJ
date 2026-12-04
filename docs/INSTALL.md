# Installing TurVJ

There are two ways: flash the ready-made SD card image, or install TurVJ on a
Handtop card you already use.

## What you need

- Anbernic **RG35XX Plus** (the H has the same chip and should work, but is untested)
- a microSD card, 8 GB or larger, for the left slot (TF1)
- a mini-HDMI cable and a screen or projector
- optional: a **powered** USB hub (one with its own power supply) for a webcam
  or a MIDI controller such as the Akai APC mini; the handheld's port does not
  supply enough power for them on its own
- optional: a second microSD card in the right slot (TF2) for more clips

## A: the SD card image

1. Download `turvj-<version>-rg35xx-plus.img.xz` and its `.sha256` from the
   [Releases](../../../releases) page.
2. Flash the `.img.xz` with [balenaEtcher](https://etcher.balena.io/) or Rufus
   (no need to unpack it). If Windows offers to format the card afterwards,
   choose **Cancel**.
3. Optional: on the boot drive that appears (`RG35XXHBOOT`), fill in `wifi.txt`
   (network name, password, country) if you want the web remote.
4. Put the card in the **left** slot (TF1), plug in HDMI and switch on. The
   first start takes longer: the system grows to fill the card.
5. Tap the **TurVJ** icon on the desktop.

The image is [Handtop](https://github.com/junsulee119/handtop) with the RG35XX
Plus device trees from ROCKNIX, plus:

- TurVJ in `/opt/turvj`, with the demo show and the demo clips in `~/TurVJ`
- the USB camera driver (three kernel modules next to the kernel's own)
- a device tree change that gives the HDMI port 5 V on battery, so a monitor
  is recognised without the charger

A few things differ from Handtop as its author ships it:

- icons on the desktop (Browser, Files, Terminal, TurVJ)
- the remote-gaming extras (Tailscale, Moonlight) are removed
- the Start button and a tap of F are left to the running app instead of
  switching Handtop's input mode (`rg35xxh-input.conf` on the boot drive)
- Wi-Fi power saving is on while idle; the TurVJ launcher turns it off while
  TurVJ runs
- the build tools TurVJ needs are installed, and its source is in `~/turvj`

The rest is unchanged: user `rg`, password `rg35xxh`, SSH off until you
enable it in Apps (change the password if you do). Handtop's own
documentation applies: <https://github.com/junsulee119/handtop>.

Do not update Handtop from Apps → Update without reading the release notes
first: a release that replaces the boot partition removes the Plus device
trees and the HDMI change.

## B: on a Handtop card you already have

On the handheld (a terminal, or over SSH):

```
sudo apt install git
git clone https://github.com/JanTurek/TurVJ.git turvj
cd turvj
sh install.sh
```

`sh install.sh --camera` also builds the USB camera driver (see
[CAMERA.md](CAMERA.md)), and `--name` publishes the web remote as
`http://turvj.local/`.

Building takes a few minutes on the handheld. The script only adds files; it
replaces nothing of Handtop. It prints how to remove TurVJ again.

### HDMI on battery

On the RG35XX Plus under Handtop the HDMI port gets no 5 V when the handheld
runs on battery, and many monitors then report no signal. The image has this
fixed. On your own card:

The cause: the regulator that feeds 5 V to the HDMI socket (`boost` on the
AXP717 power chip) is only switched on with a charger or a USB device attached.
The fix is one property in the device tree that ties it to the HDMI connector:

```
sudo apt install device-tree-compiler
cd /boot/firmware
sudo mkdir -p orig-before-hdmi5v && sudo cp dtb*.img orig-before-hdmi5v/
fdtget -t x dtb.img /soc/i2c@7081400/pmic@34/regulators/boost phandle
```

The last command prints the number of the regulator (the path can differ:
`dtc -I dtb -O dts dtb.img | grep -n -B2 -A8 boost` shows where it is, and if
the node has no `phandle` line yet it needs one that no other node uses). Then,
with that number in place of `NN`, for all three files:

```
for f in dtb.img dtb-regular.img dtb-rev6.img; do
  sudo fdtput -t x $f /connector hdmi-pwr-supply 0xNN
done
```

All three must get the same change: Handtop copies one of the other two over
`dtb.img` at every start. Restart. To undo, copy the files back from
`orig-before-hdmi5v`.

## Your clips

TurVJ plays **HAP** (`.mov`) best: the GPU decodes it and the CPU does almost
nothing. 960x540 is the size to aim for, 640x360 if you want three layers of
video and effects on top.

```
ffmpeg -i in.mp4 -vf scale=960:540 -an -c:v hap out.mov
```

On Windows, drop files or a folder on `tools/convert/turvj-convert.bat`.

Copy clips to `~/TurVJ/clips` on the system card, or to `TurVJ/clips` on a
second card in the right slot (TF2). Sub-folders become categories in the
content browser. A `name.jpg` (160x90) next to `name.mov` is used as its
thumbnail.

Over the network, with SSH enabled on the handheld:

```
scp *.mov rg@<ip-of-handheld>:TurVJ/clips/
```

## The demo clips

The 36 loops that come with the image are cut from films in the public domain
(NASA, the Prelinger Archives, US government films). Each one is listed with
its source in `CREDITS.md` inside the demo pack.

If you installed from source (B), get `turvj-demo-clips-<version>.zip` from the
[Releases](../../../releases) page and unpack it into `~/TurVJ`: the loops go to
`~/TurVJ/clips` and the show to `~/TurVJ/shows/demo.turvj` (open it with
Menu + A).

## Updating TurVJ

```
cd turvj && git pull && sh install.sh
```

Shows, settings and clips in `~/TurVJ` are not touched.
