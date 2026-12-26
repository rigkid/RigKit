#!/usr/bin/env bash
# Machine-checkable slices of the Ten Commandments.
# See docs/contract/commandments.md — keep this script small; do not turn it into a wiki.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

FAIL=0
hit() {
	echo "FAIL: $1" >&2
	FAIL=1
}

# --no-ignore is load-bearing: .gitignore holds `packs/*` so all but the four
# submodule packs are ignored, and without it rg would sweep a twentieth of
# packs/ while the grep fallback swept all of it.
# Vendored RigWorks is skipped: its Blender tree legitimately says addons/, and
# portable prose is gated upstream, not by this host script.
search() {
	# usage: search PATTERN PATH...
	local pat="$1"
	shift
	if command -v rg >/dev/null 2>&1; then
		rg -n --no-ignore --glob '!**/third_party/**' --glob '!**/build/**' \
			--glob '!**/.pio/**' --glob '!**/RigWorks/**' --glob '!**/check-invariants.*' \
			-e "$pat" "$@" 2>/dev/null || true
	else
		grep -RIn --exclude-dir=third_party --exclude-dir=build --exclude-dir=.pio \
			--exclude-dir=RigWorks --exclude='check-invariants.*' \
			-E "$pat" "$@" 2>/dev/null || true
	fi
}

search_i() {
	local pat="$1"
	shift
	if command -v rg >/dev/null 2>&1; then
		rg -n -i --no-ignore --glob '!**/third_party/**' --glob '!**/build/**' \
			--glob '!**/.pio/**' --glob '!**/RigWorks/**' --glob '!**/check-invariants.*' \
			-e "$pat" "$@" 2>/dev/null || true
	else
		grep -RIn --exclude-dir=third_party --exclude-dir=build --exclude-dir=.pio \
			--exclude-dir=RigWorks --exclude='check-invariants.*' \
			-Ei "$pat" "$@" 2>/dev/null || true
	fi
}

# --- 8. No ImGui in src/ -------------------------------------------------------
while IFS= read -r -d '' f; do
	if grep -nE '^[#[:space:]]*include[[:space:]]*[<"][^>"]*imgui' "$f" >/dev/null 2>&1; then
		hit "ImGui include in src/ ($f) — UI via IMui / packs only"
		grep -nE '^[#[:space:]]*include[[:space:]]*[<"][^>"]*imgui' "$f" >&2 || true
	fi
	if grep -nE '\bImGui::' "$f" >/dev/null 2>&1; then
		hit "ImGui:: call in src/ ($f) — UI via IMui / packs only"
		grep -nE '\bImGui::' "$f" >&2 || true
	fi
done < <(find src -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
	! -path '*/build/*' -print0 2>/dev/null)

# --- 4. rigComponent = data (no systems-shaped sources) ------------------------
if [[ -d packs/rigComponent/src ]]; then
	while IFS= read -r -d '' f; do
		base="$(basename "$f")"
		case "$base" in
			S*.cpp|S*.h|*System*.cpp|*System*.h|*Systems*.cpp|*Systems*.h)
				hit "systems-shaped file in rigComponent ($f) — data pack only"
				;;
		esac
	done < <(find packs/rigComponent/src -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
		! -path '*/third_party/*' -print0 2>/dev/null)
fi

# --- 6. One vocabulary (positive misuse only; "never addon" teaching is ok) ----
VOCAB_PATHS=(AGENTS.md docs .cursor/rules .cursor/skills skills src examples tools cmake templates)
for pat in 'addons/' 'checkout_addon' '\bIAddon\b' '\bMAddon\b' '\bAddonRegistry\b'; do
	matches="$(search "$pat" "${VOCAB_PATHS[@]}")"
	if [[ -n "$matches" ]]; then
		hit "banned vocabulary /$pat/ (use pack / packs/)"
		echo "$matches" >&2
	fi
done

# --- Markdown: no unicode arrows (to / then / > instead) -----------------------
# Pattern is ASCII \u{} so the script file's encoding cannot mangle the class.
ARROW_PATHS=(AGENTS.md docs skills packs templates examples .github)
ARROW_RE='\u{2190}|\u{2192}|\u{2194}|\u{21D0}|\u{21D2}|\u{21D4}'
arrow_globs=(--glob '*.md' --glob '*.mdc' --glob '*.yml' --glob '!**/third_party/**' --glob '!**/build/**' --glob '!**/.pio/**' --glob '!**/RigWorks/**')
if command -v rg >/dev/null 2>&1; then
	matches="$(rg -n --no-ignore "${arrow_globs[@]}" -e "$ARROW_RE" "${ARROW_PATHS[@]}" 2>/dev/null || true)"
else
	ARROW_PY=
	if command -v python3 >/dev/null 2>&1; then
		ARROW_PY=python3
	elif command -v python >/dev/null 2>&1; then
		ARROW_PY=python
	else
		hit "unicode-arrow check needs rg or python3 when rg is missing"
	fi
	matches=""
	if [[ -n "$ARROW_PY" ]]; then
		matches="$("$ARROW_PY" -c "
import pathlib, re, sys
pat = re.compile(r'[\u2190\u2192\u2194\u21d0\u21d2\u21d4]')
skip = {'third_party', 'build', 'RigWorks', '.pio'}
hits = []
for base in sys.argv[1:]:
	p = pathlib.Path(base)
	files = p.rglob('*') if p.is_dir() else [p]
	for f in files:
		if f.suffix.lower() not in {'.md', '.mdc', '.yml'}:
			continue
		if any(part in skip for part in f.parts):
			continue
		try:
			text = f.read_text(encoding='utf-8')
		except (OSError, UnicodeDecodeError):
			continue
		for i, line in enumerate(text.splitlines(), 1):
			if pat.search(line):
				hits.append(f'{f}:{i}:{line}')
