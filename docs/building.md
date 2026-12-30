# Building

On an x86_64 Linux PC with Docker, `debugfs` (e2fsprogs), `zstd`, `curl`, Python 3 and the Android NDK r29:

```sh
export ANDROID_NDK_HOME=/path/to/android-ndk-r29
mkdir -p build/images && cd build/images      # Android image, 1.2 GB
base=https://github.com/HLM319/waydroid_asahi_patches/releases/download/23.2_2026-05-30
curl -fLO $base/system.img.tar.zst && curl -fLO $base/vendor.img.tar.zst
for i in system vendor; do tar --zstd -xf $i.img.tar.zst; done; cd ../..

tools/add-kernel.sh v0.4.6                    # build/binder_linux.ko
mesa/build.sh                                 # build/mesa-overlay.tar.zst
framework/build.sh build/images/system.img    # build/services.jar*.patch, build/Launcher3QuickStep.apk.patch
hwcshim/build.sh                              # build/libhwcshim.so
tools/make-release.sh 0.1.2-alpha             # dist/
```

## A new kernel

```sh
tools/add-kernel.sh dev-20261229.2112
```

Builds the module from the source and configuration of that Orchard release, compares its code with the module already
in `build/`, and adds the kernel's build id to `installer/kernels.txt`. Then make a release.

## Tests

| | |
|---|---|
| `tools/test-install.sh dist/orchard-waydroid-VERSION build/images` | install, repair, uninstall in a container with the real images; Android does not run |
| `tools/image-root.sh build/images/system.img build/images/vendor.img build/image-root` then `hwcshim/test/run.sh build/image-root resizetest` | the shim with the image's own libraries, through qemu-user on a PC. `shimtest` needs the phone for its last two checks. `keytest 92` or `93`, on the phone, presses Overview or Home |
| `binder/test/run.sh RELEASE` | the module in QEMU: transactions, fd passing, reclaim, process death |
| `python3 tools/test_proxy.py` | the mDNS proxy's filter |
| `bench/bench.sh up`, `bench/rotate-bench.sh` | on the phone: Android on an invisible second labwc. Needs adb. Try graphics changes there first; a compositor crash on the real screen closes everything |
| `mesa/gbm-wrapper/racetest.cpp` | on the phone: the allocator library under four threads |
| `mesa/vktest.c` | Vulkan through a gralloc buffer, for both ways Android binds one |
