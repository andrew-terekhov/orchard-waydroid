#!/bin/bash
# framework/build.sh SYSTEM_IMG: patches for services.jar and its profile, against the stock files of the image.
# Result: build/services.jar.patch, build/services.jar.prof.patch (zstd --patch-from). Needs Docker and debugfs.
set -euo pipefail
F=$(cd "$(dirname "$0")" && pwd) R=$(cd "$(dirname "$0")/.." && pwd) W=$R/build/framework IMG=$(readlink -f "${1:?system.img}")
rm -rf "$W"; mkdir -p "$W/new"
for f in services.jar services.jar.prof; do debugfs -R "dump /system/framework/$f $W/$f" "$IMG" 2>/dev/null; done
echo "$(sed -n 's/^STOCK_SERVICES=//p' "$R/installer/androidctl")  $W/services.jar" | sha256sum -c --quiet
docker build -q -t orchard-waydroid-smali "$F" >/dev/null
java() { docker run --rm --network none -u "$(id -u):$(id -g)" -v "$W:/w" -w /w orchard-waydroid-smali java -Xmx3g -jar "$@"; }
java /opt/baksmali-3.0.10-fat-release.jar d services.jar/classes3.dex -o smali
python3 -I "$F/patch.py" "$W/smali/com/android/server/wm/WindowStateAnimator.smali"
java /opt/smali-3.0.10-fat-release.jar a --api 29 smali -o new.dex
python3 -I "$F/repack.py" "$W/services.jar" "$W/new/services.jar" classes3.dex "$W/new.dex"
crc() { python3 -I -c 'import sys, zipfile; print("%08x" % zipfile.ZipFile(sys.argv[1]).getinfo("classes3.dex").CRC)' "$1"; }
python3 -I "$F/prof.py" "$W/services.jar.prof" "$W/new/services.jar.prof" "$(crc "$W/services.jar")" "$(crc "$W/new/services.jar")"
for f in services.jar services.jar.prof; do
	zstd -19 --long=27 -q -f --patch-from="$W/$f" "$W/new/$f" -o "$R/build/$f.patch"
done
(cd "$W/new" && sha256sum services.jar services.jar.prof)
