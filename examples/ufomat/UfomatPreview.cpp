#include "UfomatPanels.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "packs/rigComponent/src/PathFlatten.h"
#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigVectorEditor/src/PathEditOps.h"
#include "CCode.h"
#include "CFontAxis.h"
#include "CFontFaceSource.h"
#include "CFontGlyph.h"
#include "CPath.h"
#include "FontFind.h"
#include "FontShape.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace {

bool pathXBounds(const rigkit::ecs::CPath& path, float& minX, float& maxX) {
	const auto poly = rigkit::path::flattenPath(path, 2.f);
	if (poly.empty()) {
		return false;
	}
	minX = maxX = poly[0].x;
	for (const auto& p : poly) {
		minX = std::min(minX, p.x);
		maxX = std::max(maxX, p.x);
	}
	return true;
}

class FeaturesPanel : public rigkit::ImGuiPanel {
  public:
	explicit FeaturesPanel(UfomatApp* app) : ImGuiPanel("Features"), m_app(app) {}

	void renderContents() override {
		auto* engine = getEngine();
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		if (!ecs || !m_app) {
			return;
		}
		const auto fea = m_app->ensureFeatures();
		if (fea == entt::null || !ecs->hasComponent<rigkit::ecs::CCode>(fea)) {
			ImGui::TextUnformatted("No features buffer");
			return;
		}
		auto& code = ecs->getComponent<rigkit::ecs::CCode>(fea);
		if (m_buf.capacity() < code.text.size() + 4096) {
			m_buf.resize(code.text.size() + 8192);
		}
		if (m_buf.empty()) {
			m_buf.resize(8192);
		}
		if (code.text.size() >= m_buf.size()) {
			m_buf.resize(code.text.size() + 4096);
		}
		std::snprintf(m_buf.data(), m_buf.size(), "%s", code.text.c_str());
		if (ImGui::InputTextMultiline("##fea", m_buf.data(), m_buf.size(), ImVec2(-1.f, -1.f))) {
			code.text = m_buf.data();
			code.dirty = true;
		}
	}

  private:
	UfomatApp* m_app = nullptr;
	std::vector<char> m_buf;
};

class PreviewPanel : public rigkit::ImGuiPanel {
  public:
	explicit PreviewPanel(UfomatApp* app) : ImGuiPanel("Preview"), m_app(app) {}

	void renderContents() override {
		auto* engine = getEngine();
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		if (!ecs || !m_app) {
			return;
		}
		char textBuf[256];
		std::snprintf(textBuf, sizeof(textBuf), "%s", m_app->previewText().c_str());
		if (ImGui::InputText("String", textBuf, sizeof(textBuf))) {
			m_app->previewText() = textBuf;
		}
		ImGui::SliderFloat("Size", &m_app->previewSizePx(), 12.f, 240.f, "%.0f");
		ImGui::Checkbox("Kern", &m_app->applyKern());
		for (auto e : ecs->registry().view<rigkit::ecs::CFontAxis>()) {
			const auto& ax = ecs->registry().get<rigkit::ecs::CFontAxis>(e);
			if (ax.tag.empty()) {
				continue;
			}
			if (m_app->location().find(ax.tag) == m_app->location().end()) {
				m_app->location()[ax.tag] = ax.defaultValue;
			}
			ImGui::SliderFloat(ax.tag.c_str(), &m_app->location()[ax.tag], ax.min, ax.max, "%.0f");
		}

		const auto run = rigkit::font::shapeString(*ecs, m_app->previewText(), m_app->applyKern(),
												   m_app->location());
		ImGui::Text("Advance %.0f", static_cast<double>(run.width));
		ufomat::drawShapedPreview(*ecs, run, m_app->previewSizePx(),
								  std::max(64.f, ImGui::GetContentRegionAvail().y * 0.45f));
		ufomat::drawKernMetricsTable(*ecs, run);
	}

  private:
	UfomatApp* m_app = nullptr;
};

} // namespace

namespace ufomat {

void drawShapedPreview(rigkit::MEcs& ecs, const rigkit::font::ShapedRun& run, float sizePx,
					   float heightPx) {
	float upm = 1000.f;
	for (auto e : ecs.registry().view<rigkit::ecs::CFontFaceSource>()) {
		upm = ecs.registry().get<rigkit::ecs::CFontFaceSource>(e).unitsPerEm;
		break;
	}
	const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
	const ImVec2 avail = ImGui::GetContentRegionAvail();
	const float height = heightPx > 0.f ? heightPx : std::max(48.f, avail.y);
	const float width = std::max(48.f, avail.x);
	ImDrawList* dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(canvasPos, ImVec2(canvasPos.x + width, canvasPos.y + height),
					  ImGui::GetColorU32(ImGuiCol_ChildBg));
	const float scale = sizePx / std::max(1.f, upm);
	const float baseline = canvasPos.y + height * 0.7f;
	const ImU32 col = ImGui::GetColorU32(ImGuiCol_Text, 0.92f);
	for (const auto& g : run.glyphs) {
		const auto poly = rigkit::path::flattenPath(g.path, 2.f);
		for (size_t i = 1; i < poly.size(); ++i) {
			const ImVec2 a{canvasPos.x + 12.f + (g.x + poly[i - 1].x) * scale,
						   baseline - poly[i - 1].y * scale};
			const ImVec2 b{canvasPos.x + 12.f + (g.x + poly[i].x) * scale,
						   baseline - poly[i].y * scale};
			dl->AddLine(a, b, col, 1.5f);
		}
	}
	ImGui::Dummy(ImVec2(width, height));
}

void drawKernMetricsTable(rigkit::MEcs& ecs, const rigkit::font::ShapedRun& run,
						  std::string* selectLeft, std::string* selectRight) {
	if (run.glyphs.empty()) {
		return;
	}
	const int n = static_cast<int>(run.glyphs.size());
	if (!ImGui::BeginTable("kern_metrics", n + 1,
						   ImGuiTableFlags_ScrollX | ImGuiTableFlags_Borders |
							   ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
		return;
	}
	ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 72.f);
	for (int i = 0; i < n; ++i) {
		ImGui::TableSetupColumn(run.glyphs[static_cast<size_t>(i)].name.c_str(),
								ImGuiTableColumnFlags_WidthFixed, 64.f);
	}

	auto labelRow = [](const char* title) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::TextUnformatted(title);
	};