print('\n'.join(hits))
" "${ARROW_PATHS[@]}" || true)"
	fi
fi
if [[ -n "$matches" ]]; then
	hit "unicode arrows in Markdown (write to / then / > for menus)"
	echo "$matches" >&2
fi

# --- 10. Next-year: archaeology in living first-party sources -------------------
matches="$(search_i '\bformerly\b|day-one|day one' src examples)"
if [[ -n "$matches" ]]; then
	hit "archaeology phrasing in src/ or examples/ (next-year docs only)"
	echo "$matches" >&2
fi

# Living prose (skip commandments tablet, AGENTS.md, comments/deslop skills
# that name the ban, and vendored RigWorks). Include port-map / README / skills.
ARCH_PATHS=(
	docs/authoring.md docs/contributing.md docs/packs_using.md
	docs/contract/README.md docs/contract/sude-loop.md docs/contract/rigkit.md
	docs/contract/ui.md docs/contract/distribution.md docs/contract/pi-host.md
	docs/contract/port-map.md README.md
)
for f in "${ARCH_PATHS[@]}"; do
	[[ -f "$f" ]] || continue
	matches="$(search_i '\bformerly\b|day-one|day one|\bhonest\b|\bhonesty\b' "$f")"
	if [[ -n "$matches" ]]; then
		hit "archaeology or banned honest/honesty in $f (next-year docs only)"
		echo "$matches" >&2
	fi
done
if [[ -d skills ]]; then
	matches="$(search_i '\bformerly\b|day-one|day one|\bhonest\b|\bhonesty\b' skills)"
	if [[ -n "$matches" ]]; then
		filtered="$(echo "$matches" | grep -vE 'rigkit-comments|rigkit-deslop|check-invariants' || true)"
		if [[ -n "$filtered" ]]; then
			hit "archaeology or banned honest/honesty in skills/"
			echo "$filtered" >&2
		fi
	fi
fi

# --- 10. No fake stubs (published product path that admits it does not work) ----
STUB_PATHS=(src examples packs)
# Skip tablet / skills that name the ban; skip third_party via search().
matches="$(search_i 'not implemented yet|rigGCode scaffold|\(scaffold\)' "${STUB_PATHS[@]}")"
# Allow the commandments tablet and deslop skill to discuss the rule.
if [[ -n "$matches" ]]; then
	filtered="$(echo "$matches" | grep -vE 'docs/contract/commandments\.md|rigkit-deslop|check-invariants' || true)"
	if [[ -n "$filtered" ]]; then
		hit "fake-stub phrasing in first-party code/docs (finish or do not publish)"
		echo "$filtered" >&2
	fi
fi

# --- Manifest license fields (SPDX in pack.json / app.json) --------------------
# Every checked-out pack, scaffold, and app manifest must declare license so
# GPL/MIT mixups are visible without opening LICENSE files.
check_manifest_license() {
	local mj="$1"
	local kind="$2"
	[[ -f "$mj" ]] || return 0
	if ! grep -qE '"license"[[:space:]]*:[[:space:]]*"[^"]+"' "$mj"; then
		hit "missing $kind license field ($mj) — SPDX string required"
		return
	fi
	# SPDX id, optional " Rigkid Contributors" (matches LICENSE copyright holder).
	# Leaf packs may carry the license of vendored engines (GPL-3, BSD-3).
	if ! grep -qE '"license"[[:space:]]*:[[:space:]]*"(MIT|GPL-2\.0-or-later|GPL-3\.0-or-later|BSD-3-Clause)( Rigkid Contributors)?"' "$mj"; then
		hit "unknown $kind license in $mj (expected MIT, GPL-2.0-or-later, GPL-3.0-or-later, or BSD-3-Clause)"
	fi
}
if [[ -d packs ]]; then
	for pj in packs/*/pack.json; do
		[[ -f "$pj" ]] || continue
		check_manifest_license "$pj" "pack.json"
	done
fi
check_manifest_license "templates/rigTemplate/pack.json" "pack.json"
# GPL pack must not claim MIT in the machine field.
if [[ -f packs/rigPotrace/pack.json ]]; then
	if ! grep -qE '"license"[[:space:]]*:[[:space:]]*"GPL-2\.0-or-later( Rigkid Contributors)?"' packs/rigPotrace/pack.json; then
		hit "rigPotrace must declare GPL-2.0-or-later (vendors Potrace)"
	fi
fi
# app.json — host examples, templates, contract smoke, and pack example apps.
# Cap depth so example build/ trees are not walked.
while IFS= read -r -d '' aj; do
	check_manifest_license "$aj" "app.json"
done < <(
	find examples -maxdepth 2 -name app.json -print0 2>/dev/null
	find templates/app -maxdepth 1 -name app.json -print0 2>/dev/null
	find templates/rigTemplate/examples -maxdepth 2 -name app.json -print0 2>/dev/null
	find tools/contract_smoke -maxdepth 1 -name app.json -print0 2>/dev/null
	find packs/*/examples -maxdepth 2 -name app.json -print0 2>/dev/null
)
if [[ -f packs/rigPotrace/examples/example-potrace/app.json ]]; then
	if ! grep -qE '"license"[[:space:]]*:[[:space:]]*"GPL-2\.0-or-later"' \
		packs/rigPotrace/examples/example-potrace/app.json; then
		hit "rigPotrace example app.json must declare GPL-2.0-or-later"
	fi
