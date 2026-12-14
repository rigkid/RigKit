#pragma once

#include <string>

#include "ecs/MEcs.h"

namespace stage {

/**
 * @brief Import a mesh file as entity `prop` and select it.
 * @details **rigAssimp** (glTF and the other formats that build enables).
 * Normals / tangents / UVs / PBR maps land on `CMesh` + `CRenderMaterial`.
 * @p err receives the Assimp error when the load fails.
 */
bool addProp(rigkit::MEcs& ecs, const std::string& path, std::string* err);

/**
 * @brief Import a multi-material mesh as group `prop-multi` with child parts.
 * @return false when Assimp fails or the file collapses to a single part.
 */
bool addMultiProp(rigkit::MEcs& ecs, const std::string& path, std::string* err);

} // namespace stage
