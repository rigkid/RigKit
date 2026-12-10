#include "UfomatPanels.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "packs/rigImGui/src/LayerStack.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/StackListChrome.h"
#include "packs/rigImGui/src/UiDpi.h"
#include "CFontAxis.h"
#include "CFontFaceSource.h"
#include "CFontGlyph.h"
#include "CFontLayer.h"
#include "CFontMaster.h"
#include "CLayer.h"
#include "CName.h"
#include "CPath.h"
#include "CRelationship.h"
#include "FontFind.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

/**
 * @brief Face layers and interpolation masters slot (`"ufomat.layers"` on `panel::kLayers`).
 * @details Layers speak `rig.font.layer`; a master is a layer composing
 * `rig.font.master` with its design-space location on the face's axes.
 */
class UfomatLayersSlot {
  public:
	explicit UfomatLayersSlot(UfomatApp* app) : m_app(app) {}

	void drawBody(rigkit::RigKitEngine* engine) {
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		if (!ecs || !m_app) {
			return;
		}
		entt::entity face = resolveFace(*ecs);
		if (face == entt::null) {
			ImGui::TextDisabled("No face");
			return;
		}
		if (ImGui::CollapsingHeader("Axes")) {
			renderAxes(*ecs, face);
		}
		const entt::entity active = m_app->activeLayer();
		if (active != entt::null && ecs->registry().valid(active) &&
			ecs->hasComponent<rigkit::ecs::CFontLayer>(active)) {
			if (ImGui::CollapsingHeader("Master", ImGuiTreeNodeFlags_DefaultOpen)) {
				renderMaster(*ecs, face, active);
			}
		}

		const auto ordered = orderedLayers(*ecs, face);
		std::vector<rigkit::gui::LayerRowDesc> rows;
		rows.reserve(ordered.size());
		for (auto layer : ordered) {
			std::string name = rigkit::font::stableName(*ecs, layer);
			if (name.empty()) {
				name = "layer";
			}
			const auto& lay = ecs->getComponent<rigkit::ecs::CFontLayer>(layer);
			std::string badge;
			if (lay.role == rigkit::ecs::CFontLayer::Background) {
				badge += "(bg) ";
			}
			if (ecs->hasComponent<rigkit::ecs::CFontMaster>(layer)) {
				const auto& m = ecs->getComponent<rigkit::ecs::CFontMaster>(layer);
				for (const auto& av : m.location) {
					char loc[48];
					std::snprintf(loc, sizeof(loc), "%s=%g ", av.tag.c_str(), av.value);
					badge += loc;
				}
			}
			int glyphCount = 0;
			for (auto g : ecs->registry().view<rigkit::ecs::CFontGlyph>()) {
				if (ecs->hasComponent<rigkit::ecs::CRelationship>(g) &&
					ecs->getComponent<rigkit::ecs::CRelationship>(g).parent == layer) {
					++glyphCount;
				}
			}
			char count[32];
			std::snprintf(count, sizeof(count), "[%d]", glyphCount);
			badge += count;

			const bool hasLayerMeta = ecs->hasComponent<rigkit::ecs::CLayer>(layer);
			const bool vis =
				hasLayerMeta ? ecs->getComponent<rigkit::ecs::CLayer>(layer).visible : true;
			const bool lck =
				hasLayerMeta ? ecs->getComponent<rigkit::ecs::CLayer>(layer).locked : false;

			rigkit::gui::LayerRowDesc r;
			r.id = static_cast<uint64_t>(entt::to_integral(layer));
			r.name = std::move(name);
			r.visible = vis;
			r.locked = lck;
			r.selected = (layer == active);
			r.dimmed = !vis;
			r.allowRename = true;
			r.badge = std::move(badge);
			rows.push_back(std::move(r));
		}

		rigkit::gui::LayerStackCallbacks cb;
		cb.onToggleVisible = [ecs](uint64_t id, bool vis) {
			const auto e = static_cast<entt::entity>(id);
			if (!ecs->registry().valid(e)) {
				return;
			}
			auto& meta = ecs->registry().get_or_emplace<rigkit::ecs::CLayer>(e);
			meta.visible = vis;
		};
		cb.onToggleLock = [ecs](uint64_t id, bool lck) {
			const auto e = static_cast<entt::entity>(id);
			if (!ecs->registry().valid(e)) {
				return;
			}
			auto& meta = ecs->registry().get_or_emplace<rigkit::ecs::CLayer>(e);
			meta.locked = lck;
		};
		cb.onSelect = [this](uint64_t id, bool, bool) {
			m_app->selectLayer(static_cast<entt::entity>(id));
		};
		cb.onRename = [ecs](uint64_t id, const std::string& newName) {
			const auto e = static_cast<entt::entity>(id);
			if (!ecs->registry().valid(e) || newName.empty()) {
				return;
			}
			auto& n = ecs->registry().get_or_emplace<rigkit::ecs::CName>(e);
			n.name = newName;
			n.stableId = newName;
		};
		cb.onContextMenu = [this, ecs, face, count = ordered.size()](uint64_t id) {
			const auto e = static_cast<entt::entity>(id);
			if (!ecs->registry().valid(e) || !ecs->hasComponent<rigkit::ecs::CFontLayer>(e)) {
				return;
			}
			const bool isMaster = ecs->hasComponent<rigkit::ecs::CFontMaster>(e);
			if (!isMaster && ImGui::MenuItem("Make Master")) {
				ecs->addComponent(e, defaultMaster(*ecs, face));
			}
			if (isMaster && ImGui::MenuItem("Remove Master")) {
				ecs->removeComponent<rigkit::ecs::CFontMaster>(e);
			}
			if (ImGui::MenuItem("Delete Layer", nullptr, false, count > 1)) {
				deleteLayer(*ecs, e);
			}
		};

		rigkit::LayerStackStyle style;
		style.payloadTag = "UFOMAT_LAYER";
		style.emptyText = "No layers";
		rigkit::drawLayerStackBody("ufomatLayers", rows, cb, m_stackState, style);
	}

