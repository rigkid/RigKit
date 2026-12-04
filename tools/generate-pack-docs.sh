#!/usr/bin/env bash
# Generate pack-scoped Doxygen HTML (no CMake configure required).
#
# Usage:
#   ./tools/generate-pack-docs.sh <packName> [hostRoot] [outDir]
#
# Defaults: hostRoot = repo root, outDir = <hostRoot>/build/docs/pack/<packName>
# Output: <outDir>/html/index.html
set -euo pipefail

PACK_NAME="${1:-}"
if [[ -z "$PACK_NAME" ]]; then
	echo "Usage: $0 <packName> [hostRoot] [outDir]" >&2
	exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
DEFAULT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
RIGKIT_ROOT="$(cd "${2:-$DEFAULT_ROOT}" && pwd)"

if [[ -n "${3:-}" ]]; then
	mkdir -p "$3"
	RIGKIT_DOXY_OUT="$(cd "$3" && pwd)"
else
	RIGKIT_DOXY_OUT="$RIGKIT_ROOT/build/docs/pack/$PACK_NAME"
	mkdir -p "$RIGKIT_DOXY_OUT"
	RIGKIT_DOXY_OUT="$(cd "$RIGKIT_DOXY_OUT" && pwd)"
fi

PACK_DIR="$RIGKIT_ROOT/packs/$PACK_NAME"
if [[ ! -d "$PACK_DIR" ]]; then
	echo "Pack tree missing: $PACK_DIR" >&2
	exit 1
fi

if ! command -v doxygen >/dev/null 2>&1; then
	echo "doxygen not found on PATH" >&2
	exit 1
fi

PY=""
if command -v python3 >/dev/null 2>&1; then
	PY=python3
elif command -v python >/dev/null 2>&1; then
	PY=python
else
	echo "python3 not found on PATH" >&2
	exit 1
fi

TEMPLATE="$RIGKIT_ROOT/docs/api/PackDoxyfile.in"
if [[ ! -f "$TEMPLATE" ]]; then
	echo "Missing $TEMPLATE" >&2
	exit 1
fi

PROJECT_VERSION="0.1.0"
if [[ -f "$PACK_DIR/pack.json" ]]; then
	PROJECT_VERSION="$("$PY" - "$PACK_DIR/pack.json" <<'PY'
import json, sys
with open(sys.argv[1], encoding="utf-8") as f:
	print(json.load(f).get("version") or "0.1.0")
PY
)"
fi

RIGKIT_DOXY_HAVE_DOT=NO
if command -v dot >/dev/null 2>&1; then
	RIGKIT_DOXY_HAVE_DOT=YES
fi

mkdir -p "$RIGKIT_DOXY_OUT" "$RIGKIT_DOXY_OUT/images"
"$PY" - "$PACK_NAME" "$PACK_DIR" "$RIGKIT_DOXY_OUT" <<'PY'
import os, re, shutil, sys

pack_name, pack_dir, out_dir = sys.argv[1], sys.argv[2], sys.argv[3]
readme_path = os.path.join(pack_dir, "README.md")
images_dir = os.path.join(out_dir, "images")
mainpage_path = os.path.join(out_dir, "mainpage.md")

footer = (
	"\n---\n\n"
	"## API reference\n\n"
	"- [Namespaces](namespaces.html) - free functions, enums, and constants\n"
	"- [Classes & PODs](annotated.html) - components and structs\n"
	"- [Header files](files.html) - per-header reference and source\n"
	f"- [GitHub repository](https://github.com/rigkid/{pack_name})\n"
	"- [RigKit host aggregate API](https://rigkid.github.io/rigkit/api/)\n"
)

if not os.path.isfile(readme_path):
	body = (
		f"# {pack_name} {{#mainpage}}\n\n"
		f"Pack-scoped API reference for **{pack_name}**.\n"
		+ footer
	)
	with open(mainpage_path, "w", encoding="utf-8") as f:
		f.write(body)
	sys.exit(0)

with open(readme_path, encoding="utf-8", errors="replace") as f:
	text = f.read().replace("\r\n", "\n")

