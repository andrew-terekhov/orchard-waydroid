#!/bin/bash
# binder/test/run.sh RELEASE: boots that release's kernel source in QEMU (PC only) and exercises the module:
# transactions, fd passing, reclaim, process death. Run binder/build.sh RELEASE first.
set -euo pipefail
R=$(cd "$(dirname "$0")/../.." && pwd) O=$R/build/binder/${1:?release tag} T=$R/build/binder/$1/test
mkdir -p "$T/root" "$T/out"
cp "$O/out/.config" "$T/out/.config"
docker run --rm --network none -u "$(id -u):$(id -g)" -v "$O/src:/src:ro" -v "$T/out:/out" orchard-waydroid-kernel bash -ec '
	cd /src; scripts/config --file /out/.config -e SERIAL_AMBA_PL011 -e SERIAL_AMBA_PL011_CONSOLE -e DEBUG_INFO_NONE -d DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT
	K="make -s O=/out ARCH=arm64 LLVM=1 LOCALVERSION=$1"; $K olddefconfig; $K -j"$(nproc)" Image' _ \
	"$(tr '\0' '\n' < "$O/binder_linux.ko" | sed -n 's/^vermagic=[0-9.]*\([^ ]*\) .*/\1/p')"
"${CC:-aarch64-linux-gnu-gcc}" -static -O1 -w "$R/binder/test/init.c" -o "$T/root/init"
cp "$O/binder_linux.ko" "$T/root/"
(cd "$T/root" && printf 'init\nbinder_linux.ko\n' | cpio -o -H newc --quiet > ../initrd)
timeout 100 qemu-system-aarch64 -M virt,gic-version=3 -cpu max -smp 4 -m 1500 -nographic -no-reboot \
	-kernel "$T/out/arch/arm64/boot/Image" -initrd "$T/initrd" -append "console=ttyAMA0 loglevel=5 panic=-1" > "$T/qemu.log" 2>&1 || true
tail -30 "$T/qemu.log" | cut -c1-200
