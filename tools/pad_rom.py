#!/usr/bin/env python3
"""Pad an SNES ROM dump to a size the patch can use.

Battle Tycoon: Flash Hiders SFX is a 24 Mbit (3,145,728 byte) HiROM cartridge,
but the Chinese patches write into 0x300000-0x3FFFFF, so the target file must
be 4,194,304 bytes (4 MiB).

  python3 pad_rom.py <in.sfc> <out.sfc> [--fill 0x00] [--size 4194304]

The fill byte matters: SNES HiROM mirrors banks beyond the physical chip, so
the padding of a real dump is whatever the dump used. Use --fill to match your
dump (0xFF is common for No-Intro-style dumps, 0x00 for trimmed rips).
"""
import argparse
import sys


def main() -> None:
    ap = argparse.ArgumentParser(description="Pad an SNES ROM to 4 MiB")
    ap.add_argument('src')
    ap.add_argument('dst')
    ap.add_argument('--size', type=int, default=4194304,
                    help='target size in bytes (default 4194304 = 4 MiB)')
    ap.add_argument('--fill', type=lambda s: int(s, 0), default=0x00,
                    help='fill byte for the padding (default 0x00)')
    args = ap.parse_args()

    data = open(args.src, 'rb').read()
    print(f"source : {args.src} ({len(data)} bytes)")
    if len(data) == args.size:
        print("already the target size - copying as-is")
        open(args.dst, 'wb').write(data)
        print(f"output : {args.dst}")
        return
    if len(data) > args.size:
        sys.exit(f"source is larger than the target size ({len(data)} > {args.size})")

    pad = bytes([args.fill]) * (args.size - len(data))
    open(args.dst, 'wb').write(data + pad)
    print(f"padded : +{len(pad)} bytes of 0x{args.fill:02X}")
    print(f"output : {args.dst} ({args.size} bytes)")


if __name__ == '__main__':
    main()