	void drawFooter(rigkit::RigKitEngine* engine) {
		auto* ecs = engine ? engine->getECSManager() : nullptr;
		const entt::entity face = ecs ? resolveFace(*ecs) : entt::null;
		const auto layers = (ecs && face != entt::null) ? rigkit::font::layersOfFace(*ecs, face)
														: std::vector<entt::entity>{};
		const entt::entity active = m_app ? m_app->activeLayer() : entt::null;

		rigkit::gui::LayerFooterOpts footer;
		footer.showAdd = true;
		footer.canAdd = (ecs != nullptr && face != entt::null);
		footer.addTooltip = "New layer";
		footer.onAdd = [this, ecs, face]() {
			if (ecs && face != entt::null) {
				addLayer(*ecs, face, false);
			}
		};

		footer.showDelete = true;
		footer.canDelete = (ecs != nullptr && layers.size() > 1 && active != entt::null &&
							ecs->registry().valid(active));
		footer.deleteTooltip = "Delete active layer";
		footer.onDelete = [this, ecs, active]() {
			if (ecs && active != entt::null && ecs->registry().valid(active)) {
				deleteLayer(*ecs, active);
			}
		};

		rigkit::drawLayerStackFooter(footer, [this, ecs, face]() {
			ImGui::BeginDisabled(!ecs || face == entt::null);
			if (rigkit::drawStackFooterIcon("ufomat_add_master", nullptr, "M+")) {
				if (ecs && face != entt::null) {
					addLayer(*ecs, face, true);
				}
			}
			ImGui::EndDisabled();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
				ImGui::SetTooltip("New master layer");
			}
		});
	}

  private:
	entt::entity resolveFace(rigkit::MEcs& ecs) const {
		entt::entity face = m_app ? m_app->selectedFace() : entt::null;
		if (face == entt::null || !ecs.hasComponent<rigkit::ecs::CFontFaceSource>(face)) {
			face = entt::null;
			for (auto e : ecs.registry().view<rigkit::ecs::CFontFaceSource>()) {
				face = e;
				break;
			}
		}
		return face;
	}

	/// Top = front: Foreground on top, Spare/masters in middle, Background at bottom.
	static std::vector<entt::entity> orderedLayers(rigkit::MEcs& ecs, entt::entity face) {
		auto out = rigkit::font::layersOfFace(ecs, face);
		auto rank = [&](entt::entity e) {
			const int role = ecs.getComponent<rigkit::ecs::CFontLayer>(e).role;
			if (role == rigkit::ecs::CFontLayer::Foreground) {
				return 0;
			}
			if (role == rigkit::ecs::CFontLayer::Spare) {
				return 1;
			}
			return 2;
		};
		std::stable_sort(out.begin(), out.end(),
						 [&](entt::entity a, entt::entity b) { return rank(a) < rank(b); });
		return out;
	}

	std::vector<entt::entity> axesOfFace(rigkit::MEcs& ecs, entt::entity face) {
		std::vector<entt::entity> out;
		for (auto e : ecs.registry().view<rigkit::ecs::CFontAxis>()) {
			if (ecs.hasComponent<rigkit::ecs::CRelationship>(e) &&
				ecs.getComponent<rigkit::ecs::CRelationship>(e).parent == face) {
				out.push_back(e);
			}
		}
		return out;
	}

	void renderAxes(rigkit::MEcs& ecs, entt::entity face) {
		entt::entity kill = entt::null;
		for (auto e : axesOfFace(ecs, face)) {
			auto& ax = ecs.getComponent<rigkit::ecs::CFontAxis>(e);
			ImGui::PushID(static_cast<int>(entt::to_integral(e)));
			char tag[8];
			std::snprintf(tag, sizeof(tag), "%s", ax.tag.c_str());
			ImGui::SetNextItemWidth(rigkit::uiPx(48.f));
			if (ImGui::InputText("##tag", tag, sizeof(tag))) {
				ax.tag = tag;
			}
			ImGui::SameLine();
			ImGui::SetNextItemWidth(rigkit::uiPx(160.f));
			float mmd[3] = {ax.min, ax.defaultValue, ax.max};
			if (ImGui::InputFloat3("##range", mmd, "%g")) {
				ax.min = mmd[0];
				ax.defaultValue = mmd[1];
				ax.max = mmd[2];
			}
			ImGui::SameLine();
			if (ImGui::SmallButton("X")) {
				kill = e;
			}
			ImGui::PopID();
		}
		if (kill != entt::null) {
			ecs.destroyEntity(kill);
		}
		if (ImGui::SmallButton("Add Axis")) {
			auto e = ecs.createEntity("wght");
			rigkit::ecs::CFontAxis ax;
			ax.tag = "wght";
			ax.name = "Weight";
			ax.min = 100.f;
			ax.defaultValue = 400.f;
			ax.max = 900.f;
			ecs.addComponent(e, ax);
			rigkit::ecs::CName n;
			n.name = "wght";
			n.stableId = "wght";
			ecs.addComponent(e, n);
			rigkit::ecs::CRelationship rel;
			rel.parent = face;
			ecs.addComponent(e, rel);
		}
	}

	void renderMaster(rigkit::MEcs& ecs, entt::entity face, entt::entity layer) {
		if (layer == entt::null || !ecs.registry().valid(layer) ||
			!ecs.hasComponent<rigkit::ecs::CFontLayer>(layer)) {
			return;
		}
		if (!ecs.hasComponent<rigkit::ecs::CFontMaster>(layer)) {
			ImGui::TextDisabled("Active layer has no design-space location.");
			if (ImGui::SmallButton("Make Master")) {
				ecs.addComponent(layer, defaultMaster(ecs, face));
			}
			return;
		}
		auto& m = ecs.getComponent<rigkit::ecs::CFontMaster>(layer);
		for (auto e : axesOfFace(ecs, face)) {
			const auto& ax = ecs.getComponent<rigkit::ecs::CFontAxis>(e);
			float v = m.valueFor(ax.tag, ax.defaultValue);
			const char* label = ax.name.empty() ? ax.tag.c_str() : ax.name.c_str();
			ImGui::SetNextItemWidth(rigkit::uiPx(120.f));
			if (ImGui::DragFloat(label, &v, 1.f, ax.min, ax.max, "%g")) {
				m.setValue(ax.tag, v);
			}
		}
		if (ImGui::SmallButton("Remove Master")) {
			ecs.removeComponent<rigkit::ecs::CFontMaster>(layer);
		}
	}

	rigkit::ecs::CFontMaster defaultMaster(rigkit::MEcs& ecs, entt::entity face) {
		rigkit::ecs::CFontMaster m;
		for (auto e : axesOfFace(ecs, face)) {
			const auto& ax = ecs.getComponent<rigkit::ecs::CFontAxis>(e);
			if (!ax.tag.empty()) {
				m.setValue(ax.tag, ax.defaultValue);
			}
		}
		return m;
	}

	/// New master layers copy the active layer's outlines so every master
	/// keeps the same glyph set (interpolation needs matching topology).
	void addLayer(rigkit::MEcs& ecs, entt::entity face, bool master) {
		const auto layers = rigkit::font::layersOfFace(ecs, face);
		char name[32];
		std::snprintf(name, sizeof(name), master ? "master-%zu" : "layer-%zu", layers.size());
		auto e = ecs.createEntity(name);
		rigkit::ecs::CFontLayer lay;
		lay.role = master ? rigkit::ecs::CFontLayer::Spare : rigkit::ecs::CFontLayer::Background;
		ecs.addComponent(e, lay);
		rigkit::ecs::CName n;
		n.name = name;
		n.stableId = name;
		ecs.addComponent(e, n);
		rigkit::ecs::CRelationship rel;
		rel.parent = face;
		ecs.addComponent(e, rel);
		if (master) {
			ecs.addComponent(e, defaultMaster(ecs, face));
			entt::entity source = m_app->activeLayer();
			if (source == entt::null || !ecs.registry().valid(source)) {
				source = layers.empty() ? entt::null : layers.front();
			}
			copyGlyphs(ecs, source, e);
		}
		m_app->selectLayer(e);
	}

	void copyGlyphs(rigkit::MEcs& ecs, entt::entity from, entt::entity to) {
		if (from == entt::null) {
			return;
		}
		std::vector<entt::entity> src;
		for (auto g : ecs.registry().view<rigkit::ecs::CFontGlyph>()) {
			if (ecs.hasComponent<rigkit::ecs::CRelationship>(g) &&
				ecs.getComponent<rigkit::ecs::CRelationship>(g).parent == from) {
				src.push_back(g);
			}
		}
		for (auto g : src) {
			const std::string name = rigkit::font::stableName(ecs, g);
			auto e = ecs.createEntity(name);
			ecs.addComponent(e, ecs.getComponent<rigkit::ecs::CFontGlyph>(g));
			if (ecs.hasComponent<rigkit::ecs::CPath>(g)) {
				ecs.addComponent(e, ecs.getComponent<rigkit::ecs::CPath>(g));
			}
			rigkit::ecs::CName n;
			n.name = name;
			n.stableId = name;
			ecs.addComponent(e, n);
			rigkit::ecs::CRelationship rel;
			rel.parent = to;
			ecs.addComponent(e, rel);
		}
	}

	void deleteLayer(rigkit::MEcs& ecs, entt::entity layer) {
		std::vector<entt::entity> doomed;
		for (auto g : ecs.registry().view<rigkit::ecs::CFontGlyph>()) {
			if (!ecs.hasComponent<rigkit::ecs::CRelationship>(g) ||
				ecs.getComponent<rigkit::ecs::CRelationship>(g).parent != layer) {
				continue;
			}
			for (auto child : ecs.registry().view<rigkit::ecs::CRelationship>()) {
				if (ecs.getComponent<rigkit::ecs::CRelationship>(child).parent == g) {
					doomed.push_back(child);
				}
			}
			doomed.push_back(g);
		}
		doomed.push_back(layer);
		for (auto e : doomed) {
			ecs.destroyEntity(e);
		}
		m_app->selectLayer(entt::null);
	}

	UfomatApp* m_app = nullptr;
	rigkit::LayerStackState m_stackState;
};

} // namespace

namespace ufomat {

void registerLayersSlot(rigkit::Mui& mui, UfomatApp* app) {
	auto layersSlot = std::make_shared<UfomatLayersSlot>(app);
	rigkit::PanelSlot slot;
	slot.id = "ufomat.layers";
	slot.label = "Layers";
	slot.order = 10;
	slot.contextDomain = "font";
	slot.draw = [app, layersSlot]() { layersSlot->drawBody(app ? app->getEngine() : nullptr); };
	slot.drawFooter = [app, layersSlot]() {
		layersSlot->drawFooter(app ? app->getEngine() : nullptr);
	};
	mui.registerPanelSlot(rigkit::panel::kLayers, std::move(slot), "Host");
}

} // namespace ufomat
