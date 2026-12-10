#include "UfomatPanels.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "packs/rigComponent/src/PathFlatten.h"
#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigImGui/src/UiDpi.h"
#include "CFontFaceSource.h"
#include "CFontGlyph.h"
#include "CName.h"
#include "CPath.h"
#include "CRelationship.h"
#include "FontCharsets.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

/** @brief Outline thumbnail in the em box (asc..desc), centered on the advance. */
void drawGlyphThumb(ImDrawList* dl, const ImVec2& pos, float size, const rigkit::ecs::CPath& path,
					float advance, float upm, float asc, float desc, ImU32 col) {
	const float em = std::max(1.f, asc - desc);
	const float scale = size / std::max(em, upm);
	const float baseline = pos.y + size * (asc / em);
	const float x0 = pos.x + (size - advance * scale) * 0.5f;
	const auto poly = rigkit::path::flattenPath(path, 6.f);
	for (size_t i = 1; i < poly.size(); ++i) {
		dl->AddLine(ImVec2(x0 + poly[i - 1].x * scale, baseline - poly[i - 1].y * scale),
					ImVec2(x0 + poly[i].x * scale, baseline - poly[i].y * scale), col, 1.f);
	}
}

class GlyphListPanel : public rigkit::ImGuiPanel {
  public:
	explicit GlyphListPanel(UfomatApp* app) : ImGuiPanel("Glyphs"), m_app(app) {}

	void renderContents() override {
		auto* engine = getEngine();
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		if (!ecs || !m_app) {
			return;
		}
		if (ImGui::Button("Open")) {
			m_app->promptOpen();
		}
		ImGui::SameLine();
		if (ImGui::Button("Save")) {
			m_app->promptSave();
		}
		ImGui::SameLine();
		if (ImGui::Button(m_grid ? "List" : "Grid")) {
			m_grid = !m_grid;
		}
		ImGui::Separator();
		for (auto e : ecs->registry().view<rigkit::ecs::CFontFaceSource>()) {
			const auto& face = ecs->registry().get<rigkit::ecs::CFontFaceSource>(e);
			std::string label = face.family.empty() ? "Face" : face.family;
			if (!face.style.empty()) {
				label += " " + face.style;
			}
			if (ImGui::Selectable(label.c_str(), e == m_app->selectedFace())) {
				m_app->selectFace(e);
			}
		}
		ImGui::Separator();
		renderSections(*ecs);
	}