fi

# --- Host VERSION SemVer -------------------------------------------------------
if [[ ! -f cmake/VERSION ]]; then
	hit "missing cmake/VERSION (host SemVer source of truth)"
else
	ver="$(tr -d '\r' < cmake/VERSION | head -n1 | sed 's/^[[:space:]]*//;s/[[:space:]]*$//')"
	if [[ ! "$ver" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
		hit "cmake/VERSION must be MAJOR.MINOR.PATCH (got ${ver:-empty})"
	fi
fi

# --- Pack versions SemVer ------------------------------------------------------
# pack.json "version" is the pack release line rigpack updates against
# (docs/versioning.md). Same SemVer shape as the host, per pack.
check_pack_semver() {
	local pj="$1"
	[[ -f "$pj" ]] || return 0
	if ! grep -qE '"version"[[:space:]]*:[[:space:]]*"[0-9]+\.[0-9]+\.[0-9]+"' "$pj"; then
		hit "pack.json version must be MAJOR.MINOR.PATCH ($pj)"
	fi
}
if [[ -d packs ]]; then
	for pj in packs/*/pack.json; do
		[[ -f "$pj" ]] || continue
		check_pack_semver "$pj"
	done
fi
check_pack_semver "templates/rigTemplate/pack.json"

# --- Pack constructors must not re-author pack.json identity --------------------
# description / license / url / version / dependencies live in pack.json; MPack applies them.
# Flag ctor-era setters so scaffolds and local packs cannot reintroduce a second copy.
check_pack_ctor_identity() {
	local dir="$1"
	[[ -d "$dir" ]] || return 0
	local hits
	hits="$(grep -RInE --include='*.cpp' \
		'setDescription\s*\(|setLicense\s*\(|setUrl\s*\(|setVersion\s*\(|addDependency\s*\(' \
		"$dir" 2>/dev/null | grep -vE '/(build|third_party|\.git|examples)/' || true)"
	if [[ -n "$hits" ]]; then
		hit "pack ctor must not set identity/deps (use pack.json): $dir"
		echo "$hits" >&2
	fi
}
check_pack_ctor_identity "templates/rigTemplate/src"
if [[ -d packs ]]; then
	for pj in packs/*/pack.json; do
		[[ -f "$pj" ]] || continue
		check_pack_ctor_identity "$(dirname "$pj")/src"
	done
fi

# --- Default window lives in app.json ------------------------------------------
# applyFromManifest overwrites constructor width/height/title. A second copy drifts.
# Host examples, templates, and the four submodule packs only. Other packs/ are
# local clones; their constructors belong to those repos.
window_hits=""
window_paths=()
[[ -d examples ]] && window_paths+=(examples)
[[ -d templates ]] && window_paths+=(templates)
for pack in packs/rigComponent packs/rigSystems packs/rigProject packs/rigImGui; do
	[[ -d "$pack/examples" ]] && window_paths+=("$pack/examples")
done
if [[ ${#window_paths[@]} -gt 0 ]]; then
	window_hits="$(grep -RInE --exclude-dir=build --exclude-dir=third_party --include='*.h' --include='*.cpp' \
		'window\(\)\.(width|height)[[:space:]]*=|window\(\)\.title[[:space:]]*=[[:space:]]*"' \
		"${window_paths[@]}" 2>/dev/null || true)"
fi
window_hits="$(printf '%s\n' "$window_hits" | grep -vE '/build/' | grep -v '^$' || true)"
if [[ -n "$window_hits" ]]; then
	filtered=""
	while IFS= read -r line; do
		[[ -z "$line" ]] && continue
		file="${line%%:*}"
		git check-ignore -q -- "$file" && continue
		filtered="${filtered}${line}"$'\n'
	done <<< "$window_hits"
	window_hits="$filtered"
fi
if [[ -n "$window_hits" ]]; then
	hit "default window size/title belong in app.json \"window\", not the app constructor"
	echo "$window_hits" >&2
fi

# --- Pack README screenshot, when the README claims one -----------------------
# Code packs should ship an example; data packs (*Component, plus rigProject,
# rigColorspace, rigComposition) do not need one. See packs/README.md.
# Missing examples are not a failure. A README that embeds preview.png must
# have examples/<name>/img/preview.png. Host examples/ do not count.
if [[ -d packs ]]; then
	for pj in packs/*/pack.json; do
		[[ -f "$pj" ]] || continue
		pack_dir="$(dirname "$pj")"
		pack_name="$(basename "$pack_dir")"
		readme="$pack_dir/README.md"
		[[ -f "$readme" ]] || continue
		grep -q 'preview\.png' "$readme" || continue
		preview_ok=
		while IFS= read -r -d '' preview; do
			preview_ok=1
			break
		done < <(find "$pack_dir/examples" -mindepth 3 -maxdepth 3 -name preview.png -path '*/img/preview.png' -print0 2>/dev/null)
		if [[ -z "$preview_ok" ]]; then
			hit "pack $pack_name README.md embeds preview.png but examples/<name>/img/preview.png is missing"
		fi
	done
fi

# --- Catalog ids must appear in the port map ---------------------------------
# Every table id in the vendored schema catalog is named in port-map.md, or
# covered by a `rig.<domain>.*` family row. New schema ids fail here until
# someone files them as Close, Partial, or Planned.
if [[ -f docs/contract/RigWorks/schemas/README.md && -f docs/contract/port-map.md ]]; then
	if command -v python3 >/dev/null 2>&1; then
		PY=python3
	elif command -v python >/dev/null 2>&1; then
		PY=python
	else
		hit "schema coverage check needs python3"
		PY=
	fi
	missing=""
	if [[ -n "$PY" ]]; then
	missing="$("$PY" - <<'PY'
import re
import pathlib

readme = pathlib.Path("docs/contract/RigWorks/schemas/README.md").read_text(encoding="utf-8")
port = pathlib.Path("docs/contract/port-map.md").read_text(encoding="utf-8")
ids = []
for line in readme.splitlines():
	if not line.startswith("| `rig."):
		continue
	m = re.search(r"`(rig\.[a-z0-9_.]+)`", line)
	if m:
		ids.append(m.group(1))
tokens = set(re.findall(r"`(rig\.[a-z0-9_.*]+)`", port))
wild = {t for t in tokens if t.endswith(".*")}
missing = []
for schema_id in ids:
	if schema_id in tokens:
		continue
	domain = schema_id.split(".")[1]
	if f"rig.{domain}.*" in wild:
		continue
	missing.append(schema_id)
print("\n".join(missing))
PY
)"
	fi
	if [[ -n "$missing" ]]; then
		hit "schema id missing from docs/contract/port-map.md (add a Close, Partial, or Planned row)"
		echo "$missing" >&2
	fi
fi

# --- 1/4. rigProject codec boundary (docs/packs_using.md) ------
# rigProject writes portable documents; it must not see domain PODs. Every bare
# "C*.h" include in its sources must resolve in an allowed home: its own src,
# the envelope data pack (rigProjectComponent), the floor data pack
# (rigComponent), or the host (src/). A domain header means the Phase 1 fault
# is back.
if [[ -d packs/rigProject/src ]]; then
	while IFS= read -r inc; do
		found=0
		for home in packs/rigProject/src packs/rigProjectComponent/src \
			packs/rigComponent/src src; do
			if [[ -f "$home/$inc" ]]; then
				found=1
				break
			fi
		done
		if [[ "$found" -eq 0 ]]; then
			hit "rigProject includes domain header \"$inc\" — codecs own domain PODs, rigProject owns the registry (see docs/packs_using.md)"
		fi
	done < <(grep -rhoE '#[[:space:]]*include[[:space:]]*"C[A-Za-z0-9_]+\.h"' \
		packs/rigProject/src --include='*.cpp' --include='*.h' 2>/dev/null \
		| sed -E 's/.*"([^"]+)".*/\1/' | sort -u)
fi
# Its CMake must not reach for sibling domain packs either.
if [[ -f packs/rigProject/CMakeLists.txt ]]; then
	domain_refs="$(grep -nE 'rig(Cad|Anim|Music|Show|Node|Pixel|Layout|Story|Font|Plot)(Component|Editor)?\b' \
		packs/rigProject/CMakeLists.txt || true)"
	if [[ -n "$domain_refs" ]]; then
		hit "rigProject CMake references a sibling domain pack — the basics-only tree must configure (see docs/packs_using.md)"
		echo "$domain_refs" >&2
	fi
fi
# The Contract id is rig.cad.cuboid; rig.cad.box was never a schema.
box_refs="$(search 'rig\.cad\.box' src packs examples tools templates)"
if [[ -n "$box_refs" ]]; then
	hit "rig.cad.box in first-party code — the Contract id is rig.cad.cuboid"
	echo "$box_refs" >&2
fi

# --- 1/4. Data packs register components, never systems -------------------------
# Host-side sweep covers packs that are checked out; each pack's own CI runs
# the same guard for itself (templates/rigTemplate workflow).
for data_pack in rigNodeComponent rigProjectComponent rigPixelComponent \
	rigLayoutComponent rigStoryComponent rigFontComponent rigCadComponent \
	rigAnimComponent rigMusicComponent rigShowComponent rigPlotComponent; do
	if [[ -d "packs/$data_pack/src" ]]; then
		sys_refs="$(search 'registerSystem' "packs/$data_pack/src")"
		if [[ -n "$sys_refs" ]]; then
			hit "system registered in data pack $data_pack — systems live in code packs"
			echo "$sys_refs" >&2
		fi
	fi
done

# --- No first-party .bat / .cmd (bash only; vendored third_party is fine) -------
# Host-tracked files, plus pack checkouts on disk (packs/* is gitignored except
# the submodule pointers).
bat_hits="$( {
	git ls-files '*.bat' '*.cmd'
	find . packs -type f \( -name '*.bat' -o -name '*.cmd' \) \
		! -path '*/third_party/*' ! -path '*/build/*' \
		! -path '*/RigWorks/*' ! -path '*/node_modules/*' 2>/dev/null
} | sed 's|^\./||' | grep -vE '(^|/)(third_party|RigWorks|node_modules)/' | sort -u || true )"
if [[ -n "$bat_hits" ]]; then
	hit "first-party .bat/.cmd — use bash scripts instead (third_party/ is fine)"
	echo "$bat_hits" >&2
fi

# --- 7. Shared 2D chrome lives in rigImGui (no private ruler / guide drawers) --
# Rulers and CGuide rendering/picking live in packs/rigImGui/src/Rulers.{h,cpp}.
# Flag private drawBedRulers / drawGuides / pickGuide definitions outside rigImGui.
guide_chrome_hits="$(search '^[[:space:]]*(void|entt::entity|bool)[[:space:]]+([A-Za-z0-9_]+::)?(drawBedRulers|drawGuides|drawGuidesOnPage|pickGuide|pickGuideOnViews|handleGuideDrag|handleGuideInput)[[:space:]]*\(' \
	src examples packs | grep -vE '^packs[/\\]rigImGui[/\\]src[/\\]Rulers\.(h|cpp):' || true)"
if [[ -n "$guide_chrome_hits" ]]; then
	hit "private ruler/guide chrome outside packs/rigImGui/src/Rulers.{h,cpp} (use rigImGui Rulers.h)"
	echo "$guide_chrome_hits" >&2
fi

# --- 4/9. *Ui packs own chrome only; scene rendering & systems live in CODE ----
# See docs/plan_sude_vector_render.md. Shrinking legacy allowlists cover only
# audited pre-existing offenders until migrated; zero new leaks are allowed.
if [[ -d packs ]]; then
	ui_src_dirs=()
	for d in packs/*Ui/src; do
		[[ -d "$d" ]] && ui_src_dirs+=("$d")
	done
	if [[ ${#ui_src_dirs[@]} -gt 0 ]]; then
		# Gate A: no GL shader/FBO/VAO pipelines or ImDrawList::AddCallback in *Ui.
		# Zero allowlist — all GL rendering lives in UI-free CODE packs.
		ui_gl_hits="$(search '\b(glCreateProgram|glGenFramebuffers|glGenBuffers|glGenVertexArrays|glDrawArrays|glDrawElements|AddCallback)\b' \
			"${ui_src_dirs[@]}" || true)"
		if [[ -n "$ui_gl_hits" ]]; then
			hit "GL pipeline / FBO / AddCallback inside *Ui pack — move scene rendering to a CODE pack (see docs/plan_sude_vector_render.md)"
			echo "$ui_gl_hits" >&2
		fi

		# Gate B: no Compositor, SolidFillDrawer, Clipper2 fill/stroke mesh, or PrimReserve in *Ui.
		# Zero allowlist — all *Ui packs present CODE-pack textures.
		ui_render_hits="$(search '#[[:space:]]*include[[:space:]]*"(Compositor|SolidFillDrawer)\.h"|\bcompositor::Compositor\b|\bSolidFillDrawer\b|\bpathEdit::(fillMesh|strokeMesh)\b|\bPrimReserve[[:space:]]*\(' \
			"${ui_src_dirs[@]}" || true)"
		if [[ -n "$ui_render_hits" ]]; then
			hit "scene compositing / tessellation / PrimReserve inside *Ui pack — render in a CODE pack and present texture (see docs/plan_sude_vector_render.md)"
			echo "$ui_render_hits" >&2
		fi

		# Gate C: no registerSystem inside *Ui or panel UI packs (rigCodeEditor/rigAgentty/rigColibri).
		# Zero allowlist — SUDE systems live in UI-free CODE packs; UI polling uses pack update().
		ui_sys_dirs=("${ui_src_dirs[@]}")
		for extra_ui in packs/rigCodeEditor/src packs/rigAgentty/src packs/rigColibri/src; do
			[[ -d "$extra_ui" ]] && ui_sys_dirs+=("$extra_ui")
		done
		ui_sys_hits="$(search '\bregisterSystem\b' "${ui_sys_dirs[@]}")"
		if [[ -n "$ui_sys_hits" ]]; then
			hit "registerSystem inside UI pack — SUDE systems live in UI-free CODE packs (use pack update() for UI polling)"
			echo "$ui_sys_hits" >&2
		fi
	fi

	# Gate D: no unguarded #include <imgui.h> in non-UI packs.
	# Zero allowlist — explicit UI packs and packs with RIGKIT_HAS_RIGIMGUI
	# optional guards only. rigImGui (and RigKitPacks.cmake) publishes
	# RIGKIT_HAS_RIGIMGUI PUBLIC; drop includes nested inside those #if blocks.
	filter_guarded_imgui_hits() {
		awk -v path="$1" '
			BEGIN { depth = 0 }
			/^[[:space:]]*#[[:space:]]*(if|ifdef|ifndef)[[:space:]]/ {
				depth++
				line = $0
				is_has = (line ~ /(^|[^A-Za-z0-9_])RIGKIT_HAS_RIGIMGUI([^A-Za-z0-9_]|$)/)
				if (line ~ /^[[:space:]]*#[[:space:]]*ifndef[[:space:]]/) {
					frames[depth] = is_has ? 0 : (depth > 1 ? frames[depth - 1] : 0)
				} else if (is_has) {
					frames[depth] = 1
				} else {
					frames[depth] = (depth > 1 ? frames[depth - 1] : 0)
				}
				next
			}
			depth > 0 && /^[[:space:]]*#[[:space:]]*elif[[:space:]]/ {
				frames[depth] = ($0 ~ /(^|[^A-Za-z0-9_])RIGKIT_HAS_RIGIMGUI([^A-Za-z0-9_]|$)/) ? 1 : 0
				next
			}
			depth > 0 && /^[[:space:]]*#[[:space:]]*else([[:space:]]|$)/ {
				frames[depth] = frames[depth] ? 0 : 1
				next
			}
			depth > 0 && /^[[:space:]]*#[[:space:]]*endif([[:space:]]|$)/ {
				delete frames[depth]
				depth--
				next
			}
			/^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"][^>"]*[Ii][Mm][Gg][Uu][Ii][^>"]*[>"]/ {
				if (depth == 0 || !frames[depth]) {
					printf "%s:%d:%s\n", path, NR, $0
				}
			}
		' "$1"
	}
	non_ui_imgui_hits=""
	for pj in packs/*/pack.json; do
		[[ -f "$pj" ]] || continue
		pdir="$(dirname "$pj")"
		pname="$(basename "$pdir")"
		[[ -d "$pdir/src" ]] || continue
		case "$pname" in
			*Ui|rigImGui|rigImTui|rigNodeEditor|rigCodeEditor|rigAgentty|rigColibri|rigDocumentShell)
				continue
				;;
		esac
		# Fast path: rg for imgui includes, then drop RIGKIT_HAS_RIGIMGUI-guarded ones.
		cand="$(search '^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"][^>"]*imgui[^>"]*[>"]' "$pdir/src" || true)"
		pack_hits=""
		if [[ -n "$cand" ]]; then
			# Unique files that still need the ifdef filter.
			while IFS= read -r srcf; do
				srcf="${srcf//\\//}"
				[[ -n "$srcf" ]] || continue
				file_hits="$(filter_guarded_imgui_hits "$srcf")"
				[[ -n "$file_hits" ]] || continue
				pack_hits="${pack_hits}${file_hits}"$'\n'
			done < <(printf '%s\n' "$cand" | sed -E 's/:.*//' | sort -u)
		fi
		# Zero allowlist — every non-UI pack must guard optional ImGui includes.
		if [[ -n "$pack_hits" ]]; then
			non_ui_imgui_hits="${non_ui_imgui_hits}${pack_hits}"
		fi
	done
	if [[ -n "$non_ui_imgui_hits" ]]; then
		hit "ImGui include inside non-UI pack — move UI to a *Ui pack or guard optional adapter behind RIGKIT_HAS_RIGIMGUI"
		echo "$non_ui_imgui_hits" >&2
	fi

	# Gate E: no filesystem / fstream / appPaths inside *Component data packs (zero allowlist).
	comp_io_hits=""
	for pj in packs/*Component/pack.json; do
		[[ -f "$pj" ]] || continue
		pdir="$(dirname "$pj")"
		[[ -d "$pdir/src" ]] || continue
		hits="$(search '(^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"](filesystem|fstream|[^>"]*AppPaths\.h)[>"]|\bappPaths::)' "$pdir/src" || true)"
		if [[ -n "$hits" ]]; then
			comp_io_hits="${comp_io_hits}${hits}"$'\n'
		fi
	done
	if [[ -n "$comp_io_hits" ]]; then
		hit "filesystem / fstream / appPaths inside *Component data pack — move disk I/O to a CODE pack"
		echo "$comp_io_hits" >&2
	fi

	# Gate F: packs/rigGui must stay toolkit-free (zero ImGui / GL / GLFW).
	if [[ -d packs/rigGui/src ]]; then
		riggui_hits="$(search '^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]([^>"]*imgui|glad/|GLFW/|GL/|GLES)' packs/rigGui/src || true)"
		if [[ -n "$riggui_hits" ]]; then
			hit "toolkit/GL/GLFW include inside packs/rigGui/src — rigGui must stay toolkit-free"
			echo "$riggui_hits" >&2
		fi
	fi

	# Gate G: no private standalone ImGuiPanel("Layers") or ImGuiPanel("Properties") outside rigImGui.
	# Domain layers/properties drawers register a PanelSlot on panel::kLayers / panel::kProperties.
	dup_dock_hits="$(search 'ImGuiPanel[[:space:]]*\([[:space:]]*"(Layers|Properties)"' examples packs \
		| grep -vE '^packs[/\\]rigImGui[/\\]src[/\\]' || true)"
	if [[ -n "$dup_dock_hits" ]]; then
		hit "private standalone ImGuiPanel(\"Layers\"|\"Properties\") outside rigImGui — register a PanelSlot on panel::kLayers / panel::kProperties instead"
		echo "$dup_dock_hits" >&2
	fi

	# Gate H: canonical pack-presence defines — every pack publishes RIGKIT_HAS_<UPPER_PACK_ID>=1 PUBLIC
	# (via its own CMakeLists.txt and RigKitPacks.cmake). No per-consumer RIG<CONSUMER>_HAS_<PACK>
	# aliases, no short RIG_HAS_* variants, and no consumer re-defining another pack's RIGKIT_HAS_RIG*.
	short_has_hits="$(search '\bRIG_HAS_[A-Z0-9_]*\b' src examples packs docs AGENTS.md || true)"
	if [[ -n "$short_has_hits" ]]; then
		hit "non-canonical RIG_HAS_* macro — use RIGKIT_HAS_<UPPER_PACK_ID> published PUBLIC by the owning pack"
		echo "$short_has_hits" >&2
	fi
	alias_has_hits="$(search '\bRIG[A-Z0-9]+_HAS_(PAINTY|IMGUI|IMTUI|TUIMUI|RIG[A-Z0-9]+|PLOT|PLOT_COMPONENT|SVG|GENERATORS|OBJ|SCOPE|AUDIO|VIDEO|NODEBUS|PSD|PDFWRITE|TRUETYPE|GENIMAGE|LLM|LLAMA|STABLEDIFFUSION|VIEWWRITE)\b|\bRIGPDF_HAS_VARFONT\b' packs examples \
		| grep -vE 'RIGKIT_HAS_RIG[A-Z0-9_]+' || true)"
	if [[ -n "$alias_has_hits" ]]; then
		hit "per-consumer pack-presence macro alias — link the pack and test its PUBLIC RIGKIT_HAS_<UPPER_PACK_ID> define"
		echo "$alias_has_hits" >&2
	fi
	foreign_has_hits="$(
		search 'target_compile_definitions[[:space:]]*\([^)]*\bRIGKIT_HAS_RIG[A-Z0-9_]*' packs/*/CMakeLists.txt | awk '
			{
				file = $0
				sub(/:.*/, "", file)
				pname = file
				sub(/^packs[\/\\]/, "", pname)
				sub(/[\/\\]CMakeLists\.txt$/, "", pname)
				upper = toupper(pname)
				gsub(/[^A-Z0-9_]/, "_", upper)
				if (match($0, /RIGKIT_HAS_RIG[A-Z0-9_]+/)) {
					macro = substr($0, RSTART, RLENGTH)
					if (macro != "RIGKIT_HAS_" upper && !(pname == "rigNode" && macro == "RIGKIT_HAS_RIGNODEBUS") && !(pname == "rigAudio" && macro == "RIGKIT_HAS_RIGAUDIOBUS")) {
						print $0
					}
				}
			}
		'
	)"
	if [[ -n "$foreign_has_hits" ]]; then
		hit "pack CMakeLists.txt sets another pack's RIGKIT_HAS_RIG* define — the owning pack publishes it PUBLIC"
		echo "$foreign_has_hits" >&2
	fi

	# Gate I: MCU-portable packs (packs/*/library.json) must keep MCU-shipped sources
	# free of desktop host headers (IPack/PackRegistry/RigKitEngine/spdlog/entt/ImGui/GL)
	# and must guard desktop `rigkit` linking behind `if(TARGET rigkit)` in CMakeLists.txt.
	if command -v python3 >/dev/null 2>&1; then
		MCU_PY=python3
	elif command -v python >/dev/null 2>&1; then
		MCU_PY=python
	else
		MCU_PY=
	fi
	if [[ -n "$MCU_PY" ]]; then
		mcu_hits="$("$MCU_PY" - <<'PY'
