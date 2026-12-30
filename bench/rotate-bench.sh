#!/bin/bash
# On the phone, after `bench.sh up` with the new shim installed: turns the bench screen and checks that Android follows.
# Never touches wayland-0. Screenshots: /tmp/rot-*.png
. "$(dirname "$(readlink -f "$0")")/env.sh"
export WAYLAND_DISPLAY=$(cat /tmp/bench/display 2>/dev/null)
[ -n "$WAYLAND_DISPLAY" ] && [ "$WAYLAND_DISPLAY" != wayland-0 ] && [ "$(systemctl --user is-active labwc-bench)" = active ] || { echo "bench is not up"; exit 9; }
con || exit 1
hwc=$(pgrep -f 'composer@2.1-service' | head -1); sf=$(a pidof surfaceflinger); ss=$(a pidof system_server)
state() {
	local size; size=$(a wm size | sed -n 's/^Physical size: //p')
	timeout 5 grim "/tmp/rot-$1.png"
	echo "$1: Android $size (want $2), touch range $(wp get waydroid.display_width)x$(wp get waydroid.display_height), bench $(systemctl --user is-active labwc-bench)"
	[ "$size" = "$2" ] || bad=1
}
turn() { wlr-randr --output HEADLESS-1 --transform "$1"; sleep "${2:-5}"; }
bad=0
timeout 8 waydroid app launch "${1:-com.android.calculator2}"; sleep 5
state start 828x1792
turn 90; state landscape 1792x828
turn normal; state portrait 828x1792
turn 270; state landscape270 1792x828
turn normal
for i in 1 2 3 4 5 6; do turn 90 1; turn normal 1; done; sleep 5
state after-fast-turns 828x1792
[ "$hwc" = "$(pgrep -f 'composer@2.1-service' | head -1)" ] && [ "$sf" = "$(a pidof surfaceflinger)" ] && [ "$ss" = "$(a pidof system_server)" ] || { echo "hwcomposer, SurfaceFlinger or system_server restarted"; bad=1; }
T=6 a 'logcat -d -s hwcshim:* | tail -5; logcat -d -b crash | grep -E "Cmdline|Process:" | tail -3'
[ $bad = 0 ] && echo "ALL PASS" || { echo FAILED; exit 1; }
