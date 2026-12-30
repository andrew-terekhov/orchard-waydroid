# Source on the phone: session environment, adb that never hangs, reconnect helper.
export XDG_RUNTIME_DIR=${XDG_RUNTIME_DIR:-/run/user/$(id -u)} WAYLAND_DISPLAY=wayland-0 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$(id -u)/bus
a() { timeout "${T:-10}" adb -s 192.168.240.112:5555 shell -n "$@"; }
wp() { timeout 6 waydroid prop "$@" 2>/dev/null; }
con() {
	[ "$(a echo ok 2>/dev/null)" = ok ] && return
	timeout 5 adb connect 192.168.240.112 >/dev/null; sleep 1
	[ "$(a echo ok 2>/dev/null)" = ok ] || { echo "adb: no connection (key accepted? container frozen?)"; return 1; }
}