import fnmatch
import json
import pathlib
import re

banned_inc = re.compile(
	r'^\s*#\s*include\s*[<"]([^>"]*(core/pack/IPack\.h|PackRegistry\.h|RigKitEngine\.h|spdlog/|entt/|imgui|GLFW/|glad/))',
	re.IGNORECASE,
)

hits = []
for lj in sorted(pathlib.Path("packs").glob("*/library.json")):
	pdir = lj.parent
	pname = pdir.name
	src_dir = pdir / "src"
	if not src_dir.is_dir():
		continue
	try:
		data = json.loads(lj.read_text(encoding="utf-8"))
	except Exception as exc:
		hits.append(f"{lj}: invalid JSON ({exc})")
		continue
	filters = data.get("build", {}).get("srcFilter", ["+<*>"])

	def included(rel_posix: str) -> bool:
		keep = False
		for rule in filters:
			if len(rule) < 4 or rule[0] not in ("+", "-") or rule[1] != "<" or rule[-1] != ">":
				continue
			pat = rule[2:-1]
			if fnmatch.fnmatch(rel_posix, pat) or fnmatch.fnmatch(pathlib.PurePosixPath(rel_posix).name, pat):
				keep = (rule[0] == "+")
		return keep

	for f in sorted(src_dir.rglob("*")):
		if f.suffix.lower() not in (".c", ".cpp", ".cc", ".cxx", ".h", ".hpp"):
			continue
		rel = f.relative_to(src_dir).as_posix()
		# For headers, skip a header paired with an explicitly excluded desktop .cpp (e.g. rigDmx.h).
		if f.suffix.lower() in (".h", ".hpp"):
			paired_cpp = f.with_suffix(".cpp")
			if paired_cpp.exists() and not included(paired_cpp.relative_to(src_dir).as_posix()):
				continue
		elif not included(rel):
			continue
		text = f.read_text(encoding="utf-8", errors="ignore")
		for idx, line in enumerate(text.splitlines(), 1):
			if banned_inc.search(line):
				hits.append(f"{f.as_posix()}:{idx}: MCU pack core includes desktop host header ({line.strip()})")

	cm = pdir / "CMakeLists.txt"
	if cm.is_file():
		depth = 0
		in_rigkit_guard = []
		for idx, line in enumerate(cm.read_text(encoding="utf-8", errors="ignore").splitlines(), 1):
			stripped = line.strip()
			if stripped.startswith("#"):
				continue
			if re.match(r'^if\s*\(', stripped, re.IGNORECASE):
				depth += 1
				is_guard = bool(re.search(r'TARGET\s+rigkit\b', stripped))
				in_rigkit_guard.append(is_guard or (in_rigkit_guard[-1] if in_rigkit_guard else False))
			elif re.match(r'^elseif\s*\(', stripped, re.IGNORECASE) and in_rigkit_guard:
				in_rigkit_guard[-1] = bool(re.search(r'TARGET\s+rigkit\b', stripped))
			elif re.match(r'^else\s*\(', stripped, re.IGNORECASE) and in_rigkit_guard:
				in_rigkit_guard[-1] = False
			elif re.match(r'^endif\s*\(', stripped, re.IGNORECASE) and in_rigkit_guard:
				in_rigkit_guard.pop()
				depth = max(0, depth - 1)
			elif re.search(r'target_link_libraries\s*\([^)]*\brigkit\b', stripped):
				if not (in_rigkit_guard and in_rigkit_guard[-1]):
					hits.append(f"{cm.as_posix()}:{idx}: MCU pack links rigkit outside if(TARGET rigkit)")

