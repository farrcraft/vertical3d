/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <optional>

#include "Command.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

/**
 * The values place() sets items' placements to. A value left empty keeps what each item shows.
 *
 * The rotation is three angles in degrees, turned in each item's own order. In the parent's space
 * the values are the item's own placement, as the properties editor shows it and a key holds it. A
 * joint's own placement is measured from its rest, so for a joint the values are where it stands in
 * its parent, and place() sets the placement that puts it there.
 * In the scene's space they are where the item stands, how it is turned and how large it is in
 * the scene, and place() sets the placement in the parent's space that puts it there.
 **/
struct Placing final {
    enum class Space : std::uint8_t { Parent, Scene };

    std::optional<glm::vec3> translation;
    std::optional<glm::vec3> rotation;
    std::optional<glm::vec3> scale;
    Space space = Space::Parent;
};

/**
 * Set items' placements to values, as one change, keyed when auto key is on.
 *
 * Each item starts from the placement the current frame shows, and takes the values given. An
 * item given twice is placed once. In the scene's space an item is placed after the items above
 * it, so it is placed under where they have been put.
 *
 * In the scene's space, an item whose parents scale it by no amount on some axis cannot be
 * placed at all. A rotation or a scale cannot be held under parents that do not scale evenly. A
 * scale is even when it is the same positive amount on every axis, with no shear. When one item
 * cannot be placed, nothing is set on any item.
 *
 * A 2D joint stays in its figure's plane. A translation or a rotation that takes it off the plane
 * is refused, and a scale along z does nothing. In the parent's space the plane is z = 0. In the
 * scene's space only the space of the figure has to scale evenly, since a 2D joint holds the shear
 * that the joints above it give it.
 *
 * @return the change, already made, or an empty pointer when every item already stands where the
 *         values put it. Otherwise why an item cannot take the values, and nothing is set
 **/
[[nodiscard]] std::expected<boost::shared_ptr<Command>, v3d::type::Failure> place(const boost::shared_ptr<scene::Scene>& scene,
    const scene::Items& items, const Placing& placing);

};  // namespace v3d::editor::command
