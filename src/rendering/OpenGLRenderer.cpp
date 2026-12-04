#define _USE_MATH_DEFINES
#include "rendering/OpenGLRenderer.h"

#include "rendering/U_gladGlfw.h"
#include "rendering/RendererRegistry.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <spdlog/spdlog.h>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace rigkit {
namespace {

struct OpenGLRendererRegistrar {
	OpenGLRendererRegistrar() {
		RendererRegistry::instance().registerFactory(RendererType::OpenGL, []() {
			return std::shared_ptr<IRenderer>(std::make_shared<OpenGLRenderer>());
		});
	}
};
static OpenGLRendererRegistrar g_openglRendererRegistrar;

// Byte order matches a normalized GL_UNSIGNED_BYTE RGBA attribute.
uint32_t packColor(const glm::vec4& c) {
	auto channel = [](float v) {
		return static_cast<uint32_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f);
	};
	return channel(c.r) | (channel(c.g) << 8) | (channel(c.b) << 16) | (channel(c.a) << 24);
}

// Segment count that keeps the chord within kTolerance of the true arc, so
// small circles stay cheap and large ones stay round.
int arcSegments(float radius) {
	constexpr float kTolerance = 0.3f; // design pixels
	if (radius <= kTolerance) {
		return 8;
	}
	const float step = 2.f * std::acos(std::clamp(1.f - kTolerance / radius, -1.f, 1.f));
	if (step <= 0.f) {
		return 256;
	}
	return std::clamp(static_cast<int>(std::ceil(2.0 * M_PI / step)), 8, 256);
}

glm::vec2 unitDir(glm::vec2 d) {
	const float len = glm::length(d);
	if (len < 1e-8f) {
		return {1.f, 0.f};
	}
	return d / len;
}

glm::vec2 perp(glm::vec2 d) {
	return {-d.y, d.x};
}

glm::vec2 rotate2(glm::vec2 v, float a) {
	const float c = std::cos(a);
	const float s = std::sin(a);
	return {v.x * c - v.y * s, v.x * s + v.y * c};
}

// Left/right pairs for a connected stroke: miter on gentle turns, round
// sweep on sharper ones, round caps on open ends. Same idea as the plotter
// strip expander - independent segment quads leave notches and square butts.
void buildStrokeStrip(std::span<const glm::vec2> pts, bool closed, float half,
					  std::vector<glm::vec2>& strip) {
	strip.clear();
	if (pts.size() < 2) {
		return;
	}

	std::vector<glm::vec2> poly;
	poly.reserve(pts.size());
	for (const glm::vec2& p : pts) {
		if (poly.empty() || glm::length(p - poly.back()) > 1e-6f) {
			poly.push_back(p);
		}
	}
	const bool wrap = closed && poly.size() > 2;
	if (wrap && glm::length(poly.front() - poly.back()) < 1e-4f) {
		poly.pop_back();
	}
	const size_t n = poly.size();
	if (n < 2) {
		return;
	}

	constexpr int kCapSteps = 8;
	constexpr float kRound = 0.25f;
	constexpr float kMiterLimit = 4.f;
	strip.reserve(n * 2 + static_cast<size_t>(kCapSteps) * 4 + 16);

	auto emitPair = [&](glm::vec2 p, glm::vec2 normal) {
		strip.push_back(p - normal * half);
		strip.push_back(p + normal * half);
	};
	auto dirAt = [&](size_t i, size_t j) { return unitDir(poly[j] - poly[i]); };
	auto normalIn = [&](size_t i) -> glm::vec2 {
		if (wrap) {
			return perp(dirAt((i + n - 1) % n, i));
		}
		if (i == 0) {
			return perp(dirAt(0, 1));
		}
		return perp(dirAt(i - 1, i));
	};
	auto normalOut = [&](size_t i) -> glm::vec2 {
		if (wrap) {
			return perp(dirAt(i, (i + 1) % n));
		}
		if (i + 1 == n) {
			return perp(dirAt(n - 2, n - 1));
		}
		return perp(dirAt(i, i + 1));
	};

	if (!wrap) {
		const glm::vec2 n0 = normalIn(0);
		for (int s = kCapSteps; s >= 1; --s) {
			const float a =
				static_cast<float>(M_PI) * static_cast<float>(s) / static_cast<float>(kCapSteps);
			emitPair(poly[0], rotate2(n0, a));
		}
	}

	for (size_t i = 0; i < n; ++i) {
		const glm::vec2 n0 = normalIn(i);
		const glm::vec2 n1 = normalOut(i);
		const bool join = wrap || (i > 0 && i + 1 < n);
		if (!join) {
			emitPair(poly[i], i == 0 ? n0 : n1);
			continue;
		}
		const float angle = std::atan2(n0.x * n1.y - n0.y * n1.x, glm::dot(n0, n1));
		if (std::abs(angle) <= kRound) {
			glm::vec2 n = unitDir(n0 + n1);
			if (glm::dot(n, n) < 1e-8f) {
				n = n1;
			}
			float scale = 1.f;
			const float denom = glm::dot(n, n0);
			if (std::abs(denom) > 1e-4f) {
				scale = 1.f / denom;
				if (std::abs(scale) > kMiterLimit) {
					scale = 1.f;
				}
			}
			emitPair(poly[i], n * scale);
		} else {
			const int steps =
				std::clamp(static_cast<int>(std::ceil(std::abs(angle) / kRound)), 1, 10);
			for (int s = 0; s <= steps; ++s) {
				const float t = static_cast<float>(s) / static_cast<float>(steps);
				emitPair(poly[i], rotate2(n0, angle * t));
			}
		}
	}

	if (!wrap) {
		const glm::vec2 n1 = normalOut(n - 1);
		for (int s = 1; s <= kCapSteps; ++s) {
			const float a =
				static_cast<float>(M_PI) * static_cast<float>(s) / static_cast<float>(kCapSteps);
			emitPair(poly[n - 1], rotate2(n1, a));
		}
	}

	if (wrap && strip.size() >= 4) {
		strip.push_back(strip[0]);
		strip.push_back(strip[1]);
	}
}

} // namespace

