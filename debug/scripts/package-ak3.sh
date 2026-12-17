#!/bin/bash
set -e
S=/root/raphael-6.12/source
O=/root/raphael-6.12/out
W=/root/raphael-6.12/ak3-pkg
rm -rf $W
cp -a /root/raphael-6.12/ak3-template $W
cp -f $O/arch/arm64/boot/Image.gz $W/Image.gz
cp -f /root/raphael-6.12/raphael-mainline.dtb $W/dtb
rm -f $W/dtbo.img
python3 - <<'EOF'
p = '/root/raphael-6.12/ak3-pkg/anykernel.sh'
s = open(p, 'r', encoding='utf-8', errors='replace').read()
s = s.replace('\r\n', '\n')
lines = [l for l in s.split('\n') if 'flash_generic dtbo' not in l and l.strip() != '# dtbo install' and l.strip() != '## end dtbo install']
s = '\n'.join(lines)
s = s.replace('kernel.string=Zundamon Kernel by Helium_Studio',
              'kernel.string=Raphael 6.12 charge/touch/display port')
open(p, 'w', encoding='utf-8').write(s)
EOF
chmod 755 $W/tools/busybox $W/tools/magiskboot $W/META-INF/com/google/android/update-binary 2>/dev/null || true
cat $O/arch/arm64/boot/Image.gz /root/raphael-6.12/raphael-mainline.dtb > /root/raphael-6.12/Image.gz-dtb
rm -f /root/raphael-6.12/raphael-6.12-port.zip
if command -v zip >/dev/null 2>&1; then
  (cd $W && zip -r -9 /root/raphael-6.12/raphael-6.12-port.zip . >/dev/null)
else
  python3 - <<'EOF'
import os, zipfile
root = '/root/raphael-6.12/ak3-pkg'
out = '/root/raphael-6.12/raphael-6.12-port.zip'
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for base, dirs, files in os.walk(root):
        dirs.sort(); files.sort()
        for f in files:
            p = os.path.join(base, f)
            arc = os.path.relpath(p, root)
            zf.write(p, arc)
print('zipped python')
EOF
fi
ls -l /root/raphael-6.12/Image.gz-dtb /root/raphael-6.12/raphael-mainline.dtb /root/raphael-6.12/raphael-6.12-port.zip
sha256sum /root/raphael-6.12/Image.gz-dtb /root/raphael-6.12/raphael-mainline.dtb /root/raphael-6.12/raphael-6.12-port.zip
echo '=== anykernel.sh ==='
cat $W/anykernel.sh
echo '=== package files ==='
(cd $W && find . -type f | sort)
