#!/usr/bin/env bash
# Developer bootstrap: clone missing packs under packs/ from the full catalog
# (public + private). Docs CI stays on fetch-packs-for-docs.sh + pack-remotes.txt.
#
# Usage (from host root, after checkout + submodules):
#   ./tools/fetch-all-packs.sh
#   ./tools/fetch-all-packs.sh --pull              # ff-only pull existing clean checkouts
#   ./tools/fetch-all-packs.sh --public-only       # docs/api/pack-remotes.txt only
#   ./tools/fetch-all-packs.sh --dry-run
#   ./tools/fetch-all-packs.sh --clone-host ~/src  # clone RigKit there, then fetch packs
#
# Auth: RIGKIT_CI_TOKEN or GITHUB_TOKEN (https rewrite for github.com private remotes).
# Dirty packs/<name> trees are never modified.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
REF_DEFAULT="main"
PUBLIC_ONLY=0
PULL=0
DRY_RUN=0
CLONE_HOST=""
HOST_URL="https://github.com/rigkid/RigKit.git"

usage() {
	sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'
	exit "${1:-0}"
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--public-only) PUBLIC_ONLY=1 ;;
		--pull) PULL=1 ;;
		--dry-run) DRY_RUN=1 ;;
		--clone-host)
			shift
			[[ $# -gt 0 ]] || { echo "--clone-host needs a directory" >&2; exit 2; }
			CLONE_HOST="$1"
			;;
		--host-url)
			shift
			[[ $# -gt 0 ]] || { echo "--host-url needs a URL" >&2; exit 2; }
			HOST_URL="$1"
			;;
		-h|--help) usage 0 ;;
		*)
			echo "Unknown option: $1" >&2
			usage 2
			;;
	esac
	shift
done

TOKEN="${RIGKIT_CI_TOKEN:-${GITHUB_TOKEN:-}}"

clone_url() {
	local url="$1"
	if [[ -n "$TOKEN" && "$url" =~ ^https://github.com/ ]]; then
		echo "https://x-access-token:${TOKEN}@github.com/${url#https://github.com/}"
	else
		echo "$url"
	fi
}

pack_present() {
	local dir="$1"
	[[ -f "$dir/CMakeLists.txt" || -d "$dir/src" || -d "$dir/.git" ]]
}

is_dirty() {
	local dir="$1"
	[[ -d "$dir/.git" ]] || return 1
	[[ -n "$(git -C "$dir" status --porcelain 2>/dev/null || true)" ]]
}

# name<TAB>url<TAB>ref lines on stdout
list_from_remotes_txt() {
	local list="$ROOT/docs/api/pack-remotes.txt"
	[[ -f "$list" ]] || { echo "Missing $list" >&2; return 1; }
	while IFS=$'\t' read -r name url ref || [[ -n "${name:-}" ]]; do
		[[ -z "${name:-}" || "$name" =~ ^# ]] && continue
		[[ -z "${url:-}" ]] && continue
		printf '%s\t%s\t%s\n' "$name" "$url" "${ref:-$REF_DEFAULT}"
	done <"$list"
}

# Full inventory: unique rigkid/rig* links in packs_catalog.md (Python for portability)
list_from_catalog() {
	local catalog="$ROOT/docs/packs_catalog.md"
	[[ -f "$catalog" ]] || { echo "Missing $catalog" >&2; return 1; }
	REF_DEFAULT="$REF_DEFAULT" python3 - "$catalog" <<'PY'
import os, re, sys
from pathlib import Path
ref = os.environ.get("REF_DEFAULT", "main")
text = Path(sys.argv[1]).read_text(encoding="utf-8")
names = sorted(set(re.findall(r"https://github\.com/rigkid/(rig[A-Za-z0-9_-]+)", text)))
for name in names:
    print(f"{name}\thttps://github.com/rigkid/{name}.git\t{ref}")
PY
}

ensure_host() {
	if [[ -z "$CLONE_HOST" ]]; then
		return 0
	fi
	mkdir -p "$CLONE_HOST"
	local dest="$CLONE_HOST/RigKit"
	if [[ -d "$dest/.git" ]]; then
		echo "[ok] host $dest"
		ROOT="$(cd "$dest" && pwd)"
		return 0
	fi
	if [[ -e "$dest" ]]; then
		echo "[fail] $dest exists and is not a RigKit clone" >&2
		exit 1
	fi
	local auth
	auth="$(clone_url "$HOST_URL")"
	echo "[clone] RigKit <- $HOST_URL"
	if [[ "$DRY_RUN" -eq 1 ]]; then
		ROOT="$dest"
		return 0
	fi
	git clone --recurse-submodules "$auth" "$dest"
	ROOT="$(cd "$dest" && pwd)"
}

pull_one() {
	local name="$1" ref="$2" dir="$3"
	if [[ ! -d "$dir/.git" ]]; then
		echo "[skip] $name — present but not a git checkout"
		return 0
	fi
	if is_dirty "$dir"; then
		echo "[skip] $name — dirty (commit or stash first)"
		return 0
	fi
	echo "[pull] $name @ $ref"
	if [[ "$DRY_RUN" -eq 1 ]]; then
		return 0
	fi
	if ! git -C "$dir" fetch --tags --quiet origin 2>/dev/null; then
		echo "[warn] $name — fetch failed" >&2
		return 1
	fi
	if ! git -C "$dir" checkout -q "$ref" 2>/dev/null; then
		echo "[warn] $name — cannot check out $ref" >&2
		return 1
	fi
	if ! git -C "$dir" pull --ff-only --quiet 2>/dev/null; then
		echo "[warn] $name — ff-only pull skipped/failed" >&2
	fi
	return 0
}

clone_one() {
	local name="$1" url="$2" ref="$3" dir="$4"
	echo "[fetch] $name <- $url @ $ref"
	if [[ "$DRY_RUN" -eq 1 ]]; then
		return 0
	fi
	local auth_url
	auth_url="$(clone_url "$url")"
	mkdir -p "$ROOT/packs"
	if ! git clone "$auth_url" "$dir" 2>/dev/null; then
		echo "[warn] $name — clone failed (private remote needs RIGKIT_CI_TOKEN / GITHUB_TOKEN?)" >&2
		return 1
	fi
	git -C "$dir" checkout -q "$ref" 2>/dev/null || true
	if [[ -f "$dir/.gitmodules" ]]; then
		git -C "$dir" submodule update --init --recursive --quiet 2>/dev/null || true
	fi
	echo "         fetched $name"
	return 0
}

ensure_host
cd "$ROOT"

if [[ "$DRY_RUN" -eq 0 ]]; then
	if [[ ! -f "$ROOT/CMakeLists.txt" || ! -d "$ROOT/tools" ]]; then
		echo "Not a RigKit root: $ROOT" >&2
		exit 1
	fi
fi

# Host basics when this is already a clone (no --clone-host)
if [[ -z "$CLONE_HOST" && -d "$ROOT/.git" && "$DRY_RUN" -eq 0 ]]; then
	if [[ -f "$ROOT/.gitmodules" ]]; then
		echo "[submodules] init/update"
		git -C "$ROOT" submodule update --init --recursive
	fi
fi

mapfile -t ROWS < <(
	if [[ "$PUBLIC_ONLY" -eq 1 ]]; then
		list_from_remotes_txt
	else
		list_from_catalog
	fi
)

if [[ "${#ROWS[@]}" -eq 0 ]]; then
	echo "No packs listed" >&2
	exit 1
fi

source_label="packs_catalog.md"
[[ "$PUBLIC_ONLY" -eq 1 ]] && source_label="pack-remotes.txt"
echo "fetch-all-packs: ${#ROWS[@]} pack(s) from $source_label into $ROOT/packs/"

ok_count=0
fail_count=0
already=0
for row in "${ROWS[@]}"; do
	IFS=$'\t' read -r name url ref <<<"$row"
	ref="${ref:-$REF_DEFAULT}"
	dir="$ROOT/packs/$name"
	if pack_present "$dir"; then
		if [[ "$PULL" -eq 1 ]]; then
			if pull_one "$name" "$ref" "$dir"; then
				ok_count=$((ok_count + 1))
			else
				fail_count=$((fail_count + 1))
			fi
		else
			echo "[ok] $name"
			already=$((already + 1))
			ok_count=$((ok_count + 1))
		fi
		continue
	fi
	if clone_one "$name" "$url" "$ref" "$dir"; then
		ok_count=$((ok_count + 1))
	else
		fail_count=$((fail_count + 1))
	fi
done

echo "fetch-all-packs: done (ok=$ok_count fail=$fail_count already-present=$already)"
[[ "$fail_count" -eq 0 ]]
