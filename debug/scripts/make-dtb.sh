#!/bin/bash
set -e
O=/root/raphael-6.12/out
python3 /mnt/c/Users/Administrator/AppData/Local/Temp/opencode/patch_dts.py
$O/scripts/dtc/dtc -q -I dts -O dtb -o /root/raphael-6.12/raphael-mainline.dtb /root/raphael-6.12/raphael-mainline.dts
ls -l /root/raphael-6.12/raphael-mainline.dtb
$O/scripts/dtc/dtc -q -I dtb -O dts /root/raphael-6.12/raphael-mainline.dtb | grep -n -A24 'display-subsystem@ae00000 {' | grep -E 'display-subsystem|status' | head -5
