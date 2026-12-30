# Limitations and measurements

- **Tested on one phone.** Other A12 devices might work; nobody tried.
- **Tied to kernel builds.** Linux 7.4 dropped the C Binder driver and Orchard builds without Rust, so there is no
  Rust Binder either. This project brings the C driver back as a module for listed kernels. The lasting solution is Rust
  Binder in Orchard's kernel.
- **One app window at a time.** Free-form windows do not show, and they would keep every app running.
- **Video is decoded on the CPU.** 720p plays; it costs power.
- **Vulkan** works in apps, not for Android's own interface.
- **No Google services**, no 32-bit apps, no Bluetooth, no phone functions.
- **No camera.** Orchard has a driver for the rear camera, but Android lists no camera. Not investigated yet.
- **Sound plays.** The microphone was not tested.
- **AirPlay** only with an older receiver, see [network](network.md).
- The first boot takes longer: the kernel has no userfaultfd, so Android recompiles its system code.

Whole phone, on battery, screen on at the same brightness, averages of 15-20 s (2026-12-30):

| State | Power | RAM available | Swap used |
|---|---|---|---|
| Android stopped | 1381 mW | 1677 MB | 413 MB |
| Android running, no window | 1368-1400 mW | 954-977 MB | 842-950 MB |
| Frozen, no window | 1374 mW | not measured | not measured |
| Calculator open, idle | 1397 mW | 991 MB | not measured |
| 720p30 H.264 video | 2302 mW | 963 MB | not measured |

Not measured: screen off, long runs, games.
