#!/usr/bin/env python3
"""rigshaderc - bake portable RigKit GLSL into Vulkan SPIR-V plus a layout manifest.

Usage (build runs it for you; see cmake/RigKitSpirv.cmake):

    rigshaderc.py bake  --data-root packs/rigRendering/data --out build/spirv [--include-root DIR]...
    rigshaderc.py check --data-root packs/rigRendering/data [--include-root DIR]...

The portable shaders under `<data>/shaders/**` (no `#version`, `RIG_IN` / `RIG_OUT` prelude
macros, loose `uniform`s) are what **rigGL** stitches for ES 1.00 and GL 3.30. Vulkan has no
loose uniforms and wants explicit locations and bindings, so this tool rewrites each program
into Vulkan GLSL 450 and compiles it with `glslangValidator -V`:

  * loose non-sampler uniforms of the whole program become one std140 block, set 0 binding 0
  * samplers get set 0, bindings 1.. in declaration order (`uTex` of a fullscreen pass first)
  * `RIG_IN` of a vertex shader are attributes, numbered in declaration order
  * `RIG_OUT` of a vertex shader and `RIG_IN` of its fragment shader are varyings, matched by
    name; a fullscreen fragment shader's `vUv` is location 0
  * a fragment shader with no vertex shader gets the standard fullscreen vertex shader

Per program `<dir>/<id>` it writes `<id>.vert.spv`, `<id>.frag.spv` and `<id>.vk.json`. The
JSON lists every uniform with its std140 offset, the sampler bindings, and the attribute and
varying locations, so a backend can set uniforms by name. Offsets are checked against
glslang's own reflection, so a packer bug fails the bake instead of corrupting a draw.

There is no Y flip in the output. The vertex shaders keep GL clip-space math and a generated
fullscreen vertex shader keeps `vUv` = 0 at clip y = -1, so a pass moves rows in memory order
exactly as in GL (a leaf keeps the viewport positive and flips triangle winding instead). User
vertex shaders get a wrapper that remaps clip z from GL's [-w, w] to Vulkan's [0, w]. Which edge
is v=0 is metadata on the texture, `rigkit::TextureYOrigin`
(src/rendering/TextureYOrigin.h), not something a shader or this tool changes. Mesh UVs follow
the RigWorks rule (bottom-left origin; a top-left host converts v' = 1 - v at import).

Only the default variant is baked. `ShaderLoadOptions::extraDefines` variants are runtime
text and have no `.spv`. Does not touch verbatim `#version` files; cmake handles those.
Needs Python 3.8+ and glslangValidator (Vulkan SDK or PATH).
"""

import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

INCLUDE_RE = re.compile(r'^\s*#include\s+"([^"]+)"\s*$')
VULKAN_VERSION_RE = re.compile(r"^#version\s+4\d\d(\s+core)?\s*$")

MANIFEST_VERSION = 1


class ShaderError(Exception):
    """A shader cannot be expressed in the Vulkan dialect."""


# --- shared with tools/check-shaders.sh --------------------------------------------------


def expand_includes(path, search_roots, depth=0):
    """Inline `#include "x"` the way ShaderLibrary does (own folder first, then the roots)."""
    if depth > 16:
        raise RuntimeError(f"include depth exceeded: {path}")
    with open(path, "r", encoding="utf-8") as f:
        lines = f.readlines()
    out = []
    cur_dir = os.path.dirname(path)
    for line in lines:
        m = INCLUDE_RE.match(line)
        if not m:
            out.append(line)
            continue
        inc = m.group(1)
        candidates = [os.path.join(cur_dir, inc)] + [os.path.join(r, inc) for r in search_roots]
        target = next((c for c in candidates if os.path.isfile(c)), None)
        if target is None:
            raise RuntimeError(f'missing #include "{inc}" in {path}')
        out.append(expand_includes(target, search_roots, depth + 1))
    return "".join(out)


