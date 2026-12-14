#include "SchDoc.h"

#include "rendering/IRenderer.h"
#include "SchInternal.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

using rigkit::IRenderer;
using rigkit::Paint;

namespace {

const glm::vec4 kWire{0.f, 0.42f, 0.22f, 1.f};
const glm::vec4 kBus{0.15f, 0.28f, 0.72f, 1.f};
const glm::vec4 kInk{0.08f, 0.08f, 0.1f, 1.f};
const glm::vec4 kLabel{0.12f, 0.22f, 0.62f, 1.f};
const glm::vec4 kGhost{0.12f, 0.32f, 0.72f, 1.f};

// 5x7, bit 4 is the left column. Missing glyphs draw nothing.
const uint8_t* glyph(char ch) {
	static const uint8_t g[][7] = {
		{0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
		{0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
		{0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}, // 2
		{0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E}, // 3
		{0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
		{0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
		{0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
		{0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
		{0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
		{0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, // 9
		{0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // A
		{0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, // B
		{0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, // C
		{0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, // D
		{0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, // E
		{0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, // F
		{0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, // G
		{0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // H
		{0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, // I
		{0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E}, // J
		{0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, // K
		{0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, // L
		{0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, // M
		{0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}, // N
		{0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // O
		{0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, // P
		{0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, // Q
		{0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, // R
		{0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E}, // S
		{0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, // T
		{0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // U
		{0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, // V
		{0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, // W
		{0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, // X
		{0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, // Y
		{0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, // Z
	};
	if (ch >= 'a' && ch <= 'z') {
		ch = static_cast<char>(ch - 'a' + 'A');
	}
	if (ch >= '0' && ch <= '9') {
		return g[ch - '0'];
	}
	if (ch >= 'A' && ch <= 'Z') {
		return g[10 + (ch - 'A')];
	}
	static const uint8_t dot[] = {0, 0, 0, 0, 0, 0, 0x04};
	static const uint8_t minus[] = {0, 0, 0, 0x0E, 0, 0, 0};
	static const uint8_t plus[] = {0, 0x04, 0x04, 0x1F, 0x04, 0x04, 0};
	static const uint8_t us[] = {0, 0, 0, 0, 0, 0, 0x1F};
	static const uint8_t slash[] = {0x01, 0x02, 0x04, 0x04, 0x08, 0x10, 0};
	static const uint8_t colon[] = {0, 0x04, 0, 0, 0, 0x04, 0};
	if (ch == '.') {
		return dot;
	}
	if (ch == '-') {
		return minus;
	}
	if (ch == '+') {
		return plus;
	}
	if (ch == '_') {
		return us;
	}
	if (ch == '/') {
		return slash;
	}
	if (ch == ':') {
		return colon;
	}
	return nullptr;
}

glm::vec2 toScreen(const rigkit::View2D& view, float pageH, float x, float y) {
	return view.toScreen(x, pageH - y);
}

void drawSeg(IRenderer& r, const rigkit::View2D& view, float pageH, glm::vec2 a, glm::vec2 b,
			 float widthMm, const glm::vec4& color) {
	const glm::vec2 sa = toScreen(view, pageH, a.x, a.y);
	const glm::vec2 sb = toScreen(view, pageH, b.x, b.y);
	const float w = (std::max)(1.f, widthMm * view.zoomAbs);
	r.drawLine(sa.x, sa.y, sb.x, sb.y, Paint::stroke(color, w));
}

void drawSheetPoly(IRenderer& r, const rigkit::View2D& view, float pageH,
				   const std::vector<glm::vec2>& pts, float widthMm, int fill) {
	if (pts.size() < 3) {
		return;
	}
	std::vector<glm::vec2> s;
	s.reserve(pts.size());
	for (const glm::vec2& p : pts) {
		s.push_back(toScreen(view, pageH, p.x, p.y));
	}
	if (fill == 1) {
		r.drawPolygon(s, Paint::fill({0.86f, 0.9f, 0.78f, 1.f}));
	} else if (fill == 2) {
		r.drawPolygon(s, Paint::fill({0.1f, 0.1f, 0.12f, 1.f}));
	}
	(void)widthMm;
}

void drawGlyphs(IRenderer& r, const rigkit::View2D& view, float pageH, float x, float y, float deg,
				float sizeMm, const std::string& text, const glm::vec4& color) {
	if (text.empty() || text == "~") {
		return;
	}
	const float step = sizeMm / 7.f;
	const float rad = deg * sch::kPi / 180.f;
	const float c = std::cos(rad);
	const float s = std::sin(rad);
	float pen = 0.f;
	for (char ch : text) {
		if (ch == ' ') {
			pen += step * 4.f;
			continue;
		}
		const uint8_t* rows = glyph(ch);
		if (rows) {
			for (int row = 0; row < 7; ++row) {
				for (int col = 0; col < 5; ++col) {
					if ((rows[row] & (0x10 >> col)) == 0) {
						continue;
					}
					const float lx = pen + static_cast<float>(col) * step;
					const float ly = -static_cast<float>(row) * step;
					auto corner = [&](float ox, float oy) {
						return toScreen(view, pageH, x + (lx + ox) * c - (ly + oy) * s,
										y + (lx + ox) * s + (ly + oy) * c);
					};
					const glm::vec2 p0 = corner(0.f, 0.f);
					const glm::vec2 p1 = corner(step, 0.f);
					const glm::vec2 p2 = corner(step, -step);
					const glm::vec2 p3 = corner(0.f, -step);
					r.drawPolygon({p0, p1, p2, p3}, Paint::fill(color));
				}
			}
		}
		pen += step * 6.f;
	}
}

void drawScreenText(IRenderer& r, float x, float y, float step, const std::string& text,
					const glm::vec4& color, float maxX) {
	float pen = x;
	for (char ch : text) {
		if (pen > maxX) {
			break;
		}
		if (ch == ' ') {
			pen += step * 4.f;
			continue;
		}
		const uint8_t* rows = glyph(ch);
		if (rows) {
			for (int row = 0; row < 7; ++row) {
				for (int col = 0; col < 5; ++col) {
					if ((rows[row] & (0x10 >> col)) == 0) {
						continue;
					}
					const float lx = pen + static_cast<float>(col) * step;
					const float ly = y + static_cast<float>(row) * step;
					r.drawPolygon(
						{{lx, ly}, {lx + step, ly}, {lx + step, ly + step}, {lx, ly + step}},
						Paint::fill(color));
				}
			}
		}
		pen += step * 6.f;
	}
}

void drawPicker(IRenderer& r, const SchSheet& d) {
	if (!d.place.open) {
		return;
	}
	const SchSheet::Place& p = d.place;
	const float h = p.rowH * static_cast<float>(sch::pickerRows(p));
	r.drawRect(p.panelX, p.panelY, p.panelW, h, Paint::fill({0.14f, 0.15f, 0.17f, 1.f}));
	r.drawRect(p.panelX, p.panelY, p.panelW, h, Paint::stroke({0.35f, 0.4f, 0.48f, 1.f}, 1.f));
	const float textX = p.panelX + 8.f;
	const float maxX = p.panelX + p.panelW - 8.f;
	const float step = 2.f;
	auto rowY = [&](int row) { return p.panelY + static_cast<float>(row) * p.rowH + 2.f; };
	drawScreenText(r, textX, rowY(0), step, "PLACE FROM LIBRARY", {0.55f, 0.75f, 0.95f, 1.f}, maxX);
	drawScreenText(r, textX, rowY(1), step, "> " + p.query, {0.92f, 0.92f, 0.88f, 1.f}, maxX);
	const float caret = textX + static_cast<float>(2 + p.query.size()) * step * 6.f;
	if (caret < maxX) {
		r.drawRect(caret, rowY(1), step, step * 7.f, Paint::fill({0.92f, 0.92f, 0.88f, 1.f}));
	}
	if (p.hits.empty()) {
		drawScreenText(r, textX, rowY(2), step, "NO MATCH", {0.7f, 0.55f, 0.45f, 1.f}, maxX);
	}
	for (int i = 0; i < static_cast<int>(p.hits.size()); ++i) {
		const int row = 2 + i;
		if (i == p.index) {
			r.drawRect(p.panelX + 2.f, p.panelY + static_cast<float>(row) * p.rowH + 1.f,
					   p.panelW - 4.f, p.rowH - 2.f, Paint::fill({0.22f, 0.34f, 0.52f, 1.f}));
		}
		drawScreenText(r, textX, rowY(row), step, p.hits[static_cast<size_t>(i)],
					   {0.92f, 0.92f, 0.9f, 1.f}, maxX);
	}
	const int foot = sch::pickerRows(p) - 1;
	drawScreenText(r, textX, rowY(foot), step, "UP DOWN ENTER   CLICK A ROW   ESC",
				   {0.55f, 0.58f, 0.62f, 1.f}, maxX);
}

void drawNav(IRenderer& r, const SchNav& nav, const std::string& current) {
	if (!nav.open) {
		return;
	}
	const int first = sch::navFirst(nav);
	const int vis = sch::navVisible(nav);
	const float h = nav.rowH * static_cast<float>(vis + 2);
	r.drawRect(nav.panelX, nav.panelY, nav.panelW, h, Paint::fill({0.14f, 0.15f, 0.17f, 1.f}));
	r.drawRect(nav.panelX, nav.panelY, nav.panelW, h,
			   Paint::stroke({0.35f, 0.4f, 0.48f, 1.f}, 1.f));
	const float textX = nav.panelX + 8.f;
	const float maxX = nav.panelX + nav.panelW - 8.f;
	const float step = 2.f;
	auto rowY = [&](int row) { return nav.panelY + static_cast<float>(row) * nav.rowH + 2.f; };
	drawScreenText(r, textX, rowY(0), step, "SHEETS", {0.55f, 0.75f, 0.95f, 1.f}, maxX);
	if (nav.rows.empty()) {
		drawScreenText(r, textX, rowY(1), step, "NO SHEETS", {0.7f, 0.55f, 0.45f, 1.f}, maxX);
	}
	for (int i = 0; i < vis && !nav.rows.empty(); ++i) {
		const int idx = first + i;
		const SheetLink& link = nav.rows[static_cast<size_t>(idx)];
		const int row = 1 + i;
		if (idx == nav.index) {
			r.drawRect(nav.panelX + 2.f, nav.panelY + static_cast<float>(row) * nav.rowH + 1.f,
					   nav.panelW - 4.f, nav.rowH - 2.f, Paint::fill({0.22f, 0.34f, 0.52f, 1.f}));
		}
		const bool here = link.path == current;
		const glm::vec4 color =
			here ? glm::vec4{0.65f, 0.88f, 0.7f, 1.f} : glm::vec4{0.92f, 0.92f, 0.9f, 1.f};
		drawScreenText(r, textX + static_cast<float>(link.depth) * 12.f, rowY(row), step, link.name,
					   color, maxX);
	}
	drawScreenText(r, textX, rowY(vis + 1), step, "ENTER OPENS   BACKSPACE UP   ESC",
				   {0.55f, 0.58f, 0.62f, 1.f}, maxX);
}

} // namespace

namespace sch {

int pickerRows(const SchSheet::Place& p) {
	if (p.hits.empty()) {
		return 4;
	}
	return 3 + static_cast<int>(p.hits.size());
}

int navFirst(const SchNav& nav) {
	constexpr int kWindow = 14;
	const int n = static_cast<int>(nav.rows.size());
	if (n <= kWindow) {
		return 0;
	}
	int first = nav.index - kWindow + 1;
	if (first < 0) {
		first = 0;
	}
	const int maxFirst = n - kWindow;
	if (first > maxFirst) {
		first = maxFirst;
	}
	return first;
}

int navVisible(const SchNav& nav) {
	constexpr int kWindow = 14;
	const int n = static_cast<int>(nav.rows.size());
	return n > 0 ? (std::min)(n, kWindow) : 1;
}

} // namespace sch

void SchDoc::draw(IRenderer& renderer, const rigkit::View2D& view) {
	using namespace sch;

	const glm::vec2 origin = view.toScreen(0.f, 0.f);
	renderer.drawRect(origin.x, origin.y, m->pageW * view.zoomAbs, m->pageH * view.zoomAbs,
					  Paint::fill({0.96f, 0.96f, 0.94f, 1.f}));
	renderer.drawRect(origin.x, origin.y, m->pageW * view.zoomAbs, m->pageH * view.zoomAbs,
					  Paint::stroke({0.7f, 0.7f, 0.68f, 1.f}, 1.f));

	if (m->gridMm * view.zoomAbs >= 6.f) {
		const glm::vec4 grid{0.86f, 0.86f, 0.82f, 1.f};
		for (float x = 0.f; x <= m->pageW + 0.01f; x += m->gridMm) {
			drawSeg(renderer, view, m->pageH, {x, 0.f}, {x, m->pageH}, 0.f, grid);
		}
		for (float y = 0.f; y <= m->pageH + 0.01f; y += m->gridMm) {
			drawSeg(renderer, view, m->pageH, {0.f, y}, {m->pageW, y}, 0.f, grid);
		}
	}

	auto paintLine = [&](glm::vec2 a, glm::vec2 b, float w, const glm::vec4& color) {
		drawSeg(renderer, view, m->pageH, a, b, w, color);
	};

	for (Sexpr& c : m->root.kids) {
		if (headed(c, "wire") || headed(c, "bus") || headed(c, "bus_entry")) {
			const Sexpr* pts = child(c, "pts");
			if (!pts) {
				continue;
			}
			const auto v = xyList(*pts);
			const glm::vec4 color = headed(c, "wire") ? kWire : kBus;
			const float w = headed(c, "bus") ? 0.35f : strokeMm(c);
			for (size_t i = 1; i < v.size(); ++i) {
				paintLine(v[i - 1], v[i], w, color);
			}
			continue;
		}
		if (headed(c, "junction")) {
			const Sexpr* at = child(c, "at");
			if (!at) {
				continue;
			}
			float diam = 1.f;
			if (const Sexpr* d = child(c, "diameter")) {
				diam = nthf(*d, 1);
			}
			const glm::vec2 s = toScreen(view, m->pageH, nthf(*at, 1), nthf(*at, 2));
			renderer.drawCircle(s.x, s.y, (std::max)(1.5f, diam * 0.5f * view.zoomAbs),
								Paint::fill(kWire));
			continue;
		}
		if (headed(c, "no_connect")) {
			const Sexpr* at = child(c, "at");
			if (!at) {
				continue;
			}
			const float x = nthf(*at, 1);
			const float y = nthf(*at, 2);
			paintLine({x - 0.6f, y - 0.6f}, {x + 0.6f, y + 0.6f}, 0.15f, kInk);
			paintLine({x - 0.6f, y + 0.6f}, {x + 0.6f, y - 0.6f}, 0.15f, kInk);
			continue;
		}
		if (headed(c, "label") || headed(c, "global_label") || headed(c, "hierarchical_label") ||
			headed(c, "text")) {
			const Sexpr* at = child(c, "at");
			if (!at || hidden(c)) {
				continue;
			}
			const std::string text = nth(c, 1);
			drawGlyphs(renderer, view, m->pageH, nthf(*at, 1), nthf(*at, 2), nthf(*at, 3),
					   fontMm(c), text, headed(c, "text") ? kInk : kLabel);
			continue;
		}
		if (headed(c, "polyline") || headed(c, "rectangle") || headed(c, "circle") ||
			headed(c, "arc") || headed(c, "bezier")) {
			Xf id;
			Out o = sheetOut(
				id, [&](glm::vec2 a, glm::vec2 b, float w) { paintLine(a, b, w, kInk); },
				[&](const std::vector<glm::vec2>& pts, float w, int fill) {
					drawSheetPoly(renderer, view, m->pageH, pts, w, fill);
				},
				[](glm::vec2) {});
			emitOne(c, o);
			continue;
		}
		if (headed(c, "sheet")) {
			const Sexpr* at = child(c, "at");
			const Sexpr* size = child(c, "size");
			if (at && size) {
				const float x = nthf(*at, 1);
				const float y = nthf(*at, 2);
				const float w = nthf(*size, 1);
				const float h = nthf(*size, 2);
				const glm::vec2 s = toScreen(view, m->pageH, x, y);
				renderer.drawRect(s.x, s.y, w * view.zoomAbs, h * view.zoomAbs,
								  Paint::fill({0.90f, 0.93f, 0.96f, 1.f}));
				drawSeg(renderer, view, m->pageH, {x, y}, {x + w, y}, 0.3f, kInk);
				drawSeg(renderer, view, m->pageH, {x + w, y}, {x + w, y - h}, 0.3f, kInk);
				drawSeg(renderer, view, m->pageH, {x + w, y - h}, {x, y - h}, 0.3f, kInk);
				drawSeg(renderer, view, m->pageH, {x, y - h}, {x, y}, 0.3f, kInk);
			}
			for (const Sexpr& p : c.kids) {
				if (headed(p, "property") && !hidden(p)) {
					const Sexpr* pat = child(p, "at");
					if (!pat) {
						continue;
					}
					drawGlyphs(renderer, view, m->pageH, nthf(*pat, 1), nthf(*pat, 2),
							   nthf(*pat, 3), fontMm(p), nth(p, 2), kInk);
					continue;
				}
				if (!headed(p, "pin")) {
					continue;
				}
				const Sexpr* pat = child(p, "at");
				if (!pat) {
					continue;
				}
				const float px = nthf(*pat, 1);
				const float py = nthf(*pat, 2);
				const float ang = nthf(*pat, 3) * kPi / 180.f;
				const float ix = px - std::cos(ang) * 1.6f;
				const float iy = py - std::sin(ang) * 1.6f;
				paintLine({px, py}, {ix, iy}, 0.15f, kInk);
				drawGlyphs(renderer, view, m->pageH, ix, iy, 0.f, fontMm(p), nth(p, 1), kLabel);
			}
			continue;
		}
		if (!headed(c, "symbol")) {
			continue;
		}
		const Sexpr* id = child(c, "lib_id");
		const std::string libId = id ? nth(*id, 1) : std::string();
		Sexpr* def = id ? resolveId(*m, libId) : nullptr;
		if (def) {
			const Xf xf = readXf(c);
			Out o = sheetOut(
				xf, [&](glm::vec2 a, glm::vec2 b, float w) { paintLine(a, b, w, kInk); },
				[&](const std::vector<glm::vec2>& pts, float w, int fill) {
					drawSheetPoly(renderer, view, m->pageH, pts, w, fill);
				},
				[](glm::vec2) {});
			visitDef(*def, readUnit(c), readStyle(c), o, parentLookup(*m, libId));
		}
		for (const Sexpr& p : c.kids) {
			if (!headed(p, "property") || hidden(p)) {
				continue;
			}
			const Sexpr* at = child(p, "at");
			if (!at) {
				continue;
			}
			drawGlyphs(renderer, view, m->pageH, nthf(*at, 1), nthf(*at, 2), nthf(*at, 3),
					   fontMm(p), nth(p, 2), kInk);
		}
	}

	if (m->place.armed && !m->place.open) {
		Sexpr* def = resolveId(*m, m->place.armedId);
		if (def) {
			Xf xf;
			xf.on = true;
			xf.x = snapTo(m->place.aimX, m->gridMm);
			xf.y = snapTo(m->place.aimY, m->gridMm);
			Out o = sheetOut(
				xf, [&](glm::vec2 a, glm::vec2 b, float w) { paintLine(a, b, w, kGhost); },
				[&](const std::vector<glm::vec2>& pts, float w, int fill) {
					drawSheetPoly(renderer, view, m->pageH, pts, w, fill);
				},
				[](glm::vec2) {});
			visitDef(*def, 1, 1, o, parentLookup(*m, m->place.armedId));
		}
	}

	if (m->selected) {
		const Box box = boundsOf(*m, *m->selected);
		if (box.ok) {
			const glm::vec2 s = toScreen(view, m->pageH, box.x0, box.y1);
			const float w = (box.x1 - box.x0) * view.zoomAbs;
			const float h = (box.y1 - box.y0) * view.zoomAbs;
			renderer.drawRect(s.x, s.y, w, h, Paint::stroke({0.15f, 0.4f, 0.9f, 1.f}, 1.5f));
		}
	}

	const std::string stem = pathStem(m->path);
	char hud[192];
	if (m->place.armed) {
		std::snprintf(hud, sizeof(hud), "grid %g mm   %s   placing %s",
					  static_cast<double>(m->gridMm), stem.c_str(), m->place.armedId.c_str());
	} else {
		std::snprintf(hud, sizeof(hud), "grid %g mm   %s   H sheets   A place",
					  static_cast<double>(m->gridMm), stem.c_str());
	}
	drawGlyphs(renderer, view, m->pageH, 2.f, m->pageH - 3.f, 0.f, 2.2f, hud,
			   {0.35f, 0.35f, 0.38f, 1.f});
	drawPicker(renderer, *m);
	drawNav(renderer, *n, m->path);
}
