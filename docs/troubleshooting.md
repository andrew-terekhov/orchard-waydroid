# Troubleshooting

Start with `sudo androidctl status`. Logs: `sudo waydroid log`, `sudo waydroid logcat`.

## After a kernel update

`kernel build ... is not supported by this release`: Binder is not built for the running kernel. Look for a newer
release, boot the previous kernel, or [add the kernel yourself](building.md#a-new-kernel) on a PC.
Nothing else on the phone is affected.

## Android does not boot

- Restart it once: `waydroid session stop`, then open an app.
- `sudo ./androidctl install` again from the release directory repairs changed files.
- `grep binder /proc/filesystems` empty: `sudo androidctl start`.
- Still nothing: attach `sudo waydroid logcat` output and `androidctl status` to an issue. Logs can contain account and
  app names: read them first.

## Commands or adb hang

Android is frozen because it has no window. Open any Android app. For debugging:
`waydroid prop set persist.waydroid.suspend false`, afterwards `true` again.

## The whole desktop closed

A bug in wlroots 0.20.0-0.20.2: a client whose picture cannot be imported can end labwc
([details](wlroots-abort.md)). `libhwcshim.so` avoids the known case, video. wlroots 0.20.3 fixes it.

## Windows do not follow rotation

The part that does this checks the exact builds of two libraries and stays off for others:
`sudo waydroid logcat | grep hwcshim`. Switch it off with
`waydroid prop set persist.waydroid.hwcshim_resize 0` and a new session.

## Going back to 0.1.0-alpha

Its installer does not know three changes of the later releases. Undo them, then run `sudo ./androidctl install` from the old
release:

```sh
sudo androidctl stop
sudo rm /var/lib/waydroid/overlay/system/system_ext/priv-app/Launcher3QuickStep/Launcher3QuickStep.apk
sudo rm "/var/lib/waydroid/overlay/system/bin/hw/vendor.waydroid.task@1.0-service"
```

After the installation: `waydroid prop set persist.waydroid.multi_windows true` and a new session.

## AirPlay picture is black

See [network](network.md#airplay-from-an-iphone-or-mac). Protected video (Netflix and similar) is always black.
