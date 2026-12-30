#!/bin/bash
# tools/test-install.sh RELEASE_DIR IMAGES_DIR: runs install (twice), status, autostart and uninstall in an Arch
# container with the real images; systemctl, waydroid, pacman and insmod are stand-ins. Checks the files, not Android.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
python3 -I - "$T/notes" "$(awk '!/^#/ { print $1; exit }' "$1/kernels.txt")" <<'PY'
import struct, sys
open(sys.argv[1], "wb").write(struct.pack("<3I", 4, 20, 3) + b"GNU\0" + bytes.fromhex(sys.argv[2]))
PY
docker build -q -t orchard-waydroid-test - >/dev/null 2>&1 <<'DOCKER'
FROM archlinux:base
RUN pacman -Sy --noconfirm --needed python e2fsprogs zstd diffutils
DOCKER
docker run --rm --network none --cap-add MKNOD --tmpfs /var/lib:exec,mode=755 -v "$(readlink -f "$1"):/rel:ro" -v "$(readlink -f "$2"):/images:ro" \
	-v "$T/notes:/sys/kernel/notes:ro" -v "$R/tools/test-install.inner.sh:/t.sh:ro" orchard-waydroid-test bash /t.sh