OpenGLRenderer::OpenGLRenderer() = default;

OpenGLRenderer::~OpenGLRenderer() {
	shutdown();
}

bool OpenGLRenderer::initialize(int width, int height) {
	if (m_initialized) {
		resize(width, height);
		return true;
	}

	// Gradient uniforms live in user space - the same coordinates draw calls
	// use - so a gradient follows the model matrix exactly like its geometry
	// (same semantics as the Blend2D fulfillment). Stop evaluation is a
	// fixed-bound loop with sequential mixes, legal in ESSL 1.00 fragment
	// shaders (uniform arrays indexed by the loop index, no break).
#if defined(RIGKIT_GLES)
	const char* vsSrc = R"(#version 100
attribute vec2 aPos;
attribute vec4 aColor;
uniform mat4 model;
uniform mat4 projection;
varying vec4 vColor;
varying vec2 vPos;
void main() {
	vColor = aColor;
	vPos = aPos;
	gl_Position = projection * model * vec4(aPos, 0.0, 1.0);
}
)";
	const char* fsSrc = R"(#version 100
precision mediump float;
varying vec4 vColor;
varying vec2 vPos;
uniform int uGradType;
uniform vec4 uGradGeom;
uniform int uGradCount;
uniform vec4 uGradColor[8];
uniform float uGradOffset[8];
vec4 gradientColor(vec2 p) {
	float t = 0.0;
	if (uGradType == 1) {
		vec2 d = uGradGeom.zw - uGradGeom.xy;
		t = clamp(dot(p - uGradGeom.xy, d) / max(dot(d, d), 1e-6), 0.0, 1.0);
	} else if (uGradType == 2) {
		t = clamp(length(p - uGradGeom.xy) / max(uGradGeom.z, 1e-6), 0.0, 1.0);
	} else {
		float a = atan(p.y - uGradGeom.y, p.x - uGradGeom.x) - uGradGeom.z;
		t = fract(a / 6.28318530718);
	}
	vec4 c = uGradColor[0];
	for (int i = 1; i < 8; ++i) {
		if (i < uGradCount) {
			float o0 = uGradOffset[i - 1];
			float f = clamp((t - o0) / max(uGradOffset[i] - o0, 1e-6), 0.0, 1.0);
			c = mix(c, uGradColor[i], f);
		}
	}
	return c;
}
void main() {
	gl_FragColor = (uGradType == 0) ? vColor : gradientColor(vPos);
}
)";
#else
	const char* vsSrc = R"(#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec4 aColor;
uniform mat4 model;
uniform mat4 projection;
out vec4 vColor;
out vec2 vPos;
void main() {
	vColor = aColor;
	vPos = aPos;
	gl_Position = projection * model * vec4(aPos, 0.0, 1.0);
}
)";
	const char* fsSrc = R"(#version 330 core
