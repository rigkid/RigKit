#!/usr/bin/env bash
# Format first-party C/C++ sources (src, examples, tools). Skips third_party and packs.
# One source of truth for every platform - on Windows run from Git Bash.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

if ! command -v clang-format >/dev/null 2>&1; then
	echo "clang-format is not on PATH; nothing formatted." >&2
	exit 1
fi

mapfile -t FILES < <(find src examples tools -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) 2>/dev/null | grep -vE '/build/' || true)

if [ "${#FILES[@]}" -eq 0 ]; then
	echo "No source files to format."
	exit 0
fi

echo "clang-format ($(clang-format --version | head -n1)) on ${#FILES[@]} files..."
printf '%s\0' "${FILES[@]}" | xargs -0 -n 40 clang-format -i
echo "Done."
