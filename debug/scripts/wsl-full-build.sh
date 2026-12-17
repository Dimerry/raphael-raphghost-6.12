#!/bin/bash
export PATH=/root/bin:$PATH
S=/root/raphael-6.12/source
O=/root/raphael-6.12/out
cd $S
make O=$O ARCH=arm64 LLVM=1 -j2 -k 2>&1 | tee /root/raphael-6.12/full-build.log
echo "MAKE_EXIT=${PIPESTATUS[0]}"