in vec4 vColor;
in vec2 vPos;
out vec4 FragColor;
uniform int uGradType;
uniform vec4 uGradGeom;
uniform int uGradCount;
uniform vec4 uGradColor[8];
uniform float uGradOffset[8];
vec4 gradientColor(vec2 p) {
	float t = 0.0;
	if (uGradType == 1) {
		vec2 d = uGradGeom.zw - uGradGeom.xy;
		t = clamp(dot(p - uGradGeom.xy, d) / max(dot(d, d), 1e-6), 0.0, 1.0);
	} else if (uGradType == 2) {
		t = clamp(length(p - uGradGeom.xy) / max(uGradGeom.z, 1e-6), 0.0, 1.0);
	} else {
		float a = atan(p.y - uGradGeom.y, p.x - uGradGeom.x) - uGradGeom.z;
		t = fract(a / 6.28318530718);
	}
	vec4 c = uGradColor[0];
	for (int i = 1; i < 8; ++i) {
		if (i < uGradCount) {
			float o0 = uGradOffset[i - 1];
			float f = clamp((t - o0) / max(uGradOffset[i] - o0, 1e-6), 0.0, 1.0);
			c = mix(c, uGradColor[i], f);
		}
	}
	return c;
}
void main() {
	FragColor = (uGradType == 0) ? vColor : gradientColor(vPos);
}
)";
#endif

	GLuint vs = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vs, 1, &vsSrc, nullptr);
	glCompileShader(vs);
	GLint ok = 0;
	glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[512];
		glGetShaderInfoLog(vs, 512, nullptr, log);
		spdlog::error("[OpenGLRenderer] vertex shader: {}", log);
		glDeleteShader(vs);
		return false;
	}

	GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fs, 1, &fsSrc, nullptr);
	glCompileShader(fs);
	glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[512];
		glGetShaderInfoLog(fs, 512, nullptr, log);
		spdlog::error("[OpenGLRenderer] fragment shader: {}", log);
		glDeleteShader(vs);
		glDeleteShader(fs);
		return false;
	}

	m_program = glCreateProgram();
	glAttachShader(m_program, vs);
	glAttachShader(m_program, fs);
#if defined(RIGKIT_GLES)
	glBindAttribLocation(m_program, 0, "aPos");
	glBindAttribLocation(m_program, 1, "aColor");
#endif
	glLinkProgram(m_program);
	glDeleteShader(vs);
	glDeleteShader(fs);
	glGetProgramiv(m_program, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[512];
		glGetProgramInfoLog(m_program, 512, nullptr, log);
		spdlog::error("[OpenGLRenderer] program link: {}", log);
		glDeleteProgram(m_program);
		m_program = 0;
		return false;
	}

	m_uModel = glGetUniformLocation(m_program, "model");
	m_uProjection = glGetUniformLocation(m_program, "projection");
	m_uGradType = glGetUniformLocation(m_program, "uGradType");
	m_uGradGeom = glGetUniformLocation(m_program, "uGradGeom");
	m_uGradCount = glGetUniformLocation(m_program, "uGradCount");
	m_uGradColor = glGetUniformLocation(m_program, "uGradColor");
	m_uGradOffset = glGetUniformLocation(m_program, "uGradOffset");

	glGenVertexArrays(1, &m_vao);
	glGenBuffers(1, &m_vbo);
	glBindVertexArray(m_vao);
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
	m_vboBytes = 2048 * sizeof(Vertex);
	glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_vboBytes), nullptr, GL_DYNAMIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
						  reinterpret_cast<void*>(offsetof(Vertex, pos)));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex),
						  reinterpret_cast<void*>(offsetof(Vertex, color)));
	glBindVertexArray(0);

	m_model = glm::mat4(1.f);
	m_initialized = true;
	resize(width, height);
	spdlog::info("[OpenGLRenderer] initialized {}x{}", width, height);
	return true;
}

void OpenGLRenderer::shutdown() {
	if (!m_initialized) {
		return;
	}
	flush();
	if (m_vbo) {
		glDeleteBuffers(1, &m_vbo);
		m_vbo = 0;
	}
	if (m_vao) {
		glDeleteVertexArrays(1, &m_vao);
		m_vao = 0;
	}
	if (m_program) {
		glDeleteProgram(m_program);
		m_program = 0;
	}
	m_initialized = false;
	m_vboBytes = 0;
}

