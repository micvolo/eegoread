#!/usr/bin/env python3
"""Firmware size report: app partition, static RAM, biggest groups and symbols.

Usage: size.py ELF BIN NM [TOP]
Prints a delta against the previous run (stored next to the ELF).
"""
import json
import re
import subprocess
import sys
from pathlib import Path

APP_PARTITION = 0x640000  # partitions.csv app0
DRAM = 327680             # ESP32-S3 internal data RAM reported by PlatformIO

GROUPS = [
    ("fonts", re.compile(r"(Bitmaps|Glyphs|Intervals|_font)", re.I)),
    ("hyphenation", re.compile(r"_trie_data$")),
    ("i18n", re.compile(r"^i18n_strings::")),
    ("web pages", re.compile(r"(Html|Js|Css)$")),
    ("touch firmware", re.compile(r"GSL_FIRMWARE")),
]


def main():
    elf, binf, nm = sys.argv[1:4]
    top = int(sys.argv[4]) if len(sys.argv) > 4 else 20
    out = subprocess.run([nm, "-S", "--size-sort", "-C", elf], capture_output=True, text=True, check=True).stdout
    syms = []
    for line in out.splitlines():
        p = line.split(None, 3)
        if len(p) == 4:
            syms.append((int(p[1], 16), p[2], p[3]))
    syms.sort(reverse=True)

    sec = subprocess.run([nm.replace("-nm", "-size"), "-A", elf], capture_output=True, text=True, check=True).stdout
    sizes = {p[0]: int(p[1]) for p in (l.split() for l in sec.splitlines()) if len(p) >= 2 and p[1].isdigit()}

    cur = {
        "app": Path(binf).stat().st_size,
        "text": sizes.get(".flash.text", 0),
        "rodata": sizes.get(".flash.rodata", 0),
        "ram": sizes.get(".dram0.data", 0) + sizes.get(".dram0.bss", 0),
    }
    groups = {name: 0 for name, _ in GROUPS}
    for s, _, n in syms:
        for name, rx in GROUPS:
            if rx.search(n):
                groups[name] += s
                break
    cur.update({f"group:{k}": v for k, v in groups.items()})

    last_file = Path(elf).with_name("size.last.json")
    prev = json.loads(last_file.read_text()) if last_file.exists() else {}
    last_file.write_text(json.dumps(cur))

    def row(label, key, total=None):
        v = cur[key]
        d = v - prev[key] if key in prev else 0
        pct = f"  {100 * v / total:4.1f}%" if total else ""
        delta = f"  {d:+,d}" if d else ""
        print(f"  {label:<16}{v / 1024:9,.0f} KB{pct}{delta}")

    print("eego_a4 firmware")
    row("app image", "app", APP_PARTITION)
    row("code", "text")
    row("rodata", "rodata")
    row("static RAM", "ram", DRAM)
    print("largest groups")
    for k in groups:
        row(k, f"group:{k}")
    print(f"top {top} symbols")
    for s, _, n in syms[:top]:
        print(f"  {s / 1024:7,.0f} KB  {n[:80]}")


if __name__ == "__main__":
    main()
