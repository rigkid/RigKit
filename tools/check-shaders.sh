#!/usr/bin/env bash
# Validate every pack GLSL shader under packs/*/data/shaders/ (and pack examples)
# against BOTH GLSL ES 1.00 (Raspberry Pi floor) and GLSL 3.30 core (desktop)
# using glslangValidator. Mirrors ShaderLibrary's prelude stitching and #include expansion.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STRICT=0
if [[ "${1:-}" == "--strict" ]]; then
	STRICT=1
fi

if ! command -v glslangValidator >/dev/null 2>&1; then
	if [[ "$STRICT" -eq 1 ]]; then
		echo "ERROR: glslangValidator not found on PATH (--strict)" >&2
		exit 1
	fi
	echo "WARN: glslangValidator not found on PATH; skipping shader compile gate"
	exit 0
fi

python3 - "$ROOT" <<'PY'
import os
import re
import subprocess
import sys
import tempfile

root = sys.argv[1]
glslang = "glslangValidator"

FULLSCREEN_FRAG_ES = (
    "#version 100\n"
    "#define RIG_GLES 1\n"
    "precision mediump float;\n"
    "#define RIG_IN varying\n"
    "#define RIG_OUT_COLOR gl_FragColor\n"
    "#define rigSample texture2D\n"
    "#define texture2D texture2D\n"
    "varying vec2 vUv;\n"
    "uniform sampler2D uTex;\n"
)

FULLSCREEN_FRAG_GL = (
    "#version 330 core\n"
    "#define RIG_GLES 0\n"
    "#define RIG_IN in\n"
    "#define RIG_OUT_COLOR FragColor\n"
    "#define rigSample texture\n"
    "#define texture2D texture\n"
    "in vec2 vUv;\n"
    "uniform sampler2D uTex;\n"
    "out vec4 FragColor;\n"
)

RAW_FRAG_ES = (
    "#version 100\n"
    "#define RIG_GLES 1\n"
    "precision mediump float;\n"
    "#define RIG_IN varying\n"
    "#define RIG_OUT_COLOR gl_FragColor\n"
    "#define rigSample texture2D\n"
)

RAW_FRAG_GL = (
    "#version 330 core\n"
    "#define RIG_GLES 0\n"
    "#define RIG_IN in\n"
    "#define RIG_OUT_COLOR FragColor\n"
    "#define rigSample texture\n"
    "out vec4 FragColor;\n"
)

RAW_VERT_ES = (
    "#version 100\n"
    "#define RIG_GLES 1\n"
    "#define RIG_IN attribute\n"
    "#define RIG_OUT varying\n"
    "#define rigSample texture2D\n"
)

RAW_VERT_GL = (
    "#version 330 core\n"
    "#define RIG_GLES 0\n"
    "#define RIG_IN in\n"
    "#define RIG_OUT out\n"
    "#define texture2D texture\n"
    "#define rigSample texture\n"
)


# Include expansion and the #version tests are shared with the SPIR-V bake (tools/rigshaderc.py).
sys.path.insert(0, os.path.join(root, "tools"))
from rigshaderc import expand_includes, has_version, is_vulkan_glsl  # noqa: E402


