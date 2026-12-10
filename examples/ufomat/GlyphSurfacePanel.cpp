#include "UfomatPanels.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "packs/rigComponent/src/PathBounds.h"
#include "packs/rigComponent/src/PathFlatten.h"
#include "packs/rigImGui/src/Canvas2D.h"
#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigImGui/src/PathChrome.h"
#include "packs/rigImGui/src/Rulers.h"
#include "packs/rigImGui/src/UiDpi.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigVectorEditor/src/PathEditOps.h"
#include "packs/rigVectorEditor/src/PathTools.h"
#include "CFontAnchor.h"
#include "CFontFaceSource.h"
#include "CFontGlyph.h"
#include "CLayer.h"
#include "CName.h"
#include "CPath.h"
#include "CRelationship.h"
#include "CSpatialFrame.h"
#include "FontFind.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

ImU32 vec4u32(const glm::vec4& c) {
	const auto byte = [](float v) {
		return static_cast<int>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f);
	};
	return IM_COL32(byte(c.r), byte(c.g), byte(c.b), byte(c.a));
}

rigkit::PathChromeStyle chromeFromPrefs(const UfomatSurfacePrefs& p) {
	rigkit::PathChromeStyle s;
	s.showHandles = p.showHandles;
	s.handlesOnSelectedOnly = p.handlesOnSelectedOnly;
	s.handlePx = std::max(1.f, p.handlePx);
	s.nodePx = std::max(1.f, p.nodePx);
	s.handleShape = p.handleShape;
	s.nodeTypeDisplay = p.nodeTypeDisplay;
	s.handleCol = vec4u32(p.handle);
	s.handleFill = vec4u32(p.handle);
	s.nodeFill = vec4u32(glm::vec4{p.background.r, p.background.g, p.background.b, 1.f});
	s.nodeOutline = vec4u32(p.node);
	s.nodeSelected = vec4u32(p.nodeSelected);
	return s;
}

/** @brief Push outline + width undo for one glyph entity. */
void pushGlyphSnapshot(rigkit::RigKitEngine* engine, entt::entity entity, const char* label,
					   const rigkit::ecs::CPath& beforePath,
					   const rigkit::ecs::CFontGlyph& beforeGlyph,
					   const rigkit::ecs::CPath& afterPath,
					   const rigkit::ecs::CFontGlyph& afterGlyph) {
	if (!engine || entity == entt::null) {
		return;
	}
	auto* shell = rigkit::guiShell(*engine);
	auto* stack = shell ? shell->undoStack() : nullptr;
	if (!stack) {
		return;
	}
	struct Snap {
		rigkit::ecs::CPath path;
		rigkit::ecs::CFontGlyph glyph;
	};
	stack->pushSnapshot(label, Snap{beforePath, beforeGlyph}, Snap{afterPath, afterGlyph},
						[engine, entity](const Snap& s) {
							auto* live = engine ? engine->getECSManager() : nullptr;
							if (!live || entity == entt::null) {
								return;
							}
							if (live->hasComponent<rigkit::ecs::CPath>(entity)) {
								live->getComponent<rigkit::ecs::CPath>(entity) = s.path;
							}
							if (live->hasComponent<rigkit::ecs::CFontGlyph>(entity)) {
								live->getComponent<rigkit::ecs::CFontGlyph>(entity) = s.glyph;
							}
						});
}

/** @brief Run a bag-based PathEditOps call on the glyph's single CPath. */
template <typename Fn> bool editAsBag(rigkit::ecs::CPath& path, Fn&& fn) {
	rigkit::ecs::CPaths bag;
	bag.paths.push_back(path);
	if (!fn(bag)) {
		return false;
	}
	path = bag.paths[0];
	return true;
}

/** @brief Index of the tail contour's MoveTo, or -1. */
int tailContourStart(const rigkit::ecs::CPath& path) {
	for (int i = static_cast<int>(path.commands.size()) - 1; i >= 0; --i) {
		if (path.commands[static_cast<size_t>(i)].type == rigkit::ecs::CPath::Cmd::MoveTo) {
			return i;
		}
	}
	return -1;
}

/** @brief True when the tail contour is open (drawable by the pen). */
bool tailContourOpen(const rigkit::ecs::CPath& path) {
	if (path.commands.empty()) {
		return false;
	}
	return path.commands.back().type != rigkit::ecs::CPath::Cmd::Close;
}

