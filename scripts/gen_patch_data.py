#!/usr/bin/env python3
"""Regenerate src/patch_data.h from the bundled IPS patches.

The executable carries all three translation patches so the player only needs
the original cartridge image: the picker applies the chosen patch at run time.
This script turns patches/*.ips into a C header.

Usage:  python3 scripts/gen_patch_data.py
"""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

PATCHES = [
    ("Battle_Tycoon_SFX_ZH-TW_v1.7.ips", "kIpsZhTw"),
    ("Battle_Tycoon_SFX_ZH-CN_v1.0.ips", "kIpsZhCn"),
    ("Battle_Tycoon_SFX_ZH-HK_v1.0.ips", "kIpsZhHk"),
]


def emit(path, name):
    data = open(path, "rb").read()
    lines = [
        "/* Auto-generated from %s - do not hand-edit." % os.path.basename(path),
        " * Regenerate with scripts/gen_patch_data.py.",
        " */",
        "#pragma once",
        "",
        "static const unsigned char %s[] = {" % name,
    ]
    for i in range(0, len(data), 16):
        lines.append("  " + ", ".join("0x%02x" % b for b in data[i:i + 16]) + ",")
    lines.append("};")
    lines.append("static const unsigned long %sLen = %dUL;" % (name, len(data)))
    lines.append("")
    return "\n".join(lines)


def main():
    out = os.path.join(ROOT, "src", "patch_data.h")
    parts = []
    for fname, symbol in PATCHES:
        path = os.path.join(ROOT, "patches", fname)
        if not os.path.exists(path):
            raise SystemExit("missing patch: %s" % path)
        parts.append(emit(path, symbol))
    with open(out, "w", encoding="utf-8") as f:
        f.write("\n".join(parts))
    print("wrote %s (%d bytes)" % (out, os.path.getsize(out)))


if __name__ == "__main__":
    main()
