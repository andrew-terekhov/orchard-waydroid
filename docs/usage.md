# Using it

| | |
|---|---|
| Open an app | its entry in the launcher, or `waydroid app launch PACKAGE` (`waydroid app list`) |
| The whole Android screen | `waydroid show-full-ui` |
| Install an APK | `waydroid app install file.apk`. arm64 only. F-Droid is a good first one |
| Leave or enter full screen | **Super+F** for the focused window (labwc's own key in Omarchy), or "Android Fullscreen" in the launcher for all Android windows |
| Stop Android | `waydroid session stop`; `sudo androidctl stop` stops the service too |

Android windows open in full screen. Without a keyboard: swipe up to the home screen, then "Android Fullscreen".
Android follows the window's size, so it turns with the phone and fills the screen.

Every app has its own window and closing the window closes the app. One app runs in front at a time: the windows of the
others show their last picture until you switch to them. Without a window Android freezes after a few minutes and uses no
CPU; opening an app wakes it. Commands to a frozen Android hang.

## Android's navigation buttons

| Button | In an app window | With the whole Android screen |
|---|---|---|
| Back (triangle) | back inside the app | the same |
| Home (circle) | the desktop's home screen; all windows are minimized, the app keeps running | Android's launcher |
| Overview (square) | the desktop's window overview | Android's list of apps |

Home and Overview reach the desktop as the keys `XF86LaunchF` and `XF86TaskPane`, which the installer binds in labwc's
`rc.xml`. You can bind them to something else there. In landscape the buttons are not drawn.

## An app stays narrow when the phone is turned

It asks Android for portrait only. Override that for this app, then close and reopen it (`sudo waydroid shell`):

```sh
am compat enable 265464455 PACKAGE     # OVERRIDE_ANY_ORIENTATION
am compat enable 265451093 PACKAGE     # OVERRIDE_UNDEFINED_ORIENTATION_TO_NOSENSOR
```

The app then follows the window and cannot choose an orientation itself, for example for full-screen video. Undo:
`am compat reset` with the same arguments.