def first_code_line(src):
    for line in src.splitlines():
        s = line.strip()
        if s and not s.startswith("//"):
            return s
    return ""


def has_version(src):
    return first_code_line(src).startswith("#version")


def is_vulkan_glsl(src):
    """Verbatim `#version 4xx` files are Vulkan GLSL (baked by cmake/RigKitSpirv.cmake)."""
    return bool(VULKAN_VERSION_RE.match(first_code_line(src)))


# --- std140 ------------------------------------------------------------------------------

# type -> (size, alignment, columns) in std140. `columns` > 1 marks matrices (each column is
# padded to a vec4 stride of 16 bytes).
_SCALARS = {"float": 4, "int": 4, "uint": 4, "bool": 4}
_VECS = {
    "vec2": 8, "ivec2": 8, "uvec2": 8, "bvec2": 8,
    "vec3": 12, "ivec3": 12, "uvec3": 12, "bvec3": 12,
    "vec4": 16, "ivec4": 16, "uvec4": 16, "bvec4": 16,
}
_VEC_ALIGN = {8: 8, 12: 16, 16: 16}
_MATS = {"mat2": (2, 8), "mat3": (3, 12), "mat4": (4, 16)}  # columns, column bytes


def _round_up(value, to):
    return (value + to - 1) // to * to


def std140_layout(members):
    """Offsets for [(type, name, count)] in std140. Returns (members, blockSize).

    `count` is 0 for a plain value, N for an array of N. Raises ShaderError on a type that
    this tool does not know (structs, doubles).
    """
    out = []
    offset = 0
    for gl_type, name, count in members:
        stride = 0
        if gl_type in _SCALARS:
            size, align = _SCALARS[gl_type], 4
        elif gl_type in _VECS:
            size = _VECS[gl_type]
            align = _VEC_ALIGN[size]
        elif gl_type in _MATS:
            cols, _ = _MATS[gl_type]
            size, align = cols * 16, 16
        else:
            raise ShaderError(f"uniform '{name}' has unsupported type '{gl_type}'")
        if count:
            # std140: array elements are rounded up to a vec4 stride.
            stride = _round_up(size, 16)
            size = stride * count
            align = 16
        offset = _round_up(offset, align)
        entry = {"name": name, "type": gl_type, "offset": offset}
        if count:
            entry["count"] = count
            entry["arrayStride"] = stride
        out.append(entry)
        offset += size
    return out, _round_up(offset, 16)


# --- parsing the portable dialect --------------------------------------------------------

_UNIFORM_RE = re.compile(
    r"^[ \t]*uniform[ \t]+(?:(?:lowp|mediump|highp)[ \t]+)?(\w+)[ \t]+([^;{}()]+);[ \t]*(?://.*)?$"
)
_IO_RE = re.compile(
    r"^[ \t]*(RIG_IN|RIG_OUT)[ \t]+(?:(?:lowp|mediump|highp)[ \t]+)?(\w+)[ \t]+(\w+)[ \t]*;"
    r"[ \t]*(?://.*)?$"
)
_NAME_RE = re.compile(r"^(\w+)(?:\[(\w+)\])?$")


