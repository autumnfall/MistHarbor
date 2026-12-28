#!/usr/bin/env python3
"""Bundle the compiled game as a standalone, local-file-safe page."""
import base64
import html
import sys
from pathlib import Path

source = Path("platform/web/index.html").read_text(encoding="utf-8")
icon = base64.b64encode(Path("platform/web/icon.png").read_bytes()).decode("ascii")
payload = base64.b64encode(Path("build/game.wasm").read_bytes()).decode("ascii")
licenses = "\n\n".join(
    f"{p}\n{p.read_text(encoding='utf-8')}" for p in sorted(Path("licenses/font").rglob("*.txt"))
)
dest = Path(sys.argv[1]) if len(sys.argv)>1 else Path("exports/MistHarbor.html")
dest.parent.mkdir(parents=True,exist_ok=True)
dest.write_text(source.replace("__ICON__", icon).replace("__WASM__", payload).replace("__LICENSES__", html.escape(licenses)), encoding="utf-8")
print(f"{dest}  {dest.stat().st_size:,} bytes")
