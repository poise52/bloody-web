#!/usr/bin/env bash
# Enforces 1-3 line English top-of-file // header comments and zero inline comments in code files.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

python3 - "$@" <<'PY'
import os
import re
import sys

EXTS = {".blood", ".h", ".c", ".m"}
SKIP_DIRS = {".git", ".blood", "build", "dist", "node_modules", "target"}

def collect_files(args):
    if args:
        return [p for p in args if os.path.isfile(p) and os.path.splitext(p)[1] in EXTS]
    out = []
    for root, dirs, files in os.walk("."):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for f in sorted(files):
            if os.path.splitext(f)[1] in EXTS:
                out.append(os.path.join(root, f))
    return out

def has_non_english_script(text):
    return bool(re.search(r"[\u0400-\u04FF\u4E00-\u9FFF\u3040-\u30FF]", text))

def check_file(path):
    errors = []
    with open(path, "r", encoding="utf-8") as fh:
        lines = fh.readlines()
    if not lines:
        return [f"{path}: empty file"]

    header_end = 0
    while header_end < len(lines) and lines[header_end].startswith("//"):
        if has_non_english_script(lines[header_end]):
            errors.append(f"{path}:{header_end + 1}: header comment must be English only")
        header_end += 1

    if header_end == 0:
        errors.append(f"{path}:1: missing 1-3 line top '//' English header comment")
    elif header_end > 3:
        errors.append(f"{path}:4: top header comment exceeds 3 lines ({header_end} lines)")

    in_triple = False
    for idx in range(header_end, len(lines)):
        line = lines[idx]
        line_no = idx + 1
        i = 0
        n = len(line)
        in_str = False
        in_char = False
        while i < n:
            ch = line[i]
            nxt = line[i + 1] if i + 1 < n else ""
            if in_triple:
                if line[i:i + 3] == '"""':
                    in_triple = False
                    i += 3
                    continue
                i += 1
                continue
            if in_str:
                if ch == "\\":
                    i += 2
                    continue
                if ch == '"':
                    in_str = False
                i += 1
                continue
            if in_char:
                if ch == "\\":
                    i += 2
                    continue
                if ch == "'":
                    in_char = False
                i += 1
                continue
            if line[i:i + 3] == '"""':
                in_triple = True
                i += 3
                continue
            if ch == '"':
                in_str = True
                i += 1
                continue
            if ch == "'":
                in_char = True
                i += 1
                continue
            if ch == "/" and nxt == "/":
                errors.append(f"{path}:{line_no}: inline '//' comment forbidden outside 1-3 line file header")
                break
            if ch == "/" and nxt == "*":
                errors.append(f"{path}:{line_no}: block '/*' comment forbidden")
                break
            i += 1

    return errors

files = collect_files(sys.argv[1:])
all_errors = []
for path in files:
    all_errors.extend(check_file(path))

if all_errors:
    for err in all_errors:
        print(err, file=sys.stderr)
    sys.exit(1)

print(f"comment-policy ok ({len(files)} files checked)")
PY
