#!/usr/bin/env python3
"""Keep the resident image inside the tested OS-9 map allocation budget."""
import sys
from pathlib import Path
p=Path(sys.argv[1]);data=p.read_bytes();memory=int.from_bytes(data[11:13],'big')
rounded=lambda size:(size+8191)//8192*8192
# Leave $FE00..$FFFF clear in the top-mapped primary module, and reserve a
# whole free DAT slot for linked subroutine code. Data/stack slots stay mapped.
if len(data)>32*1024-512 or rounded(len(data))+rounded(memory)+8192>65536:
    raise SystemExit(f'Resident map budget exceeded: code {len(data)}, data/stack {memory}; reserve an 8 KiB module slot')
print(f'Native resident map verified: {len(data)} code bytes, {memory} data/stack bytes')