class Stage:
    """One parsed stage: its body with declarations removed, and what it declared."""

    def __init__(self, kind, path, body):
        self.kind = kind  # "vert" or "frag"
        self.path = path
        self.uniforms = []  # (type, name, count)
        self.samplers = []  # (type, name)
        self.ins = []  # (type, name)
        self.outs = []  # (type, name)
        self.fullscreen = False
        self.lines = []
        self._parse(body)

    def _fail(self, line_no, message):
        raise ShaderError(f"{self.path}:{line_no}: {message}")

    def _parse(self, body):
        for number, line in enumerate(body.splitlines(), 1):
            io = _IO_RE.match(line)
            if io:
                direction, gl_type, name = io.groups()
                (self.ins if direction == "RIG_IN" else self.outs).append((gl_type, name))
                self.lines.append((direction, len(self.ins) + len(self.outs) - 1, line))
                continue
            uni = _UNIFORM_RE.match(line)
            if uni:
                gl_type, names = uni.groups()
                for raw in names.split(","):
                    nm = _NAME_RE.match(raw.strip())
                    if not nm:
                        self._fail(number, f"cannot parse uniform declaration '{raw.strip()}'")
                    name, dim = nm.groups()
                    count = 0
                    if dim is not None:
                        if not dim.isdigit():
                            self._fail(number, f"uniform array size '{dim}' must be a number")
                        count = int(dim)
                    if gl_type.startswith("sampler"):
                        if count:
                            self._fail(number, "sampler arrays are not supported")
                        self.samplers.append((gl_type, name))
                    else:
                        self.uniforms.append((gl_type, name, count))
                self.lines.append(("UNIFORM", 0, line))
                continue
            self.lines.append(("CODE", 0, line))
        if self.kind == "frag":
            # Same rule as tools/check-shaders.sh: a fragment shader that declares its own
            # RIG_IN is raw; otherwise it gets the fullscreen prelude (`vUv`, `uTex`).
            self.fullscreen = not self.ins


_FULLSCREEN_VERT = """#version 450
layout(location = 0) out vec2 vUv;
void main() {
\tvec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
\tvUv = p;
\tgl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
"""


def _prelude(kind):
    common = (
        "#version 450\n"
        "#define RIG_GLES 0\n"
        "#define texture2D texture\n"
        "#define rigSample(tex, uv) texture((tex), (uv))\n"
    )
    if kind == "frag":
        common += "#define RIG_OUT_COLOR FragColor\nlayout(location = 0) out vec4 FragColor;\n"
    return common