class GlyphSurfacePanel : public rigkit::ImGuiPanel {
  public:
	explicit GlyphSurfacePanel(UfomatApp* app)
		: ImGuiPanel("Glyph", ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar |
								  ImGuiWindowFlags_NoScrollWithMouse),
		  m_app(app) {}

	void renderContents() override {
		auto* engine = getEngine();
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		if (!ecs || !m_app) {
			ImGui::TextUnformatted("No ECS");
			return;
		}
		const auto glyph = m_app->selectedGlyph();
		if (glyph == entt::null || !ecs->hasComponent<rigkit::ecs::CFontGlyph>(glyph)) {
			ImGui::TextUnformatted("Select a glyph");
			return;
		}
		if (!ecs->hasComponent<rigkit::ecs::CPath>(glyph)) {
			ecs->addComponent(glyph, rigkit::ecs::CPath{});
		}
		auto& path = ecs->getComponent<rigkit::ecs::CPath>(glyph);
		auto& g = ecs->getComponent<rigkit::ecs::CFontGlyph>(glyph);
		auto& view = m_app->canvasView();
		const auto& emRect = m_app->emRect();
		const rigkit::ecs::CSpatialFrame fontFrame = rigkit::ecs::CSpatialFrame::pdf2D("upm");
		ImGuiIO& io = ImGui::GetIO();

		// Face metrics drive the fit, the guides, and metric-line drags.
		float upm = 1000.f;
		float asc = 800.f;
		float desc = -200.f;
		float cap = 700.f;
		float xh = 500.f;
		entt::entity faceEnt = m_app->selectedFace();
		if (faceEnt == entt::null || !ecs->hasComponent<rigkit::ecs::CFontFaceSource>(faceEnt)) {
			faceEnt = entt::null;
			for (auto e : ecs->registry().view<rigkit::ecs::CFontFaceSource>()) {
				faceEnt = e;
				break;
			}
		}
		rigkit::ecs::CFontFaceSource* facePod = nullptr;
		if (faceEnt != entt::null && ecs->hasComponent<rigkit::ecs::CFontFaceSource>(faceEnt)) {
			facePod = &ecs->getComponent<rigkit::ecs::CFontFaceSource>(faceEnt);
			upm = facePod->unitsPerEm;
			asc = facePod->ascender;
			desc = facePod->descender;
			cap = facePod->capHeight;
			xh = facePod->xHeight;
		}

		// Tool rail.
		auto endPen = [&]() {
			if (m_penActive && tailContourOpen(path)) {
				const int tail = tailContourStart(path);
				if (tail >= 0 && tail == static_cast<int>(path.commands.size()) - 1) {
					path.commands.pop_back(); // dangling MoveTo
				}
			}
			m_penActive = false;
			m_penHasOut = false;
			m_penPressed = false;
			m_shapeActive = false;
		};
		auto toolButton = [&](const char* label, Tool t) {
			const bool on = m_tool == t;
			if (on) {
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetColorU32(ImGuiCol_ButtonActive));
			}
			if (ImGui::SmallButton(label) && m_tool != t) {
				endPen();
				m_tool = t;
			}
			if (on) {
				ImGui::PopStyleColor();
			}
			ImGui::SameLine();
		};
		toolButton("Select (V)", Tool::Select);
		toolButton("Pen (P)", Tool::Pen);
		toolButton("Add (A)", Tool::AddPoint);
		toolButton("Delete (D)", Tool::RemovePoint);
		toolButton("Rect (R)", Tool::Rect);
		toolButton("Ellipse (E)", Tool::Ellipse);
		if (ImGui::SmallButton("Fit (F)")) {
			m_refit = true;
		}