# Drop redundant self-link to this Pages site.
text = re.sub(
	rf"(?m)^\[API/docs\]\(https://rigkid\.github\.io/{re.escape(pack_name)}/?\)\s*$",
	"",
	text,
)

# Copy local images into images_dir and rewrite paths to basenames for Doxygen IMAGE_PATH.
img_counter = 0
def rewrite_img(m):
	global img_counter
	alt, target = m.group(1), m.group(2).strip()
	if re.match(r"^(https?://|data:)", target, re.I):
		return m.group(0)
	src = os.path.normpath(os.path.join(pack_dir, target))
	if os.path.isfile(src):
		base = os.path.basename(src)
		dst = os.path.join(images_dir, base)
		if os.path.exists(dst) and os.path.abspath(src) != os.path.abspath(dst):
			img_counter += 1
			stem, ext = os.path.splitext(base)
			base = f"{stem}_{img_counter}{ext}"
			dst = os.path.join(images_dir, base)
		shutil.copy2(src, dst)
		return f"![{alt}]({base})"
	return ""

# Rewrite relative non-image links to GitHub URLs so links work on Pages without Doxygen warnings.
def rewrite_link(m):
	prefix, label, target = m.group(1), m.group(2), m.group(3).strip()
	if prefix == "!":
		return m.group(0)
	if re.match(r"^(https?://|mailto:|#)", target, re.I):
		return m.group(0)
	if target.startswith("../../"):
		rel = target[6:].lstrip("/")
		return f"[{label}](https://github.com/rigkid/RigKit/blob/main/{rel})"
	rel = target.lstrip("./")
	return f"[{label}](https://github.com/rigkid/{pack_name}/blob/main/{rel})"

# Escape bare <placeholder> tokens outside code spans so Doxygen does not warn on HTML tags.
allowed_html = {
	"a", "b", "br", "code", "dd", "del", "details", "div", "dl", "dt", "em",
	"h1", "h2", "h3", "h4", "hr", "i", "img", "kbd", "li", "ol", "p", "pre",
	"small", "span", "strong", "sub", "summary", "sup", "table", "tbody", "td",
	"th", "thead", "tr", "tt", "u", "ul",
}
def escape_angles_in_prose(segment):
	def repl(m):
		tag = m.group(1).lower()
		if tag in allowed_html:
			return m.group(0)
		return m.group(0).replace("<", "&lt;").replace(">", "&gt;")
	return re.sub(r"</?([A-Za-z][A-Za-z0-9_-]*)(?:\s[^<>]*)?>", repl, segment)

# Convert a heading line to its GitHub anchor slug so [text](#slug) resolves in Doxygen.
def heading_slug(title):
	s = re.sub(r"`([^`]*)`", r"\1", title)
	s = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", s)
	s = s.strip().lower()
	s = re.sub(r"[^a-z0-9 _-]", "", s)
	s = re.sub(r"\s+", "-", s)
	return s

referenced_slugs = set(re.findall(r"\]\(#([a-z0-9_-]+)\)", text, re.I))

out_lines = []
in_fence = False
has_mainpage = False
seen_slugs = {}
last_level = 1
for line in text.split("\n"):
	stripped = line.lstrip()
	if stripped.startswith("```"):
		in_fence = not in_fence
		out_lines.append(line)
		continue
	if in_fence:
		out_lines.append(line)
		continue
	hm = re.match(r"^(#{1,6})\s+(.+?)\s*$", line)
	if hm:
		hashes, title = hm.group(1), hm.group(2)
		level = len(hashes)
		if not has_mainpage and level == 1:
			if "{#mainpage}" not in title:
				line = f"# {title} {{#mainpage}}"
			has_mainpage = True
			last_level = 1
		else:
			if level > last_level + 1:
				level = last_level + 1
				hashes = "#" * level
			last_level = level
			slug = heading_slug(title)
			if slug and "{#" not in title:
				count = seen_slugs.get(slug, 0)
				seen_slugs[slug] = count + 1
				if count > 0:
					slug = f"{slug}-{count}"
				if slug in referenced_slugs:
					line = f"{hashes} {title} {{#{slug}}}"
				else:
					line = f"{hashes} {title}"
	line = re.sub(r"!\[([^\]]*)\]\(([^)]+)\)", rewrite_img, line)
	line = re.sub(r"(!?)\[([^\]]+)\]\(([^)]+)\)", rewrite_link, line)
	# Protect inline code spans when escaping bare angle brackets.
	parts = re.split(r"(`[^`]*`)", line)
	for i in range(0, len(parts), 2):
		parts[i] = escape_angles_in_prose(parts[i])
	out_lines.append("".join(parts))