class Program:
    """A vertex/fragment pair (or a fragment alone) translated to Vulkan GLSL 450."""

    def __init__(self, ident, frag, vert=None):
        self.ident = ident
        self.frag = frag
        self.vert = vert
        self.uniform_members = []
        self.uniform_size = 0
        self.samplers = []  # {"name","type","binding"}
        self.attribs = []
        self.varyings = []
        if vert is not None and not any(n == "vUv" for _, n in vert.outs):
            # A paired vertex shader that does not pass `vUv` means the pass is drawn raw
            # (geometry, no `uTex`), so the fullscreen prelude does not apply.
            frag.fullscreen = False
        self.vert_generated = vert is None and frag.fullscreen
        self._plan()

    def _plan(self):
        stages = [s for s in (self.vert, self.frag) if s]

        merged = []
        seen = {}
        for stage in stages:
            for gl_type, name, count in stage.uniforms:
                key = (gl_type, count)
                if name in seen:
                    if seen[name] != key:
                        raise ShaderError(
                            f"{self.ident}: uniform '{name}' has different types in vert and frag"
                        )
                    continue
                seen[name] = key
                merged.append((gl_type, name, count))
        self.uniform_members, self.uniform_size = std140_layout(merged)

        sampler_decls = []
        if self.frag.fullscreen:
            sampler_decls.append(("sampler2D", "uTex"))
        for stage in stages:
            for decl in stage.samplers:
                if decl[1] not in [d[1] for d in sampler_decls]:
                    sampler_decls.append(decl)
        self.samplers = [
            {"name": name, "type": gl_type, "binding": 1 + index}
            for index, (gl_type, name) in enumerate(sampler_decls)
        ]

        if self.vert:
            self.attribs = [
                {"name": n, "type": t, "location": i} for i, (t, n) in enumerate(self.vert.ins)
            ]
            self.varyings = [
                {"name": n, "type": t, "location": i} for i, (t, n) in enumerate(self.vert.outs)
            ]
            by_name = {v["name"]: v for v in self.varyings}
            wanted = list(self.frag.ins)
            if self.frag.fullscreen:
                wanted = [("vec2", "vUv")]
            for gl_type, name in wanted:
                match = by_name.get(name)
                if match is None:
                    raise ShaderError(
                        f"{self.ident}: fragment input '{name}' has no matching vertex output"
                    )
                if match["type"] != gl_type:
                    raise ShaderError(
                        f"{self.ident}: '{name}' is {match['type']} in vert but {gl_type} in frag"
                    )
        elif self.frag.fullscreen:
            self.varyings = [{"name": "vUv", "type": "vec2", "location": 0}]
        else:
            self.varyings = [
                {"name": n, "type": t, "location": i} for i, (t, n) in enumerate(self.frag.ins)
            ]

    def _block(self):
        text = ""
        if self.uniform_members:
            text += "layout(std140, set = 0, binding = 0) uniform Params {\n"
            for m in self.uniform_members:
                arr = f"[{m['count']}]" if "count" in m else ""
                text += f"\t{m['type']} {m['name']}{arr};\n"
            text += "};\n"
        for s in self.samplers:
            text += f"layout(set = 0, binding = {s['binding']}) uniform {s['type']} {s['name']};\n"
        return text

    def source(self, stage):
        """Vulkan GLSL 450 text for @p stage (a Stage of this program)."""
        text = _prelude(stage.kind)
        if stage.kind == "frag" and stage.fullscreen:
            loc = next(v["location"] for v in self.varyings if v["name"] == "vUv")
            text += f"layout(location = {loc}) in vec2 vUv;\n"
        text += self._block()
        text += "#line 1\n"

        ins = {"vert": self.attribs, "frag": self.varyings}[stage.kind]
        in_loc = {v["name"]: v["location"] for v in ins}
        out_loc = {v["name"]: v["location"] for v in self.varyings}
        in_index = out_index = 0
        for tag, _, line in stage.lines:
            if tag == "UNIFORM":
                text += "\n"
            elif tag == "RIG_IN":
                gl_type, name = stage.ins[in_index]
                in_index += 1
                loc = in_loc[name]
                text += f"layout(location = {loc}) in {gl_type} {name};\n"
            elif tag == "RIG_OUT":
                gl_type, name = stage.outs[out_index]
                out_index += 1
                text += f"layout(location = {out_loc[name]}) out {gl_type} {name};\n"
            else:
                text += line + "\n"
        text = re.sub(r"\bgl_VertexID\b", "gl_VertexIndex", text)
        text = re.sub(r"\bgl_InstanceID\b", "gl_InstanceIndex", text)
        if stage.kind == "vert":
            # GL clips z to [-w, w], Vulkan to [0, w]. Remap after the user's main so GL-style
            # projection matrices keep working and depth ordering is unchanged.
            text, renamed = re.subn(r"\bvoid\s+main\s*\(\s*\)", "void rigUserMain()", text, count=1)
            if renamed:
                text += (
                    "\nvoid main() {\n"
                    "\trigUserMain();\n"
                    "\tgl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;\n"
                    "}\n"
                )
        return text

    def manifest(self):
        return {
            "version": MANIFEST_VERSION,
            "id": self.ident,
            "dialect": "vulkan450",
            "vert": os.path.basename(self.ident) + ".vert.spv" if self.vert or self.vert_generated else None,
            "frag": os.path.basename(self.ident) + ".frag.spv",
            "vertGenerated": self.vert_generated,
            "uniformBlock": {
                "set": 0,
                "binding": 0,
                "size": self.uniform_size,
                "members": self.uniform_members,
            },
            "samplers": [dict(s, set=0) for s in self.samplers],
            "attribs": self.attribs,
            "varyings": self.varyings,
        }


# --- glslang -----------------------------------------------------------------------------


def find_glslang(explicit=None):
    if explicit:
        return explicit
    for key in ("VULKAN_SDK",):
        sdk = os.environ.get(key)
        if sdk:
            for sub in ("Bin", "bin"):
                for exe in ("glslangValidator.exe", "glslangValidator"):
                    cand = os.path.join(sdk, sub, exe)
                    if os.path.isfile(cand):
                        return cand
    return shutil.which("glslangValidator")