	labelRow("");
	for (int i = 0; i < n; ++i) {
		ImGui::TableSetColumnIndex(i + 1);
		const auto& g = run.glyphs[static_cast<size_t>(i)];
		ImGui::PushID(i);
		if (ImGui::Selectable(g.name.c_str(), false)) {
			if (selectLeft) {
				*selectLeft = g.name;
			}
			if (selectRight && i + 1 < n) {
				*selectRight = run.glyphs[static_cast<size_t>(i + 1)].name;
			}
		}
		ImGui::PopID();
	}

	// Width / sidebearing edits write the source glyph (name lookup), not the
	// shaped copy. LSB translates the outline and keeps RSB by growing width;
	// RSB only moves the advance.
	auto sourceGlyph = [&](const std::string& name) -> rigkit::ecs::CFontGlyph* {
		const auto e = rigkit::font::findNamed(ecs, name);
		if (e == entt::null || !ecs.hasComponent<rigkit::ecs::CFontGlyph>(e)) {
			return nullptr;
		}
		return &ecs.getComponent<rigkit::ecs::CFontGlyph>(e);
	};
	auto sourcePath = [&](const std::string& name) -> rigkit::ecs::CPath* {
		const auto e = rigkit::font::findNamed(ecs, name);
		if (e == entt::null || !ecs.hasComponent<rigkit::ecs::CPath>(e)) {
			return nullptr;
		}
		return &ecs.getComponent<rigkit::ecs::CPath>(e);
	};

	labelRow("Width");
	for (int i = 0; i < n; ++i) {
		ImGui::TableSetColumnIndex(i + 1);
		const auto& g = run.glyphs[static_cast<size_t>(i)];
		float w = g.advance;
		ImGui::PushID(2000 + i);
		ImGui::SetNextItemWidth(-1.f);
		if (ImGui::InputFloat("##w", &w, 0.f, 0.f, "%.0f")) {
			if (auto* src = sourceGlyph(g.name)) {
				src->width = w;
			}
		}
		ImGui::PopID();
	}

	labelRow("L Side");
	for (int i = 0; i < n; ++i) {
		ImGui::TableSetColumnIndex(i + 1);
		const auto& g = run.glyphs[static_cast<size_t>(i)];
		float minX = 0.f;
		float maxX = 0.f;
		const bool haveBounds = pathXBounds(g.path, minX, maxX);
		float lsb = haveBounds ? minX : 0.f;
		ImGui::PushID(3000 + i);
		ImGui::SetNextItemWidth(-1.f);
		if (ImGui::InputFloat("##lsb", &lsb, 0.f, 0.f, "%.0f") && haveBounds) {
			const float delta = lsb - minX;
			auto* path = sourcePath(g.name);
			auto* src = sourceGlyph(g.name);
			if (path && src && delta != 0.f) {
				rigkit::pathEdit::translatePath(*path, {delta, 0.f});
				src->width += delta;
			}
		}
		ImGui::PopID();
	}

	labelRow("R Side");
	for (int i = 0; i < n; ++i) {
		ImGui::TableSetColumnIndex(i + 1);
		const auto& g = run.glyphs[static_cast<size_t>(i)];
		float minX = 0.f;
		float maxX = 0.f;
		const bool haveBounds = pathXBounds(g.path, minX, maxX);
		float rsb = haveBounds ? g.advance - maxX : g.advance;
		ImGui::PushID(4000 + i);
		ImGui::SetNextItemWidth(-1.f);
		if (ImGui::InputFloat("##rsb", &rsb, 0.f, 0.f, "%.0f") && haveBounds) {
			if (auto* src = sourceGlyph(g.name)) {
				src->width = maxX + rsb;
			}
		}
		ImGui::PopID();
	}

	labelRow("Kern");
	for (int i = 0; i + 1 < n; ++i) {
		ImGui::TableSetColumnIndex(i + 1);
		const auto& a = run.glyphs[static_cast<size_t>(i)];
		const auto& b = run.glyphs[static_cast<size_t>(i + 1)];
		float v = rigkit::font::kernValue(ecs, a.name, b.name);
		ImGui::PushID(1000 + i);
		ImGui::SetNextItemWidth(-1.f);
		if (ImGui::InputFloat("##k", &v, 0.f, 0.f, "%.0f")) {
			rigkit::font::setKernPair(ecs, a.name, b.name, v);
			if (selectLeft) {
				*selectLeft = a.name;
			}
			if (selectRight) {
				*selectRight = b.name;
			}
		}
		ImGui::PopID();
	}

	labelRow("Offset");
	for (int i = 0; i < n; ++i) {
		ImGui::TableSetColumnIndex(i + 1);
		ImGui::Text("%.0f", static_cast<double>(run.glyphs[static_cast<size_t>(i)].x));
	}
	ImGui::EndTable();
}

void registerPreviewPanels(rigkit::MWindow& wm, UfomatApp* app) {
	wm.createWindow<FeaturesPanel>(app);
	wm.createWindow<PreviewPanel>(app);
}

} // namespace ufomat
