#!/bin/bash
# Android in an invisible second labwc, so that a compositor crash does not touch the user's desktop.
#   bench.sh up | down | stop-android ; `. bench.sh env` sets WAYLAND_DISPLAY to it
. "$(dirname "$(readlink -f "$0")")/env.sh"
D=/tmp/bench; F=$D/display
case ${1:-} in
up|labwc)
	mkdir -p $D/cfg; echo '<labwc_config><windowRules><windowRule identifier="*"><action name="Maximize"/></windowRule></windowRules></labwc_config>' > $D/cfg/rc.xml; : > $D/cfg/autostart
	[ "$(systemctl --user is-active labwc-bench)" != active ] || { echo "already up: $(cat $F)"; exit 1; }
	# A crashed bench leaves its socket behind.
	old=$(cat $F 2>/dev/null); [ -z "$old" ] || [ "$old" = wayland-0 ] || rm -f "$XDG_RUNTIME_DIR/$old" "$XDG_RUNTIME_DIR/$old.lock"
	before=$(ls $XDG_RUNTIME_DIR | grep -E '^wayland-[0-9]+$')
	systemctl --user reset-failed labwc-bench 2>/dev/null
	systemd-run -q --user --collect --unit=labwc-bench -p StandardOutput=append:$D/labwc.log -p StandardError=append:$D/labwc.log \
		-E WLR_BACKENDS=headless -E WLR_HEADLESS_OUTPUTS=1 -E LABWC_UPDATE_ACTIVATION_ENV=0 -E WAYLAND_DISPLAY= -E DISPLAY= -E XDG_RUNTIME_DIR labwc -d -C $D/cfg
	for i in 1 2 3 4 5 6 7 8; do sleep 0.5; n=$(ls $XDG_RUNTIME_DIR | grep -E '^wayland-[0-9]+$' | grep -vxF "$before"); [ -n "$n" ] && break; done
	[ -n "$n" ] && [ "$n" != wayland-0 ] || { echo "no bench socket"; tail -5 $D/labwc.log; exit 1; }
	echo "$n" > $F; export WAYLAND_DISPLAY=$n
	wlr-randr --output HEADLESS-1 --custom-mode 828x1792@60 --scale 2 && echo "bench on $n"
	[ "$1" = labwc ] && exit
	systemctl --user reset-failed android-session 2>/dev/null
	systemd-run -q --user --collect --unit=android-session -E WAYLAND_DISPLAY -E XDG_RUNTIME_DIR waydroid session start
	for i in $(seq 25); do sleep 1.5; [ "$(wp get sys.boot_completed)" = 1 ] && break; done; echo "boot=$(wp get sys.boot_completed)" ;;
down) timeout 30 waydroid session stop; systemctl --user stop labwc-bench ;;
env) [ -s $F ] && export WAYLAND_DISPLAY=$(cat $F) ;;
esac
