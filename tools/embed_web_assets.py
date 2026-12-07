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
setup_template = source.parent / "templates" / "setup.html.tpl"
parts.append("static const uint8_t setupTemplate[] PROGMEM = {" + ", ".join(str(b) for b in setup_template.read_bytes()) + ", 0};\n")
settings_template = source.parent / "templates" / "settings.html.tpl"
parts.append("static const uint8_t settingsTemplate[] PROGMEM = {" + ", ".join(str(b) for b in settings_template.read_bytes()) + ", 0};\n")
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
env.Append(CPPPATH=[str(output), str(source.parent)])

# Discover private language catalogues and validate template coverage.
import re
required = set(re.findall(r"\{\{lang\.([a-z_]+)\}\}", template.read_text(encoding="utf-8")))
required.update(re.findall(r"\{\{lang\.([a-z_]+)\}\}", setup_template.read_text(encoding="utf-8")))
required.update(re.findall(r"\{\{lang\.([a-z_]+)\}\}", settings_template.read_text(encoding="utf-8")))
required.update(("page_unavailable", "setup_invalid", "setup_connecting", "setup_failed", "setup_success"))
required.discard("locale")
def unique_pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"Duplicate language key: {key}")
        result[key] = value
    return result

def cpp_string(value):
    return '"' + ''.join(f"\\{byte:03o}" for byte in value.encode("utf-8")) + '"'

language_parts = ['#pragma once\n#include "template.h"\nnamespace WebLanguages {\n']
catalogues = []
for path in sorted((source.parent / "languages").glob("*.json")):
    locale = path.stem
    if not re.fullmatch(r"[a-z]{2,3}(?:-[A-Za-z0-9]{2,8})*", locale):
        raise ValueError(f"Invalid locale: {locale}")
    values = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_pairs)
    if not isinstance(values, dict) or set(values) != required or any(
        not isinstance(v, str) or not v or "\x00" in v for v in values.values()
    ):
        raise ValueError(f"Invalid or incomplete language catalogue: {path}")
    name = f"catalogue_{len(catalogues)}"
    language_parts.append(f"static const Template::Variable {name}[] = {{\n")
    for key, value in {"locale": locale, **values}.items():
        language_parts.append(f"  {{{cpp_string('lang.' + key)}, {cpp_string(value)}}},\n")
    language_parts.append("};\n")
    catalogues.append(f"  {{{cpp_string(locale)}, {name}, sizeof({name}) / sizeof({name}[0])}},\n")
if not catalogues:
    raise ValueError("No language catalogues")
language_parts.append("struct Catalogue { const char* locale; const Template::Variable* entries; size_t count; };\n")
language_parts.append("static const Catalogue catalogues[] = {\n" + "".join(catalogues) + "};\n}\n")
language_header = output / "web_languages.generated.h"
language_content = "".join(language_parts)
if not language_header.exists() or language_header.read_text(encoding="utf-8") != language_content:
    language_header.write_text(language_content, encoding="utf-8")
