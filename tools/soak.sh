#!/bin/sh
# soak.sh - endurance test on the device: runs the installed TurVJ for a given
# time (default 30 minutes) while switching clips and generators through the
# web API, and logs memory, temperatures, battery, GPU clock and fps.
#
# usage (on the handheld, over SSH):  sh tools/soak.sh [seconds] [out dir]
# result: <out dir>/soak.csv (one line every 30 s), soak.log (TurVJ's own output)
#
# It works on a COPY of the session, so the saved show is not touched. It takes
# over both screens for the whole time and refuses to start if TurVJ, RetroArch
# or TurPlayback is already running.
SECS="${1:-1800}"
OUT="${2:-$HOME/turvj-bench/soak}"
export XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0 SDL_VIDEODRIVER=wayland
if pgrep -x turvj >/dev/null || pgrep -x retroarch >/dev/null || pgrep -x TurPlayback >/dev/null; then
    echo "turvj, retroarch or TurPlayback is running - not testing"
    exit 1
fi
mkdir -p "$OUT"
cp "$HOME/TurVJ/session.turvj" "$OUT/soak.turvj" || exit 1
cd "$OUT" || exit 1
setsid timeout -k 2 $((SECS + 40)) /opt/turvj/turvj --comp "$OUT/soak.turvj" --profile </dev/null >soak.log 2>&1 &
sleep 5
PID=$(pgrep -x turvj)
PIN=$(grep -o "PIN [0-9]*" soak.log | awk '{print $2}')
[ -n "$PID" ] && [ -n "$PIN" ] || { echo "turvj did not start"; tail -5 soak.log; exit 1; }
U=http://127.0.0.1:8090
cmd() { curl -s -m 3 -o /dev/null -H "X-Pin: $PIN" --data-binary "$1" $U/api/cmd; }
faults() { sudo -n dmesg 2>/dev/null | grep -cE "panfrost.*(fault|timeout)"; }
F0=$(faults)
B=/sys/class/power_supply/battery
echo "t,rss_kb,mem_avail_kb,swap_used_kb,gpu_c,cpu_c,ddr_c,bat_pct,bat_mv,bat_ma,bat_status,gpu_mhz,cpu_mhz,fps,gpu_faults,fds,threads" >soak.csv
sample() {
    rss=$(awk '/VmRSS/{print $2}' /proc/$PID/status 2>/dev/null)
    thr=$(awk '/Threads/{print $2}' /proc/$PID/status 2>/dev/null)
    fds=$(ls /proc/$PID/fd 2>/dev/null | wc -l)
    avail=$(awk '/MemAvailable/{print $2}' /proc/meminfo)
    swap=$(awk '/SwapTotal/{t=$2} /SwapFree/{f=$2} END{print t-f}' /proc/meminfo)
    fps=$(curl -s -m 3 -H "X-Pin: $PIN" $U/api/state | grep -o '"fps":[0-9.]*' | cut -d: -f2)
    echo "$1,${rss:-dead},$avail,$swap,$(($(cat /sys/class/thermal/thermal_zone0/temp) / 1000)),$(($(cat /sys/class/thermal/thermal_zone2/temp) / 1000)),$(($(cat /sys/class/thermal/thermal_zone3/temp) / 1000)),$(cat $B/capacity),$(($(cat $B/voltage_now) / 1000)),$(($(cat $B/current_now) / 1000)),$(cat $B/status | tr ' ' '_'),$(($(cat /sys/class/devfreq/1800000.gpu/cur_freq) / 1000000)),$(($(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq) / 1000)),${fps:-none},$(($(faults) - F0)),$fds,$thr" >>soak.csv
}
cmd "fx 0 0 rgbshift.frag"
T0=$(date +%s)
k=0
while :; do
    now=$(($(date +%s) - T0))
    [ "$now" -ge "$SECS" ] && break
    kill -0 "$PID" 2>/dev/null || { echo "turvj died at $now s" | tee -a soak.csv; break; }
    # every 10 s: next clip on layer 0 (HAP, H.264, MJPEG, a generator), next
    # generator on layer 1; layer 2 comes and goes; master effect toggles
    cmd "ctl trigger 0 $((k % 5)) 1
ctl trigger 1 $((k % 8)) 1"
    case $((k % 3)) in
    0) cmd "ctl trigger 2 $(((k / 3) % 8)) 1" ;;
    2) cmd "ctl clear 2 0 1" ;;
    esac
    [ $((k % 6)) -eq 3 ] && cmd "ctl fx 0 0 1"
    [ $((k % 3)) -eq 0 ] && sample "$now"
    k=$((k + 1))
    sleep 10
done
sample "$(($(date +%s) - T0))"
pkill -x turvj
sleep 2
pgrep -x turvj >/dev/null && pkill -KILL -x turvj
echo "soak done: $(($(wc -l <soak.csv) - 1)) samples in $OUT/soak.csv"
