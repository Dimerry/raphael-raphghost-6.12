#!/usr/bin/env python3
import re
src = '/root/raphael-6.12/template_raw.dts'
dst = '/root/raphael-6.12/raphael-mainline.dts'
lines = open(src, 'r', encoding='utf-8', errors='replace').read().splitlines(True)

targets = {
    'display-subsystem@ae00000',
    'display-controller@ae01000',
    'dsi@ae94000',
    'phy@ae94400',
}

out = []
stack = []
changed = []
for line in lines:
    m = re.match(r'^\s*([A-Za-z0-9_,.@+-]+)\s*\{\s*$', line)
    if m:
        stack.append(m.group(1))
        out.append(line)
        continue
    if re.match(r'^\s*\}\s*;\s*$', line):
        if stack:
            stack.pop()
        out.append(line)
        continue
    if line.strip() == 'status = "disabled";' and stack and stack[-1] in targets:
        out.append(line.replace('"disabled"', '"okay"'))
        changed.append(stack[-1])
        continue
    out.append(line)

open(dst, 'w', encoding='utf-8').write(''.join(out))
print('changed:', changed)
