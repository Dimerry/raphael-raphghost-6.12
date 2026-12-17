#!/bin/bash
set -e
export PATH=/root/bin:$PATH
S=/root/raphael-6.12/source
O=/root/raphael-6.12/out
CFG=$O/.config
$S/scripts/config --file $CFG -e PHY_QCOM_QMP_COMBO
$S/scripts/config --file $CFG -e PHY_QCOM_QMP_USB
$S/scripts/config --file $CFG -e PHY_QCOM_QMP_PCIE
$S/scripts/config --file $CFG -e PHY_QCOM_QMP_PCIE_8996
make -C $S O=$O ARCH=arm64 LLVM=1 olddefconfig
grep -E 'PHY_QCOM_QMP' $CFG
cd $S
make O=$O ARCH=arm64 LLVM=1 -j2 2>&1 | tee /root/raphael-6.12/rebuild.log
echo "MAKE_EXIT=${PIPESTATUS[0]}"
ls -l $O/arch/arm64/boot/Image $O/arch/arm64/boot/Image.gz
