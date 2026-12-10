#include "UfomatPanels.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImGui/src/MWindow.h"
#include "CFontFaceSource.h"

#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

namespace {

int currentYear() {
	const std::time_t t = std::time(nullptr);
	const std::tm* tmv = std::localtime(&t);
	return tmv ? tmv->tm_year + 1900 : 2026;
}

std::string firstNonEmpty(const std::string& a, const std::string& b, const std::string& c = {}) {
	if (!a.empty()) {
		return a;
	}
	return b.empty() ? c : b;
}

/** @brief Next version string: empty is 1.000, else bump the third decimal. */
std::string autoVersion(const std::string& cur) {
	const double v = cur.empty() ? 1.0 : std::atof(cur.c_str()) + 0.001;
	char buf[32];
	std::snprintf(buf, sizeof(buf), "%.3f", v);
	return buf;
}

std::string autoCopyright(const rigkit::ecs::CFontFaceSource& f) {
	const std::string owner = firstNonEmpty(f.designer, f.manufacturer, f.family);
	char buf[256];
	std::snprintf(buf, sizeof(buf), "Copyright %d %s. All rights reserved.", currentYear(),
				  owner.c_str());
	return buf;
}

std::string autoTrademark(const rigkit::ecs::CFontFaceSource& f) {
	const std::string owner = firstNonEmpty(f.manufacturer, f.designer, f.family);
	char buf[256];
	std::snprintf(buf, sizeof(buf), "%s is a trademark of %s.",
				  f.family.empty() ? "This font" : f.family.c_str(), owner.c_str());
	return buf;
}

constexpr const char* kOflNotice =
	"This Font Software is licensed under the SIL Open Font License, Version 1.1.";
constexpr const char* kOflUrl = "https://openfontlicense.org";

/** @brief Face metadata editor - fontinfo.plist fields on `CFontFaceSource`. */
class FontInfoPanel : public rigkit::ImGuiPanel {
  public:
	explicit FontInfoPanel(UfomatApp* app) : ImGuiPanel("Font Info"), m_app(app) {}

	void renderContents() override {
		auto* engine = getEngine();
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		if (!ecs || !m_app) {
			return;
		}
		entt::entity face = m_app->selectedFace();
		if (face == entt::null || !ecs->hasComponent<rigkit::ecs::CFontFaceSource>(face)) {
			for (auto e : ecs->registry().view<rigkit::ecs::CFontFaceSource>()) {
				face = e;
				break;
			}
		}
		if (face == entt::null) {
			ImGui::TextUnformatted("No face");
			return;
		}
		auto& f = ecs->getComponent<rigkit::ecs::CFontFaceSource>(face);

		auto textField = [](const char* label, std::string& value) {
			char buf[256];
			std::snprintf(buf, sizeof(buf), "%s", value.c_str());
			if (ImGui::InputText(label, buf, sizeof(buf))) {
				value = buf;
			}
		};
		auto textBlock = [](const char* label, std::string& value, float lines) {
			char buf[2048];
			std::snprintf(buf, sizeof(buf), "%s", value.c_str());
			const ImVec2 size(-FLT_MIN, ImGui::GetTextLineHeight() * lines +
											ImGui::GetStyle().FramePadding.y * 2.f);
			if (label[0] != '#') {
				ImGui::TextUnformatted(label);
			}
			ImGui::PushID(label);
			if (ImGui::InputTextMultiline("##text", buf, sizeof(buf), size)) {
				value = buf;
			}
			ImGui::PopID();
		};

		// "Auto" fills a field from the others, like the generate buttons in
		// font editors. It overwrites; undo is retyping.
		auto autoButton = [](const char* id) {
			ImGui::SameLine();
			return ImGui::SmallButton(id);
		};

		ImGui::SeparatorText("Identity");
		textField("Family", f.family);
		textField("Style", f.style);
		textField("Version", f.version);
		if (autoButton("Auto##version")) {
			f.version = autoVersion(f.version);
		}

		ImGui::SeparatorText("Dimensions");
		bool metricsChanged = false;
		metricsChanged |= ImGui::InputFloat("Units Per Em", &f.unitsPerEm, 0.f, 0.f, "%.0f");
		metricsChanged |= ImGui::InputFloat("Ascender", &f.ascender, 0.f, 0.f, "%.0f");
		metricsChanged |= ImGui::InputFloat("Descender", &f.descender, 0.f, 0.f, "%.0f");
		metricsChanged |= ImGui::InputFloat("Cap Height", &f.capHeight, 0.f, 0.f, "%.0f");
		metricsChanged |= ImGui::InputFloat("x-Height", &f.xHeight, 0.f, 0.f, "%.0f");
		ImGui::InputFloat("Italic Angle", &f.italicAngle, 0.f, 0.f, "%.1f");
		if (metricsChanged) {
			m_app->syncBoardFromFace();
		}

		ImGui::SeparatorText("Parties");
		textField("Designer", f.designer);
		textField("Designer URL", f.designerUrl);
		textField("Manufacturer", f.manufacturer);
		textField("Manufacturer URL", f.manufacturerUrl);

		ImGui::SeparatorText("Legal");
		ImGui::TextUnformatted("Copyright");
		if (autoButton("Auto##copyright")) {
			f.copyright = autoCopyright(f);
		}
		textBlock("##copyright", f.copyright, 2.f);
		textField("Trademark", f.trademark);
		if (autoButton("Auto##trademark")) {
			f.trademark = autoTrademark(f);
		}
		ImGui::TextUnformatted("Licence");
		if (autoButton("OFL##licence")) {
			f.licence = kOflNotice;
			if (f.licenceUrl.empty()) {
				f.licenceUrl = kOflUrl;
			}
		}
		textBlock("##licence", f.licence, 3.f);
		textField("Licence URL", f.licenceUrl);

		ImGui::SeparatorText("Note");
		textBlock("##note", f.note, 3.f);
	}

  private:
	UfomatApp* m_app = nullptr;
};

} // namespace

namespace ufomat {

void registerFontInfoPanel(rigkit::MWindow& wm, UfomatApp* app) {
	wm.createWindow<FontInfoPanel>(app);
}

} // namespace ufomat