print("\n".join(hits))
PY
)"
		if [[ -n "$mcu_hits" ]]; then
			hit "MCU-portable pack (library.json) violates host-free core boundary (see packs/README.md#dual-target-packs)"
			echo "$mcu_hits" >&2
		fi
	fi

	# Gate J: no inline GLSL string literals in packs/*/src/.
	# Pack shaders live in packs/<pack>/data/shaders/<pack>/*.glsl and load via
	# rigRendering::ShaderLibrary (docs/plan_shaders.md). Only core
	# src/rendering/OpenGLRenderer.cpp keeps its tiny 2D fallback inline.
	if command -v python3 >/dev/null 2>&1; then
		SH_PY=python3
	elif command -v python >/dev/null 2>&1; then
		SH_PY=python
	else
		SH_PY=
	fi
	if [[ -n "$SH_PY" ]]; then
		inline_shader_hits="$("$SH_PY" - <<'PY'
import pathlib
import re

pat = re.compile(r'#version\s+(?:100|120|150|300|330|4[0-6]0)\b|R"GLSL\(')

# Prelude stitcher itself (not a shader asset).
infra = {
	"packs/rigRendering/src/ShaderLibrary.cpp",
	# Passes a "#version NNN" string to ImGui_ImplOpenGL3_Init (not an inline shader).
	"packs/rigImGui/src/Mui.cpp",
}

