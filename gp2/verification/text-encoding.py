#!/usr/bin/env python3
"""Every text file the launcher, importers and GPed use names its encoding.

Without one, Python on Windows uses the computer's own code page. The font map
then reads wrongly and the first mission import stops, unless Python was started
with -X utf8. This check reads the sources and needs no game files.
"""
import ast
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
GTK = {"window.py", "workspace.py"}  # the earlier interface, Linux only
FILES = [ROOT / "play", ROOT / "GPed", ROOT / "pal_disc.py",
         *(p for p in (ROOT / "editor").glob("*.py") if p.name not in GTK),
         *(p for p in (ROOT / "native/mission").glob("*.py")
           if not p.stem.endswith(("_verify", "_catalog", "_check")))]


def missing(call):
    name = getattr(call.func, "attr", getattr(call.func, "id", ""))
    names = {keyword.arg for keyword in call.keywords}
    if "encoding" in names or None in names:
        return False
    first = call.args[0].value if call.args and isinstance(call.args[0], ast.Constant) else ""
    if name == "read_text":
        return not call.args
    if name == "write_text":
        return len(call.args) < 2
    if name == "NamedTemporaryFile":
        return first == "w"
    return name in ("run", "Popen", "check_output") and "text" in names


found = []
for path in sorted(FILES):
    for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
        if isinstance(node, ast.Call) and missing(node):
            found.append(f"{path.relative_to(ROOT).as_posix()}:{node.lineno}: {ast.unparse(node)[:100]}")
layout = json.loads((ROOT / "assets/fonts/pal-layout.json").read_text(encoding="utf-8"))
cells = [(letters, xs) for rows in layout.values() for _, _, _, letters, xs, _ in rows]
assert all(len(letters) == len(xs) for letters, xs in cells)
print(*found, sep="\n")
print(f"{len(FILES)} files, {len(found)} without an encoding")
sys.exit(bool(found))
