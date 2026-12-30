#!/bin/bash
# tools/add-kernel.sh RELEASE...: allow the kernels of Orchard releases.
# One module serves all listed kernels, so its code has to be the same for each of them.
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd) L=$R/installer/kernels.txt
code() { python3 -I - "$1" <<'PY'
import hashlib, struct, sys
b = open(sys.argv[1], "rb").read()
shoff, = struct.unpack_from("<Q", b, 40)
size, count, names = struct.unpack_from("<3H", b, 58)
sec = [struct.unpack_from("<2I4Q2I2Q", b, shoff + i * size) for i in range(count)]
tab = sec[names]
h = hashlib.sha256()
for s in sec:
    name = b[tab[4] + s[0]:b.index(b"\0", tab[4] + s[0])].decode()
    if s[1] == 8 or not s[2] & 2 or name.startswith((".note", ".gnu.linkonce")):
        continue  # not loaded, or differs with paths only
    h.update(name.encode() + b[s[4]:s[4] + s[5]])
print(h.hexdigest())
PY
}
want='' first=''
for tag in "$@"; do
	"$R/binder/build.sh" "$tag"
	now=$(code "$R/build/binder/$tag/binder_linux.ko") id=$(cat "$R/build/binder/$tag/build-id")
	if [ -f "$R/build/binder_linux.ko" ]; then want=$(code "$R/build/binder_linux.ko"); fi
	if [ -z "$want" ]; then cp "$R/build/binder/$tag/binder_linux.ko" "$R/build/"; first=$tag
	elif [ "$want" != "$now" ]; then
		echo "$tag: the module's code differs from build/binder_linux.ko. One release cannot serve both:"
		echo "remove build/binder_linux.ko and the old kernels from installer/kernels.txt, then add the kernels again."
		exit 1
	fi
	grep -q "^$id" "$L" && echo "$tag: already listed" || { echo "$id $tag" >> "$L"; echo "$tag: added"; }
done
[ -z "$first" ] || echo "build/binder_linux.ko comes from $first"
