#!/system/bin/sh
echo "pstore-persist-test-$(date +%s)" > /dev/pmsg0
echo "write_rc=$?"
ls -la /sys/fs/pstore
dmesg | tail -5
