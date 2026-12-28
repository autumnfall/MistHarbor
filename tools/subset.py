#!/usr/bin/env python3
"""Extract only glyphs referenced by the C++ UI, with their original metrics."""
import pathlib
import re
import sys

src = pathlib.Path(__file__).resolve().parents[1] / "src"
chars = set(range(32, 127))
for pattern in ("*.cpp", "*.hpp"):
    for p in src.glob(pattern):
        chars.update(ord(c) for c in p.read_text(encoding="utf-8") if ord(c) > 127)
data = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8")
entries = {}
for block in data.split("STARTCHAR ")[1:]:
    n = int(re.search(r"ENCODING (-?\d+)", block)[1])
    if n not in chars:
        continue
    advance = int(re.search(r"DWIDTH (\d+)", block)[1])
    w, h, x, y = map(int, re.search(r"BBX (.*)", block)[1].split())
    bitmap = [0] * 12
    for j, row in enumerate(block.split("BITMAP\n")[1].splitlines()[:h]):
        line = 10 - y - h + j
        if 0 <= line < 12:
            bits = int(row, 16) << 16
            bitmap[line] = (bits >> (len(row) * 4 + x)) & 0xffff
    entries[n] = f'{{{n},{advance},{{' + ','.join(hex(v) if v else '0' for v in bitmap) + '}}'
missing = chars - entries.keys()
if missing:
    sys.exit("Missing glyphs " + "".join(chr(c) for c in sorted(missing)))
out = src / "glyphs.inc"
content = "// Subset of Fusion Pixel 12px. See ../licenses/font/OFL.txt.\n" + ",\n".join(entries[n] for n in sorted(chars)) + "\n"
if not out.exists() or content != out.read_text(encoding="utf-8"):
    out.write_text(content, encoding="utf-8")
print(f"{len(chars)} glyphs")
