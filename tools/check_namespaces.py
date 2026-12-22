#!/usr/bin/env python3
"""Gate K: namespaces follow docs/namespaces.md.

Scans host src/ and packs/*/src/ (never third_party/ or build/) for named
namespace declarations and fails on:

  - a child of `rig` (rig:: is the flat artist surface; internals are rigkit::<domain>)
  - a root other than `rig` / `rigkit` (no global namespaces in host or pack code)
  - a segment that is not lowercase or camelCase (no PascalCase, no snake_case)
  - an internals namespace spelled anything other than `detail`

`ALLOWED` holds exceptions that are not ours (third-party extension namespaces and
vendored code). Nothing else is exempt.
"""

import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SKIP_DIRS = {"third_party", "build", ".git", "node_modules", "_deps"}
EXTS = (".h", ".hpp", ".cpp", ".cc", ".inl", ".mm")

# Exceptions that are not first-party namespaces: extension points and forward
# declarations of external libraries, and vendored DSP code that keeps its upstream name.
ALLOWED = {
    "spdlog",  # custom sinks extend spdlog::sinks
    "rosic",  # vendored Open303 DSP
    "ableton",  # forward declaration of ableton::Link (Ableton Link library)
    "VarFont",  # forward declarations of the external ImVarFont library
    "ImVarFont",  # stub of the external ImVarFont GL renderer API
}

SEGMENT_RE = re.compile(r"[a-z][a-z0-9]*(?:[A-Z][a-z0-9]*)*")
DETAIL_LIKE_RE = re.compile(r"(?i)(detail|internal|impl)$")
NS_HEAD_RE = re.compile(
    r"(?:^|[\s;}])(?:inline\s+)?namespace\s+([A-Za-z_]\w*(?:\s*::\s*[A-Za-z_]\w*)*)\s*$"
)


def _digit_separator(text, i):
    """True for the quote in 1'000'000. False for a char literal, including L'x' / u8'x'."""
    j = i - 1
    while j >= 0 and (text[j].isalnum() or text[j] in "_'"):
        j -= 1
    token = text[j + 1 : i]
    return bool(token) and token[0].isdigit()


def strip(text):
    """Remove comments, string and char literals, and preprocessor lines (keep newlines)."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            while i < n and text[i] != "\n":
                i += 1
        elif text.startswith("/*", i):
            i += 2
            while i + 1 < n and not text.startswith("*/", i):
                if text[i] == "\n":
                    out.append("\n")
                i += 1
            i += 2
        elif c == "R" and text.startswith('R"', i) and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
            m = re.match(r'R"([^(\s]*)\(', text[i:])
            if not m:
                out.append(c)
                i += 1
                continue
            end = ")" + m.group(1) + '"'
            j = text.find(end, i + len(m.group(0)))
            j = n if j < 0 else j
            out.append("\n" * text[i:j].count("\n"))
            i = j + len(end)
        elif c == '"':
            i += 1
            while i < n and text[i] != '"':
                i += 2 if text[i] == "\\" else 1
            i += 1
            out.append('""')
        elif c == "'" and not _digit_separator(text, i):
            i += 1
            while i < n and text[i] != "'":
                i += 2 if text[i] == "\\" else 1
            i += 1
            out.append("''")
        else:
            out.append(c)
            i += 1
    lines = "".join(out).split("\n")
    continued = False
    for k, line in enumerate(lines):
        if continued or line.lstrip().startswith("#"):
            continued = line.rstrip().endswith("\\")
            lines[k] = ""
    return "\n".join(lines)


def declared_namespaces(path):
    """Yield (qualified name, line) for every named namespace declared in the file."""
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        text = strip(fh.read())
    stack = []  # qualified namespace name, or None for any other block
    start = 0
    line = 1
    for i, c in enumerate(text):
        if c == "\n":
            line += 1
        elif c == "{":
            m = NS_HEAD_RE.search(text[start:i])
            if m:
                name = re.sub(r"\s+", "", m.group(1))
                parent = next((s for s in reversed(stack) if s), "")
                full = parent + "::" + name if parent else name
                stack.append(full)
                yield full, line
            else:
                stack.append(None)
            start = i + 1
        elif c == "}":
            if stack:
                stack.pop()
            start = i + 1
        elif c == ";":
            start = i + 1


def violation(full):
    segs = full.split("::")
    if full in ALLOWED or segs[0] in ALLOWED:
        return None
    if segs[0] not in ("rig", "rigkit"):
        return "global namespace (use rigkit::<domain>)"
    if segs[0] == "rig" and len(segs) > 1:
        return "rig:: is the flat artist surface; use rigkit::" + "::".join(segs[1:])
    for s in segs[1:]:
        if s != "detail" and DETAIL_LIKE_RE.search(s):
            return "internals namespace must be spelled `detail`"
        if not SEGMENT_RE.fullmatch(s):
            return "namespace `%s` is not lowercase or camelCase" % s
    return None


def sources():
    bases = [os.path.join(ROOT, "src")]
    packs = os.path.join(ROOT, "packs")
    if os.path.isdir(packs):
        bases += [os.path.join(packs, p, "src") for p in sorted(os.listdir(packs))]
    for base in bases:
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS and not d.startswith("build")]
            for name in sorted(filenames):
                if name.endswith(EXTS):
                    yield os.path.join(dirpath, name)


def main():
    hits = {}
    for path in sources():
        for full, line in declared_namespaces(path):
            why = violation(full)
            if why:
                rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
                hits.setdefault((full, why), (rel, line))
    for (full, why), (rel, line) in sorted(hits.items()):
        print("%s:%d: namespace %s - %s" % (rel, line, full, why))
    return 1 if hits else 0


if __name__ == "__main__":
    sys.exit(main())
