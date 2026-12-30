# Changelog

## 0.1.2-alpha (2026-12-30)

- Fix flicker: pictures from minutes ago flashed up between new frames in apps and in Android's launcher, mostly after full
  screen was toggled.

## 0.1.1-alpha (2026-12-30)

- Several apps can have windows at once; opening an app no longer closes the window of the previous one.
- Closing a window closes the app. Before, it went on running in the background.
- The keyboard opens inside the app's window, not in a window of its own.
- Android's navigation buttons are drawn in app windows. Home shows the desktop's home screen and keeps the app's window,
  Overview opens the desktop's window overview (labwc).

## 0.1.0-alpha (2026-12-30)

First version: Binder module for Orchard's 16K kernels, Mesa for the A12 with `VK_ANDROID_native_buffer`, app windows,
full screen and rotation, video without compositor crashes, fixes for a race that broke some boots and for a crash on rotation, `androidnet` for AirPlay and other ports, one installer.
