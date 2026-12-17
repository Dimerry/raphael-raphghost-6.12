#!/system/bin/sh
echo '--- psy list ---'
ls /sys/class/power_supply/
for s in usb battery bms wireless main dc pc_port charge_pump_master cp_slave; do
  d=/sys/class/power_supply/$s
  [ -d "$d" ] || continue
  echo "--- $s ---"
  ls "$d" | tr '\n' ' '
  echo
  for f in real_type quick_charge_type typec_mode pd_active usb_type type online present status health resistance soh; do
    [ -f "$d/$f" ] && echo "$f=$(cat $d/$f)"
  done
done
echo '--- usbpd ---'
ls /sys/class/usbpd/usbpd0/ 2>/dev/null | tr '\n' ' '
echo
