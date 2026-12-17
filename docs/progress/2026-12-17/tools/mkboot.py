#!/usr/bin/env python3
import sys, os, struct, gzip, zlib, subprocess, hashlib, tempfile

def main():
    if len(sys.argv) != 6:
        print("usage: mkboot.py kernel_raw dtb ramdisk.cpio header.txt out.img")
        return 1
    kern_f, dtb_f, rd_f, hdr_f, out_f = sys.argv[1:6]
    base = open(r"/mnt/e/k20pro-build/ak/boot-orig.img", "rb").read()
    assert base[:8] == b"ANDROID!" and len(base) == 0x8000000
    buf = bytearray(len(base))

    img = open(kern_f, "rb").read()
    co = zlib.compressobj(9, zlib.DEFLATED, 31)
    gz = co.compress(img) + co.flush()
    dtb = open(dtb_f, "rb").read()
    ksec = gz + dtb
    ks = len(ksec)

    tmp_lz4 = out_f + ".rd.lz4"
    subprocess.check_call(["/root/build/lz4legacy", rd_f, tmp_lz4])
    rsec = open(tmp_lz4, "rb").read()
    os.unlink(tmp_lz4)
    rs = len(rsec)

    # header from original
    buf[0:4096] = base[0:4096]
    struct.pack_into("<I", buf, 8, ks)
    struct.pack_into("<I", buf, 16, rs)
    # header text cmdline
    ht = open(hdr_f, "rb").read().decode("latin1")
    cmd = None
    for line in ht.splitlines():
        if line.startswith("cmdline="):
            cmd = line[len("cmdline="):]
            break
    if cmd is not None:
        cb = cmd.encode("latin1")
        assert len(cb) < 512, len(cb)
        buf[64:576] = cb + b"\x00" * (512 - len(cb))
    # magiskboot/AOSP boot v0 id: sha1(section || size_le32 for each non-empty section incl. second)
    h = hashlib.sha1()
    h.update(ksec); h.update(struct.pack("<I", ks))
    h.update(rsec); h.update(struct.pack("<I", rs))
    h.update(struct.pack("<I", 0))  # second section empty + size 0
    buf[576:596] = h.digest()
    buf[596:608] = b"\x00" * 12

    page = 4096
    p = page
    assert p + ks <= len(buf)
    buf[p:p+ks] = ksec
    p2 = (p + ks + page - 1) // page * page
    assert p2 + rs <= len(buf)
    buf[p2:p2+rs] = rsec
    p3 = (p2 + rs + page - 1) // page * page
    # copy AVB0 vbmeta page and update footer
    orig_p3 = 0x168e000
    buf[p3:p3+page] = base[orig_p3:orig_p3+page]
    footer = bytearray(base[0x7ffffc0:0x8000000])
    struct.pack_into(">Q", footer, 12, p3)
    struct.pack_into(">Q", footer, 20, p3)
    buf[0x7ffffc0:0x8000000] = footer

    open(out_f, "wb").write(buf)
    print("packed %s: kernel_img=%d gz=%d dtb=%d ks=%d rs=%d p2=0x%x p3=0x%x" % (
        out_f, len(img), len(gz), len(dtb), ks, rs, p2, p3))
    return 0

if __name__ == "__main__":
    sys.exit(main())
