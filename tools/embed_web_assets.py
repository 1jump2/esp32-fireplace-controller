"""Embed the public document tree into firmware flash."""
from pathlib import Path
import json

Import("env")
source = Path(env.subst("$PROJECT_DIR")) / "src" / "web" / "public"
output = Path(env.subst("$BUILD_DIR")) / "generated"
output.mkdir(parents=True, exist_ok=True)
header = output / "web_assets.generated.h"
mime = {".html": "text/html; charset=utf-8", ".css": "text/css; charset=utf-8",
        ".js": "application/javascript; charset=utf-8", ".svg": "image/svg+xml",
        ".png": "image/png", ".ico": "image/x-icon", ".json": "application/json"}
parts = ["#pragma once\n#include <Arduino.h>\nnamespace WebAssets {\n"]
entries = []
template = source.parent / "templates" / "index.html.tpl"
data = template.read_bytes()
parts.append("static const uint8_t indexTemplate[] PROGMEM = {" + ", ".join(str(b) for b in data) + ", 0};\n")
for path in sorted(source.rglob("*")):
    if not path.is_file():
        continue
    relative = path.relative_to(source)
    if any(part.startswith(".") for part in relative.parts):
        continue
    if path.is_symlink() or path.suffix.lower() not in mime:
        raise ValueError(f"Unsupported public asset: {relative}")
    route = "/" + relative.as_posix()
    name = f"asset_{len(entries)}"
    data = path.read_bytes()
    parts.append(f"static const uint8_t {name}[] PROGMEM = {{\n")
    for offset in range(0, len(data), 16):
        parts.append("  " + ", ".join(str(b) for b in data[offset:offset + 16]) + ",\n")
    parts.append("  0\n};\n")
    entries.append(f"  {{{json.dumps(route)}, {json.dumps(mime[path.suffix.lower()])}, {name}, {len(data)}}},\n")
parts.append("struct Asset { const char* route; const char* mime; const uint8_t* data; size_t length; };\n")
parts.append("static const Asset assets[] = {\n" + "".join(entries) + "};\n}\n")
content = "".join(parts)
if not header.exists() or header.read_text(encoding="utf-8") != content:
    header.write_text(content, encoding="utf-8")
env.Append(CPPPATH=[str(output)])
