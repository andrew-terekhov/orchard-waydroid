#!/bin/bash
# The hwcomposer shim and its tests. Needs ANDROID_NDK_HOME (r29). Result: build/libhwcshim.so, build/hwcshim-test/.
set -euo pipefail
H=$(cd "$(dirname "$0")" && pwd) O=$H/../build
B=${ANDROID_NDK_HOME:?path of the Android NDK r29}/toolchains/llvm/prebuilt/linux-x86_64/bin
mkdir -p "$O/hwcshim-test"
cc() { "$B/aarch64-linux-android35-clang++" -static-libstdc++ -Wl,-z,max-page-size=16384 "$@"; }
cc -std=c++20 -O2 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-return-type-c-linkage -fPIC -shared -fvisibility=hidden \
	"$H/shim.cpp" -o "$O/libhwcshim.so" -llog -Wl,--exclude-libs,ALL
"$B/llvm-strip" -s "$O/libhwcshim.so"
for t in shimtest resizetest; do cc -std=c++17 -O1 -w "$H/test/$t.cpp" -o "$O/hwcshim-test/$t" -ldl; done
cc -std=c++20 -O1 -w "$H/test/keytest.cpp" -o "$O/hwcshim-test/keytest" -llog
cp "$O/libhwcshim.so" "$O/hwcshim-test/"
