# Network access and AirPlay

Android sits behind NAT inside the phone: it reaches the internet, but nothing on the Wi-Fi sees its services. Two
things are missing, and `androidnet` adds them until `off` or a reboot:

- discovery: mDNS announcements do not leave the internal bridge. An unprivileged proxy repeats the AirPlay ones on
  the Wi-Fi with the phone's address and drops all others;
- ports: an nftables table forwards them from the Wi-Fi interface to Android.

```sh
sudo androidnet on                     # AirPlay receiver
sudo androidnet open tcp 8080          # a port of any other app; "close" undoes it
sudo androidnet status
sudo androidnet off
```

**What this exposes.** `on` opens TCP 7000 to everyone on the Wi-Fi, and TCP and UDP 32768-60999 for 12 hours to devices
that connected to 7000. Set a PIN in the receiver app. Nothing is opened on VPN or USB interfaces. adb (5555) and ssh
(22) are refused.

## AirPlay from an iPhone or Mac

Tested with [android-airplay-server](https://github.com/jqssun/android-airplay-server) **0.0.30** as the receiver.
0.0.36 connects but stays black: it refuses software video decoders, and Android here has no others. Do not let F-Droid
update it. In its settings turn H.265 off and limit the frame rate to 30. Keep its window open while you cast.
