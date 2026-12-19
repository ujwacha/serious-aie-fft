#!/usr/bin/env python3
"""Compute the hw_emu PS-app fingerprints from the csim reference cubes.

The PS app walks the cube as little-endian uint32 words and reports
NONZERO + FNV-1a-64.  The kernel stores cint16 as ap_uint<32>; this prints
both plausible packings so the emulator output can be matched to one.
"""
import sys
from pathlib import Path

FNV_OFF = 0xCBF29CE484222325
FNV_PRIME = 0x100000001B3
MASK = 0xFFFFFFFFFFFFFFFF


def fnv1a64(buf: bytes) -> int:
    h = FNV_OFF
    for b in buf:
        h ^= b
        h = (h * FNV_PRIME) & MASK
    return h


def load(path: Path):
    re = []
    im = []
    for line in path.read_text().splitlines():
        f = line.split()
        re.append(int(f[0]) & 0xFFFF)
        im.append(int(f[1]) & 0xFFFF)
    return re, im


def report(name: str, path: Path) -> None:
    re, im = load(path)
    for packing, word in (
        ("r_lo_i_hi", lambda r, i: (i << 16) | r),
        ("i_lo_r_hi", lambda r, i: (r << 16) | i),
    ):
        words = [word(r, i) for r, i in zip(re, im)]
        buf = b"".join(w.to_bytes(4, "little") for w in words)
        nz = sum(1 for w in words if w)
        h = fnv1a64(buf)
        print(f"{name} {packing}: NONZERO={nz} HASH=0x{h:016x}")
        print(f"  FIRST16=" + " ".join(f"0x{w:08x}" for w in words[:16]))


work = Path(sys.argv[1] if len(sys.argv) > 1 else "work")
report("RANGE", work / "mm_range.txt")
report("DOPPLER", work / "mm_doppler.txt")