hits = []
for src_dir in sorted(pathlib.Path("packs").glob("*/src")):
	if not src_dir.is_dir():
		continue
	for f in sorted(src_dir.rglob("*")):
		if f.suffix.lower() not in (".c", ".cpp", ".cc", ".cxx", ".h", ".hpp"):
			continue
		if "third_party" in f.parts or "build" in f.parts:
			continue
		rel = f.as_posix()
		if rel in infra:
			continue
		text = f.read_text(encoding="utf-8", errors="ignore")
		for idx, line in enumerate(text.splitlines(), 1):
			stripped = line.lstrip()
			if stripped.startswith("//") or stripped.startswith("*") or stripped.startswith("/*"):
				continue
			code = line.split("//", 1)[0]
			if pat.search(code):
				hits.append(f"{rel}:{idx}: {stripped[:120]}")
				break

print("\n".join(hits))
PY
)"
		if [[ -n "$inline_shader_hits" ]]; then
			hit "inline GLSL string in packs/*/src/ — put shaders in packs/<pack>/data/shaders/<pack>/*.glsl and load via ShaderLibrary (docs/plan_shaders.md)"
			echo "$inline_shader_hits" >&2
		fi
	fi

	# Gate K: namespaces follow docs/namespaces.md.
	# rig:: is the flat artist surface; host and packs live in rigkit::<domain>;
	# lowercase/camelCase segments; internals spelled `detail`; no global namespaces.
	if [[ -n "$SH_PY" ]]; then
		ns_hits="$("$SH_PY" tools/check_namespaces.py || true)"
		if [[ -n "$ns_hits" ]]; then
			hit "namespace outside docs/namespaces.md (rig:: is flat; use rigkit::<domain>, camelCase, detail)"
			echo "$ns_hits" >&2
		fi
	fi

	# Gate L: pack convenience umbrellas U_<packId>.h (docs/includes.md).
	# Apps may include them; pack sources keep leaf headers. Each umbrella
	# lists that pack's public surface only.
	if [[ -n "$SH_PY" ]]; then
		umbrella_hits="$("$SH_PY" tools/check_pack_umbrellas.py || true)"
		if [[ -n "$umbrella_hits" ]]; then
			hit "pack umbrella U_<packId>.h missing, incomplete, or included from pack sources (docs/includes.md)"
			echo "$umbrella_hits" >&2
		fi
	else
		hit "pack umbrella check needs python3 or python"
	fi
