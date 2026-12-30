# orchard-waydroid

Android 16 on an iPhone XR that runs [Orchard Linux](https://github.com/OrchardLinux/orchard): native ARM64 code on
the phone's own kernel, drawn by its GPU, with every app in its own Wayland window. No emulation, no virtual machine,
no second kernel. It packages what [Waydroid](https://waydro.id) needs on this phone.

**Alpha.** Developed and tested on one iPhone XR with Omarchy (labwc). It loads a kernel module and needs root.
Unofficial: not connected with Orchard, Waydroid, LineageOS, Google or Apple.

<p align="center">
  <img src="docs/images/about.png" width="24%" alt="About phone: Apple iPhone XR, Android 16">
  <img src="docs/images/settings.png" width="24%" alt="Android settings">
  <img src="docs/images/calc.png" width="24%" alt="Calculator">
  <img src="docs/images/fdroid.png" width="24%" alt="F-Droid">
</p>
<p align="center">
  <img src="docs/images/ppsspp-land.png" width="97%" alt="PPSSPP in landscape">
</p>

## What works

| | |
|---|---|
| Android | LineageOS 23.2, 16 KiB pages, no Google services, boots in about 18 s |
| Graphics | OpenGL ES 3.2 and Vulkan 1.3 on the A12's GPU |
| Windows | one window per app, several at once, full screen, rotation, touch; Android's Home and Overview buttons work with the desktop |
| Sound | playback and microphone |
| Apps | any arm64 APK that does not need Google services: F-Droid, Organic Maps, PPSSPP |
| Network | internet access; [ports and AirPlay](docs/network.md) reachable from Wi-Fi when you allow it |
| Idle cost | no measurable extra power, about 700 MB of RAM ([numbers](docs/limitations.md)) |

Not there: camera, hardware video decoding, more than one live app at a time, 32-bit apps, Google Play.
See [limitations](docs/limitations.md).

## Install

You need an iPhone XR with Orchard Linux (Arch based) on a [supported kernel](installer/kernels.txt), 5.5 GB free
and about 1.2 GB of download. On the phone, with the files of the
[latest release](https://github.com/andrew-terekhov/orchard-waydroid/releases):

```sh
sha256sum -c --ignore-missing SHA256SUMS
tar -xzf orchard-waydroid-*.tar.gz && cd orchard-waydroid-*/
sudo ./androidctl install
```

Then open an Android app from the launcher. Details, updates and removal: [docs/install.md](docs/install.md).

## Documentation

- [Installing, updating, removing](docs/install.md)
- [Using it](docs/usage.md): apps, full screen, rotation, commands
- [Network access and AirPlay](docs/network.md)
- [Troubleshooting](docs/troubleshooting.md)
- [Limitations and measurements](docs/limitations.md)
- [How it works](docs/architecture.md)
- [Building](docs/building.md) and testing

## License

[Apache-2.0](LICENSE) for this project's own code. The Binder module is GPL-2.0, the Mesa patches are MIT; see
[LICENSES](LICENSES/README.md). The Android image is not part of this project: the installer downloads it from
[its author](https://github.com/HLM319/waydroid_asahi_patches).
