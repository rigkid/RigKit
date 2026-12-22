#!/usr/bin/env python3
"""Unit tests for tools/rigshaderc.py (translation only; no glslang needed).

    python3 tools/test_rigshaderc.py
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import rigshaderc as rs  # noqa: E402


def stage(kind, body):
    return rs.Stage(kind, f"test.{kind}.glsl", body)


class Std140Test(unittest.TestCase):
    def test_matches_glslang_reflection(self):
        # Offsets glslang reports for the same block (checked by hand with `glslangValidator -q`).
        members, size = rs.std140_layout(
            [
                ("float", "a", 0),
                ("vec3", "b", 0),
                ("float", "c", 0),
                ("float", "d", 3),
                ("mat3", "m", 0),
                ("vec2", "e", 0),
            ]
        )
        offsets = {m["name"]: m["offset"] for m in members}
        self.assertEqual(offsets, {"a": 0, "b": 16, "c": 28, "d": 32, "m": 80, "e": 128})
        self.assertEqual(size, 144)  # rounded up to a vec4

    def test_array_stride_is_a_vec4(self):
        members, _ = rs.std140_layout([("float", "w", 64)])
        self.assertEqual(members[0]["arrayStride"], 16)
        self.assertEqual(members[0]["count"], 64)

    def test_unknown_type_is_refused(self):
        with self.assertRaises(rs.ShaderError):
            rs.std140_layout([("Light", "uLight", 0)])


class ParseTest(unittest.TestCase):
    def test_declarations_are_collected_and_removed(self):
        s = stage(
            "frag",
            "uniform float uA, uB;\n"
            "uniform vec4 uColors[4]; // palette\n"
            "uniform sampler2D uMask;\n"
            "void main() {}\n",
        )
        self.assertEqual([u[1] for u in s.uniforms], ["uA", "uB", "uColors"])
        self.assertEqual(s.uniforms[2], ("vec4", "uColors", 4))
        self.assertEqual(s.samplers, [("sampler2D", "uMask")])
        self.assertTrue(s.fullscreen)

    def test_rig_in_makes_a_fragment_raw(self):
        self.assertFalse(stage("frag", "RIG_IN vec2 vTex;\nvoid main() {}\n").fullscreen)

    def test_symbolic_array_size_is_refused(self):
        with self.assertRaises(rs.ShaderError):
            stage("frag", "uniform vec4 uC[MAX];\n")

    def test_sampler_array_is_refused(self):
        with self.assertRaises(rs.ShaderError):
            stage("frag", "uniform sampler2D uT[2];\n")


class ProgramTest(unittest.TestCase):
    def test_fullscreen_pass_gets_generated_vertex_and_utex(self):
        p = rs.Program("x/blit", stage("frag", "void main() { RIG_OUT_COLOR = rigSample(uTex, vUv); }\n"))
        self.assertTrue(p.vert_generated)
        self.assertEqual(p.samplers, [{"name": "uTex", "type": "sampler2D", "binding": 1}])
        text = p.source(p.frag)
        self.assertIn("layout(location = 0) in vec2 vUv;", text)
        self.assertIn("layout(set = 0, binding = 1) uniform sampler2D uTex;", text)
        self.assertEqual(p.manifest()["vert"], "blit.vert.spv")

    def test_uniforms_are_unioned_across_stages(self):
        vert = stage("vert", "RIG_IN vec2 aPos;\nuniform mat4 uMvp;\nuniform float uT;\nvoid main() {}\n")
        frag = stage("frag", "uniform float uT;\nuniform vec4 uColor;\nvoid main() {}\n")
        p = rs.Program("x/p", frag, vert)
        self.assertEqual([m["name"] for m in p.uniform_members], ["uMvp", "uT", "uColor"])
        self.assertEqual(p.uniform_members[1]["offset"], 64)
        self.assertEqual(p.uniform_members[2]["offset"], 80)
        self.assertFalse(p.frag.fullscreen)  # the vertex shader passes no vUv: drawn raw
        self.assertEqual(p.attribs, [{"name": "aPos", "type": "vec2", "location": 0}])

    def test_vertex_clip_z_is_remapped_to_vulkan_range(self):
        vert = stage("vert", "RIG_IN vec2 aPos;\nuniform mat4 uMvp;\nvoid main() { gl_Position = uMvp * vec4(aPos, 0.0, 1.0); }\n")
        p = rs.Program("x/p", stage("frag", "void main() {}\n"), vert)
        text = p.source(p.vert)
        self.assertIn("void rigUserMain()", text)
        self.assertIn("gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;", text)
        self.assertNotIn("rigUserMain", rs._FULLSCREEN_VERT)

    def test_same_uniform_with_two_types_is_refused(self):
        vert = stage("vert", "uniform float uT;\nvoid main() {}\n")
        frag = stage("frag", "uniform int uT;\nvoid main() {}\n")
        with self.assertRaises(rs.ShaderError):
            rs.Program("x/p", frag, vert)

    def test_varyings_are_matched_by_name(self):
        vert = stage("vert", "RIG_IN vec2 aPos;\nRIG_OUT vec2 vA;\nRIG_OUT vec3 vB;\nvoid main() {}\n")
        frag = stage("frag", "RIG_IN vec3 vB;\nvoid main() {}\n")
        p = rs.Program("x/p", frag, vert)
        text = p.source(p.frag)
        self.assertIn("layout(location = 1) in vec3 vB;", text)
        self.assertIn("layout(location = 1) out vec3 vB;", p.source(p.vert))

    def test_missing_or_mistyped_varying_is_refused(self):
        vert = stage("vert", "RIG_OUT vec2 vA;\nvoid main() {}\n")
        with self.assertRaises(rs.ShaderError):
            rs.Program("x/p", stage("frag", "RIG_IN vec2 vZ;\nvoid main() {}\n"), vert)
        with self.assertRaises(rs.ShaderError):
            rs.Program("x/p", stage("frag", "RIG_IN vec3 vA;\nvoid main() {}\n"), vert)

    def test_line_numbers_are_kept(self):
        frag = stage("frag", "uniform float uA;\nvoid main() {\n\tRIG_OUT_COLOR = vec4(uA);\n}\n")
        text = rs.Program("x/p", frag).source(frag)
        body = text.split("#line 1\n", 1)[1].splitlines()
        self.assertEqual(body[0], "")  # the removed uniform line
        self.assertEqual(body[1], "void main() {")

    def test_vertex_builtin_names_are_translated(self):
        vert = stage("vert", "void main() { gl_Position = vec4(float(gl_VertexID), 0.0, 0.0, 1.0); }\n")
        frag = stage("frag", "void main() {}\n")
        text = rs.Program("x/p", frag, vert).source(vert)
        self.assertIn("gl_VertexIndex", text)
        self.assertNotIn("gl_VertexID", text)


if __name__ == "__main__":
    unittest.main()
