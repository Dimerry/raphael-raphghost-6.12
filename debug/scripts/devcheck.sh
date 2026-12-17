#!/system/bin/sh
echo "=== id ==="
id
echo "=== /vendor ==="
ls -la /vendor
echo "=== /vendor/firmware ==="
ls -la /vendor/firmware 2>&1 | head -100
echo "=== /vendor/firmware_mnt ==="
ls -la /vendor/firmware_mnt 2>&1 | head -30
echo "=== /vendor/etc ==="
ls /vendor/etc 2>&1 | head -50
echo "=== /vendor/etc/firmware ==="
ls -la /vendor/etc/firmware 2>&1 | head -30
echo "=== /vendor/lib/firmware ==="
ls -la /vendor/lib/firmware 2>&1 | head -20
echo "=== /vendor/bin ==="
ls /vendor/bin 2>&1 | head -20
echo "=== /data/local/tmp ==="
ls -la /data/local/tmp 2>&1 | head
echo "=== power_supply listing ==="
ls -ld /sys/class/power_supply/* 2>&1
echo "=== usb node listing ==="
ls -la /sys/class/power_supply/usb/ 2>&1 | head -50
echo "=== /sys/module/kgsl ==="
ls -la /sys/module/kgsl 2>&1 | head
ls -la /sys/kernel/kgsl 2>&1 | head
echo "=== /proc/version ==="
cat /proc/version
