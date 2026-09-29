#!/usr/bin/env python3
"""Extract a legacy Android boot image without mounting production storage."""

import argparse
import json
import struct
from pathlib import Path


parser = argparse.ArgumentParser()
parser.add_argument("image", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()

raw = args.image.read_bytes()
assert raw[:8] == b"ANDROID!", "not an Android boot image"
fields = struct.unpack_from("<10I", raw, 8)
kernel_size, kernel_addr, ramdisk_size, ramdisk_addr = fields[:4]
second_size, second_addr, tags_addr, page_size, dt_size, _ = fields[4:]
assert page_size >= 512 and page_size & (page_size - 1) == 0


def align(value: int) -> int:
    return (value + page_size - 1) & -page_size


kernel_offset = page_size
ramdisk_offset = kernel_offset + align(kernel_size)
second_offset = ramdisk_offset + align(ramdisk_size)
dt_offset = second_offset + align(second_size)
assert dt_offset + dt_size <= len(raw), "truncated Android boot image"

args.output.mkdir(parents=True, exist_ok=False)
parts = {
    "kernel": raw[kernel_offset:kernel_offset + kernel_size],
    "ramdisk.gz": raw[ramdisk_offset:ramdisk_offset + ramdisk_size],
}
if second_size:
    parts["second"] = raw[second_offset:second_offset + second_size]
if dt_size:
    parts["dt"] = raw[dt_offset:dt_offset + dt_size]
for name, content in parts.items():
    (args.output / name).write_bytes(content)

name = raw[48:64].split(b"\0", 1)[0].decode("ascii", "replace")
cmdline = (raw[64:576] + raw[608:1632]).split(b"\0", 1)[0].decode(
    "ascii", "replace"
)
metadata = {
    "kernel_size": kernel_size,
    "kernel_addr": f"0x{kernel_addr:08x}",
    "ramdisk_size": ramdisk_size,
    "ramdisk_addr": f"0x{ramdisk_addr:08x}",
    "second_size": second_size,
    "second_addr": f"0x{second_addr:08x}",
    "tags_addr": f"0x{tags_addr:08x}",
    "page_size": page_size,
    "dt_size": dt_size,
    "name": name,
    "cmdline": cmdline,
}
(args.output / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n")
print(json.dumps(metadata, indent=2))