		// Align rail: the picked point's contour, or the whole outline when
		// nothing is picked. Frame is 0..width across, baseline..cap up.
		{
			const float top = cap > 0.f ? cap : (xh > 0.f ? xh : asc);
			int first = 0;
			int last = static_cast<int>(path.commands.size()) - 1;
			if (m_cmd >= 0 && m_cmd <= last) {
				first = m_cmd;
				while (first > 0 && path.commands[static_cast<size_t>(first)].type !=
										rigkit::ecs::CPath::Cmd::MoveTo) {
					--first;
				}
				last = first;
				while (last + 1 < static_cast<int>(path.commands.size()) &&
					   path.commands[static_cast<size_t>(last + 1)].type !=
						   rigkit::ecs::CPath::Cmd::MoveTo) {
					++last;
				}
			}
			rigkit::path::PathBounds b;
			if (!path.commands.empty() && last >= first) {
				rigkit::ecs::CPath part;
				part.commands.assign(path.commands.begin() + first,
									 path.commands.begin() + last + 1);
				b = rigkit::path::boundsOfPath(part, 1.f);
			}
			auto alignTo = [&](float dx, float dy, const char* label) {
				if (std::fabs(dx) < 1e-4f && std::fabs(dy) < 1e-4f) {
					return;
				}
				m_snapPath = path;
				m_snapGlyph = g;
				const glm::vec2 d{std::round(dx), std::round(dy)};
				for (int i = first; i <= last; ++i) {
					auto& c = path.commands[static_cast<size_t>(i)];
					c.p += d;
					c.c1 += d;
					c.c2 += d;
				}
				pushGlyphSnapshot(engine, glyph, label, m_snapPath, m_snapGlyph, path, g);
			};
			ImGui::TextDisabled(m_cmd >= 0 ? "Align contour" : "Align all");
			ImGui::SameLine();
			ImGui::BeginDisabled(b.empty);
			if (ImGui::SmallButton("Left")) {
				alignTo(-b.minX, 0.f, "Align left");
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("Center")) {
				alignTo(g.width * 0.5f - (b.minX + b.maxX) * 0.5f, 0.f, "Align center");
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("Right")) {
				alignTo(g.width - b.maxX, 0.f, "Align right");
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("Base")) {
				alignTo(0.f, -b.minY, "Align baseline");
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("Middle")) {
				alignTo(0.f, top * 0.5f - (b.minY + b.maxY) * 0.5f, "Align middle");
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("Cap")) {
				alignTo(0.f, top - b.maxY, "Align cap");
			}
			ImGui::EndDisabled();
		}
		if (ImGui::IsWindowFocused() && !io.WantTextInput) {
			if (ImGui::IsKeyPressed(ImGuiKey_V)) {
				endPen();
				m_tool = Tool::Select;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_P)) {
				m_tool = Tool::Pen;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_A)) {
				endPen();
				m_tool = Tool::AddPoint;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_D)) {
				endPen();
				m_tool = Tool::RemovePoint;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_R)) {
				endPen();
				m_tool = Tool::Rect;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_E)) {
				endPen();
				m_tool = Tool::Ellipse;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_F)) {
				m_refit = true;
			}
			if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
				endPen();
			}
		}

		const ImGuiStyle& style = ImGui::GetStyle();
		const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		const float width = std::max(rigkit::uiPx(80.f), avail.x);
		const float height = std::max(rigkit::uiPx(80.f), avail.y);
		const float uiScale = rigkit::uiPx(1.f);
		if (glyph != m_lastGlyph) {
			m_lastGlyph = glyph;
			m_refit = true;
			endPen();
			m_cmd = -1;
		}
		const bool resized = std::fabs(width - m_fitW) > 1.f || std::fabs(height - m_fitH) > 1.f;
		if ((m_refit || resized) && width > rigkit::uiPx(120.f) && height > rigkit::uiPx(120.f)) {
			rigkit::canvasFit(view, fontFrame, ImVec2(width, height),
							  {0.f, desc, std::max(upm, g.width), asc},
							  rigkit::rulerStripThickness(uiScale) + rigkit::uiPx(12.f));
			m_fitW = width;
			m_fitH = height;
			m_refit = false;
		}

		ImGui::InvisibleButton("glyph_canvas", rigkit::uiHitSize(ImVec2(width, height)),
							   ImGuiButtonFlags_MouseButtonLeft |
								   ImGuiButtonFlags_MouseButtonMiddle);
		const bool hovered = ImGui::IsItemHovered();
		const bool active = ImGui::IsItemActive();
		const bool toolDrag = m_dragging || m_dragMetric != MetricDrag::None;
		const auto nav =
			rigkit::canvasHandleNavigation(view, fontFrame, canvasPos, hovered, active, !toolDrag);
		const bool middle = nav.blocksLeftClick();

		const rigkit::CanvasMap2D map =
			rigkit::CanvasMap2D::fromView(canvasPos, ImVec2(width, height), view, fontFrame);
		const glm::vec2 mouse = map.toContent(io.MousePos);
		auto toScreen = [&](const glm::vec2& pt) { return map.toScreen(pt); };
		// Drawing tools snap to whole font units.
		const glm::vec2 snapped{std::round(mouse.x), std::round(mouse.y)};

		const float tol = std::max(4.f, 8.f / std::max(0.05f, view.scale));
		const float hitPx = rigkit::uiPx(4.f);
		auto metricUnderMouse = [&]() {
			if (facePod) {
				if (std::fabs(io.MousePos.y - toScreen({0.f, asc}).y) < hitPx) {
					return MetricDrag::Asc;
				}
				if (std::fabs(io.MousePos.y - toScreen({0.f, cap}).y) < hitPx) {
					return MetricDrag::Cap;
				}
				if (std::fabs(io.MousePos.y - toScreen({0.f, xh}).y) < hitPx) {
					return MetricDrag::XH;
				}
				if (std::fabs(io.MousePos.y - toScreen({0.f, desc}).y) < hitPx) {
					return MetricDrag::Desc;
				}
			}
			if (std::fabs(io.MousePos.x - toScreen({g.width, 0.f}).x) < hitPx) {
				return MetricDrag::Width;
			}
			return MetricDrag::None;
		};

		const entt::entity ownLayer =
			ecs->hasComponent<rigkit::ecs::CRelationship>(glyph)
				? ecs->getComponent<rigkit::ecs::CRelationship>(glyph).parent
				: entt::null;
		const bool layerLocked = ownLayer != entt::null && ecs->registry().valid(ownLayer) &&
								 ecs->hasComponent<rigkit::ecs::CLayer>(ownLayer) &&
								 ecs->getComponent<rigkit::ecs::CLayer>(ownLayer).locked;

		if (layerLocked) {
			m_dragging = false;
			m_dragMetric = MetricDrag::None;
			m_penPressed = false;
			m_shapeActive = false;
		} else if (m_tool == Tool::Select) {
			if (hovered && !middle && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
				int cmd = -1;
				rigkit::ecs::PathEditPart part = rigkit::ecs::PathEditPart::None;
				if (rigkit::pathEdit::pickHit(path, mouse, tol, cmd, part) &&
					part == rigkit::ecs::PathEditPart::Endpoint) {
					m_snapPath = path;
					m_snapGlyph = g;
					m_cmd = cmd;
					m_part = part;
					if (rigkit::pathEdit::toggleEndpointSmooth(path, cmd)) {
						pushGlyphSnapshot(engine, glyph, "Toggle node type", m_snapPath,
										  m_snapGlyph, path, g);
					}
				}
				m_dragging = false;
				m_haveSnap = false;
			} else if (hovered && !middle && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
				m_snapPath = path;
				m_snapGlyph = g;
				m_haveSnap = true;
				m_dragMetric = MetricDrag::None;
				if (rigkit::pathEdit::pickHit(path, mouse, tol, m_cmd, m_part)) {
					m_lastMouse = mouse;
					m_dragging = true;
				} else {
					m_cmd = -1;
					m_part = rigkit::ecs::PathEditPart::None;
					m_dragging = false;
					m_dragMetric = metricUnderMouse();
				}
			}
			if (active && m_dragging && !middle && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
				const glm::vec2 delta = mouse - m_lastMouse;
				rigkit::pathEdit::moveHit(path, m_cmd, m_part, delta, io.KeyAlt, io.KeyShift);
				m_lastMouse = mouse;
			}
			if (active && m_dragMetric != MetricDrag::None && !middle &&
				ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
				const float yu = std::round(mouse.y);
				switch (m_dragMetric) {
				case MetricDrag::Asc:
					facePod->ascender = std::max(1.f, yu);
					break;
				case MetricDrag::Cap:
					facePod->capHeight = yu;
					break;
				case MetricDrag::XH:
					facePod->xHeight = yu;
					break;
				case MetricDrag::Desc:
					facePod->descender = std::min(0.f, yu);
					break;
				case MetricDrag::Width:
					g.width = std::max(0.f, std::round(mouse.x));
					break;
				default:
					break;
				}
				if (facePod && m_dragMetric != MetricDrag::Width) {
					m_app->syncBoardFromFace();
				}
			}
			// Cursor feedback on metric lines.
			if (hovered && !m_dragging) {
				const MetricDrag target = (active && m_dragMetric != MetricDrag::None)
											  ? m_dragMetric
											  : metricUnderMouse();
				if (target == MetricDrag::Width) {
					ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
				} else if (target != MetricDrag::None) {
					ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
				}
			}
			if (ImGui::IsItemDeactivated()) {
				if (m_haveSnap && (m_dragging || m_dragMetric == MetricDrag::Width)) {
					pushGlyphSnapshot(engine, glyph,
									  m_dragMetric == MetricDrag::Width ? "Set width"
																		: "Edit outline",
									  m_snapPath, m_snapGlyph, path, g);
				}
				m_dragging = false;
				m_haveSnap = false;
				m_dragMetric = MetricDrag::None;
			}
		} else if (m_tool == Tool::Pen) {
			if (hovered && !middle && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
				m_snapPath = path;
				m_snapGlyph = g;
				m_penDown = snapped;
				m_penPressed = true;
				if (!m_penActive || !tailContourOpen(path)) {
					path.commands.push_back({rigkit::ecs::CPath::Cmd::MoveTo, snapped, {}, {}});
					m_penActive = true;
					m_penFresh = true;
					m_penHasOut = false;
				} else {
					m_penFresh = false;
				}
			}
			if (m_penPressed && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
				m_penPressed = false;
				const bool draggedOut = glm::length(snapped - m_penDown) > tol;
				const int tail = tailContourStart(path);
				const char* label = "Pen point";
				if (m_penFresh) {
					// First anchor of the contour; a drag sets its outgoing handle.
					m_penHasOut = draggedOut;
					if (draggedOut) {
						m_penOut = snapped;
					}
					label = "Pen start";
				} else if (tail >= 0 &&
						   glm::length(m_penDown - path.commands[static_cast<size_t>(tail)].p) <=
							   tol &&
						   static_cast<int>(path.commands.size()) - tail > 1) {
					path.commands.push_back({rigkit::ecs::CPath::Cmd::Close, {}, {}, {}});
					m_penActive = false;
					m_penHasOut = false;
					label = "Pen close";
				} else if (draggedOut) {
					// Drag shapes the curve: c1 = previous outgoing, c2 mirrors the drag.
					const glm::vec2 c1 = m_penHasOut ? m_penOut : path.commands.back().p;
					const glm::vec2 c2 = m_penDown * 2.f - snapped;
					path.commands.push_back({rigkit::ecs::CPath::Cmd::CubicTo, m_penDown, c1, c2});
					m_penOut = snapped;
					m_penHasOut = true;
					label = "Pen curve";
				} else if (m_penHasOut) {
					path.commands.push_back(
						{rigkit::ecs::CPath::Cmd::CubicTo, m_penDown, m_penOut, m_penDown});
					m_penHasOut = false;
				} else {
					path.commands.push_back({rigkit::ecs::CPath::Cmd::LineTo, m_penDown, {}, {}});
				}
				pushGlyphSnapshot(engine, glyph, label, m_snapPath, m_snapGlyph, path, g);
			}
		} else if (m_tool == Tool::AddPoint) {
			if (hovered && !middle && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
				int cmd = -1;
				rigkit::ecs::PathEditPart part = rigkit::ecs::PathEditPart::None;
				if (rigkit::pathEdit::pickHit(path, mouse, tol, cmd, part) &&
					part == rigkit::ecs::PathEditPart::Segment) {
					m_snapPath = path;
					m_snapGlyph = g;
					const float t = rigkit::artboards::segmentHitT(path, cmd, mouse);
					if (editAsBag(path, [&](rigkit::ecs::CPaths& bag) {
							return rigkit::pathEdit::insertOnSegment(bag, 0, cmd, t) >= 0;
						})) {
						pushGlyphSnapshot(engine, glyph, "Add point", m_snapPath, m_snapGlyph, path,
										  g);
					}
				}
			}
		} else if (m_tool == Tool::RemovePoint) {
			if (hovered && !middle && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
				int cmd = -1;
				rigkit::ecs::PathEditPart part = rigkit::ecs::PathEditPart::None;
				if (rigkit::pathEdit::pickHit(path, mouse, tol, cmd, part) &&
					part == rigkit::ecs::PathEditPart::Endpoint) {
					m_snapPath = path;
					m_snapGlyph = g;
					if (editAsBag(path, [&](rigkit::ecs::CPaths& bag) {
							return rigkit::pathEdit::deleteCommand(bag, 0, cmd);
						})) {
						m_cmd = -1;
						pushGlyphSnapshot(engine, glyph, "Delete point", m_snapPath, m_snapGlyph,
										  path, g);
					}
				}
			}
		} else if (m_tool == Tool::Rect || m_tool == Tool::Ellipse) {
			if (hovered && !middle && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
				m_snapPath = path;
				m_snapGlyph = g;
				m_shape0 = snapped;
				m_shapeActive = true;
			}
		}

		const auto& prefs = m_app->surfacePrefs();
		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImVec2 canvasMax(canvasPos.x + width, canvasPos.y + height);
		dl->AddRectFilled(canvasPos, canvasMax, vec4u32(prefs.background), style.FrameRounding);
		dl->AddRect(canvasPos, canvasMax, ImGui::GetColorU32(ImGuiCol_Border), style.FrameRounding);
		dl->PushClipRect(canvasPos, canvasMax, true);

		rigkit::drawCanvasSheet(dl, map, emRect, IM_COL32(245, 245, 240, 90),
								IM_COL32(40, 40, 40, 220), 1.5f);
		{
			auto grid = prefs.metrics;
			grid.a *= 0.45f;
			rigkit::drawCanvasGrid(dl, map, emRect, 100.f, vec4u32(grid));
		}

		const ImU32 guide = vec4u32(prefs.metrics);
		const ImU32 labelCol = vec4u32(prefs.labels);
		const float rulerPx = rigkit::rulerStripThickness(uiScale);
		// Metric lines run the full canvas so the window reads as one surface.
		auto hline = [&](float y, ImU32 col, float th) {
			const float sy = toScreen({0.f, y}).y;
			dl->AddLine(ImVec2(canvasPos.x, sy), ImVec2(canvasMax.x, sy), col, th);
		};
		auto vline = [&](float x, float th) {
			const float sx = toScreen({x, 0.f}).x;
			dl->AddLine(ImVec2(sx, canvasPos.y), ImVec2(sx, canvasMax.y), guide, th);
		};
		hline(0.f, guide, 1.5f);
		hline(asc, guide, 1.f);
		hline(desc, guide, 1.f);
		hline(cap, guide, 1.f);
		hline(xh, guide, 1.f);
		vline(0.f, 1.f);
		vline(g.width, 1.5f);

		if (prefs.showMetricLabels) {
			auto metricLabel = [&](float y, const char* name) {
				const float sy = toScreen({0.f, y}).y;
				const ImVec2 sz = ImGui::CalcTextSize(name);
				dl->AddText(ImVec2(canvasPos.x + rulerPx + 6.f, sy - sz.y - 2.f), labelCol, name);
				if (prefs.showMetricValues) {
					char buf[32];
					std::snprintf(buf, sizeof(buf), "%.0f", y);
					const ImVec2 vz = ImGui::CalcTextSize(buf);
					dl->AddText(ImVec2(canvasMax.x - vz.x - 6.f, sy - vz.y - 2.f), labelCol, buf);
				}
			};
			metricLabel(asc, "Ascender");
			metricLabel(cap, "Cap Height");
			metricLabel(xh, "x-Height");
			metricLabel(0.f, "Baseline");
			if (std::fabs(desc) > 0.5f) {
				metricLabel(desc, "Descender");
			}
			char wbuf[48];
			std::snprintf(wbuf, sizeof(wbuf), "%.0f", g.width);
			const ImVec2 wsz = ImGui::CalcTextSize(wbuf);
			dl->AddText(ImVec2(toScreen({g.width, 0.f}).x - wsz.x - 4.f, canvasMax.y - wsz.y - 4.f),
						labelCol, wbuf);
		}

		// Ghost the same glyph from the face's other layers (masters,
		// background) so masters can be drawn against each other.
		if (prefs.showOtherLayers && faceEnt != entt::null) {
			const std::string glyphName = rigkit::font::stableName(*ecs, glyph);
			const ImU32 ghostCol = vec4u32(prefs.ghost);
			for (auto layer : rigkit::font::layersOfFace(*ecs, faceEnt)) {
				if (layer == ownLayer) {
					continue;
				}
				if (ecs->hasComponent<rigkit::ecs::CLayer>(layer) &&
					!ecs->getComponent<rigkit::ecs::CLayer>(layer).visible) {
					continue;
				}
				const auto other = rigkit::font::findGlyphInLayer(*ecs, layer, glyphName);
				if (other == entt::null || !ecs->hasComponent<rigkit::ecs::CPath>(other)) {
					continue;
				}
				const auto gp =
					rigkit::path::flattenPath(ecs->getComponent<rigkit::ecs::CPath>(other), 2.f);
				for (size_t i = 1; i < gp.size(); ++i) {
					dl->AddLine(toScreen(gp[i - 1]), toScreen(gp[i]), ghostCol, rigkit::uiPx(1.f));
				}
			}
		}

		const auto poly = rigkit::path::flattenPath(path, 2.f);
		const ImU32 pathCol = vec4u32(prefs.path);
		for (size_t i = 1; i < poly.size(); ++i) {
			dl->AddLine(toScreen(poly[i - 1]), toScreen(poly[i]), pathCol, rigkit::uiPx(2.f));
		}
		rigkit::drawPathAnchors(dl, map, path, m_cmd, chromeFromPrefs(prefs));

		if (prefs.showUfoAnchors) {
			const ImU32 ancCol = vec4u32(prefs.node);
			const float r = std::max(3.f, prefs.nodePx + 1.f);
			for (auto e : ecs->registry().view<rigkit::ecs::CFontAnchor>()) {
				if (!ecs->hasComponent<rigkit::ecs::CRelationship>(e)) {
					continue;
				}
				if (ecs->getComponent<rigkit::ecs::CRelationship>(e).parent != glyph) {
					continue;
				}
				const auto& a = ecs->getComponent<rigkit::ecs::CFontAnchor>(e);
				const ImVec2 p = toScreen(a.point);
				dl->AddLine(ImVec2(p.x - r, p.y), ImVec2(p.x + r, p.y), ancCol, 1.5f);
				dl->AddLine(ImVec2(p.x, p.y - r), ImVec2(p.x, p.y + r), ancCol, 1.5f);
				dl->AddLine(ImVec2(p.x - r * 0.7f, p.y - r * 0.7f),
							ImVec2(p.x + r * 0.7f, p.y + r * 0.7f), ancCol, 1.f);
				dl->AddLine(ImVec2(p.x - r * 0.7f, p.y + r * 0.7f),
							ImVec2(p.x + r * 0.7f, p.y - r * 0.7f), ancCol, 1.f);
				if (ecs->hasComponent<rigkit::ecs::CName>(e)) {
					const auto& n = ecs->getComponent<rigkit::ecs::CName>(e);
					if (!n.stableId.empty()) {
						dl->AddText(ImVec2(p.x + r + 4.f, p.y - 8.f), labelCol, n.stableId.c_str());
					}
				}
			}
		}

		// Pen rubber band + snapped target.
		if (m_tool == Tool::Pen && hovered && !middle) {
			const ImU32 penCol = vec4u32(prefs.handle);
			if (m_penActive && tailContourOpen(path) && !path.commands.empty()) {
				dl->AddLine(toScreen(path.commands.back().p), toScreen(snapped), penCol, 1.f);
			}
			if (m_penPressed && ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
				glm::length(snapped - m_penDown) > tol) {
				const ImVec2 a = toScreen(m_penDown);
				dl->AddLine(toScreen(m_penDown * 2.f - snapped), a, penCol, 1.f);
				dl->AddLine(a, toScreen(snapped), penCol, 1.f);
			}
			dl->AddCircle(toScreen(snapped), rigkit::uiPx(3.f), penCol, 0, 1.5f);
		}

		// Shape rubber band: preview while dragging, commit a new contour on
		// release. Shift constrains to a square / circle.
		if ((m_tool == Tool::Rect || m_tool == Tool::Ellipse) && m_shapeActive) {
			glm::vec2 b = snapped;
			if (io.KeyShift) {
				const glm::vec2 d = b - m_shape0;
				const float ext = std::max(std::abs(d.x), std::abs(d.y));
				b = m_shape0 + glm::vec2{d.x < 0.f ? -ext : ext, d.y < 0.f ? -ext : ext};
			}
			const glm::vec2 mn = glm::min(m_shape0, b);
			const glm::vec2 mx = glm::max(m_shape0, b);
			const bool isRect = m_tool == Tool::Rect;
			if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
				m_shapeActive = false;
			} else if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
				const ImU32 col = vec4u32(prefs.handle);
				const ImVec2 pa = toScreen(mn);
				const ImVec2 pb = toScreen(mx);
				const ImVec2 p0(std::min(pa.x, pb.x), std::min(pa.y, pb.y));
				const ImVec2 p1(std::max(pa.x, pb.x), std::max(pa.y, pb.y));
				if (isRect) {
					dl->AddRect(p0, p1, col, 0.f, 0, 1.5f);
				} else {
					dl->AddEllipse(ImVec2((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f),
								   ImVec2((p1.x - p0.x) * 0.5f, (p1.y - p0.y) * 0.5f), col, 0.f, 0,
								   1.5f);
				}
			} else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
				m_shapeActive = false;
				if (mx.x - mn.x >= 1.f && mx.y - mn.y >= 1.f) {
					using Cmd = rigkit::ecs::CPath::Cmd;
					if (isRect) {
						// Counter-clockwise in y-up font units = filled outer contour.
						path.commands.push_back({Cmd::MoveTo, mn, {}, {}});
						path.commands.push_back({Cmd::LineTo, {mx.x, mn.y}, {}, {}});
						path.commands.push_back({Cmd::LineTo, mx, {}, {}});
						path.commands.push_back({Cmd::LineTo, {mn.x, mx.y}, {}, {}});
						path.commands.push_back({Cmd::Close, {}, {}, {}});
					} else {
						const glm::vec2 c = (mn + mx) * 0.5f;
						const float rx = (mx.x - mn.x) * 0.5f;
						const float ry = (mx.y - mn.y) * 0.5f;
						constexpr float k = 0.5522847498f; // cubic kappa
						const float kx = rx * k;
						const float ky = ry * k;
						path.commands.push_back({Cmd::MoveTo, {c.x + rx, c.y}, {}, {}});
						path.commands.push_back({Cmd::CubicTo,
												 {c.x, c.y + ry},
												 {c.x + rx, c.y + ky},
												 {c.x + kx, c.y + ry}});
						path.commands.push_back({Cmd::CubicTo,
												 {c.x - rx, c.y},
												 {c.x - kx, c.y + ry},
												 {c.x - rx, c.y + ky}});
						path.commands.push_back({Cmd::CubicTo,
												 {c.x, c.y - ry},
												 {c.x - rx, c.y - ky},
												 {c.x - kx, c.y - ry}});
						path.commands.push_back({Cmd::CubicTo,
												 {c.x + rx, c.y},
												 {c.x + kx, c.y - ry},
												 {c.x + rx, c.y - ky}});
						path.commands.push_back({Cmd::Close, {}, {}, {}});
					}
					pushGlyphSnapshot(engine, glyph, isRect ? "Rect" : "Ellipse", m_snapPath,
									  m_snapGlyph, path, g);
				}
			}
		}

		const rigkit::RulerView rv = map.toRulerView(uiScale, &fontFrame, "u", view.scale);
		rigkit::RulerStyle rs;
		rs.minorTicks = true;
		rigkit::drawRulers(dl, rv, rs, io.MousePos);
		dl->PopClipRect();
	}

  private:
	enum class Tool : int { Select = 0, Pen, AddPoint, RemovePoint, Rect, Ellipse };
	enum class MetricDrag : int { None = 0, Asc, Cap, XH, Desc, Width };

	UfomatApp* m_app = nullptr;
	rigkit::ecs::CPath m_snapPath;
	rigkit::ecs::CFontGlyph m_snapGlyph;
	bool m_haveSnap = false;
	bool m_dragging = false;
	int m_cmd = -1;
	rigkit::ecs::PathEditPart m_part = rigkit::ecs::PathEditPart::None;
	glm::vec2 m_lastMouse{0.f};
	float m_fitW = 0.f;
	float m_fitH = 0.f;
	bool m_refit = true;
	entt::entity m_lastGlyph = entt::null;
	Tool m_tool = Tool::Select;
	MetricDrag m_dragMetric = MetricDrag::None;
	bool m_penActive = false;
	bool m_penFresh = false;
	bool m_penHasOut = false;
	bool m_penPressed = false;
	glm::vec2 m_penDown{0.f};
	glm::vec2 m_penOut{0.f};
	bool m_shapeActive = false;
	glm::vec2 m_shape0{0.f};
};

} // namespace

namespace ufomat {

void registerGlyphSurfacePanel(rigkit::MWindow& wm, UfomatApp* app) {
	wm.createWindow<GlyphSurfacePanel>(app);
}

} // namespace ufomat
