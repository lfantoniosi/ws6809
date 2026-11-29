#!/usr/bin/env python3
"""Wrap a linked position-independent WS component as an OS-9 subroutine."""
import re
import sys
from pathlib import Path

source, destination, link_map = map(Path, sys.argv[1:])
body = source.read_bytes()
assert body[:6] == b'WS69\0\1'
for section,length in re.findall(r'Section: (\w+) .*length ([0-9A-F]+)',link_map.read_text()):
    if section in ['bss','rwdata'] and int(length,16):
        raise SystemExit('Module has private global data: '+str(source))
name = bytearray(destination.name.encode('ascii'))
name[-1] |= 0x80
size = 13 + len(name) + 1 + len(body) + 3
assert size <= 8192, (destination, size)
header = bytearray(b'\x87\xcd' + size.to_bytes(2, 'big') + b'\0\x0d\x21\x81\0')
header[8] = 0xff
for byte in header[:8]: header[8] ^= byte
header += (13 + len(name) + 1 + 6).to_bytes(2, 'big') + b'\0\0'
module = header + name + b'\x01' + body
crc = 0xffffff
for byte in module:
    crc ^= byte << 16
    for _ in range(8):
        crc = (crc << 1) ^ (0x800063 if crc & 0x800000 else 0)
        crc &= 0xffffff
module += (crc ^ 0xffffff).to_bytes(3, 'big')
destination.write_bytes(module)
print(f'Native OS-9 subroutine: {destination.name}, {size} bytes')
