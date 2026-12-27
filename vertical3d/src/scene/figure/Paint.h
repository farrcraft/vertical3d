/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Slot.h>

#include <optional>
#include <string>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::figure {

/**
 * What the material of a part is made from. Two equal ones look the same, so the parts that have
 * them share a material.
 **/
struct Paint final {
    /**
     * An image file as a render reads it.
     **/
    struct Picture final {
        std::string file;               /**< where it is, as a render finds it **/
        bool premultiplied = false;     /**< whether its colours are multiplied by its alpha, as they are stored **/

        bool operator==(const Picture& other) const = default;
    };

    std::optional<Picture> picture{};   /**< none for a part whose image cannot be read, which is shown as white **/
    glm::vec4 colour{ 1.0F };           /**< multiplies the picture, straight and as it is displayed **/
    std::optional<glm::vec3> dark{};    /**< the colour where the picture is black, for a two-colour tint **/
    v3d::animation::rig::Slot::Blend blend = v3d::animation::rig::Slot::Blend::Normal;

    /**
     * Whether the scene's lights light it. It is false for an additive part, which always shows its
     * own colour, and for one that multiplies, which has no colour of its own to light.
     **/
    bool lit = false;

    /**
     * What a part of a figure is painted with.
     *
     * @param part one that draws
     * @param picture its image, or none for one that cannot be read
     * @param lit whether the scene lights the figure
     **/
    static Paint of(const v3d::animation::rig::Part& part, const std::optional<Picture>& picture, bool lit);

    /**
     * A name for the material: "figure", the name of the picture's file and a number made from all
     * the paint holds. Two paints that differ have different names, and one paint has the same name
     * in every run.
     **/
    std::string name() const;

    bool operator==(const Paint& other) const = default;
};

};  // namespace v3d::editor::scene::figure
