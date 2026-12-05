"""Generate flash-resident web assets in the environment's build directory."""
from pathlib import Path

Import("env")

source = Path(env.subst("$PROJECT_DIR")) / "src" / "web" / "public"
output = Path(env.subst("$BUILD_DIR")) / "generated"
output.mkdir(parents=True, exist_ok=True)
header = output / "web_assets.generated.h"
parts = ["#pragma once\n#include <Arduino.h>\nnamespace WebAssets {\n"]
for name, filename in (("index", "index.html"), ("style", "assets/css/style.css"), ("app", "assets/js/app.js")):
    data = (source / filename).read_bytes()
    if b"\x00" in data:
        raise ValueError(f"Unexpected NUL in {filename}")
    parts.append(f"static const char {name}[] PROGMEM = {{\n")
    for offset in range(0, len(data), 16):
        parts.append("  " + ", ".join(str(b) for b in data[offset:offset + 16]) + ",\n")
    parts.append("  0\n};\n")
parts.append("}\n")
content = "".join(parts)
if not header.exists() or header.read_text(encoding="utf-8") != content:
    header.write_text(content, encoding="utf-8")
env.Append(CPPPATH=[str(output)])
