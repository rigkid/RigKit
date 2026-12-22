#pragma once

#include <cstddef>
#include <string>

#include "core/json.h"

namespace rigkit {

class MEcs;

/**
 * @file EcsToolOps.h
 * @brief The three live-scene operations an agent tool can offer: list, inspect, set one field.
 * @details Pure bodies over `MEcs`, the component catalog and `GetProperties()` (via
 * `PropertyJson`), so every registered component is visible without per-type code. Packs wrap
 * them as tools (rigLlm for the in-app chat, rigMcp for outside agents) and own the
 * confirmation policy; nothing here asks anyone. Entities are addressed by the integer id that
 * `ecsListEntities` returns. None of these create or destroy entities or touch the filesystem.
 */

/** @brief Names and component names of up to @p maxListed entities, as a JSON array. */
json ecsListEntities(MEcs& ecs, std::size_t maxListed = 400);

/**
 * @brief Every registered component of `args["entity"]` with its field values.
 * @param out Set to `{entity, name, components}` on success.
 * @return false with @p err when the entity id is missing or not valid.
 */
bool ecsInspectEntity(MEcs& ecs, const json& args, json& out, std::string& err);

/**
 * @brief Set one field: `args` carries `entity`, `component`, `property` and `value`.
 * @details An enum field accepts its label as a string. Buttons are not editable.
 * @return false with @p err when anything does not resolve.
 */
bool ecsSetProperty(MEcs& ecs, const json& args, std::string& err);

} // namespace rigkit
