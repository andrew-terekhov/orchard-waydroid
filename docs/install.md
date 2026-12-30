# Installing, updating, removing

## Requirements

- iPhone XR (A12) with Orchard Linux, an Arch based system (`pacman`) and a Wayland desktop. Tested with Omarchy and labwc.
- A kernel listed in [`kernels.txt`](../installer/kernels.txt). The installer checks this before it changes anything.
- 5.5 GB free on `/`, about 1.2 GB of download.
- Your own user with `sudo`.

Know what you agree to: this loads an out-of-tree **kernel module** that also uses kernel functions which are not
exported to modules, and installs files as root. A fault in it can crash the phone. Save your work first.

## Install

Download `orchard-waydroid-VERSION.tar.gz` and `SHA256SUMS` from the release, then on the phone:

```sh
sha256sum -c --ignore-missing SHA256SUMS
tar -xzf orchard-waydroid-*.tar.gz && cd orchard-waydroid-*/
sudo ./androidctl install
```

It installs `waydroid`, `android-tools` and small helpers with pacman, loads Binder, downloads the Android image and
checks its SHA-256, adds the files listed in [architecture](architecture.md), and boots Android twice. In labwc's
`rc.xml` it adds a window rule and two key bindings (copy: `rc.xml.bak-android`). Running it again repairs or updates an installation; apps and
data stay.

To use image archives you already have: `sudo ANDROID_IMAGES=/path ./androidctl install`, with `system.img.tar.zst`
and `vendor.img.tar.zst` in that directory.

## After a reboot

Nothing starts by itself. Either run `sudo androidctl start` when you want Android, or once
`sudo androidctl autostart on`. That loads Binder and starts Waydroid's small service at boot; Android itself starts
with the first app you open.

## Updates

- **Kernel:** Binder is built for exact kernel builds. After a system update and *before rebooting* run
  `androidctl status`. If it says the kernel of the next boot is not supported, Android will not start with it until you
  install a release that lists it. Everything else keeps working.
- **This project:** download the new release and run `sudo ./androidctl install` from it.

## Remove

```sh
sudo androidctl uninstall
```

Asks before deleting Android's apps and data. The Binder module leaves memory with the next reboot.
