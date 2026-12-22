#include "StageProp.h"

#include "AssimpIO.h"
#include "CGroup.h"
#include "CRelationship.h"
#include "CRenderMaterial.h"
#include "CSelectable.h"
#include "CSelection.h"
#include "CTransform.h"

namespace stage {

bool addProp(rigkit::MEcs& ecs, const std::string& path, std::string* err) {
	rigkit::assimp::IoResult loaded;
	rigkit::ecs::CDrawStyle style;
	style.setFillColor(0.15f, 0.75f, 0.35f);
	style.hasStroke = false;
	auto prop = rigkit::assimp::makeMeshFromFile(ecs, path, style, "prop", &loaded);
	if (prop == entt::null) {
		if (err) {
			*err = loaded.error.empty() ? "prop mesh failed to load" : loaded.error;
		}
		return false;
	}
	auto& xf = ecs.getComponent<rigkit::ecs::CTransform>(prop);
	xf.position = {-1.4f, 0.f, 1.1f};

	ecs.addComponent(prop, rigkit::ecs::CSelectable{});
	rigkit::ecs::CSelection selection;
	selection.isSelected = true;
	ecs.addComponent(prop, selection);
	return true;
}

bool addMultiProp(rigkit::MEcs& ecs, const std::string& path, std::string* err) {
	rigkit::assimp::IoResult loaded;
	rigkit::ecs::CDrawStyle style;
	style.setFillColor(1.f, 1.f, 1.f);
	style.hasStroke = false;
	auto root = rigkit::assimp::makeMeshFromFile(ecs, path, style, "prop-multi", &loaded);
	if (root == entt::null) {
		if (err) {
			*err = loaded.error.empty() ? "multi prop failed to load" : loaded.error;
		}
		return false;
	}
	if (!ecs.hasComponent<rigkit::ecs::CGroup>(root)) {
		if (err) {
			*err = "multi prop did not spawn a group root";
		}
		return false;
	}
	int children = 0;
	int materials = 0;
	for (auto entity : ecs.view<rigkit::ecs::CRelationship>()) {
		if (ecs.getComponent<rigkit::ecs::CRelationship>(entity).parent != root) {
			continue;
		}
		++children;
		if (ecs.hasComponent<rigkit::ecs::CRenderMaterial>(entity)) {
			++materials;
		}
	}
	if (children < 2 || materials < 2) {
		if (err) {
			*err = "multi prop expected 2+ material children (have " + std::to_string(children) +
				   " children, " + std::to_string(materials) + " materials)";
		}
		return false;
	}
	ecs.getComponent<rigkit::ecs::CTransform>(root).position = {-2.2f, 0.f, 0.2f};
	return true;
}

} // namespace stage
