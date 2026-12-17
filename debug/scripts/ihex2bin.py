#!/usr/bin/env python3
import sys

def ihex_to_bin(src, dst):
    mem = {}
    base = 0
    with open(src, 'r') as f:
        for line in f:
            line = line.strip()
            if not line or not line.startswith(':'):
                continue
            b = bytes.fromhex(line[1:])
            count = b[0]
            addr = (b[1] << 8) | b[2]
            rtype = b[3]
            data = b[4:4+count]
            if rtype == 0:
                for i, byte in enumerate(data):
                    mem[base + addr + i] = byte
            elif rtype == 1:
                break
            elif rtype == 2:
                base = ((data[0] << 8) | data[1]) << 4
            elif rtype == 4:
                base = ((data[0] << 8) | data[1]) << 16
            elif rtype == 3:
                pass
    if not mem:
        raise SystemExit("no data in " + src)
    lo, hi = min(mem), max(mem)
    out = bytearray([0xFF] * (hi - lo + 1))
    for k, v in mem.items():
        out[k - lo] = v
    with open(dst, 'wb') as f:
        f.write(out)
    print(src, "->", dst, "len", len(out), "range", hex(lo), hex(hi))

ihex_to_bin(sys.argv[1], sys.argv[2])
