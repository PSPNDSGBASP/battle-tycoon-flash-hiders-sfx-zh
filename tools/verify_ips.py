#!/usr/bin/env python3
"""Verify that every IPS record is present in a patched file (byte-exact)."""
import struct
import sys


def records(patch: bytes):
    i = 5
    while patch[i:i + 3] != b'EOF':
        off = struct.unpack('>I', b'\x00' + patch[i:i + 3])[0]
        i += 3
        size = struct.unpack('>H', patch[i:i + 2])[0]
        i += 2
        if size == 0:
            run = struct.unpack('>I', b'\x00' + patch[i:i + 3])[0]
            i += 3
            data = patch[i:i + 1] * run
            i += 1
        else:
            data = patch[i:i + size]
            i += size
        yield off, data


def main() -> None:
    patch = open(sys.argv[1], 'rb').read()
    target = open(sys.argv[2], 'rb').read()
    ok = True
    n = 0
    for off, data in records(patch):
        if target[off:off + len(data)] != data:
            ok = False
            print(f"MISMATCH @0x{off:08X}")
        n += 1
    print(f"re-verified {n} records -> {'ALL MATCH ✅' if ok else 'FAILED ❌'}")
    print(f"target size: {len(target)} bytes")
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
