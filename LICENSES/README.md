# Third-party components

| Component | License | Source |
|---|---|---|
| `binder/src`, `binder_linux.ko` | GPL-2.0-only ([text](GPL-2.0-only.txt)) | The C Binder driver of the Linux kernel, removed in 7.4; `deps.c`, `deps.h` and `Kbuild` are from this project, under the same license. Each release has a source archive |
| `mesa/patches`, `mesa-overlay.tar.zst` | MIT, and the licenses of Mesa's parts | [OrchardLinux/mesa](https://github.com/OrchardLinux/mesa) at the commit in `mesa/build.sh`, plus the patches here |
| `mesa/gbm-wrapper`, `libgbm_mesa_wrapper.so` in the overlay | Apache-2.0 | [WayDroid-ATV's minigbm](https://github.com/WayDroid-ATV/android_external_minigbm), changed as noted in the file |
| `services.jar.patch` | Apache-2.0 | A difference to LineageOS's `services.jar` |
| `Launcher3QuickStep.apk.patch` | Apache-2.0 | A difference to LineageOS's launcher |

Not distributed here, changed only on the phone by the installer: `waydroid-init` (GPL-3.0, one byte of a property
name), `vendor.waydroid.task@1.0-service` (two call numbers) and `init.waydroid.rc` (one line).

Android images: built by [HLM319](https://github.com/HLM319/waydroid_asahi_patches) from LineageOS and WayDroid-ATV,
downloaded from there by the installer. They contain Google packages, which the installer hides.
