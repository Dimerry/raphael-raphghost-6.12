#!/usr/bin/env python3
import sys, os, struct, zlib, hashlib

BASE = "/root/raphael-6.12/boot-orig.img"
PAGE = 4096
FOOTER_OFF = 0x7ffffc0

def align(x, a=PAGE):
    return (x + a - 1) // a * a

def main():
    if len(sys.argv) < 4 or len(sys.argv) > 6:
        print("usage: mkboot-local.py kernel_raw dtb out.img [extra_cmdline]")
        return 1
    kern_f, dtb_f, out_f = sys.argv[1:4]
    extra_cmd = sys.argv[4] if len(sys.argv) == 5 else None
    base = open(BASE, "rb").read()
    assert base[:8] == b"ANDROID!" and len(base) == 0x8000000
    ks_old, _, rs_old, _ = struct.unpack_from("<IIII", base, 8)
    page = struct.unpack_from("<I", base, 36)[0]
    assert page == PAGE
    p2_old = align(page + ks_old)
    orig_p3 = align(p2_old + rs_old)
    assert orig_p3 == 0x168e000, hex(orig_p3)
    rsec = base[p2_old:p2_old + rs_old]
    assert len(rsec) == rs_old

    img = open(kern_f, "rb").read()
    co = zlib.compressobj(9, zlib.DEFLATED, 31)
    gz = co.compress(img) + co.flush()
    dtb = open(dtb_f, "rb").read()
    ksec = gz + dtb
    ks = len(ksec)
    rs = len(rsec)

    buf = bytearray(len(base))
    buf[0:PAGE] = base[0:PAGE]
    struct.pack_into("<I", buf, 8, ks)
    struct.pack_into("<I", buf, 16, rs)
    if extra_cmd:
        cur = base[64:576].split(b"\x00")[0].decode("latin1")
        new = (cur + " " + extra_cmd).strip()
        cb = new.encode("latin1")
        assert len(cb) < 512, len(cb)
        buf[64:576] = cb + b"\x00" * (512 - len(cb))

    h = hashlib.sha1()
    h.update(ksec); h.update(struct.pack("<I", ks))
    h.update(rsec); h.update(struct.pack("<I", rs))
    h.update(struct.pack("<I", 0))
    buf[576:596] = h.digest()
    buf[596:608] = b"\x00" * 12

    p = PAGE
    assert p + ks <= len(buf)
    buf[p:p + ks] = ksec
    p2 = align(p + ks)
    assert p2 + rs <= len(buf)
    buf[p2:p2 + rs] = rsec
    p3 = align(p2 + rs)

    buf[p3:p3 + PAGE] = base[orig_p3:orig_p3 + PAGE]
    footer = bytearray(base[FOOTER_OFF:])
    struct.pack_into(">Q", footer, 12, p3)
    struct.pack_into(">Q", footer, 20, p3)
    buf[FOOTER_OFF:] = footer

    open(out_f, "wb").write(buf)
    print("packed %s: raw=%d gz=%d dtb=%d ks=%d rs=%d p2=0x%x p3=0x%x cmdline=%s" % (
        out_f, len(img), len(gz), len(dtb), ks, rs, p2, p3,
        buf[64:576].split(b"\x00")[0].decode("latin1")))
    return 0

if __name__ == "__main__":
    sys.exit(main())
