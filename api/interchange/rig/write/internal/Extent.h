/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include <glm/vec2.hpp>

namespace v3d::interchange::rig::write::internal {

/**
 * A rectangle in uvs.
 **/
struct Extent final {
    glm::vec2 min{ 0.0F };
    glm::vec2 max{ 1.0F };

    /**
     * What a mesh's uvs reach across its image: the whole of it, and more where they pass its
     * edges.
     **/
    static Extent reached(const std::vector<glm::vec2>& uvs);

    /**
     * The least rectangle that holds some uvs, of which there is at least one.
     **/
    static Extent spanned(const std::vector<glm::vec2>& uvs);

    /**
     * @return whether it has an area
     **/
    bool sized() const;

    /**
     * @return the place on this of a uv that runs from 0 to 1 across it, which is an edge's own at
     *         0 and at 1
     **/
    glm::vec2 at(glm::vec2 uv) const;

    /**
     * @return where a place on this is, from 0 to 1 across it
     **/
    glm::vec2 across(glm::vec2 place) const;
};

};  // namespace v3d::interchange::rig::write::internal
