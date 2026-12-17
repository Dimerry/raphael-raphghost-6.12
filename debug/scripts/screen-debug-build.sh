#!/bin/bash
set -e
export PATH=/root/bin:$PATH
S=/root/raphael-6.12/source
O=/root/raphael-6.12/out
CFG=$O/.config
$S/scripts/config --file $CFG -d DRM_MSM
$S/scripts/config --file $CFG -e VT
$S/scripts/config --file $CFG -e VT_CONSOLE
$S/scripts/config --file $CFG -e FRAMEBUFFER_CONSOLE
$S/scripts/config --file $CFG -e FONT_8x16
$S/scripts/config --file $CFG -e ARM64_ERRATUM_1286807
$S/scripts/config --file $CFG -e ARM64_ERRATUM_2441007
$S/scripts/config --file $CFG -d CMDLINE_FROM_BOOTLOADER
$S/scripts/config --file $CFG -e CMDLINE_EXTEND
$S/scripts/config --file $CFG --set-str CMDLINE "firmware_class.path=/vendor/firmware,/vendor/firmware_mnt/image console=tty0 initcall_debug"
make -C $S O=$O ARCH=arm64 LLVM=1 olddefconfig
grep -E '^(CONFIG_|# CONFIG_)(DRM_MSM|VT|VT_CONSOLE|FRAMEBUFFER_CONSOLE|FONT_8x16|CMDLINE|CMDLINE_EXTEND|CMDLINE_FROM_BOOTLOADER|ARM64_ERRATUM_1286807|ARM64_ERRATUM_2441007|DRM_SIMPLEDRM|PHY_QCOM_QMP_USB)' $CFG
python3 - <<'EOF'
src='/root/raphael-6.12/template_raw.dts'
dst='/root/raphael-6.12/raphael-screen.dts'
lines=open(src, encoding='utf-8', errors='replace').read().splitlines(True)
out=[]; infb=False; depth=0; done=False
for l in lines:
    if not infb and 'framebuffer@9c000000 {' in l:
        infb=True; done=False
    if infb and not done and l.strip()=='status = "disabled";':
        l=l.replace('"disabled"','"okay"'); done=True
    out.append(l)
    if infb and l.strip()=='};' and done:
        infb=False
open(dst,'w',encoding='utf-8').write(''.join(out))
print('framebuffer patched:', done)
EOF
$O/scripts/dtc/dtc -q -I dts -O dtb -o /root/raphael-6.12/raphael-screen.dtb /root/raphael-6.12/raphael-screen.dts
ls -l /root/raphael-6.12/raphael-screen.dtb
cd $S
make O=$O ARCH=arm64 LLVM=1 -j2 2>&1 | tee /root/raphael-6.12/screen-build.log
echo "MAKE_EXIT=${PIPESTATUS[0]}"
ls -l $O/arch/arm64/boot/Image $O/arch/arm64/boot/Image.gz