void OpenGLRenderer::resize(int width, int height) {
	m_width = width > 0 ? width : 1;
	m_height = height > 0 ? height : 1;
	if (m_fbWidth <= 0 || m_fbHeight <= 0) {
		m_fbWidth = m_width;
		m_fbHeight = m_height;
	}
}

void OpenGLRenderer::setFramebufferSize(int width, int height) {
	m_fbWidth = width > 0 ? width : 1;
	m_fbHeight = height > 0 ? height : 1;
}

void OpenGLRenderer::updateProjection() {
	// Origin top-left, y grows down - design pixels, not framebuffer pixels.
	const glm::mat4 projection =
		glm::ortho(0.f, static_cast<float>(m_width), static_cast<float>(m_height), 0.f, -1.f, 1.f);
	glUseProgram(m_program);
	glUniformMatrix4fv(m_uProjection, 1, GL_FALSE, glm::value_ptr(projection));
	glUniformMatrix4fv(m_uModel, 1, GL_FALSE, glm::value_ptr(m_model));
}

void OpenGLRenderer::beginFrame() {
	if (!m_initialized) {
		return;
	}
	flush();
	const int vpW = m_fbWidth > 0 ? m_fbWidth : m_width;
	const int vpH = m_fbHeight > 0 ? m_fbHeight : m_height;
	glViewport(0, 0, vpW, vpH);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_DEPTH_TEST);
#if !defined(RIGKIT_GLES)
	glEnable(GL_MULTISAMPLE);
#endif
	updateProjection();
}

void OpenGLRenderer::endFrame() {
	flush();
}

void OpenGLRenderer::clear(const glm::vec4& color) {
	flush();
	glClearColor(color.r, color.g, color.b, color.a);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void OpenGLRenderer::openBatch(unsigned mode, float lineWidth) {
	if (!m_batch.empty() && m_batchMode == mode && m_batchLineWidth == lineWidth) {
		return;
	}
	flush();
	m_batchMode = mode;
	m_batchLineWidth = lineWidth;
}

void OpenGLRenderer::enqueue(unsigned mode, std::span<const glm::vec2> pts, uint32_t color,
							 float lineWidth) {
	if (!m_initialized || pts.empty()) {
		return;
	}
	openBatch(mode, lineWidth);
	m_batch.reserve(m_batch.size() + pts.size());
	for (const glm::vec2& p : pts) {
		m_batch.push_back({p, color});
	}
}

void OpenGLRenderer::flush() {
	if (!m_initialized || m_batch.empty()) {
		return;
	}
	updateProjection();
	glUniform1i(m_uGradType, m_gradType);
	if (m_gradType != 0) {
		glUniform4fv(m_uGradGeom, 1, glm::value_ptr(m_gradGeom));
		glUniform1i(m_uGradCount, m_gradCount);
		glUniform4fv(m_uGradColor, kMaxGradientStops, glm::value_ptr(m_gradColors[0]));
		glUniform1fv(m_uGradOffset, kMaxGradientStops, m_gradOffsets.data());
	}
#if !defined(RIGKIT_GLES)
	if (m_batchMode == GL_LINES) {
		glLineWidth(std::max(1.f, m_batchLineWidth));
	}
#endif
	glBindVertexArray(m_vao);
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
	const size_t bytes = m_batch.size() * sizeof(Vertex);
	if (bytes > m_vboBytes) {
		m_vboBytes = bytes;
		glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_vboBytes), nullptr,
					 GL_DYNAMIC_DRAW);
	}
	glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), m_batch.data());
	glDrawArrays(static_cast<GLenum>(m_batchMode), 0, static_cast<GLsizei>(m_batch.size()));
	glBindVertexArray(0);
	m_batch.clear();
}

void OpenGLRenderer::drawFilledPoly(std::span<const glm::vec2> pts, uint32_t color) {
	if (!m_initialized || pts.size() < 3) {
		return;
	}
	// Convex fan as independent triangles, so consecutive fills merge into one
	// batch. Concave outlines and holes need a real tessellator (Blend2D pack).
	openBatch(GL_TRIANGLES, 0.f);
	reserveBatch((pts.size() - 2) * 3);
	for (size_t i = 1; i + 1 < pts.size(); ++i) {
		m_batch.push_back({pts[0], color});
		m_batch.push_back({pts[i], color});
		m_batch.push_back({pts[i + 1], color});
	}
}

void OpenGLRenderer::reserveBatch(size_t add) {
	const size_t need = m_batch.size() + add;
	if (need > m_batch.capacity()) {
		m_batch.reserve(std::max(need, m_batch.capacity() * 2));
	}
}

