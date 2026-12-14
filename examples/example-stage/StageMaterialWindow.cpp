#include "StageMaterialWindow.h"

#if STAGE_WITH_EDITOR
#include <imgui.h>

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "CCamera.h"
#include "CMesh.h"
#include "CRelationship.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CSelection.h"
#include "CSphere.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace stage {
namespace {

using rigkit::ecs::CCamera;
using rigkit::ecs::CMesh;
using rigkit::ecs::CRelationship;
using rigkit::ecs::CRenderEnvironment;
using rigkit::ecs::CRenderMaterial;
using rigkit::ecs::CSelection;
using rigkit::ecs::CSphere;

struct MaterialPreset {
	const char* name;
	const char* category;
	CRenderMaterial material;
};

CRenderMaterial makeMat(float r, float g, float b, float metallic, float roughness,
						float ior = 1.5f, float clearcoat = 0.f, float coatRough = 0.f,
						float emR = 0.f, float emG = 0.f, float emB = 0.f, float emStr = 1.f,
						float alpha = 1.f,
						CRenderMaterial::AlphaMode alphaMode = CRenderMaterial::AlphaMode::Opaque,
						bool doubleSided = false) {
	CRenderMaterial m;
	m.albedoR = r;
	m.albedoG = g;
	m.albedoB = b;
	m.metallic = metallic;
	m.roughness = roughness;
	m.ior = ior;
	m.clearcoat = clearcoat;
	m.clearcoatRoughness = coatRough;
	m.emissiveR = emR;
	m.emissiveG = emG;
	m.emissiveB = emB;
	m.emissiveStrength = emStr;
	m.alpha = alpha;
	m.alphaMode = alphaMode;
	m.doubleSided = doubleSided;
	return m;
}

const std::vector<MaterialPreset>& presets() {
	static const std::vector<MaterialPreset> kPresets = {
		// Metals
		{"Chrome", "Metal", makeMat(0.95f, 0.96f, 0.97f, 1.0f, 0.04f)},
		{"Brushed Alu", "Metal", makeMat(0.84f, 0.86f, 0.88f, 1.0f, 0.28f)},
		{"Polished Gold", "Metal", makeMat(1.00f, 0.78f, 0.34f, 1.0f, 0.10f)},
		{"Aged Copper", "Metal", makeMat(0.85f, 0.45f, 0.30f, 1.0f, 0.36f)},
		{"Cast Iron", "Metal", makeMat(0.22f, 0.22f, 0.24f, 0.95f, 0.55f)},
		// Dielectrics
		{"Matte Clay", "Dielectric", makeMat(0.78f, 0.73f, 0.66f, 0.0f, 0.88f)},
		{"Satin Plastic", "Dielectric", makeMat(0.18f, 0.48f, 0.88f, 0.0f, 0.32f)},
		{"Velvet Cloth", "Dielectric",
		 makeMat(0.62f, 0.16f, 0.22f, 0.0f, 0.94f, 1.5f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 1.f,
				 CRenderMaterial::AlphaMode::Opaque, true)},
		{"Porcelain", "Dielectric", makeMat(0.95f, 0.94f, 0.92f, 0.0f, 0.12f, 1.54f)},
		{"Dark Rubber", "Dielectric", makeMat(0.10f, 0.10f, 0.11f, 0.0f, 0.78f)},
		// Clearcoat / High-IOR
		{"Car Paint Red", "Clearcoat",
		 makeMat(0.72f, 0.05f, 0.05f, 0.35f, 0.28f, 1.5f, 1.0f, 0.04f)},
		{"Car Paint Blue", "Clearcoat",
		 makeMat(0.06f, 0.20f, 0.62f, 0.45f, 0.24f, 1.5f, 1.0f, 0.04f)},
		{"Carbon Coat", "Clearcoat", makeMat(0.10f, 0.11f, 0.12f, 0.15f, 0.42f, 1.5f, 1.0f, 0.06f)},
		{"Glazed Teal", "Clearcoat",
		 makeMat(0.12f, 0.46f, 0.42f, 0.0f, 0.35f, 1.65f, 0.85f, 0.05f)},
		{"Crystal", "Clearcoat", makeMat(0.96f, 0.98f, 1.00f, 0.0f, 0.03f, 2.40f)},
		// Emissive / HDR Bloom
		{"Warm Neon", "Emissive",
		 makeMat(0.20f, 0.10f, 0.05f, 0.0f, 0.30f, 1.5f, 0.f, 0.f, 1.0f, 0.42f, 0.10f, 4.0f)},
		{"Cyan Plasma", "Emissive",
		 makeMat(0.08f, 0.18f, 0.22f, 0.0f, 0.20f, 1.5f, 0.f, 0.f, 0.15f, 0.85f, 1.00f, 5.0f)},
		{"Soft Lamp", "Emissive",
		 makeMat(0.95f, 0.92f, 0.85f, 0.0f, 0.60f, 1.5f, 0.f, 0.f, 1.0f, 0.92f, 0.78f, 1.8f)},
		// Translucent
		{"Tinted Glass", "Glass",
		 makeMat(0.75f, 0.92f, 0.96f, 0.0f, 0.06f, 1.52f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.35f,
				 CRenderMaterial::AlphaMode::Blend, true)},
		{"Frosted Glass", "Glass",
		 makeMat(0.90f, 0.92f, 0.95f, 0.0f, 0.45f, 1.50f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.55f,
				 CRenderMaterial::AlphaMode::Blend, true)},
	};
	return kPresets;
}

bool isRenderable(rigkit::MEcs& ecs, entt::entity e) {
	return ecs.registry().valid(e) && (ecs.hasComponent<CMesh>(e) || ecs.hasComponent<CSphere>(e));
}

void collectTargetEntities(rigkit::MEcs& ecs, std::vector<entt::entity>& out) {
	out.clear();
	auto addUnique = [&](entt::entity e) {
		if (std::find(out.begin(), out.end(), e) == out.end()) {
			out.push_back(e);
		}
	};
	auto selView = ecs.view<CSelection>();
	std::vector<entt::entity> roots;
	for (auto e : selView) {
		const auto& s = selView.get<CSelection>(e);
		if (s.isSelected || s.isMultiSelected) {
			roots.push_back(e);
		}
	}
	for (auto root : roots) {
		if (isRenderable(ecs, root)) {
			addUnique(root);
			continue;
		}
		// If a parent group is selected (e.g. prop-multi), apply to its renderable children.
		for (auto child : ecs.view<CRelationship>()) {
			if (ecs.getComponent<CRelationship>(child).parent == root && isRenderable(ecs, child)) {
				addUnique(child);
			}
		}
	}
}

void applyPreset(rigkit::MEcs& ecs, const std::vector<entt::entity>& targets,
				 const CRenderMaterial& preset, bool keepMaps) {
	for (auto e : targets) {
		CRenderMaterial next = preset;
		if (keepMaps && ecs.hasComponent<CRenderMaterial>(e)) {
			const auto& prev = ecs.getComponent<CRenderMaterial>(e);
			next.albedoMap = prev.albedoMap;
			next.normalMap = prev.normalMap;
			next.normalScale = prev.normalScale;
			next.metallicRoughnessMap = prev.metallicRoughnessMap;
			next.occlusionMap = prev.occlusionMap;
			next.occlusionStrength = prev.occlusionStrength;
			next.emissiveMap = prev.emissiveMap;
		}
		if (ecs.hasComponent<CRenderMaterial>(e)) {
			ecs.getComponent<CRenderMaterial>(e) = next;
		} else {
			ecs.addComponent<CRenderMaterial>(e, next);
		}
	}
}

ImU32 toU32(float r, float g, float b, float a = 1.f) {
	auto clamp01 = [](float v) { return std::clamp(v, 0.f, 1.f); };
	return ImGui::ColorConvertFloat4ToU32(ImVec4(clamp01(r), clamp01(g), clamp01(b), clamp01(a)));
}

void drawSwatchDisc(ImDrawList* dl, ImVec2 center, float radius, const CRenderMaterial& m) {
	// Subtle checkerboard behind translucent materials.
	if (m.alphaMode == CRenderMaterial::AlphaMode::Blend || m.alpha < 0.99f) {
		const float cell = radius * 0.45f;
		for (int iy = -2; iy <= 1; ++iy) {
			for (int ix = -2; ix <= 1; ++ix) {
				ImVec2 p0(center.x + ix * cell, center.y + iy * cell);
				ImVec2 p1(p0.x + cell, p0.y + cell);
				const bool odd = ((ix + iy) & 1) != 0;
				dl->AddRectFilled(p0, p1,
								  odd ? IM_COL32(82, 86, 94, 255) : IM_COL32(46, 50, 56, 255));
			}
		}
	}

	const float emMag = (m.emissiveR + m.emissiveG + m.emissiveB) * m.emissiveStrength;
	if (emMag > 0.05f) {
		dl->AddCircleFilled(center, radius * 1.18f,
							toU32(m.emissiveR, m.emissiveG, m.emissiveB, 0.35f), 24);
	}

	const float baseAlpha =
		(m.alphaMode == CRenderMaterial::AlphaMode::Blend) ? std::max(0.32f, m.alpha) : 1.f;
	const float shadeDark = m.metallic > 0.5f ? 0.35f : 0.48f;
	const float emBoost = std::min(emMag * 0.25f, 1.f);
	const float br = std::min(1.f, m.albedoR * shadeDark + m.emissiveR * emBoost);
	const float bg = std::min(1.f, m.albedoG * shadeDark + m.emissiveG * emBoost);
	const float bb = std::min(1.f, m.albedoB * shadeDark + m.emissiveB * emBoost);
	dl->AddCircleFilled(center, radius, toU32(br, bg, bb, baseAlpha), 28);

	// Lit body shifted toward upper-left key light.
	const ImVec2 litC(center.x - radius * 0.16f, center.y - radius * 0.16f);
	const float lr = std::min(1.f, m.albedoR + m.emissiveR * emBoost);
	const float lg = std::min(1.f, m.albedoG + m.emissiveG * emBoost);
	const float lb = std::min(1.f, m.albedoB + m.emissiveB * emBoost);
	dl->AddCircleFilled(litC, radius * 0.74f, toU32(lr, lg, lb, baseAlpha * 0.88f), 24);

	// Specular highlight sized by roughness, tinted by albedo on metals.
	const float specR = radius * (0.12f + 0.32f * m.roughness);
	const float specA = std::clamp(1.05f - m.roughness * 0.85f, 0.15f, 0.95f);
	const ImVec2 specC(center.x - radius * 0.30f, center.y - radius * 0.32f);
	const float sr = 1.f - m.metallic + m.metallic * std::min(1.f, m.albedoR + 0.25f);
	const float sg = 1.f - m.metallic + m.metallic * std::min(1.f, m.albedoG + 0.25f);
	const float sb = 1.f - m.metallic + m.metallic * std::min(1.f, m.albedoB + 0.25f);
	dl->AddCircleFilled(specC, specR, toU32(sr, sg, sb, specA), 18);

	if (m.clearcoat > 0.05f) {
		const float coatR = radius * (0.09f + 0.12f * m.clearcoatRoughness);
		dl->AddCircleFilled(ImVec2(center.x - radius * 0.34f, center.y - radius * 0.36f), coatR,
							toU32(1.f, 1.f, 1.f, 0.85f * m.clearcoat), 16);
		dl->AddCircle(center, radius - 0.5f, toU32(0.95f, 0.97f, 1.f, 0.45f * m.clearcoat), 28,
					  1.2f);
	} else {
		dl->AddCircle(center, radius, IM_COL32(255, 255, 255, 42), 28, 1.f);
	}
}

} // namespace

