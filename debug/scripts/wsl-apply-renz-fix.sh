#!/bin/bash
set -e
S=/root/raphael-6.12/source
O=/root/raphael-6.12/out
CFG=$O/.config
export PATH=/root/bin:$PATH
tr -d '\r' < /mnt/c/Users/Administrator/AppData/Local/Temp/opencode/renz-fix-full.patch > /root/raphael-6.12/renz-fix.patch
cd $S
# clean up any accidental partial uapi dir under include (leave symlink intact)
if [ -d drivers/kernelsu/include/uapi ] && [ ! -L drivers/kernelsu/include/uapi ]; then
  rm -rf drivers/kernelsu/include/uapi
  ln -s ../../uapi drivers/kernelsu/include/uapi
fi
git apply --check --exclude=fs/susfs.c --exclude=arch/arm64/configs/raphael_defconfig /root/raphael-6.12/renz-fix.patch
git apply --exclude=fs/susfs.c --exclude=arch/arm64/configs/raphael_defconfig /root/raphael-6.12/renz-fix.patch
echo '=== applied ==='
ls -la drivers/uapi
$S/scripts/config --file $CFG -d RAPHAEL_AUDIO_TECHPACK
$S/scripts/config --file $CFG -e QCOM_KGSL
$S/scripts/config --file $CFG -e KSU
$S/scripts/config --file $CFG -e KSU_SUSFS
make -C $S O=$O ARCH=arm64 LLVM=1 olddefconfig
grep -E 'RAPHAEL_AUDIO_TECHPACK|QCOM_KGSL=|CONFIG_KSU=|CONFIG_KSU_SUSFS=' $CFG
