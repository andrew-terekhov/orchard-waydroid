#!/bin/bash
# Mesa's asahi drivers (OpenGL ES and Vulkan) for Android on the A12. Result: build/mesa-overlay.tar.zst.
# Needs Docker and ANDROID_NDK_HOME (r29).
set -euo pipefail
R=$(cd "$(dirname "$0")/.." && pwd) M=$(cd "$(dirname "$0")" && pwd) B=$R/build/mesa
COMMIT=f53b4fc9ccf1c7612dab2c8ba891bd64c1566d15
: "${ANDROID_NDK_HOME:?path of the Android NDK r29}"
mkdir -p "$B/b"
if [ ! -d "$B/src/.git" ]; then
	git init -q "$B/src"
	git -C "$B/src" fetch -q --depth 1 https://github.com/OrchardLinux/mesa "$COMMIT"
	git -C "$B/src" checkout -q FETCH_HEAD
	for p in "$M"/patches/*.patch; do git -C "$B/src" apply "$p"; done
fi
docker build -q -t orchard-waydroid-mesa "$M" >/dev/null
docker run --rm -u "$(id -u):$(id -g)" -v "$B/src:/src" -v "$B/b:/b" -v "$ANDROID_NDK_HOME:/ndk:ro" -v "$M/cross.ini:/cross.ini:ro" orchard-waydroid-mesa bash -ec '
	export HOME=/tmp PATH=/b/tools/bin:$PATH; cd /src
	if [ ! -d /b/tools/bin ]; then
		meson setup /b/host /src --buildtype=release --prefix=/b/tools -Dplatforms= -Dgallium-drivers= -Dvulkan-drivers= -Dopengl=false \
			-Dgles1=disabled -Dgles2=disabled -Degl=disabled -Dgbm=disabled -Dglx=disabled -Dllvm=enabled -Dshared-llvm=enabled -Dmesa-clc=enabled \
			-Dinstall-mesa-clc=true -Dprecomp-compiler=enabled -Dinstall-precomp-compiler=true -Dtools=asahi -Dvideo-codecs= -Dbuild-tests=false
		ninja -C /b/host install
	fi
	[ -f /b/target/build.ninja ] || meson setup /b/target /src --cross-file /cross.ini --buildtype=release -Db_ndebug=true --prefix=/b/install \
		-Dplatforms=android -Dplatform-sdk-version=35 -Dandroid-stub=true -Dandroid-libbacktrace=disabled \
		-Dgallium-drivers=asahi -Dvulkan-drivers=asahi -Dgbm=enabled -Dgbm-backends-path=/vendor/lib64 -Degl=enabled \
		-Dopengl=true -Dgles1=enabled -Dgles2=enabled -Dllvm=disabled -Dmesa-clc=system -Dprecomp-compiler=system \
		-Dcpp_rtti=false -Dlmsensors=disabled -Dgallium-va=disabled -Dvideo-codecs= -Dxmlconfig=disabled -Dshader-cache=enabled \
		-Dzstd=disabled -Dbuild-tests=false -Dallow-fallback-for=libdrm -Dlibdrm:default_library=static --force-fallback-for=libdrm,zlib,expat
	ninja -C /b/target install' > "$B/build.log" 2>&1 || { tail -20 "$B/build.log"; exit 1; }
I=$B/b/install/lib O=$B/overlay L=$B/overlay/vendor/lib64
rm -rf "$O"; mkdir -p "$L/egl" "$L/hw"
strip() { "$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" -o "$L/$2" "$I/$1"; chmod 644 "$L/$2"; }
strip libEGL.so egl/libEGL_mesa.so; strip libGLESv1_CM.so egl/libGLESv1_CM_mesa.so; strip libGLESv2.so egl/libGLESv2_mesa.so
strip libgallium_dri.so libgallium_dri.so; strip libgbm_mesa.so libgbm_mesa.so; strip gbm/dri_gbm.so dri_gbm.so
strip libvulkan_asahi.so hw/vulkan.asahi.so
# The image's allocator reaches Mesa through this library; its own copy has a race.
"$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang++" -std=c++20 -O2 -w -fPIC -shared -s \
	-static-libstdc++ -fvisibility=hidden -I"$B/src/src/gbm/main" -I"$B/src/include/drm-uapi" "$M/gbm-wrapper/gbm_mesa_wrapper.cpp" \
	-o "$L/libgbm_mesa_wrapper.so" -Wl,-soname,libgbm_mesa_wrapper.so -Wl,-z,max-page-size=16384 -Wl,--exclude-libs,ALL "$L/libgbm_mesa.so" -llog
tar -C "$O" --sort=name --owner=0 --group=0 --mtime=@0 -cf - vendor | zstd -19 -T0 -q -f -o "$R/build/mesa-overlay.tar.zst"
ls -l "$R/build/mesa-overlay.tar.zst"