StageMaterialWindow::StageMaterialWindow() : ImGuiPanel("Materials") {
	setCategory("Edit");
}

void StageMaterialWindow::renderContents() {
	auto* engine = getEngine();
	auto* ecs = engine ? engine->getECSManager() : nullptr;
	if (!ecs) {
		return;
	}

	std::vector<entt::entity> targets;
	collectTargetEntities(*ecs, targets);

	if (targets.empty()) {
		ImGui::TextDisabled("Click any 3D object in the viewport to select it.");
	} else if (targets.size() == 1) {
		const std::string name = ecs->entityName(targets.front());
		const bool hasMat = ecs->hasComponent<CRenderMaterial>(targets.front());
		ImGui::Text("Target: %s (%s)", name.empty() ? "entity" : name.c_str(),
					hasMat ? "PBR" : "Lambert");
	} else {
		ImGui::Text("Targets: %zu objects", targets.size());
	}

	ImGui::Checkbox("Keep existing maps", &m_keepMaps);
	ImGui::SameLine();
	ImGui::BeginDisabled(targets.empty());
	if (ImGui::SmallButton("Lambert (no PBR)")) {
		for (auto e : targets) {
			if (ecs->hasComponent<CRenderMaterial>(e)) {
				ecs->removeComponent<CRenderMaterial>(e);
			}
		}
	}
	ImGui::EndDisabled();

	static constexpr const char* kCategories[] = {
		"All", "Metal", "Dielectric", "Clearcoat", "Emissive", "Glass",
	};
	for (int i = 0; i < 6; ++i) {
		if (i > 0) {
			ImGui::SameLine();
		}
		const bool active = (m_category == i);
		if (active) {
			ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		}
		if (ImGui::SmallButton(kCategories[i])) {
			m_category = i;
		}
		if (active) {
			ImGui::PopStyleColor();
		}
	}

	ImGui::Separator();

	// Swatch grid.
	const float availW = ImGui::GetContentRegionAvail().x;
	const float cardW = 84.f;
	const float cardH = 86.f;
	const float spacing = ImGui::GetStyle().ItemSpacing.x;
	const int cols = std::max(1, static_cast<int>((availW + spacing) / (cardW + spacing)));

	int shown = 0;
	for (const auto& preset : presets()) {
		if (m_category != 0 && std::strcmp(preset.category, kCategories[m_category]) != 0) {
			continue;
		}
		if (shown > 0 && (shown % cols) != 0) {
			ImGui::SameLine();
		}
		++shown;

		ImGui::PushID(preset.name);
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		ImGui::BeginDisabled(targets.empty());
		const bool clicked = ImGui::InvisibleButton("##swatch", ImVec2(cardW, cardH));
		const bool hovered = ImGui::IsItemHovered();
		ImGui::EndDisabled();

		ImDrawList* dl = ImGui::GetWindowDrawList();
		const ImU32 bgCol = hovered ? IM_COL32(70, 78, 92, 220) : IM_COL32(36, 40, 48, 180);
		const ImU32 borderCol = hovered ? IM_COL32(255, 196, 86, 230) : IM_COL32(80, 86, 98, 120);
		dl->AddRectFilled(pos, ImVec2(pos.x + cardW, pos.y + cardH), bgCol, 5.f);
		dl->AddRect(pos, ImVec2(pos.x + cardW, pos.y + cardH), borderCol, 5.f);

		drawSwatchDisc(dl, ImVec2(pos.x + cardW * 0.5f, pos.y + 32.f), 22.f, preset.material);

		const ImVec2 textSize = ImGui::CalcTextSize(preset.name);
		const float textX = pos.x + std::max(4.f, (cardW - textSize.x) * 0.5f);
		dl->AddText(ImVec2(textX, pos.y + 62.f), IM_COL32(235, 238, 244, 255), preset.name);

		if (hovered) {
			const auto& m = preset.material;
			ImGui::BeginTooltip();
			ImGui::Text("%s (%s)", preset.name, preset.category);
			ImGui::TextDisabled("Metallic %.2f  Roughness %.2f  IOR %.2f", m.metallic, m.roughness,
								m.ior);
			if (m.clearcoat > 0.01f) {
				ImGui::TextDisabled("Clearcoat %.2f (rough %.2f)", m.clearcoat,
									m.clearcoatRoughness);
			}
			if ((m.emissiveR + m.emissiveG + m.emissiveB) * m.emissiveStrength > 0.01f) {
				ImGui::TextDisabled("Emissive strength %.1f", m.emissiveStrength);
			}
			if (m.alphaMode == CRenderMaterial::AlphaMode::Blend) {
				ImGui::TextDisabled("Alpha %.2f (Blend, double-sided)", m.alpha);
			}
			ImGui::EndTooltip();
		}

		if (clicked && !targets.empty()) {
			applyPreset(*ecs, targets, preset.material, m_keepMaps);
		}
		ImGui::PopID();
	}

	ImGui::Spacing();
	if (ImGui::CollapsingHeader("Render Engine", ImGuiTreeNodeFlags_DefaultOpen)) {
		// Active camera shade mode.
		for (auto camE : ecs->view<CCamera>()) {
			auto& cam = ecs->getComponent<CCamera>(camE);
			if (!cam.active) {
				continue;
			}
			ImGui::TextUnformatted("Shade:");
			static constexpr const char* kShadeNames[] = {"Solid", "Wireframe", "Sketch"};
			for (int i = 0; i < 3; ++i) {
				ImGui::SameLine();
				const bool on = static_cast<int>(cam.shade) == i;
				if (on) {
					ImGui::PushStyleColor(ImGuiCol_Button,
										  ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
				}
				if (ImGui::SmallButton(kShadeNames[i])) {
					cam.shade = static_cast<CCamera::Shade>(i);
				}
				if (on) {
					ImGui::PopStyleColor();
				}
			}
			break;
		}

		// Active environment HDR / IBL / Tonemap controls.
		for (auto envE : ecs->view<CRenderEnvironment>()) {
			auto& env = ecs->getComponent<CRenderEnvironment>(envE);
			static constexpr const char* kToneNames[] = {"AgX", "ACES", "Neutral", "None"};
			int tone = static_cast<int>(env.toneMap);
			if (ImGui::Combo("Tone map", &tone, kToneNames, 4)) {
				env.toneMap = static_cast<CRenderEnvironment::ToneMap>(tone);
			}
			ImGui::SliderFloat("Exposure (EV)", &env.exposure, -3.f, 3.f, "%.2f");
			ImGui::SliderFloat("Env intensity", &env.intensity, 0.f, 3.f, "%.2f");
			ImGui::SliderFloat("Env rotation", &env.rotation, 0.f, 360.f, "%.0f deg");
			ImGui::Checkbox("Skybox", &env.showBackground);
			if (env.showBackground) {
				ImGui::SameLine();
				ImGui::SetNextItemWidth(110.f);
				ImGui::SliderFloat("Blur", &env.backgroundBlur, 0.f, 1.f, "%.2f");
			}
			ImGui::Checkbox("Bloom", &env.bloom);
			if (env.bloom) {
				ImGui::SameLine();
				ImGui::SetNextItemWidth(110.f);
				ImGui::SliderFloat("Amount", &env.bloomIntensity, 0.f, 0.6f, "%.2f");
			}
			break;
		}
	}
}

} // namespace stage
#endif
