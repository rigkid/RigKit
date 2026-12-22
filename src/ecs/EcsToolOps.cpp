#include "ecs/EcsToolOps.h"

#include "ecs/MEcs.h"
#include "ecs/PropertyJson.h"

namespace rigkit {
namespace {

bool resolveEntity(MEcs& ecs, const json& args, entt::entity& out, std::string& err) {
	if (!args.contains("entity") || !args["entity"].is_number_integer()) {
		err = "entity must be the integer id from ecs_list_entities";
		return false;
	}
	const auto id = static_cast<entt::id_type>(args["entity"].get<long long>());
	const entt::entity e = static_cast<entt::entity>(id);
	if (!ecs.registry().valid(e)) {
		err = "no such entity: " + std::to_string(id);
		return false;
	}
	out = e;
	return true;
}

const ComponentTypeInfo* findComponent(MEcs& ecs, const std::string& name) {
	for (const auto& info : ecs.componentTypes()) {
		if (info.name == name) {
			return &info;
		}
	}
	return nullptr;
}

} // namespace

json ecsListEntities(MEcs& ecs, std::size_t maxListed) {
	json out = json::array();
	std::size_t count = 0;
	for (entt::entity e : ecs.getAllEntities()) {
		if (++count > maxListed) {
			break;
		}
		json comps = json::array();
		for (const auto& info : ecs.componentTypes()) {
			if (ecs.hasRegisteredComponent(info, e)) {
				comps.push_back(info.name);
			}
		}
		out.push_back({{"entity", static_cast<long long>(entt::to_integral(e))},
					   {"name", ecs.entityName(e)},
					   {"components", comps}});
	}
	return out;
}

bool ecsInspectEntity(MEcs& ecs, const json& args, json& out, std::string& err) {
	entt::entity e = entt::null;
	if (!resolveEntity(ecs, args, e, err)) {
		return false;
	}
	json comps = json::object();
	for (const auto& info : ecs.componentTypes()) {
		if (!ecs.hasRegisteredComponent(info, e)) {
			continue;
		}
		auto props = ecs.registeredProperties(info, e);
		json fields = propsToJson(props);
		for (const auto& p : props) {
			// A choice reads as its label, the way the Rig schemas spell it.
			if (p.type == EPT_ENUM && p.enumNames) {
				const int v = *static_cast<const int*>(p.data);
				if (v >= 0 && v < p.enumCount) {
					fields[p.name] = p.enumNames[v];
				}
			}
		}
		comps[info.name] = std::move(fields);
	}
	out = json{{"entity", static_cast<long long>(entt::to_integral(e))},
			   {"name", ecs.entityName(e)},
			   {"components", comps}};
	return true;
}

bool ecsSetProperty(MEcs& ecs, const json& args, std::string& err) {
	entt::entity e = entt::null;
	if (!resolveEntity(ecs, args, e, err)) {
		return false;
	}
	const std::string component = args.value("component", "");
	const std::string property = args.value("property", "");
	if (component.empty() || property.empty() || !args.contains("value")) {
		err = "need component, property and value";
		return false;
	}
	const ComponentTypeInfo* info = findComponent(ecs, component);
	if (!info) {
		err = "unknown component: " + component;
		return false;
	}
	if (!ecs.hasRegisteredComponent(*info, e)) {
		err = "entity has no " + component;
		return false;
	}
	auto props = ecs.registeredProperties(*info, e);
	const sProp* target = nullptr;
	for (const auto& p : props) {
		if (p.name == property && p.type != EPT_BUTTON) {
			target = &p;
			break;
		}
	}
	if (!target) {
		err = component + " has no editable property " + property;
		return false;
	}
	json value = args["value"];
	if (target->type == EPT_ENUM && target->enumNames && value.is_string()) {
		int index = -1;
		for (int i = 0; i < target->enumCount; ++i) {
			if (value.get<std::string>() == target->enumNames[i]) {
				index = i;
				break;
			}
		}
		if (index < 0) {
			err = "unknown choice for " + property;
			return false;
		}
		value = index;
	}
	jsonToProps(json{{property, value}}, props);
	return true;
}

} // namespace rigkit
