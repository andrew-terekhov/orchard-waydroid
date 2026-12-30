# How it works

Waydroid runs Android in an LXC container on the host's kernel. The image is LineageOS 23.2 for 16 KiB pages, built by
HLM319 for Asahi Linux. These parts make it work on an iPhone XR:

| Part | Why |
|---|---|
| `binder/` | Linux 7.4 removed the C Binder driver. This is that driver as a module. It finds 13 kernel symbols that are not exported through `kallsyms_lookup_name`, whose address the loader passes and the module checks. Loaded only on listed kernel builds, because structures must match exactly |
| `mesa/` | The image's Mesa supports G13 and later GPUs. Orchard's Mesa supports the A12's G11; here it is built for Android, with `VK_ANDROID_native_buffer` added to Honeykrisp so that apps can use Vulkan |
| `mesa/gbm-wrapper/` | The library between the image's buffer allocator and Mesa, rebuilt with a lock. The image's copy has a race between four threads: now and then the allocator crashed during boot and Android's interface kept restarting |
| `framework/` | Waydroid's hwcomposer finds app windows by surface names like `TID:<task>#<package>/<window>`. This image does not write them. One method in `services.jar` is changed; the release has only the difference. The launcher, which draws the navigation buttons, is changed the same way: Home and Overview set the property `waydroid.nav` |
| `hwcshim/` | A library preloaded into hwcomposer, see below |
| `installer/androidctl` | Installs through Waydroid's overlay directory; the image files stay as they are |

Changed on the phone: `waydroid-init` forces low-RAM mode below 3 GB, and this image's SystemUI crashes in that mode, so
one letter of the property name is changed. It also does not know the kernel driver's name (`agx`), so the GPU is chosen
in `waydroid_settings`. `vendor.waydroid.task@1.0-service` closes an app with its window, but uses call numbers from before
Android 16; two of them are corrected. Google packages are hidden with whiteouts.

## hwcshim

1. hwcomposer called `IWaydroidTask` while holding its window lock, which could deadlock with system_server and
   SurfaceFlinger. The calls now run on their own thread.
2. SurfaceView layers (video, games) and the keyboard get the task of their app, else they would be missing or open as a
   window of their own.
3. Video frames came with a format the compositor cannot import (`9997`). They are described as YV12. Formats the
   compositor did not announce are shown in red shades instead of [ending it](wlroots-abort.md).
4. The image's hwcomposer keeps the size it started with. The shim gives Android the new size after a rotation or a full
   screen toggle, by setting the display mode between two frames and reporting a hotplug. It uses offsets of two exact
   library builds, checked by build id, and stays off otherwise.
5. After a size change hwcomposer makes its Wayland buffers again from the handles of the last frame, some of which Android
   has freed by then. libwayland then fails with `EBADF`, hwcomposer aborts and Android's graphics restart. The shim keeps
   track of freed handles and leaves such a layer out of that frame.
6. hwcomposer runs with `persist.waydroid.multi_windows=false`: one live app, the other windows keep a picture of their last
   frame, Android's bars and keyboard are inside the window. By itself it drops all windows when Android's launcher shows and
   mixes up apps while one opens over another. The shim decides which app a frame belongs to and which window goes.
7. A thread watches `waydroid.nav` and presses `XF86TaskPane` or `XF86LaunchF` on a virtual keyboard over its own Wayland
   connection. labwc's key bindings open the window overview or the home screen.
8. hwcomposer finds the Wayland buffer it made for an Android buffer by the address of its handle. After a size change new
   buffers often get the addresses of freed ones, and old pictures showed up between new frames. The shim compares the
   dma-buf behind the handle too and makes hwcomposer replace a wrong entry.
