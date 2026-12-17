#!/system/bin/sh
echo "=== pstore ==="
ls -la /sys/fs/pstore
for f in /sys/fs/pstore/*; do
  [ -f "$f" ] || continue
  echo "=== $f ==="
  cat "$f" 2>&1 | head -c 8000
  echo
done
echo "=== dmesg ramoops/pstore/panic ==="
dmesg | grep -i -E 'ramoops|pstore|panic|kmsg|watchdog' | tail -30
echo "=== ramoops platform ==="
ls /sys/bus/platform/devices 2>/dev/null | grep -i -E 'ramoops|a1600000'
echo "=== reserved-memory ==="
ls /proc/device-tree/reserved-memory 2>/dev/null | grep -i ramoops
