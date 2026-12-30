#!/bin/bash
# tools/make-release.sh VERSION: dist/orchard-waydroid-VERSION.tar.gz from build/ and installer/, with checksums.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd) V=${1:?version, for example 0.1.0-alpha} N=orchard-waydroid-$1
cd "$R"
D=dist/$N; rm -rf "$D"; mkdir -p "$D"
for f in binder_linux.ko mesa-overlay.tar.zst libhwcshim.so services.jar.patch services.jar.prof.patch Launcher3QuickStep.apk.patch; do
	[ -s "build/$f" ] || { echo "build/$f is missing: see docs/building.md"; exit 1; }
	install -m644 "build/$f" "$D/$f"
done
install -m755 installer/androidctl installer/files/{androidnet,android-fullscreen} "$D/"
install -m644 installer/kernels.txt installer/files/{mdns-proxy.py,labwc-rule.py,android-fullscreen.desktop,properties.txt,hidden-packages.txt} "$D/"
cat LICENSE LICENSES/README.md > "$D/LICENSE.txt"
echo "$V" > "$D/VERSION"
(cd "$D" && sha256sum -- * > SHA256SUMS)
tar -C dist --sort=name --owner=0 --group=0 --mtime="@${SOURCE_DATE_EPOCH:-0}" -czf "dist/$N.tar.gz" "$N"
# Source of the GPL kernel module, next to the binary.
tar --sort=name --owner=0 --group=0 --mtime="@${SOURCE_DATE_EPOCH:-0}" --transform "s,^,orchard-waydroid-binder-$V/," \
	-czf "dist/orchard-waydroid-binder-$V-source.tar.gz" binder tools/{add-kernel.sh,kernel-id.py} installer/kernels.txt LICENSES/GPL-2.0-only.txt
(cd dist && sha256sum "$N.tar.gz" "orchard-waydroid-binder-$V-source.tar.gz" | tee SHA256SUMS)
