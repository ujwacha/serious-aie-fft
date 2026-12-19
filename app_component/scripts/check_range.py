#!/usr/bin/env python3
"""Print the same range-cube fingerprint the bare-metal app prints.

Run this on ``tb/work/mm_range.txt`` from a csim run and compare with the
``RANGE_HASH=`` / ``RANGE_NONZERO=`` lines the PS app writes to the QEMU UART.

The app hashes the 524288 range words (seq 0) in DDR order, little endian, so
this reads the text dump in the same order and packs ``r | i << 16``.
"""

import pathlib
import struct
import sys

FNV_OFFSET = 0xCBF29CE484222325
FNV_PRIME = 0x100000001B3
MASK64 = (1 << 64) - 1

RANGE_WORDS = 2048 * 256


def main() -> int:
    path = pathlib.Path(
        sys.argv[1]
        if len(sys.argv) > 1
        else "central-controller-element/tb/work/mm_range.txt"
    )
    words = []
    with path.open("r", encoding="ascii") as f:
        for line in f:
            parts = line.split()
            if len(parts) != 2:
                continue
            r = int(parts[0]) & 0xFFFF
            i = int(parts[1]) & 0xFFFF
            words.append(r | (i << 16))

    if len(words) < RANGE_WORDS:
        print(f"check_range: {path} has {len(words)} words, need {RANGE_WORDS}")
        return 1

    h = FNV_OFFSET
    nonzero = 0
    for w in words[:RANGE_WORDS]:
        if w:
            nonzero += 1
        h ^= w
        h = (h * FNV_PRIME) & MASK64

    print(f"RANGE_NONZERO={nonzero}")
    print(f"RANGE_HASH=0x{h:016x}")
    first = " ".join(f"0x{w:08x}" for w in words[:16])
    print(f"RANGE_FIRST16={first}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