result = "\n".join(out_lines).strip() + "\n"
if not has_mainpage:
	result = f"# {pack_name} {{#mainpage}}\n\n" + result
result += footer

with open(mainpage_path, "w", encoding="utf-8") as f:
	f.write(result)
PY

# Native Doxygen on Windows needs D:/... not Git Bash /d/...
doxy_path() {
	local p="$1"
	if command -v cygpath >/dev/null 2>&1; then
		cygpath -m "$p"
	elif [[ -d "$p" ]] && (cd "$p" && pwd -W >/dev/null 2>&1); then
		(cd "$p" && pwd -W | sed 's|\\|/|g')
	else
		echo "${p//\\//}"
	fi
}

root_esc="$(doxy_path "$RIGKIT_ROOT")"
out_esc="$(doxy_path "$RIGKIT_DOXY_OUT")"

# Native doxygen runs the filter. On Windows that is cmd.exe, so the launcher
# is a .cmd that calls Windows Python. Elsewhere it is a shell script.
FILTER_SCRIPT="$(doxy_path "$RIGKIT_ROOT/tools/doxygen_ensure_file.py")"
if command -v cygpath >/dev/null 2>&1; then
	PY_ESC="$(cygpath -m "$(command -v "$PY")")"
	LAUNCHER="$RIGKIT_DOXY_OUT/ensure-file-filter.cmd"
	LAUNCHER_ESC="$(doxy_path "$LAUNCHER")"
	printf '@echo off\r\n"%s" "%s" "%%~1"\r\n' "$PY_ESC" "$FILTER_SCRIPT" >"$LAUNCHER"
else
	PY_ESC="$(command -v "$PY")"
	LAUNCHER="$RIGKIT_DOXY_OUT/ensure-file-filter"
	LAUNCHER_ESC="$(doxy_path "$LAUNCHER")"
	printf '#!/bin/sh\nexec "%s" "%s" "$1"\n' "$PY_ESC" "$FILTER_SCRIPT" >"$LAUNCHER"
	chmod +x "$LAUNCHER"
fi
RIGKIT_DOXY_FILTER_PATTERNS="*.h=\"${LAUNCHER_ESC}\" *.hpp=\"${LAUNCHER_ESC}\""
FILTER_ESC="${RIGKIT_DOXY_FILTER_PATTERNS//&/\\&}"

DOXYFILE="$RIGKIT_DOXY_OUT/Doxyfile"
sed \
	-e "s|@PACK_NAME@|${PACK_NAME}|g" \
	-e "s|@PROJECT_VERSION@|${PROJECT_VERSION}|g" \
	-e "s|@RIGKIT_ROOT@|${root_esc}|g" \
	-e "s|@RIGKIT_DOXY_OUT@|${out_esc}|g" \
	-e "s|@RIGKIT_DOXY_HAVE_DOT@|${RIGKIT_DOXY_HAVE_DOT}|g" \
	-e "s|@RIGKIT_DOXY_FILTER_PATTERNS@|${FILTER_ESC}|g" \
	"$TEMPLATE" >"$DOXYFILE"

echo "Doxygen → $RIGKIT_DOXY_OUT/html (pack=$PACK_NAME)"
doxygen "$DOXYFILE"
if [[ ! -f "$RIGKIT_DOXY_OUT/html/index.html" ]]; then
	echo "Doxygen did not produce html/index.html" >&2
	exit 1
fi
echo "Done: $RIGKIT_DOXY_OUT/html/index.html"
