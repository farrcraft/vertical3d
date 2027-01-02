/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>

#include <cstdint>
#include <expected>
#include <functional>

#include "Outlining.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure::mesh {

/**
 * Gives the pixels of an image::Part by its id, or why there are none.
 **/
using Pixels = std::function<std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure>(std::int64_t part)>;

/**
 * Trace the image a region or a mesh shows at rest, and give it the outlines as a mesh. The image
 * stays where it is. An island of paint has an outline of its own, and a hole is filled.
 *
 * - A region becomes a mesh, and keeps what makeMesh() keeps.
 * - A mesh has every point replaced. The new ones take their weights and their blend shapes'
 *   offsets from the nearest places on the old mesh. It keeps its binds and its weight groups, and
 *   loses its fixed edges.
 *
 * No point is selected after it.
 *
 * It is refused for anything else, for an image with nothing painted, and for a setting out of
 * range. It is refused for a mesh that brep::flat::replaceOutlines() refuses.
 **/
[[nodiscard]] Change::Made trace(const Change::Subject& subject, const Pixels& pixels, const Outlining& outlining);

};  // namespace v3d::editor::command::figure::mesh
