/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::view::figure {

/**
 * A mesh that a slot of a figure shows, and where its points are on the figure's plane.
 **/
struct Bent final {
    std::size_t source = 0;                             /**< the attachment that has the geometry, an index into the setup's **/
    const v3d::brep::BRep* geometry = nullptr;          /**< the figure's, which outlives this **/
    std::vector<std::optional<glm::vec3>> points{};     /**< by vertex, or nothing for one that no face uses **/
};

};  // namespace v3d::editor::view::figure
