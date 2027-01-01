#!/usr/bin/env python3
"""Find file names that pass through the Windows ANSI code page.

On Windows, std::filesystem::path(std::string) and path::string() convert with
the computer's ANSI code page. The players carry every name as UTF-8, so such a
conversion breaks a folder like "Žluťoučký" or "音" while plain names keep
working. fs::u8path(text) and path.u8string() are the correct pair.

    python windows-path-text.py BUILD [BUILD ...]

Each BUILD holds a compile_commands.json from the LLVM-MinGW toolchain. The
check compiles nothing: it lays a copy of libc++'s path.h over the real one, in
which those conversions are marked, and asks the compiler for a syntax check of
every C++ file. It exits 1 if anything is marked. Text built on the spot, such
as folder/(std::to_string(id)+".bin"), is accepted because it is plain ASCII.
"""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

NOTE = "ANSI file name"
MARK = f'[[deprecated("{NOTE}")]] '
CONSTRUCTOR = "path(const _Source& __src, format = format::auto_format)"
MARKED = """
  template <class _Ch, class = __enable_if_t<is_same<__remove_const_t<_Ch>, char>::value> >
  %s_LIBCPP_HIDE_FROM_ABI path(_Ch* const& __s, format = format::auto_format) : path(string_type()) { (void)__s; }
  _LIBCPP_HIDE_FROM_ABI path(std::string&& __s, format = format::auto_format) : path(__s.begin(), __s.end()) {}
  %s_LIBCPP_HIDE_FROM_ABI path(const std::string& __s, format = format::auto_format) : path(__s.begin(), __s.end()) {}
  %s_LIBCPP_HIDE_FROM_ABI path& operator=(const std::string& __s) { return *this = path(__s.begin(), __s.end()); }
  %s_LIBCPP_HIDE_FROM_ABI path& operator/=(const std::string& __s) { return *this /= path(__s.begin(), __s.end()); }
  %s_LIBCPP_HIDE_FROM_ABI path& operator+=(const std::string& __s) { return *this += path(__s.begin(), __s.end()); }
""" % ((MARK,) * 5)


def marked_header(text):
    at = text.rindex("  template <class _Source", 0, text.index(CONSTRUCTOR))
    text = text[:at] + MARKED + text[at:]
    for name in ("string", "generic_string"):
        plain = f"_LIBCPP_HIDE_FROM_ABI std::string {name}() const {{ return {name}<char>(); }}"
        if text.count(plain) != 1:
            raise SystemExit(f"Unfamiliar libc++ path.h: cannot mark {name}()")
        text = text.replace(plain, MARK + plain)
    return text


def main():
    builds = [Path(b) for b in sys.argv[1:]]
    if not builds:
        raise SystemExit(__doc__)
    entries = {}
    for build in builds:
        for entry in json.loads((build / "compile_commands.json").read_text(encoding="utf-8")):
            source = entry["file"].replace("\\", "/")
            if source.endswith(".cpp") and "/tests/" not in source and "/verification/" not in source:
                entries.setdefault(source, entry)
    if not entries:
        raise SystemExit("No C++ files in those builds")
    compiler = Path(re.match(r'"?([^"]+?\.exe)', next(iter(entries.values()))["command"]).group(1))
    header = compiler.parent.parent / "include/c++/v1/__filesystem/path.h"
    with tempfile.TemporaryDirectory(prefix="woj-path-text-") as temporary:
        copy, overlay = Path(temporary) / "path.h", Path(temporary) / "overlay.yaml"
        copy.write_text(marked_header(header.read_text(encoding="utf-8")), encoding="utf-8")
        overlay.write_text(json.dumps({"version": 0, "case-sensitive": "false", "roots": [
            {"type": "file", "name": str(header), "external-contents": str(copy)}]}), encoding="utf-8")

        def check(item):
            source, entry = item
            command = re.sub(r" -o \S+", "", entry["command"]).replace(" -c ", " ")
            command += f' -fsyntax-only -Wno-everything -Wdeprecated-declarations -ivfsoverlay "{overlay}"'
            result = subprocess.run(command, cwd=entry["directory"], capture_output=True, text=True,
                                    encoding="utf-8", errors="replace")
            return source, result.returncode, result.stderr.splitlines()

        found, failed = set(), []
        with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
            for source, code, lines in pool.map(check, entries.items()):
                if code:
                    failed.append((source, next((line for line in lines if "error" in line), "")))
                for number, line in enumerate(lines):
                    if "warning:" in line and NOTE in line:
                        code_line = lines[number + 1].split("|", 1)[-1].strip() if number + 1 < len(lines) else ""
                        found.add((line.split(": warning")[0].replace("\\", "/"), code_line[:140]))
    for where, text in sorted(found):
        print(f"{where}: {text}")
    for source, error in failed:
        print(f"could not check {source}: {error}")
    print(f"{len(entries)} C++ files, {len(found)} ANSI file names, {len(failed)} files not checked")
    return 1 if found or failed else 0


if __name__ == "__main__":
    sys.exit(main())