  private:
	/// Group the active layer's glyphs by Unicode block; each section can
	/// generate its missing glyphs into that layer.
	void renderSections(rigkit::MEcs& ecs) {
		const entt::entity layer = m_app->activeLayer();
		const bool filter = layer != entt::null && ecs.registry().valid(layer);
		const auto& sets = rigkit::font::charsets();
		const size_t other = sets.size();
		std::vector<std::vector<entt::entity>> buckets(sets.size() + 1);
		for (auto e : ecs.registry().view<rigkit::ecs::CFontGlyph>()) {
			if (filter && (!ecs.hasComponent<rigkit::ecs::CRelationship>(e) ||
						   ecs.getComponent<rigkit::ecs::CRelationship>(e).parent != layer)) {
				continue;
			}
			const auto& g = ecs.registry().get<rigkit::ecs::CFontGlyph>(e);
			const int idx = g.unicodes.empty() ? -1 : rigkit::font::charsetIndex(g.unicodes[0]);
			buckets[idx < 0 ? other : static_cast<size_t>(idx)].push_back(e);
		}
		auto firstCp = [&ecs](entt::entity e) {
			const auto& u = ecs.registry().get<rigkit::ecs::CFontGlyph>(e).unicodes;
			return u.empty() ? UINT32_MAX : u[0];
		};
		for (auto& bucket : buckets) {
			std::sort(bucket.begin(), bucket.end(),
					  [&](entt::entity a, entt::entity b) { return firstCp(a) < firstCp(b); });
		}
		char label[96];
		for (size_t i = 0; i < sets.size(); ++i) {
			const int total = static_cast<int>(sets[i].last - sets[i].first + 1);
			const int present = static_cast<int>(buckets[i].size());
			std::snprintf(label, sizeof(label), "%s  %d/%d###charset%zu", sets[i].name, present,
						  total, i);
			if (!ImGui::CollapsingHeader(label, i == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
				continue;
			}
			if (present < total) {
				std::snprintf(label, sizeof(label), "Generate missing (%d)###gen%zu",
							  total - present, i);
				if (ImGui::SmallButton(label)) {
					rigkit::font::generateCharset(ecs, sets[i], m_app->activeLayer());
					continue; // buckets are stale this frame
				}
			}
			renderBucket(ecs, buckets[i]);
		}
		if (!buckets[other].empty()) {
			std::snprintf(label, sizeof(label), "Other  %d###charsetOther",
						  static_cast<int>(buckets[other].size()));
			if (ImGui::CollapsingHeader(label)) {
				renderBucket(ecs, buckets[other]);
			}
		}
	}

	void renderBucket(rigkit::MEcs& ecs, const std::vector<entt::entity>& glyphs) {
		if (m_grid) {
			renderGrid(ecs, glyphs);
		} else {
			renderList(ecs, glyphs);
		}
	}

	void renderList(rigkit::MEcs& ecs, const std::vector<entt::entity>& glyphs) {
		for (auto e : glyphs) {
			const auto& g = ecs.registry().get<rigkit::ecs::CFontGlyph>(e);
			std::string label = ecs.entityName(e);
			if (label.empty() && ecs.hasComponent<rigkit::ecs::CName>(e)) {
				label = ecs.getComponent<rigkit::ecs::CName>(e).stableId;
			}
			if (!g.unicodes.empty()) {
				label += "  U+";
				char hex[16];
				std::snprintf(hex, sizeof(hex), "%04X", g.unicodes[0]);
				label += hex;
			}
			const bool selected = (e == m_app->selectedGlyph());
			if (ImGui::Selectable(label.c_str(), selected)) {
				m_app->selectGlyph(e);
			}
		}
	}

	void renderGrid(rigkit::MEcs& ecs, const std::vector<entt::entity>& glyphs) {
		float upm = 1000.f;
		float asc = 800.f;
		float desc = -200.f;
		for (auto e : ecs.registry().view<rigkit::ecs::CFontFaceSource>()) {
			const auto& f = ecs.registry().get<rigkit::ecs::CFontFaceSource>(e);
			upm = f.unitsPerEm;
			asc = f.ascender;
			desc = f.descender;
			break;
		}
		const float cell = rigkit::uiPx(64.f);
		const float labelH = ImGui::GetTextLineHeight();
		const float stride = cell + ImGui::GetStyle().ItemSpacing.x;
		const int cols = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / stride));
		ImDrawList* dl = ImGui::GetWindowDrawList();
		int i = 0;
		for (auto e : glyphs) {
			const auto& g = ecs.registry().get<rigkit::ecs::CFontGlyph>(e);
			std::string label = ecs.entityName(e);
			if (label.empty() && ecs.hasComponent<rigkit::ecs::CName>(e)) {
				label = ecs.getComponent<rigkit::ecs::CName>(e).stableId;
			}
			if (i % cols != 0) {
				ImGui::SameLine();
			}
			++i;
			const bool selected = (e == m_app->selectedGlyph());
			const ImVec2 pos = ImGui::GetCursorScreenPos();
			ImGui::PushID(static_cast<int>(entt::to_integral(e)));
			if (ImGui::Selectable("##cell", selected, 0, ImVec2(cell, cell + labelH))) {
				m_app->selectGlyph(e);
			}
			ImGui::PopID();
			dl->AddRect(pos, ImVec2(pos.x + cell, pos.y + cell),
						ImGui::GetColorU32(ImGuiCol_Border));
			if (ecs.hasComponent<rigkit::ecs::CPath>(e)) {
				drawGlyphThumb(dl, pos, cell, ecs.getComponent<rigkit::ecs::CPath>(e), g.width, upm,
							   asc, desc, ImGui::GetColorU32(ImGuiCol_Text, 0.9f));
			}
			const ImVec2 sz = ImGui::CalcTextSize(label.c_str());
			dl->AddText(ImVec2(pos.x + (cell - sz.x) * 0.5f, pos.y + cell + 1.f),
						ImGui::GetColorU32(ImGuiCol_Text, 0.75f), label.c_str());
		}
	}

	UfomatApp* m_app = nullptr;
	bool m_grid = false;
};

} // namespace

namespace ufomat {

void registerGlyphListPanel(rigkit::MWindow& wm, UfomatApp* app) {
	wm.createWindow<GlyphListPanel>(app);
}

} // namespace ufomat