void OpenGLRenderer::drawStrokedPoly(std::span<const glm::vec2> pts, bool closed, uint32_t color,
									 float width) {
	if (!m_initialized || pts.size() < 2) {
		return;
	}
	// Wide GL_LINES are sheared parallelograms (and GLES only guarantees width
	// 1). A connected left/right strip keeps joins watertight and can cap ends.
	const float half = std::max(0.5f, width * 0.5f);
	buildStrokeStrip(pts, closed, half, m_strokeScratch);
	const size_t pairs = m_strokeScratch.size() / 2;
	if (pairs < 2) {
		return;
	}
	openBatch(GL_TRIANGLES, 0.f);
	reserveBatch((pairs - 1) * 6);
	for (size_t i = 1; i < pairs; ++i) {
		const glm::vec2 l0 = m_strokeScratch[(i - 1) * 2];
		const glm::vec2 r0 = m_strokeScratch[(i - 1) * 2 + 1];
		const glm::vec2 l1 = m_strokeScratch[i * 2];
		const glm::vec2 r1 = m_strokeScratch[i * 2 + 1];
		m_batch.push_back({l0, color});
		m_batch.push_back({r0, color});
		m_batch.push_back({l1, color});
		m_batch.push_back({r0, color});
		m_batch.push_back({r1, color});
		m_batch.push_back({l1, color});
	}
}

void OpenGLRenderer::drawOutline(std::span<const glm::vec2> pts, const Paint& paint) {
	if (paint.mode == Paint::Mode::Fill) {
		drawFilledPoly(pts, packColor(paint.color));
	} else {
		drawStrokedPoly(pts, true, packColor(paint.color), paint.strokeWidth);
	}
}

const std::vector<glm::vec2>& OpenGLRenderer::ellipsePoints(float cx, float cy, float rx,
															float ry) {
	const int segments = arcSegments(std::max(std::abs(rx), std::abs(ry)));
	m_ellipseScratch.clear();
	m_ellipseScratch.reserve(static_cast<size_t>(segments));
	for (int i = 0; i < segments; ++i) {
		const float t = static_cast<float>(2.0 * M_PI * i / segments);
		m_ellipseScratch.emplace_back(cx + rx * std::cos(t), cy + ry * std::sin(t));
	}
	return m_ellipseScratch;
}

void OpenGLRenderer::drawLine(float x1, float y1, float x2, float y2, const Paint& paint) {
	const std::array<glm::vec2, 2> pts{{{x1, y1}, {x2, y2}}};
	drawStrokedPoly(pts, false, packColor(paint.color), paint.strokeWidth);
}

void OpenGLRenderer::drawRect(float x, float y, float width, float height, const Paint& paint) {
	const std::array<glm::vec2, 4> pts{
		{{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}}};
	drawOutline(pts, paint);
}

void OpenGLRenderer::drawCircle(float x, float y, float radius, const Paint& paint) {
	drawEllipse(x, y, radius * 2.f, radius * 2.f, paint);
}

void OpenGLRenderer::drawEllipse(float x, float y, float width, float height, const Paint& paint) {
	// Center + full width/height (same convention as Blend2DRenderer).
	drawOutline(ellipsePoints(x, y, width * 0.5f, height * 0.5f), paint);
}

void OpenGLRenderer::drawTriangle(float x1, float y1, float x2, float y2, float x3, float y3,
								  const Paint& paint) {
	const std::array<glm::vec2, 3> pts{{{x1, y1}, {x2, y2}, {x3, y3}}};
	drawOutline(pts, paint);
}

void OpenGLRenderer::drawPolygon(const std::vector<glm::vec2>& points, const Paint& paint) {
	drawOutline(points, paint);
}

void OpenGLRenderer::drawTriangles(const std::vector<glm::vec2>& pts, const Paint& paint) {
	if (pts.size() < 3) {
		return;
	}
	enqueue(GL_TRIANGLES, pts, packColor(paint.color), 0.f);
}

void OpenGLRenderer::drawLines(const std::vector<glm::vec2>& pts, const Paint& paint) {
	if (pts.size() < 2) {
		return;
	}
	// Independent segments (IRenderer contract). Connected runs go through
	// drawPolygon / path stroke so joins stay on one contour.
	const uint32_t color = packColor(paint.color);
	for (size_t i = 0; i + 1 < pts.size(); i += 2) {
		drawStrokedPoly(std::span<const glm::vec2>(pts.data() + i, 2), false, color,
						paint.strokeWidth);
	}
}

