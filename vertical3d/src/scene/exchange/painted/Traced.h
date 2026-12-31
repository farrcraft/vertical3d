/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/image/Image.h>
#include <api/type/Failure.h>

#include <expected>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted {

/**
 * The flat geometry of a mesh that follows the outlines of what an image has painted, with its UVs.
 * It has no points inside the outlines.
 *
 * @param corner where the image's top left corner is, in the space of the mesh's joint
 * @param speckled receives whether islands were left out as specks
 * @return the geometry, or why there is none
 **/
[[nodiscard]] std::expected<boost::shared_ptr<v3d::brep::BRep>, v3d::type::Failure> traced(const v3d::image::Image& image, const glm::vec2& corner,
    float pixelsPerUnit, bool* speckled);

};  // namespace v3d::editor::scene::exchange::painted
