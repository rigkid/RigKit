#include "UfomatPanels.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImGui/src/MWindow.h"
#include "CFontGlyph.h"
#include "CFontGroup.h"
#include "CFontKern.h"
#include "FontFind.h"
#include "FontShape.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

std::string glyphLabel(rigkit::MEcs& ecs, entt::entity e) {
	std::string label = rigkit::font::stableName(ecs, e);
	if (label.empty()) {
		label = ecs.entityName(e);
	}
	return label;
}

std::string utf8FromCp(uint32_t cp) {
	char buf[5]{};
	if (cp < 0x80) {
		buf[0] = static_cast<char>(cp);
	} else if (cp < 0x800) {
		buf[0] = static_cast<char>(0xC0 | (cp >> 6));
		buf[1] = static_cast<char>(0x80 | (cp & 0x3F));
	} else if (cp < 0x10000) {
		buf[0] = static_cast<char>(0xE0 | (cp >> 12));
		buf[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
		buf[2] = static_cast<char>(0x80 | (cp & 0x3F));
	} else {
		buf[0] = static_cast<char>(0xF0 | (cp >> 18));
		buf[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
		buf[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
		buf[3] = static_cast<char>(0x80 | (cp & 0x3F));
	}
	return buf;
}

std::string glyphPreviewChar(rigkit::MEcs& ecs, const std::string& name) {
	auto e = rigkit::font::findNamed(ecs, name);
	if (e != entt::null && ecs.hasComponent<rigkit::ecs::CFontGlyph>(e)) {
		const auto& g = ecs.getComponent<rigkit::ecs::CFontGlyph>(e);
		if (!g.unicodes.empty()) {
			return utf8FromCp(g.unicodes[0]);
		}
	}
	if (e != entt::null && ecs.hasComponent<rigkit::ecs::CFontGroup>(e)) {
		const auto& group = ecs.getComponent<rigkit::ecs::CFontGroup>(e);
		if (!group.members.empty()) {
			return glyphPreviewChar(ecs, group.members.front());
		}
	}
	return name.size() == 1 ? name : std::string{};
}

std::string shortGroupName(const std::string& name) {
	constexpr const char* k1 = "public.kern1.";
	constexpr const char* k2 = "public.kern2.";
	if (name.rfind(k1, 0) == 0) {
		return name.substr(std::strlen(k1));
	}
	if (name.rfind(k2, 0) == 0) {
		return name.substr(std::strlen(k2));
	}
	return name;
}

class KernPanel : public rigkit::ImGuiPanel {
  public:
	explicit KernPanel(UfomatApp* app) : ImGuiPanel("Kern"), m_app(app) {}

	void renderContents() override {
		auto* engine = getEngine();
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		if (!ecs || !m_app) {
			return;
		}
		if (m_left.empty() && m_right.empty()) {
			for (auto e : ecs->registry().view<rigkit::ecs::CFontKern>()) {
				const auto& k = ecs->registry().get<rigkit::ecs::CFontKern>(e);
				selectPair(*ecs, k.left, k.right);
				break;
			}
		}

		// Bottom region: value row + wrap + 72px strip + 6-row metrics table.
		const float previewH = std::clamp(ImGui::GetContentRegionAvail().y * 0.55f, 260.f, 400.f);
		const float listW = std::max(180.f, ImGui::GetContentRegionAvail().x * 0.34f);

		ImGui::BeginChild("kern_pairs", ImVec2(listW, -previewH),
						  ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
		ImGui::TextUnformatted("Pairs");
		ImGui::SetNextItemWidth(-1.f);
		ImGui::InputTextWithHint("##kfilter", "Search", m_filter, sizeof(m_filter));
		int pairCount = 0;
		for (auto e : ecs->registry().view<rigkit::ecs::CFontKern>()) {
			const auto& k = ecs->registry().get<rigkit::ecs::CFontKern>(e);
			char row[160];
			std::snprintf(row, sizeof(row), "%s  %s  %.0f", k.left.c_str(), k.right.c_str(),
						  static_cast<double>(k.value));
			if (m_filter[0] != '\0' && std::strstr(row, m_filter) == nullptr) {
				continue;
			}
			++pairCount;
			const bool sel = k.left == m_left && k.right == m_right;
			ImGui::PushID(static_cast<int>(entt::to_integral(e)));
			if (ImGui::Selectable(row, sel)) {
				selectPair(*ecs, k.left, k.right);
			}
			ImGui::PopID();
		}
		if (pairCount == 0) {
			ImGui::TextDisabled("No pairs");
		}
		ImGui::EndChild();

		ImGui::SameLine();
		ImGui::BeginChild("kern_sides", ImVec2(0.f, -previewH), ImGuiChildFlags_Borders);
		if (ImGui::BeginTabBar("kern_sides_tabs")) {
			if (ImGui::BeginTabItem("Side 1")) {
				drawSide(*ecs, true);
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Side 2")) {
				drawSide(*ecs, false);
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
		ImGui::EndChild();

		ImGui::BeginChild("kern_edit", ImVec2(0.f, 0.f), ImGuiChildFlags_Borders);
		ImGui::Text("Left  %s", m_left.empty() ? "-" : m_left.c_str());
		ImGui::SameLine(0.f, 24.f);
		ImGui::Text("Right  %s", m_right.empty() ? "-" : m_right.c_str());
		if (!m_left.empty() && !m_right.empty()) {
			const float resolved = rigkit::font::kernValue(*ecs, m_left, m_right);
			const auto exact = rigkit::font::findKernEntity(*ecs, m_left, m_right);
			float v = exact != entt::null ? ecs->getComponent<rigkit::ecs::CFontKern>(exact).value
										  : resolved;
			ImGui::SetNextItemWidth(120.f);
			if (ImGui::InputFloat("Value", &v, 1.f, 10.f, "%.0f")) {
				rigkit::font::setKernPair(*ecs, m_left, m_right, v);
			}
			ImGui::SameLine();
			if (exact == entt::null && std::fabs(resolved) > 0.5f) {
				ImGui::TextDisabled("resolved %.0f", static_cast<double>(resolved));
			}
		}
		ImGui::SetNextItemWidth(48.f);
		if (ImGui::InputText("Wrap", m_wrap, sizeof(m_wrap))) {
			if (!m_left.empty() && !m_right.empty()) {
				selectPair(*ecs, m_left, m_right);
			}
		}
		const std::string preview = m_app->previewText();
		const auto run =
			rigkit::font::shapeString(*ecs, preview, m_app->applyKern(), m_app->location());
		ImGui::Text("Preview  %s   advance %.0f", preview.c_str(), static_cast<double>(run.width));
		ufomat::drawShapedPreview(*ecs, run, std::min(72.f, m_app->previewSizePx()), 72.f);
		const std::string oldL = m_left;
		const std::string oldR = m_right;
		ufomat::drawKernMetricsTable(*ecs, run, &m_left, &m_right);
		if (m_left != oldL || m_right != oldR) {
			selectPair(*ecs, m_left, m_right);
		}
		ImGui::EndChild();
	}

  private:
	void selectPair(rigkit::MEcs& ecs, const std::string& left, const std::string& right) {
		m_left = left;
		m_right = right;
		if (!m_app) {
			return;
		}
		const std::string a = glyphPreviewChar(ecs, left);
		const std::string b = glyphPreviewChar(ecs, right);
		const std::string w = m_wrap;
		if (!a.empty() && !b.empty()) {
			const std::string unit = w + a + b;
			m_app->previewText() = unit + unit + unit;
		}
	}

	void drawSide(rigkit::MEcs& ecs, bool leftSide) {
		const int want = leftSide ? rigkit::ecs::CFontGroup::Left : rigkit::ecs::CFontGroup::Right;
		ImGui::TextUnformatted("Groups");
		for (auto e : ecs.registry().view<rigkit::ecs::CFontGroup>()) {
			const auto& g = ecs.registry().get<rigkit::ecs::CFontGroup>(e);
			if (g.side != want && g.side != rigkit::ecs::CFontGroup::Unclassified) {
				continue;
			}
			const std::string n = glyphLabel(ecs, e);
			if (n.empty()) {
				continue;
			}
			char row[160];
			std::snprintf(row, sizeof(row), "%s  (%zu)", shortGroupName(n).c_str(),
						  g.members.size());
			const bool sel = leftSide ? n == m_left : n == m_right;
			ImGui::PushID(static_cast<int>(entt::to_integral(e)));
			if (ImGui::Selectable(row, sel)) {
				if (leftSide) {
					selectPair(ecs, n, m_right);
				} else {
					selectPair(ecs, m_left, n);
				}
			}
			ImGui::PopID();
			if (sel && !g.members.empty()) {
				ImGui::Indent();
				for (const auto& m : g.members) {
					ImGui::TextDisabled("%s", m.c_str());
				}
				ImGui::Unindent();
			}
		}

		ImGui::Separator();
		ImGui::TextUnformatted("Glyphs");
		if (ImGui::BeginTable(leftSide ? "kg1" : "kg2", 6, ImGuiTableFlags_SizingStretchSame)) {
			for (auto e : ecs.registry().view<rigkit::ecs::CFontGlyph>()) {
				const std::string n = glyphLabel(ecs, e);
				if (n.empty()) {
					continue;
				}
				ImGui::TableNextColumn();
				const bool sel = leftSide ? n == m_left : n == m_right;
				ImGui::PushID(static_cast<int>(entt::to_integral(e)));
				if (ImGui::Selectable(n.c_str(), sel)) {
					if (leftSide) {
						selectPair(ecs, n, m_right);
					} else {
						selectPair(ecs, m_left, n);
					}
				}
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
	}

	UfomatApp* m_app = nullptr;
	std::string m_left;
	std::string m_right;
	char m_filter[64]{};
	char m_wrap[8]{"n"};
};

} // namespace

namespace ufomat {

void registerKernPanel(rigkit::MWindow& wm, UfomatApp* app) {
	wm.createWindow<KernPanel>(app);
}

} // namespace ufomat
