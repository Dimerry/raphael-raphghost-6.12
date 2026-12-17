#!/system/bin/sh
echo "=== usb ==="
for f in /sys/class/power_supply/usb/*; do
  n=${f##*/}
  case "$n" in device|subsystem|of_node|hwmon*|wakeup*) continue;; esac
  printf '%s=' "$n"; cat "$f" 2>&1
done
echo "=== battery ==="
for f in /sys/class/power_supply/battery/*; do
  n=${f##*/}
  case "$n" in device|subsystem|of_node|hwmon*|wakeup*) continue;; esac
  printf '%s=' "$n"; cat "$f" 2>&1
done
echo "=== bms ==="
for f in /sys/class/power_supply/bms/*; do
  n=${f##*/}
  case "$n" in device|subsystem|of_node|hwmon*|wakeup*) continue;; esac
  printf '%s=' "$n"; cat "$f" 2>&1
done
echo "=== dc ==="
for f in /sys/class/power_supply/dc/*; do
  n=${f##*/}
  case "$n" in device|subsystem|of_node|hwmon*|wakeup*) continue;; esac
  printf '%s=' "$n"; cat "$f" 2>&1
done
echo "=== main ==="
for f in /sys/class/power_supply/main/*; do
  n=${f##*/}
  case "$n" in device|subsystem|of_node|hwmon*|wakeup*) continue;; esac
  printf '%s=' "$n"; cat "$f" 2>&1
done
echo "=== qcom-battery ==="
for f in /sys/class/qcom-battery/*; do
  n=${f##*/}
  case "$n" in device|subsystem|of_node|hwmon*|wakeup*) continue;; esac
  printf '%s=' "$n"; cat "$f" 2>&1
done
echo "=== usbpd0 ==="
for f in /sys/class/usbpd/usbpd0/*; do
  n=${f##*/}
  case "$n" in device|subsystem|power|uevent|driver|modalias) continue;; esac
  printf '%s=' "$n"; head -c 500 "$f" 2>&1; echo
done
echo "=== classes ==="
ls /sys/class | tr '\n' ' '
echo
ls /sys/class/typec 2>&1
echo "=== iio ==="
ls /sys/bus/iio/devices 2>&1
echo "=== dri ==="
ls /sys/class/drm 2>&1
ls /sys/class/graphics 2>&1
echo "=== touch ==="
ls /sys/bus/i2c/devices 2>&1
ls /sys/class/input 2>&1
getprop ro.boot.hardware 2>&1