def find_spirv_val(glslang):
    """spirv-val next to glslangValidator, or on PATH. None when absent (validation skipped)."""
    here = os.path.dirname(glslang)
    for exe in ("spirv-val.exe", "spirv-val"):
        cand = os.path.join(here, exe)
        if os.path.isfile(cand):
            return cand
    return shutil.which("spirv-val")


_SPIRV_VAL = {"path": None}


def validate_spirv(path, label):
    tool = _SPIRV_VAL["path"]
    if not tool:
        return
    res = subprocess.run(
        [tool, "--target-env", "vulkan1.0", path],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    if res.returncode != 0:
        raise ShaderError(f"{label}: spirv-val:\n{res.stdout.strip()}")


_REFLECT_RE = re.compile(r"^(\w+): offset (-?\d+), type [0-9a-f]+, size (\d+)")


def compile_stage(glslang, stage_kind, source, out_path, label):
    """Compile @p source to @p out_path. Returns glslang's uniform offsets {name: offset}."""
    with tempfile.TemporaryDirectory() as tmp:
        src_path = os.path.join(tmp, "stage." + stage_kind)
        with open(src_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(source)
        res = subprocess.run(
            [glslang, "-V", "-q", "-S", stage_kind, "-o", out_path, src_path],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
    if res.returncode != 0:
        raise ShaderError(f"{label}:\n{res.stdout.strip()}")
    validate_spirv(out_path, label)
    offsets = {}
    in_uniforms = False
    for line in res.stdout.splitlines():
        if line.startswith("Uniform reflection:"):
            in_uniforms = True
            continue
        if line.endswith("reflection:"):
            in_uniforms = False
            continue
        if in_uniforms:
            m = _REFLECT_RE.match(line.strip())
            if m and int(m.group(2)) >= 0:
                offsets[m.group(1)] = int(m.group(2))
    return offsets


def verify_layout(program, offsets, label):
    expected = {m["name"]: m["offset"] for m in program.uniform_members}
    for name, offset in offsets.items():
        if name in expected and expected[name] != offset:
            raise ShaderError(
                f"{label}: std140 offset of '{name}' is {offset} in glslang, "
                f"{expected[name]} in rigshaderc"
            )


def bake_program(glslang, program, out_dir, keep_source=False):
    base = os.path.basename(program.ident)
    os.makedirs(out_dir, exist_ok=True)
    frag_src = program.source(program.frag)
    frag_out = os.path.join(out_dir, base + ".frag.spv")
    verify_layout(program, compile_stage(glslang, "frag", frag_src, frag_out, program.ident + " [frag]"),
                  program.ident + " [frag]")
    if program.vert:
        vert_src = program.source(program.vert)
        vert_out = os.path.join(out_dir, base + ".vert.spv")
        verify_layout(program, compile_stage(glslang, "vert", vert_src, vert_out, program.ident + " [vert]"),
                      program.ident + " [vert]")
    elif program.vert_generated:
        vert_src = _FULLSCREEN_VERT
        vert_out = os.path.join(out_dir, base + ".vert.spv")
        compile_stage(glslang, "vert", vert_src, vert_out, program.ident + " [fullscreen vert]")
    if keep_source:
        with open(os.path.join(out_dir, base + ".frag.vk.glsl"), "w", encoding="utf-8", newline="\n") as f:
            f.write(frag_src)
    with open(os.path.join(out_dir, base + ".vk.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(program.manifest(), f, indent=2)
        f.write("\n")


# --- discovering programs ----------------------------------------------------------------


def discover(data_root, include_roots):
    """Yield (ident, rel_dir, Program-or-ShaderError) for every portable program."""
    shader_root = os.path.join(data_root, "shaders")
    if not os.path.isdir(shader_root):
        return
    search = [shader_root] + list(include_roots)
    found = {}
    for dirpath, dirnames, filenames in os.walk(shader_root):
        dirnames[:] = sorted(d for d in dirnames if d != "common")
        for fn in sorted(filenames):
            for kind in ("frag", "vert"):
                suffix = f".{kind}.glsl"
                if fn.endswith(suffix):
                    found.setdefault((dirpath, fn[: -len(suffix)]), {})[kind] = os.path.join(dirpath, fn)
    for (dirpath, stem), files in sorted(found.items()):
        rel_dir = os.path.relpath(dirpath, data_root).replace("\\", "/")
        ident = os.path.relpath(os.path.join(dirpath, stem), shader_root).replace("\\", "/")
        try:
            stages = {}
            for kind, path in files.items():
                body = expand_includes(path, search)
                if has_version(body):
                    stages = None  # verbatim #version file: not a portable program
                    break
                stages[kind] = Stage(kind, os.path.relpath(path, data_root).replace("\\", "/"), body)
            if stages is None:
                continue
            if "frag" not in stages:
                continue  # ShaderLibrary needs a fragment shader
            yield ident, rel_dir, Program(ident, stages["frag"], stages.get("vert"))
        except (ShaderError, RuntimeError, UnicodeDecodeError) as exc:
            yield ident, rel_dir, ShaderError(str(exc))


def run(args):
    glslang = find_glslang(args.glslang)
    if not glslang:
        print("rigshaderc: glslangValidator not found (install the Vulkan SDK)", file=sys.stderr)
        return 2
    _SPIRV_VAL["path"] = find_spirv_val(glslang)
    out_root = args.out
    cleanup = None
    if args.command == "check":
        cleanup = tempfile.TemporaryDirectory()
        out_root = cleanup.name
    baked = failed = 0
    jobs = []
    for ident, rel_dir, program in discover(args.data_root, args.include_root):
        if args.only and args.only not in ident:
            continue
        if isinstance(program, ShaderError):
            print(f"FAIL [{ident}] {program}", file=sys.stderr)
            failed += 1
            continue
        jobs.append((ident, rel_dir, program))

    def one(job):
        ident, rel_dir, program = job
        try:
            bake_program(glslang, program, os.path.join(out_root, rel_dir), args.keep_source)
            return ident, None
        except ShaderError as exc:
            return ident, exc

    # glslang is a separate process per stage, so threads here just overlap the waiting.
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        for ident, error in pool.map(one, jobs):
            if error:
                print(f"FAIL [{ident}] {error}", file=sys.stderr)
                failed += 1
            else:
                baked += 1
    if cleanup:
        cleanup.cleanup()
    if args.stamp and failed == 0:
        os.makedirs(os.path.dirname(os.path.abspath(args.stamp)), exist_ok=True)
        with open(args.stamp, "w", encoding="utf-8") as f:
            f.write(f"{baked} programs\n")
    verb = "checked" if args.command == "check" else "baked"
    print(f"rigshaderc: {verb} {baked} program(s), {failed} failed")
    return 1 if failed else 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("command", choices=("bake", "check"))
    parser.add_argument("--data-root", required=True, help="pack data/ folder holding shaders/")
    parser.add_argument("--include-root", action="append", default=[],
                        help="extra folder searched for #include (repeatable)")
    parser.add_argument("--out", help="output folder (bake); mirrors data-root's layout")
    parser.add_argument("--stamp", help="file written when every program baked")
    parser.add_argument("--glslang", help="path to glslangValidator")
    parser.add_argument("--only", help="only programs whose id contains this text")
    parser.add_argument("--keep-source", action="store_true", help="also write <id>.frag.vk.glsl")
    args = parser.parse_args(argv)
    if args.command == "bake" and not args.out:
        parser.error("bake needs --out")
    return run(args)


if __name__ == "__main__":
    sys.exit(main())
