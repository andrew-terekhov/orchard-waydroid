#!/bin/bash
# binder/build.sh RELEASE: binder_linux.ko for the kernel of an Orchard release (v0.4.6, dev-20261229.1645).
# Uses the source and configuration published with that release. Result: build/binder/RELEASE/.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd) TAG=${1:?Orchard release tag}
URL=https://github.com/OrchardLinux/orchard/releases/download/$TAG
O=$R/build/binder/$TAG
mkdir -p "$O"/{src,out,m}
get() { [ -s "$O/$1" ] || { curl -fsSL --retry 3 "$URL/$1" -o "$O/$1.part" && mv "$O/$1.part" "$O/$1"; }; }
get config-apple-16k & get platform-apple-16k.tar.gz & get kernel-source-apple-16k.tar.gz & wait
[ -f "$O/src/Makefile" ] || tar -xzf "$O/kernel-source-apple-16k.tar.gz" -C "$O/src"
tar -xzOf "$O/platform-apple-16k.tar.gz" --wildcards '*/vmlinuz' > "$O/vmlinuz"
version=$(tar -tzf "$O/platform-apple-16k.tar.gz" | sed -n 's,.*lib/modules/\([^/]*\)/vmlinuz$,\1,p')
cp "$O/config-apple-16k" "$O/out/.config"
cp "$R"/binder/src/* "$O/m/"
[ -n "${NO_DOCKER_BUILD:-}" ] || docker build -q -t orchard-waydroid-kernel "$R/binder" >/dev/null
docker run --rm --network none -u "$(id -u):$(id -g)" -v "$O/src:/src:ro" -v "$O/out:/out" -v "$O/m:/m" orchard-waydroid-kernel bash -ec '
	cd /src; base=$(make -s kernelversion)
	K="make -s O=/out ARCH=arm64 LLVM=1 LOCALVERSION=${1#"$base"} KBUILD_MODPOST_WARN=1"
	$K olddefconfig; $K modules_prepare; $K M=/m -j"$(nproc)" modules' _ "$version" > "$O/build.log" 2>&1 ||
	{ tail -20 "$O/build.log"; exit 1; }
magic=$(tr '\0' '\n' < "$O/m/binder_linux.ko" | sed -n 's/^vermagic=\([^ ]*\) .*/\1/p')
[ "$magic" = "$version" ] || { echo "vermagic $magic, kernel is $version"; exit 1; }
cp "$O/m/binder_linux.ko" "$O/binder_linux.ko"
python3 -I "$R/tools/kernel-id.py" "$O/vmlinuz" > "$O/build-id"
echo "$TAG: kernel $version, build $(cat "$O/build-id"), module $(sha256sum "$O/binder_linux.ko" | cut -c1-16)"