void OpenGLRenderer::beginPath() {
	m_path.clear();
	m_pathOpen = true;
	m_pathClosed = false;
}

void OpenGLRenderer::moveTo(float x, float y) {
	if (m_pathOpen) {
		m_path.emplace_back(x, y);
	}
}

void OpenGLRenderer::lineTo(float x, float y) {
	if (m_pathOpen) {
		m_path.emplace_back(x, y);
	}
}

void OpenGLRenderer::curveTo(float, float, float, float, float x, float y) {
	lineTo(x, y);
}

void OpenGLRenderer::closePath() {
	m_pathOpen = false;
	m_pathClosed = true;
}

void OpenGLRenderer::fill(const glm::vec4& color) {
	drawFilledPoly(m_path, packColor(color));
}

void OpenGLRenderer::stroke(const glm::vec4& color, float width) {
	drawStrokedPoly(m_path, m_pathClosed, packColor(color), width);
}

void OpenGLRenderer::setFont(const std::string& fontPath, float size) {
	if (m_textBackend) {
		m_textBackend->setFont(fontPath, size);
		return;
	}
}

void OpenGLRenderer::drawText(const std::string& text, float x, float y, const glm::vec4& color) {
	flush();
	if (m_textBackend) {
		m_textBackend->drawText(text, x, y, color);
		return;
	}
	// Placeholder bar until a font pack lands, so text occupies space instead
	// of vanishing.
	drawRect(x, y, static_cast<float>(text.size()) * 8.f, 12.f, Paint::fill(color));
}

glm::vec2 OpenGLRenderer::getTextBounds(const std::string& text) {
	if (m_textBackend) {
		return m_textBackend->getTextBounds(text);
	}
	return {static_cast<float>(text.size()) * 8.f, 12.f};
}

void OpenGLRenderer::pushMatrix() {
	flush();
	m_matrixStack.push_back(m_model);
}

void OpenGLRenderer::popMatrix() {
	flush();
	if (!m_matrixStack.empty()) {
		m_model = m_matrixStack.back();
		m_matrixStack.pop_back();
	}
}

void OpenGLRenderer::translate(float x, float y) {
	flush();
	m_model = glm::translate(m_model, glm::vec3(x, y, 0.f));
}

void OpenGLRenderer::rotate(float angle) {
	flush();
	m_model = glm::rotate(m_model, angle, glm::vec3(0.f, 0.f, 1.f));
}

void OpenGLRenderer::scale(float sx, float sy) {
	flush();
	m_model = glm::scale(m_model, glm::vec3(sx, sy, 1.f));
}

void OpenGLRenderer::resetMatrix() {
	flush();
	m_model = glm::mat4(1.f);
	m_matrixStack.clear();
}

void OpenGLRenderer::applyGradient(int type, const glm::vec4& geom,
								   const std::vector<GradientStop>& stops) {
	flush();
	if (stops.empty()) {
		m_gradType = 0;
		return;
	}
	m_gradType = type;
	m_gradGeom = geom;
	m_gradCount = static_cast<int>(std::min<size_t>(stops.size(), kMaxGradientStops));
	for (int i = 0; i < m_gradCount; ++i) {
		m_gradOffsets[static_cast<size_t>(i)] = stops[static_cast<size_t>(i)].offset;
		m_gradColors[static_cast<size_t>(i)] = stops[static_cast<size_t>(i)].color;
	}
}

void OpenGLRenderer::setLinearGradient(float x1, float y1, float x2, float y2,
									   const std::vector<GradientStop>& stops) {
	applyGradient(1, glm::vec4(x1, y1, x2, y2), stops);
}

void OpenGLRenderer::setRadialGradient(float cx, float cy, float radius,
									   const std::vector<GradientStop>& stops) {
	applyGradient(2, glm::vec4(cx, cy, radius, 0.f), stops);
}

void OpenGLRenderer::setConicGradient(float cx, float cy, float angle,
									  const std::vector<GradientStop>& stops) {
	applyGradient(3, glm::vec4(cx, cy, angle, 0.f), stops);
}

void OpenGLRenderer::clearGradient() {
	flush();
	m_gradType = 0;
}

bool OpenGLRenderer::saveToFile(const std::string&) {
	return false;
}

bool OpenGLRenderer::saveToMemory(std::vector<uint8_t>&) {
	return false;
}

} // namespace rigkit
