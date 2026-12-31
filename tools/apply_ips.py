#!/usr/bin/env python3
"""Apply an IPS patch to a ROM/binary.

Usage:
  python3 apply_ips.py <patch.ips> <input.bin> [-o output.bin]

Rules:
  - The input file is NEVER modified unless -o is omitted AND --inplace is given.
  - IPS records: 3-byte big-endian offset, 2-byte big-endian length.
    length == 0 -> RLE run: 3-byte big-endian count + 1 byte value.
  - "EOF" terminates the patch.
"""
import argparse
import os
import struct
import sys


def apply_ips(patch: bytes, base: bytearray) -> tuple[bytearray, int]:
    if patch[:5] != b'PATCH':
        raise SystemExit("not an IPS patch (missing 'PATCH' magic)")
    i = 5
    records = 0
    while True:
        if patch[i:i + 3] == b'EOF':
            i += 3
            break
        if i + 5 > len(patch):
            raise SystemExit("truncated IPS: ran out of data")
        off = struct.unpack('>I', b'\x00' + patch[i:i + 3])[0]
        i += 3
        size = struct.unpack('>H', patch[i:i + 2])[0]
        i += 2
        if size == 0:
            run = struct.unpack('>I', b'\x00' + patch[i:i + 3])[0]
            i += 3
            val = patch[i:i + 1]
            i += 1
            data = val * run
        else:
            data = patch[i:i + size]
            i += size
        end = off + len(data)
        if end > len(base):
            base.extend(b'\x00' * (end - len(base)))
        base[off:end] = data
        records += 1
    return base, records


def main() -> None:
    ap = argparse.ArgumentParser(description="Apply an IPS patch")
    ap.add_argument('patch')
    ap.add_argument('input')
    ap.add_argument('-o', '--output', help='output file (default: <input>.ips-applied)')
    ap.add_argument('--inplace', action='store_true', help='overwrite the input file')
    args = ap.parse_args()

    patch = open(args.patch, 'rb').read()
    base = bytearray(open(args.input, 'rb').read())
    before = len(base)
    out, records = apply_ips(patch, base)

    if args.inplace:
        dest = args.input
    elif args.output:
        dest = args.output
    else:
        dest = args.input + '.ips-applied'

    with open(dest, 'wb') as f:
        f.write(out)
    print(f"applied {records} records -> {dest}")
    print(f"size: {before} -> {len(out)} bytes")


if __name__ == '__main__':
    main()
