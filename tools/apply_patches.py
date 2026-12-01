#!/usr/bin/env python3
"""Apply RVA byte patches to the unpacked BF1BOT image and rebuild an IDA-loadable PE.
Usage: apply_patches.py <patches.json> [--out-prefix NAME] [--image PATH] [--template PATH] [--out-dir DIR]

Paths default to:
  image    = $BF1BOT_IMAGE    or <repo>/bin/dinput8_unpacked.bin
  template = $BF1BOT_TEMPLATE_PE or <repo>/bin/dinput8_code.pe
  out dir  = $BF1BOT_OUT_DIR  or <repo>/build
Patch entry: {"rva":"0x11CE54","expect":"F3 44 ...","bytes":"F3 44 ...","why":"..."}
'??' wildcards allowed in expect (skip compare) and in bytes (keep original byte).
"""
import json, sys, struct, os

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMG = os.path.join(BASE, "bin", "dinput8_unpacked.bin")
TEMPLATE = os.path.join(BASE, "bin", "dinput8_code.pe")

def parse(s, allow_wild=True):
    out = []
    for tok in s.replace(",", " ").split():
        if tok == "??":
            out.append(None)
        else:
            out.append(int(tok, 16))
    return out

def main():
    pj = sys.argv[1]
    prefix = "patched"
    if "--out-prefix" in sys.argv:
        prefix = sys.argv[sys.argv.index("--out-prefix") + 1]
    img = bytearray(open(IMG, "rb").read())
    # pad so that scratch RVAs (e.g. 0x71CC000) can be addressed; the enormous
    # zero region of section 3 is committed at runtime, so writing there is valid.
    if len(img) < 0x7200000:
        img.extend(b"\x00" * (0x7200000 - len(img)))
    spec = json.load(open(pj, encoding="utf-8"))
    ok = 0; bad = 0
    for p in spec.get("patches", []):
        rva = int(p["rva"], 16)
        exp = parse(p.get("expect", ""))
        new = parse(p.get("bytes", ""))
        if len(exp) != len(new) or not new:
            print(f"BAD LENGTH 0x{rva:X} expect={len(exp)} bytes={len(new)}"); bad += 1; continue
        cur = bytes(img[rva:rva+len(new)])
        mism = [i for i in range(len(new)) if exp[i] is not None and cur[i] != exp[i]]
        if mism:
            print(f"MISMATCH 0x{rva:X} at {mism[:6]} cur={cur.hex(' ')} ({p.get('why','')})"); bad += 1; continue
        for i, v in enumerate(new):
            if v is not None:
                img[rva+i] = v
        ok += 1
    print(f"applied {ok}, failed {bad}")
    if bad:
        sys.exit(1)
    outimg = os.path.join(OUTDIR, f"{prefix}_image.bin")
    open(outimg, "wb").write(bytes(img))
    # Rebuild the two analysis sections, including the mapped text tail.
    disk = open(TEMPLATE, "rb").read()
    pe = struct.unpack_from("<I", disk, 0x3c)[0]
    nsec = struct.unpack_from("<H", disk, pe+6)[0]
    optsize = struct.unpack_from("<H", disk, pe+20)[0]
    opt = pe + 24
    hdr = 0x400
    out = bytearray(disk[:hdr])
    secoff = pe + 24 + optsize
    secs = []
    o = secoff
    for i in range(nsec):
        secs.append([disk[o:o+8], *struct.unpack_from("<IIII", disk, o+8), struct.unpack_from("<I", disk, o+36)[0]])
        o += 40
    keep = [s for s in secs if s[2] < 0x305000 and s[1] > 0]
    pos = hdr
    newhdr = []
    for name, vs, va, rs, ra, ch in keep:
        if va == 0x1000:
            vs = 0x228000 - va  # Include the live .text tail (code and float pool).
        raw = bytes(img[va:va+vs])
        rawsize = (len(raw) + 0x1ff) & ~0x1ff
        newhdr.append((name, vs, va, rawsize, pos, ch))
        out += raw + b"\x00" * (rawsize - len(raw))
        pos += rawsize
    struct.pack_into("<H", out, pe+6, len(newhdr))
    struct.pack_into("<I", out, opt+16, 0x1000)
    struct.pack_into("<I", out, opt+56, 0x305000)
    struct.pack_into("<I", out, opt+60, hdr)
    for i in range(16):
        struct.pack_into("<II", out, opt+112+i*8, 0, 0)
    for i, (name, vs, va, rawsize, newoff, ch) in enumerate(newhdr):
        o = secoff + i*40
        out[o:o+8] = name.ljust(8, b"\x00")
        struct.pack_into("<IIII", out, o+8, vs, va, rawsize, newoff)
        struct.pack_into("<I", out, o+36, ch)
    outpe = os.path.join(OUTDIR, f"{prefix}_code.pe")
    open(outpe, "wb").write(bytes(out))
    print("wrote", outpe, len(out), "and", outimg)

main()
