#!/bin/bash
# Runs inside the container of test-install.sh.
set -euo pipefail
ok() { echo "PASS $1"; }
no() { echo "FAIL $1"; bad=1; }
check() { local n=$1; shift; if "$@"; then ok "$n"; else no "$n"; fi; }
bad=0
useradd -m phone
mkdir -p /m /home/phone/.config/labwc
cat > /m/log <<'E'
#!/bin/bash
echo "$(basename "$0") $*" >> /tmp/calls
case "$(basename "$0") $*" in
"waydroid init") mkdir -p /var/lib/waydroid; printf '[waydroid]\narch = arm64\n\n[properties]\n' > /var/lib/waydroid/waydroid.cfg ;;
"waydroid prop get sys.boot_completed") echo 1 ;;
"waydroid prop get ro.config.low_ram") echo false ;;
"systemctl is-active"*) echo inactive; exit 3 ;;
esac
E
chmod 755 /m/log
for c in systemctl systemd-run waydroid pacman insmod sleep pkill mountpoint; do ln -s log /m/$c; done
touch /tmp/calls; chmod 666 /tmp/calls
cat > /m/sudo <<'E'
#!/bin/bash
[ "$1" = -u ] || exit 9; u=$2; shift 2
exec setpriv --reuid "$u" --regid "$u" --clear-groups "$@"
E
chmod 755 /m/sudo
export PATH=/m:$PATH SUDO_USER=phone ANDROID_IMAGES=/images
rc=/home/phone/.config/labwc/rc.xml
printf '<?xml version="1.0"?>\n<labwc_config>\n  <!-- mine -->\n  <keyboard/>\n</labwc_config>\n' > $rc; cp $rc /tmp/rc.orig
chown -R phone: /home/phone
cp -R /rel /tmp/rel
echo x >> /tmp/rel/VERSION
if /tmp/rel/androidctl install >/tmp/out 2>&1; then no "damaged release is refused"; else check "damaged release is refused" grep -q damaged /tmp/out; fi
rm -rf /tmp/rel; cp -R /rel /tmp/rel
/tmp/rel/androidctl install > /tmp/out 2>&1 && ok install || { no install; tail -20 /tmp/out; exit 1; }
rm -rf /tmp/rel
L=/usr/local/lib/orchard-waydroid O=/var/lib/waydroid/overlay
check "images unpacked" test "$(du -m /etc/waydroid-extra/images/system.img | cut -f1)" -gt 2000
check "installed files are complete" sh -c "cd $L && sha256sum -c --quiet SHA256SUMS"
check "commands linked" test -x /usr/local/bin/androidctl -a -x /usr/local/bin/androidnet
sum() { sha256sum "$1" | cut -d' ' -f1; }
check "services.jar as built" test "$(sum $O/system/framework/services.jar)" = 2fbba578c26828ca77aa5afef0275f0140c38d606e8ccfeb6ed7d54662447e8e
check "profile as built" test "$(sum $O/system/framework/services.jar.prof)" = e0aa600065aed9667997ea8b5e3e15ab90a33dd1b29af51f9b3bdd10a237491a
check "waydroid-init as tested on the phone" test "$(sum $O/vendor/bin/waydroid-init)" = 081a001ab7acf89665f50c3165df19a0abab56fb905fc96c04a9221331413963
check "task service calls removeTask" test "$(sum $O/system/bin/hw/vendor.waydroid.task@1.0-service)" = a3a5a30746f1bd84f5188b8189169bc0152e4559c7ec59f12b36c591e866453f
check "launcher as built" test "$(sum $O/system/system_ext/priv-app/Launcher3QuickStep/Launcher3QuickStep.apk)" = 2ea3c8e47799f1ffb4497e95875be3612e5f3f44f3b55f946013d8ac6361587a
check "init.waydroid.rc as tested on the phone" test "$(sum $O/system/etc/init/init.waydroid.rc)" = 54c965dadfb96271157a96b6b27482cf4001dfd0f62f97eff1b6a273d9098334
check "Mesa and shim in place" test -s $O/vendor/lib64/hw/vulkan.asahi.so -a -s $O/vendor/lib64/libhwcshim.so -a -s $O/vendor/lib64/libgbm_mesa_wrapper.so
check "Google hidden" test -c $O/system/product/priv-app/GmsCore
check "properties written" grep -q '^debug.hwui.renderer = skiagl' /var/lib/waydroid/waydroid.cfg
check "GPU choice written" grep -q vulkan=asahi /home/phone/.local/share/waydroid/data/misc/waydroid_settings
check "labwc rule added, still XML" sh -c "grep -q 'identifier=\"waydroid' $rc && python3 -c 'import xml.dom.minidom,sys; xml.dom.minidom.parse(\"$rc\")'"
check "labwc keys added" test "$(grep -c 'XF86TaskPane\|XF86LaunchF' $rc)" = 2
check "user keeps the labwc file" test "$(stat -c %U $rc)" = phone
cp $rc /tmp/rc.1
androidctl install > /tmp/out 2>&1 && ok "install again" || { no "install again"; tail -20 /tmp/out; }
check "labwc rule only once" cmp -s $rc /tmp/rc.1
check "images not unpacked again" grep -q "system image: present" /tmp/out
L1=/tmp/rc.old; sed '/orchard-waydroid: Android.s Overview/,/<\/keyboard>/d' $rc > $L1
check "test file is without the keys" sh -c "! grep -q XF86TaskPane $L1 && grep -q waydroid $L1"
python3 -I $L/labwc-rule.py add $L1; check "an earlier release's labwc file gets the keys" cmp -s $L1 $rc
androidctl status > /tmp/out 2>&1; check "status: kernel supported" grep -q "supported$" /tmp/out
androidctl autostart on; check "autostart unit" grep -q "androidctl start" /etc/systemd/system/orchard-waydroid.service
echo y | androidctl uninstall > /tmp/out 2>&1 || { no uninstall; tail /tmp/out; }
check "uninstall leaves nothing" sh -c '! ls -d /usr/local/lib/orchard-waydroid /usr/local/bin/android* /var/lib/waydroid /etc/waydroid-extra /etc/systemd/system/orchard-waydroid.service /home/phone/.local/share/waydroid 2>/dev/null'
check "labwc file as before" cmp -s $rc /tmp/rc.orig
[ $bad = 0 ] && echo "ALL PASS" || { echo FAILED; exit 1; }
