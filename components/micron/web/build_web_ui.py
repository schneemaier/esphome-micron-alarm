#!/usr/bin/env python3
"""Compress components/micron/web/micron_ui.js into PROGMEM C++ header micron_web_ui.h."""

import gzip
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SRC = ROOT / "micron_ui.js"
DST = ROOT.parent / "micron_web_ui.h"


def main() -> None:
    raw = SRC.read_bytes()
    gz = gzip.compress(raw, compresslevel=9, mtime=0)

    lines = [
        "#pragma once",
        "// Auto-generated from components/micron/web/micron_ui.js by components/micron/web/build_web_ui.py.",
        "// Do not edit by hand; edit web/micron_ui.js and re-run build_web_ui.py.",
        f"// Raw size: {len(raw)} bytes, Gzip size: {len(gz)} bytes",
        "#include <cstddef>",
        "#include <cstdint>",
        "#include \"esphome/core/progmem.h\"",
        "",
        "namespace esphome {",
        "namespace micron {",
        "",
        "static const uint8_t MICRON_WEB_INDEX_HTML[] PROGMEM =",
        "    \"<!DOCTYPE html><html><head><meta charset=UTF-8>\"",
        "    \"<meta name=viewport content=\\\"width=device-width,initial-scale=1\\\">\"",
        "    \"<link rel=icon href=data:><title>Micron MX-900</title></head>\"",
        "    \"<body><esp-app></esp-app><script src=\\\"/micron/ui.js\\\"></script></body></html>\";",
        "static constexpr size_t MICRON_WEB_INDEX_HTML_SIZE = sizeof(MICRON_WEB_INDEX_HTML) - 1;",
        "",
        f"static constexpr size_t MICRON_WEB_UI_JS_GZ_SIZE = {len(gz)};",
        "static const uint8_t MICRON_WEB_UI_JS_GZ[] PROGMEM = {",
    ]

    for i in range(0, len(gz), 16):
        chunk = ", ".join(f"0x{b:02x}" for b in gz[i : i + 16])
        lines.append(f"    {chunk},")

    lines.extend(
        [
            "};",
            "",
            "}  // namespace micron",
            "}  // namespace esphome",
            "",
        ]
    )

    DST.write_text("\n".join(lines), encoding="utf-8")
    print(f"Generated {DST.name}: raw={len(raw)} B -> gzip={len(gz)} B ({len(gz)/1024:.2f} KB)")


if __name__ == "__main__":
    main()
