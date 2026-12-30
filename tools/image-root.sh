#!/bin/bash
# tools/image-root.sh SYSTEM_IMG VENDOR_IMG DIR: the parts of the Android images the shim tests need. No root.
set -euo pipefail
S=$(readlink -f "$1") V=$(readlink -f "$2") D=$3
mkdir -p "$D"/{system,vendor,apex/com.android.runtime}
debugfs -R "rdump /system/lib64 $D/system" "$S" 2>/dev/null
debugfs -R "rdump /lib64 $D/vendor" "$V" 2>/dev/null
debugfs -R "dump /system/apex/com.android.runtime.apex $D/runtime.apex" "$S" 2>/dev/null
unzip -qoj "$D/runtime.apex" apex_payload.img -d "$D"
debugfs -R "rdump / $D/apex/com.android.runtime" "$D/apex_payload.img" 2>/dev/null
rm -f "$D/runtime.apex" "$D/apex_payload.img"
ls "$D/apex/com.android.runtime/bin/linker64" "$D/vendor/lib64/hw/hwcomposer.waydroid.so"