fi

# --- Host path & locale safety (src/) ------------------------------------------
# Never mutate process locale (breaks float parsing and MSYS2/MinGW UTF-8),
# never call throwing fs::canonical() or no-arg fs::current_path() in host src/.
locale_hits="$(search '\b(std::locale|setlocale)[[:space:]]*\(' src || true)"
if [[ -n "$locale_hits" ]]; then
	hit "std::locale / setlocale in src/ — breaks decimal parsing and MSYS2/MinGW UTF-8"
	echo "$locale_hits" >&2
fi
fs_throw_hits="$(search '(std::filesystem|fs)::(canonical[[:space:]]*\(|current_path[[:space:]]*\([[:space:]]*\))' src || true)"
if [[ -n "$fs_throw_hits" ]]; then
	hit "throwing fs::canonical() or no-arg fs::current_path() in src/ — use appPaths / std::error_code"
	echo "$fs_throw_hits" >&2
fi

# --- Self-contained Windows build/bin/ (no missing MSYS2/MinGW DLLs) ----------
# add_rigkit_application must statically link MinGW GCC/libstdc++/winpthread and
# invoke cmake/RigKitDeployWinDeps.cmake at POST_BUILD for any remaining DLLs.
if [[ ! -f cmake/RigKitDeployWinDeps.cmake ]]; then
	hit "missing cmake/RigKitDeployWinDeps.cmake (self-contained Windows runtime deploy)"
fi
if [[ -f CMakeLists.txt ]]; then
	for tok in '-static-libgcc' '-static-libstdc++' '-lwinpthread' 'RigKitDeployWinDeps.cmake'; do
		if ! grep -Fq -- "$tok" CMakeLists.txt; then
			hit "CMakeLists.txt missing '$tok' — Windows/MinGW apps must produce self-contained build/bin/"
		fi
	done
fi

if [[ "$FAIL" -ne 0 ]]; then
	echo "" >&2
	echo "Ten Commandments invariant check failed. See docs/contract/commandments.md" >&2
	exit 1
fi

echo "OK: check-invariants (Ten Commandments machine gates)"
