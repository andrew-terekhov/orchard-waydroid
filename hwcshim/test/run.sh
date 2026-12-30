#!/bin/bash
# hwcshim/test/run.sh IMAGE_ROOT resizetest|shimtest [TESTS_DIR]
# Runs a test with the image's real libraries, unprivileged. IMAGE_ROOT holds system/, vendor/ and the unpacked
# com.android.runtime apex as apex/com.android.runtime (tools/image-root.sh makes it).
# On a PC through qemu-user (binfmt); there the last two checks of shimtest fail, they need Binder and a compositor.
set -euo pipefail
R=$(readlink -f "$1") T=$2 D=$(readlink -f "${3:-$(dirname "$0")/../../build/hwcshim-test}")
extra=()
[ -e /dev/binderfs/anbox-hwbinder ] && extra+=(--dev-bind /dev/binderfs/anbox-hwbinder /dev/hwbinder)
W=${XDG_RUNTIME_DIR:-/nonexistent}/${WAYLAND_DISPLAY:-wayland-0}
[ "$T" = shimtest ] && [ -S "$W" ] && [ "$(uname -m)" = aarch64 ] && extra+=(--ro-bind "$W" /run/w/wayland-0 --setenv XDG_RUNTIME_DIR /run/w --setenv WAYLAND_DISPLAY wayland-0)
exec timeout 110 bwrap --unshare-user --unshare-pid --unshare-net --ro-bind "$R/system" /system --ro-bind "$R/vendor" /vendor \
	--ro-bind "$R/apex" /apex --proc /proc --dev /dev --tmpfs /data --dir /data/misc --ro-bind "$D" /t "${extra[@]}" --setenv HWCSHIM_DEBUG 1 \
	--setenv LD_PRELOAD /t/libhwcshim.so --setenv ANDROID_ROOT /system \
	--setenv LD_LIBRARY_PATH /vendor/lib64:/vendor/lib64/hw:/apex/com.android.runtime/lib64/bionic:/system/lib64 \
	/apex/com.android.runtime/bin/linker64 "/t/$T"
