#!/bin/bash
set -e
export PATH=/root/bin:$PATH
S=/root/raphael-6.12/source
O=/root/raphael-6.12/out
CFG=$O/.config
$S/scripts/config --file $CFG -e BOOTPARAM_SOFTLOCKUP_PANIC
$S/scripts/config --file $CFG -e BOOTPARAM_HUNG_TASK_PANIC
$S/scripts/config --file $CFG -e BOOTPARAM_HARDLOCKUP_PANIC
$S/scripts/config --file $CFG --set-val DEFAULT_HUNG_TASK_TIMEOUT 10
$S/scripts/config --file $CFG --set-val PANIC_TIMEOUT 0
$S/scripts/config --file $CFG -e CMDLINE_EXTEND
$S/scripts/config --file $CFG --set-str CMDLINE "firmware_class.path=/vendor/firmware,/vendor/firmware_mnt/image"
make -C $S O=$O ARCH=arm64 LLVM=1 olddefconfig
grep -E 'BOOTPARAM_SOFTLOCKUP_PANIC|BOOTPARAM_HUNG_TASK_PANIC|DEFAULT_HUNG_TASK_TIMEOUT|PANIC_TIMEOUT|CMDLINE_EXTEND|CMDLINE=|PHY_QCOM_QMP_USB|PHY_QCOM_QMP_COMBO' $CFG
cd $S
make O=$O ARCH=arm64 LLVM=1 -j2 2>&1 | tee /root/raphael-6.12/rebuild.log
echo "MAKE_EXIT=${PIPESTATUS[0]}"
ls -l $O/arch/arm64/boot/Image $O/arch/arm64/boot/Image.gz
