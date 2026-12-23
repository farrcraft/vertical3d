/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/Scene.h>

#include "Attribute.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command {

/**
 * A rectangle of the texture, by its lower left and upper right corners.
 **/
struct UvRect final {
    glm::vec2 min{ 0.0F, 0.0F };
    glm::vec2 max{ 1.0F, 1.0F };
};

/**
 * Lay the selected faces of every selected mesh flat in a rectangle of the texture.
 *
 * Each mesh's faces are seen along the average of their normals, from outside, so a texture is
 * not mirrored. The mesh's y axis runs up the texture. Seen from straight above its z axis does,
 * and seen from straight below its -z axis. What is seen is stretched to fill the rectangle, so
 * faces that hide one another overlap, and a face seen edge on has no area.
 *
 * The coordinates go into the mesh's UV attribute, which is made, with every other corner at
 * (0, 0), when the mesh has none.
 *
 * @return the change, or why there is none: no face is selected, the rectangle has no area, the
 *         normals of a mesh's faces cancel out, or its UV attribute is not a Uv on corners
 **/
[[nodiscard]] Assigned projectUvs(const boost::shared_ptr<scene::Scene>& scene, const UvRect& rect);

};  // namespace v3d::editor::command