def check_source(tmp_dir, label, stage, src):
    ext = ".frag" if stage == "frag" else ".vert"
    p = os.path.join(tmp_dir, "check" + ext)
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        f.write(src)
    cmd = [glslang, "-S", stage, p]
    if is_vulkan_glsl(src):
        cmd.insert(1, "-V")  # Vulkan semantics: push constants, locations, no loose uniforms
    res = subprocess.run(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    if res.returncode != 0:
        print(f"FAIL [{label}]:\n{res.stdout.strip()}", file=sys.stderr)
        return False
    return True


shader_roots = []
packs_dir = os.path.join(root, "packs")
if os.path.isdir(packs_dir):
    for pack in sorted(os.listdir(packs_dir)):
        pdir = os.path.join(packs_dir, pack)
        if not os.path.isdir(pdir):
            continue
        sr = os.path.join(pdir, "data", "shaders")
        if os.path.isdir(sr):
            shader_roots.append(sr)
        ex_root = os.path.join(pdir, "examples")
        if os.path.isdir(ex_root):
            for ex in sorted(os.listdir(ex_root)):
                esr = os.path.join(ex_root, ex, "data", "shaders")
                if os.path.isdir(esr):
                    shader_roots.append(esr)

passed = 0
failed = 0

with tempfile.TemporaryDirectory() as tmp_dir:
    for sr in shader_roots:
        for dirpath, _, filenames in os.walk(sr):
            norm_parts = os.path.relpath(dirpath, sr).replace("\\", "/").split("/")
            if "common" in norm_parts:
                continue
            for fn in sorted(filenames):
                if fn.endswith(".spv"):
                    continue  # baked binaries sit next to their .glsl
                full = os.path.join(dirpath, fn)
                rel = os.path.relpath(full, root).replace("\\", "/")
                try:
                    body = expand_includes(full, shader_roots)
                except Exception as exc:
                    print(f"FAIL [{rel}]: {exc}", file=sys.stderr)
                    failed += 1
                    continue

                if fn.endswith(".frag.glsl"):
                    if has_version(body):
                        ok = check_source(tmp_dir, f"{rel} (verbatim)", "frag", body)
                        passed += int(ok)
                        failed += int(not ok)
                    else:
                        use_raw = "RIG_IN " in body
                        es_pre = RAW_FRAG_ES if use_raw else FULLSCREEN_FRAG_ES
                        gl_pre = RAW_FRAG_GL if use_raw else FULLSCREEN_FRAG_GL
                        for dialect, pre in (("ES100", es_pre), ("GL330", gl_pre)):
                            ok = check_source(tmp_dir, f"{rel} [{dialect}]", "frag", pre + body)
                            passed += int(ok)
                            failed += int(not ok)
                elif fn.endswith(".vert.glsl"):
                    if has_version(body):
                        ok = check_source(tmp_dir, f"{rel} (verbatim)", "vert", body)
                        passed += int(ok)
                        failed += int(not ok)
                    else:
                        for dialect, pre in (("ES100", RAW_VERT_ES), ("GL330", RAW_VERT_GL)):
                            ok = check_source(tmp_dir, f"{rel} [{dialect}]", "vert", pre + body)
                            passed += int(ok)
                            failed += int(not ok)
                elif fn.endswith(".es.frag") or fn.endswith(".gl330.frag"):
                    ok = check_source(tmp_dir, rel, "frag", body)
                    passed += int(ok)
                    failed += int(not ok)
                elif fn.endswith(".es.vert") or fn.endswith(".gl330.vert"):
                    ok = check_source(tmp_dir, rel, "vert", body)
                    passed += int(ok)
                    failed += int(not ok)

# Portable shaders must also translate to Vulkan GLSL (tools/rigshaderc.py): every program
# compiles with glslang -V, validates with spirv-val when present, and its std140 layout
# matches glslang's reflection.
vulkan_programs = 0
include_args = [arg for sr in shader_roots for arg in ("--include-root", sr)]
for sr in shader_roots:
    res = subprocess.run(
        [sys.executable, os.path.join(root, "tools", "rigshaderc.py"), "check",
         "--data-root", os.path.dirname(sr)] + include_args,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    if res.returncode != 0:
        print(res.stderr.strip(), file=sys.stderr)
        failed += max(1, res.stderr.count("FAIL ["))
    m = re.search(r"checked (\d+) program", res.stdout)
    vulkan_programs += int(m.group(1)) if m else 0

if failed > 0:
    print(f"ERROR: check-shaders failed ({failed} failed, {passed} passed)", file=sys.stderr)
    sys.exit(1)

print(f"OK: check-shaders ({passed} ES100+GL330 checks, {vulkan_programs} Vulkan programs baked)")
PY

python3 "$ROOT/tools/test_rigshaderc.py" 2>&1 | tail -n 3
