/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/weight/brush/Coat.h>
#include <api/brep/weight/brush/Keeping.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <vector>

#include "Change.h"
#include "Painting.h"

namespace v3d::editor::command::weight {

/**
 * @return how many points any of a stroke's coats reaches
 **/
std::size_t reached(const std::vector<v3d::brep::weight::brush::Coat>& coats);

/**
 * @return what a stroke keeps of a mesh's weights, or a failure when a locked group is not one of
 *         the mesh
 **/
[[nodiscard]] std::expected<v3d::brep::weight::brush::Keeping, v3d::type::Failure> keepingOf(const Change::Subject& subject, const v3d::brep::BRep& mesh,
    const Painting& painting);

};  // namespace v3d::editor::command::weight
