#!/usr/bin/env python3
"""Régénère src/manifest_json.h à partir de manifest.json.

À relancer après toute modification de manifest.json, afin que
`bin/traitimg-m10 --list` reste identique au fichier (cahier des charges §3.6).
Outil de développement uniquement : le binaire livré est en C pur.
"""
import json, pathlib

root = pathlib.Path(__file__).resolve().parent
text = (root / "manifest.json").read_text(encoding="utf-8")
json.loads(text)  # refuse un manifeste invalide
if not text.endswith("\n"):
    text += "\n"

lines = []
for line in text.splitlines(keepends=True):
    esc = line.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
    lines.append(f'    "{esc}"')
header = ("/* GÉNÉRÉ par gen_manifest_h.py depuis manifest.json — ne pas éditer à la main. */\n"
          "#ifndef M10_MANIFEST_JSON_H\n#define M10_MANIFEST_JSON_H\n\n"
          "static const char MANIFEST_JSON[] =\n" + "\n".join(lines) + ";\n\n#endif\n")
(root / "src" / "manifest_json.h").write_text(header, encoding="utf-8")
print("OK -> src/manifest_json.h")
