/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "Blend.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * A place in a figure's draw order, on one of its joints, that shows one attachment at a time or
 * none.
 **/
struct Slot final {
    std::int64_t id = 0;            /**< unique within the document, and never reused in it **/
    std::string name;               /**< unique within the figure **/
    std::int64_t joint = 0;         /**< the document id of the 2D joint it stands on **/
    std::string shows;              /**< the name of the attachment shown at rest, or empty for none **/
    glm::vec4 colour{ 1.0F };       /**< multiplies every part it shows, in straight RGBA **/

    /**
     * The colour the darkest texel becomes, for a two-colour tint, or none for a slot tinted by
     * colour alone.
     **/
    std::optional<glm::vec3> dark{};
    Blend blend = Blend::Normal;

    bool operator==(const Slot& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat
